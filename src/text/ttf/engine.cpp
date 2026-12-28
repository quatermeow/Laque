#include "text/atlas.h"
#include "text/ttf/font.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace laque {

namespace {

bool readFileBytes(const char* path, std::vector<u8>& out) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs) return false;
    auto sz = ifs.tellg();
    if (sz <= 0 || sz > 32 * 1024 * 1024) return false;
    out.resize(static_cast<size_t>(sz));
    ifs.seekg(0, std::ios::beg);
    return static_cast<bool>(ifs.read(reinterpret_cast<char*>(out.data()), sz));
}

u32 nextUtf8(const char*& p, const char* end) {
    unsigned char b0 = static_cast<unsigned char>(*p++);
    if (b0 < 0x80) return b0;
    if ((b0 & 0xE0) == 0xC0 && p < end) {
        return ((b0 & 0x1Fu) << 6) | (static_cast<unsigned char>(*p++) & 0x3Fu);
    }
    if ((b0 & 0xF0) == 0xE0 && p + 1 < end) {
        u32 b1 = static_cast<unsigned char>(*p++);
        u32 b2 = static_cast<unsigned char>(*p++);
        return ((b0 & 0x0Fu) << 12) | ((b1 & 0x3Fu) << 6) | (b2 & 0x3Fu);
    }
    if ((b0 & 0xF8) == 0xF0 && p + 2 < end) {
        u32 b1 = static_cast<unsigned char>(*p++);
        u32 b2 = static_cast<unsigned char>(*p++);
        u32 b3 = static_cast<unsigned char>(*p++);
        return ((b0 & 0x07u) << 18) | ((b1 & 0x3Fu) << 12) | ((b2 & 0x3Fu) << 6) | (b3 & 0x3Fu);
    }
    return b0;
}

class TtfTextEngine final : public TextEngine {
public:
    bool init(f32 dpiScale) override {
        m_dpi = dpiScale > 0.25f ? dpiScale : 1.0f;
        m_atlas.reset();
        m_cache.clear();
        tryLoadDefaults();
        return true;
    }

    void shutdown() override {
        m_cache.clear();
    }

    void setDpi(f32 dpiScale) override {
        f32 d = dpiScale > 0.25f ? dpiScale : 1.0f;
        if (std::fabs(d - m_dpi) > 0.01f) {
            m_dpi = d;
            m_atlas.reset();
            m_cache.clear();
        }
    }

    bool loadFont(Str path, TextFamily slot) override {
        std::string p(path);
        std::vector<u8> bytes;
        if (!readFileBytes(p.c_str(), bytes)) return false;
        return loadFontFromMemory({ bytes.data(), static_cast<u32>(bytes.size()) }, slot);
    }

    bool loadFontFromMemory(Span<const u8> data, TextFamily slot) override {
        ttf::Font& dst = (slot == TextFamily::Mono) ? m_mono : m_sans;
        if (!dst.load(data)) return false;
        m_cache.clear();
        m_atlas.reset();
        return true;
    }

    TextMetrics measure(Str text, const TextStyle& style, f32 maxWidth) override {
        const ttf::Font& f = pickFont(style.family);
        TextMetrics tm{};
        f32 px = style.size > 1.0f ? style.size : 13.0f;
        f32 mult = style.lineHeight > 0.5f ? style.lineHeight : 1.38f;
        tm.lineH = std::ceil(px * mult);
        if (!f.valid()) {
            tm.capHeight = px * 0.72f;
            tm.descent = px * 0.22f;
            tm.ascent = std::floor((tm.lineH + tm.capHeight) * 0.5f + 0.5f);
            tm.width = static_cast<f32>(text.size()) * px * 0.54f;
            tm.height = tm.lineH;
            return tm;
        }
        f32 sc = f.scaleForPx(px);
        tm.descent = -static_cast<f32>(f.descent()) * sc;
        tm.capHeight = static_cast<f32>(f.capHeight()) * sc;
        tm.ascent = std::floor((tm.lineH + tm.capHeight) * 0.5f + 0.5f);

        f32 lineW = 0.0f, maxLineW = 0.0f;
        u32 lines = 1;
        u16 prevGid = 0;
        const char* p = text.data();
        const char* end = p + text.size();
        while (p < end) {
            u32 cp = nextUtf8(p, end);
            if (cp == '\n') {
                maxLineW = std::max(maxLineW, lineW);
                lineW = 0.0f;
                ++lines;
                prevGid = 0;
                continue;
            }
            if (cp == '\r') continue;
            u16 gid = f.glyphIndex(cp);
            f32 adv = static_cast<f32>(f.advanceWidth(gid)) * sc + style.tracking;
            if (prevGid) adv += static_cast<f32>(f.kerning(prevGid, gid)) * sc;
            if (maxWidth > 0.0f && style.wrap && lineW > 0.0f && lineW + adv > maxWidth) {
                maxLineW = std::max(maxLineW, lineW);
                lineW = adv;
                ++lines;
            } else {
                lineW += adv;
            }
            prevGid = gid;
        }
        tm.width = std::max(maxLineW, lineW);
        tm.height = static_cast<f32>(lines) * tm.lineH;
        return tm;
    }

    f32 lineHeight(const TextStyle& style) override {
        f32 px = style.size > 1.0f ? style.size : 13.0f;
        f32 mult = style.lineHeight > 0.5f ? style.lineHeight : 1.38f;
        return std::ceil(px * mult);
    }

    f32 ascent(const TextStyle& style) override {
        const ttf::Font& f = pickFont(style.family);
        f32 px = style.size > 1.0f ? style.size : 13.0f;
        f32 lh = lineHeight(style);
        f32 capH = f.valid() ? static_cast<f32>(f.capHeight()) * f.scaleForPx(px) : px * 0.72f;
        return std::floor((lh + capH) * 0.5f + 0.5f);
    }

    GlyphInfo glyph(u32 cp, TextFamily family, f32 size, Weight weight) override {
        (void)weight;
        const ttf::Font& f = pickFont(family);
        if (!f.valid()) return {};
        u32 qSize = static_cast<u32>(std::round((size > 1.0f ? size : 13.0f) * m_dpi * 2.0f));
        u64 key = (static_cast<u64>(cp) << 24) | (static_cast<u64>(qSize & 0xFFFFFu) << 4) | static_cast<u64>(family);
        auto it = m_cache.find(key);
        if (it != m_cache.end()) return it->second;

        f32 px = static_cast<f32>(qSize) * 0.5f;
        f32 sc = f.scaleForPx(px);
        f32 invDpi = 1.0f / m_dpi;
        u16 gid = f.glyphIndex(cp);
        GlyphInfo gi{};
        gi.advance = static_cast<f32>(f.advanceWidth(gid)) * sc * invDpi;
        if (gid == 0 || cp <= 32) {
            gi.valid = false;
            m_cache.emplace(key, gi);
            return gi;
        }
        std::vector<ttf::Edge> edges;
        ttf::GlyphBox box{};
        if (!f.buildEdges(gid, sc, edges, box)) {
            gi.valid = false;
            m_cache.emplace(key, gi);
            return gi;
        }
        std::vector<u8> alpha;
        u32 gw = 0, gh = 0;
        ttf::rasterizeEdges(edges, box, alpha, gw, gh);
        AtlasRect ar = m_atlas.alloc(gw, gh);
        if (!ar.ok) {
            m_atlas.reset();
            m_cache.clear();
            ar = m_atlas.alloc(gw, gh);
            if (!ar.ok) return gi;
        }
        m_atlas.write(ar.x, ar.y, gw, gh, alpha.data(), gw);
        f32 aw = static_cast<f32>(m_atlas.width());
        f32 ah = static_cast<f32>(m_atlas.height());
        gi.x = static_cast<f32>(ar.x);
        gi.y = static_cast<f32>(ar.y);
        gi.w = static_cast<f32>(gw) * invDpi;
        gi.h = static_cast<f32>(gh) * invDpi;
        gi.bearingX = static_cast<f32>(box.x0) * invDpi;
        gi.bearingY = static_cast<f32>(-box.y0) * invDpi;
        gi.u0 = static_cast<f32>(ar.x) / aw;
        gi.v0 = static_cast<f32>(ar.y) / ah;
        gi.u1 = static_cast<f32>(ar.x + gw) / aw;
        gi.v1 = static_cast<f32>(ar.y + gh) / ah;
        gi.valid = true;
        m_cache.emplace(key, gi);
        return gi;
    }

    f32 glyphAdvance(u32 cp, TextFamily family, f32 size, Weight weight) override {
        return glyphAdvanceOnly(cp, family, size, weight);
    }

    f32 glyphAdvanceOnly(u32 cp, TextFamily family, f32 size, Weight weight) override {
        (void)weight;
        const ttf::Font& f = pickFont(family);
        if (!f.valid()) return size * 0.54f;
        return static_cast<f32>(f.advanceWidth(f.glyphIndex(cp))) * f.scaleForPx(size > 1.0f ? size : 13.0f);
    }

    f32 kerningPair(u32 leftCp, u32 rightCp, TextFamily family, f32 size, Weight weight) override {
        (void)weight;
        const ttf::Font& f = pickFont(family);
        if (!f.valid()) return 0.0f;
        return static_cast<f32>(f.kerning(f.glyphIndex(leftCp), f.glyphIndex(rightCp))) * f.scaleForPx(size > 1.0f ? size : 13.0f);
    }

    const u8* atlasData() const override { return m_atlas.data(); }
    u32 atlasWidth() const override { return m_atlas.width(); }
    u32 atlasHeight() const override { return m_atlas.height(); }
    bool atlasDirty() const override { return m_atlas.dirty(); }
    bool atlasDirtyRect(u32& x0, u32& y0, u32& x1, u32& y1) const override { return m_atlas.dirtyRect(x0, y0, x1, y1); }
    void clearAtlasDirty() override { m_atlas.clearDirty(); }
    bool atlasWasReset() const override { return m_atlas.wasReset(); }
    void clearAtlasReset() override { m_atlas.clearReset(); }

private:
    const ttf::Font& pickFont(TextFamily fam) const {
        if (fam == TextFamily::Mono && m_mono.valid()) return m_mono;
        return m_sans;
    }

    void tryLoadDefaults() {
        static const char* const kSansCandidates[] = {
            "/system/fonts/Roboto-Regular.ttf",
            "/system/fonts/NotoSans-Regular.ttf",
            "/system/fonts/DroidSans.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
            "/usr/share/fonts/truetype/ubuntu/Ubuntu-R.ttf",
            "/usr/share/fonts/TTF/DejaVuSans.ttf",
            "C:/Windows/Fonts/segoeui.ttf",
            "C:/Windows/Fonts/arial.ttf",
        };
        static const char* const kMonoCandidates[] = {
            "/system/fonts/DroidSansMono.ttf",
            "/system/fonts/RobotoMono-Regular.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
            "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
            "/usr/share/fonts/TTF/DejaVuSansMono.ttf",
            "C:/Windows/Fonts/consola.ttf",
        };
        for (const char* p : kSansCandidates) {
            if (!m_sans.valid() && loadFont(p, TextFamily::Sans)) break;
        }
        for (const char* p : kMonoCandidates) {
            if (!m_mono.valid() && loadFont(p, TextFamily::Mono)) break;
        }
    }

    f32 m_dpi = 1.0f;
    GlyphAtlas m_atlas{ 1024, 1024 };
    ttf::Font m_sans;
    ttf::Font m_mono;
    std::unordered_map<u64, GlyphInfo> m_cache;
};

}

TextEngine* createTtfTextEngine() {
    return new TtfTextEngine();
}

}

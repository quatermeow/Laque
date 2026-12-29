#include "text/atlas.h"
#include "text/ttf/fallback.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>
#include <vector>

namespace laque {

namespace {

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

inline bool isBoldWeight(Weight w) {
    return w == Weight::SemiBold || w == Weight::Bold;
}

class TtfTextEngine final : public TextEngine {
public:
    bool init(f32 dpiScale) override {
        m_dpi = dpiScale > 0.25f ? dpiScale : 1.0f;
        m_atlas.reset();
        m_cache.clear();
        m_fonts.initSystemFonts();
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
            m_colorAtlas.reset();
            m_cache.clear();
        }
    }

    bool loadFont(Str path, TextFamily slot) override {
        std::string p(path);
        std::vector<u8> bytes;
        if (!ttf::readFontFile(p.c_str(), bytes)) return false;
        return loadFontFromMemory({ bytes.data(), static_cast<u32>(bytes.size()) }, slot);
    }

    bool loadFontFromMemory(Span<const u8> data, TextFamily slot) override {
        if (!m_fonts.setPrimary(slot, data, 0)) return false;
        m_cache.clear();
        m_atlas.reset();
        return true;
    }

    TextMetrics measure(Str text, const TextStyle& style, f32 maxWidth) override {
        bool bold = isBoldWeight(style.weight);
        const ttf::Font& pf = m_fonts.primary(style.family, bold, style.italic);
        TextMetrics tm{};
        f32 px = style.size > 1.0f ? style.size : 13.0f;
        f32 mult = style.lineHeight > 0.5f ? style.lineHeight : 1.38f;
        tm.lineH = std::ceil(px * mult);
        if (!pf.valid()) {
            tm.capHeight = px * 0.72f;
            tm.descent = px * 0.22f;
            tm.ascent = std::floor((tm.lineH + tm.capHeight) * 0.5f + 0.5f);
            tm.width = static_cast<f32>(text.size()) * px * 0.54f;
            tm.height = tm.lineH;
            return tm;
        }
        f32 psc = pf.scaleForPx(px);
        tm.descent = -static_cast<f32>(pf.descent()) * psc;
        tm.capHeight = static_cast<f32>(pf.capHeight()) * psc;
        tm.ascent = std::floor((tm.lineH + tm.capHeight) * 0.5f + 0.5f);

        bool rtl = ttf::hasRtlText(text);
        std::vector<u32> lineCps;
        std::vector<u32> visCps;
        f32 maxLineW = 0.0f;
        u32 lines = 1;

        auto flushLine = [&]() {
            const u32* cps = lineCps.data();
            u32 cnt = static_cast<u32>(lineCps.size());
            if (rtl && cnt > 0) {
                ttf::reorderBidiLine(cps, cnt, visCps);
                cps = visCps.data();
                cnt = static_cast<u32>(visCps.size());
            }
            f32 lineW = 0.0f;
            u16 prevGid = 0;
            u8 prevFontId = 255;
            for (u32 i = 0; i < cnt; ++i) {
                ttf::ResolvedGlyph rg = m_fonts.resolve(cps[i], style.family, bold, style.italic);
                const ttf::Font* rf = rg.font ? rg.font : &pf;
                f32 sc = rf->scaleForPx(px);
                f32 adv = static_cast<f32>(rf->advanceWidth(rg.gid)) * sc + style.tracking;
                if (prevGid && rg.fontId == prevFontId) {
                    adv += static_cast<f32>(rf->kerning(prevGid, rg.gid)) * sc;
                }
                if (maxWidth > 0.0f && style.wrap && lineW > 0.0f && lineW + adv > maxWidth) {
                    maxLineW = std::max(maxLineW, lineW);
                    lineW = adv;
                    ++lines;
                } else {
                    lineW += adv;
                }
                prevGid = rg.gid;
                prevFontId = rg.fontId;
            }
            maxLineW = std::max(maxLineW, lineW);
            lineCps.clear();
        };

        const char* p = text.data();
        const char* end = p + text.size();
        while (p < end) {
            u32 cp = nextUtf8(p, end);
            if (cp == '\r') continue;
            if (cp == '\n') {
                flushLine();
                ++lines;
                continue;
            }
            lineCps.push_back(cp);
        }
        flushLine();

        tm.width = maxLineW;
        tm.height = static_cast<f32>(lines) * tm.lineH;
        return tm;
    }

    f32 lineHeight(const TextStyle& style) override {
        f32 px = style.size > 1.0f ? style.size : 13.0f;
        f32 mult = style.lineHeight > 0.5f ? style.lineHeight : 1.38f;
        return std::ceil(px * mult);
    }

    f32 ascent(const TextStyle& style) override {
        const ttf::Font& f = m_fonts.primary(style.family, isBoldWeight(style.weight), style.italic);
        f32 px = style.size > 1.0f ? style.size : 13.0f;
        f32 lh = lineHeight(style);
        f32 capH = f.valid() ? static_cast<f32>(f.capHeight()) * f.scaleForPx(px) : px * 0.72f;
        return std::floor((lh + capH) * 0.5f + 0.5f);
    }

    GlyphInfo glyph(u32 cp, TextFamily family, f32 size, Weight weight) override {
        return glyphStyled(cp, family, size, weight, false);
    }

    GlyphInfo glyphStyled(u32 cp, TextFamily family, f32 size, Weight weight, bool italic) override {
        bool bold = isBoldWeight(weight);
        u32 qSize = static_cast<u32>(std::round((size > 1.0f ? size : 13.0f) * m_dpi * 2.0f));
        u64 styleBits = (static_cast<u64>(family) & 1u) | (bold ? 2u : 0u) | (italic ? 4u : 0u);
        u64 key = (static_cast<u64>(cp) << 24) | (static_cast<u64>(qSize & 0x1FFFFu) << 7) | (styleBits << 4);
        auto it = m_cache.find(key);
        if (it != m_cache.end()) return it->second;

        ttf::ResolvedGlyph rg = m_fonts.resolve(cp, family, bold, italic);
        if (!rg.font || !rg.font->valid()) return {};

        f32 px = static_cast<f32>(qSize) * 0.5f;
        f32 sc = rg.font->scaleForPx(px);
        f32 invDpi = 1.0f / m_dpi;
        GlyphInfo gi{};
        gi.advance = static_cast<f32>(rg.font->advanceWidth(rg.gid)) * sc * invDpi;
        if (rg.gid == 0 || cp <= 32) {
            gi.valid = false;
            m_cache.emplace(key, gi);
            return gi;
        }
        if ((cp >= 0x203Cu && cp <= 0x3299u) || (cp >= 0x1F000u && cp <= 0x1FAFFu)) {
            std::vector<u8> rgba;
            u32 cw = 0, ch = 0;
            ttf::GlyphBox cbox{};
            if (rg.font->rasterizeColorGlyph(rg.gid, sc, rgba, cw, ch, cbox)) {
                AtlasRect car = m_colorAtlas.alloc(cw, ch);
                if (!car.ok) {
                    m_colorAtlas.reset();
                    m_cache.clear();
                    car = m_colorAtlas.alloc(cw, ch);
                }
                if (car.ok) {
                    m_colorAtlas.write(car.x, car.y, cw, ch, rgba.data(), cw * 4u);
                    f32 aw = static_cast<f32>(m_colorAtlas.width());
                    f32 ah = static_cast<f32>(m_colorAtlas.height());
                    gi.x = static_cast<f32>(car.x);
                    gi.y = static_cast<f32>(car.y);
                    gi.w = static_cast<f32>(cw) * invDpi;
                    gi.h = static_cast<f32>(ch) * invDpi;
                    gi.bearingX = static_cast<f32>(cbox.x0) * invDpi;
                    gi.bearingY = static_cast<f32>(-cbox.y0) * invDpi;
                    gi.u0 = static_cast<f32>(car.x) / aw;
                    gi.v0 = static_cast<f32>(car.y) / ah;
                    gi.u1 = static_cast<f32>(car.x + cw) / aw;
                    gi.v1 = static_cast<f32>(car.y + ch) / ah;
                    gi.valid = true;
                    gi.isColor = true;
                    m_cache.emplace(key, gi);
                    return gi;
                }
            }
        }
        std::vector<ttf::Edge> edges;
        ttf::GlyphBox box{};
        if (!rg.font->buildEdges(rg.gid, sc, edges, box)) {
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
        ttf::ResolvedGlyph rg = m_fonts.resolve(cp, family, isBoldWeight(weight), false);
        if (!rg.font || !rg.font->valid()) return size * 0.54f;
        return static_cast<f32>(rg.font->advanceWidth(rg.gid)) * rg.font->scaleForPx(size > 1.0f ? size : 13.0f);
    }

    f32 kerningPair(u32 leftCp, u32 rightCp, TextFamily family, f32 size, Weight weight) override {
        bool bold = isBoldWeight(weight);
        ttf::ResolvedGlyph l = m_fonts.resolve(leftCp, family, bold, false);
        ttf::ResolvedGlyph r = m_fonts.resolve(rightCp, family, bold, false);
        if (!l.font || !r.font || l.fontId != r.fontId) return 0.0f;
        return static_cast<f32>(l.font->kerning(l.gid, r.gid)) * l.font->scaleForPx(size > 1.0f ? size : 13.0f);
    }

    const u8* atlasData() const override { return m_atlas.data(); }
    u32 atlasWidth() const override { return m_atlas.width(); }
    u32 atlasHeight() const override { return m_atlas.height(); }
    bool atlasDirty() const override { return m_atlas.dirty(); }
    bool atlasDirtyRect(u32& x0, u32& y0, u32& x1, u32& y1) const override { return m_atlas.dirtyRect(x0, y0, x1, y1); }
    void clearAtlasDirty() override { m_atlas.clearDirty(); }
    bool atlasWasReset() const override { return m_atlas.wasReset(); }
    void clearAtlasReset() override { m_atlas.clearReset(); }
    const u8* colorAtlasData() const override { return m_colorAtlas.data(); }
    u32 colorAtlasWidth() const override { return m_colorAtlas.width(); }
    u32 colorAtlasHeight() const override { return m_colorAtlas.height(); }
    bool colorAtlasDirty() const override { return m_colorAtlas.dirty(); }
    void clearColorAtlasDirty() override { m_colorAtlas.clearDirty(); }
    bool colorAtlasWasReset() const override { return m_colorAtlas.wasReset(); }
    void clearColorAtlasReset() override { m_colorAtlas.clearReset(); }

private:
    f32 m_dpi = 1.0f;
    GlyphAtlas m_atlas{ 1024, 1024 };
    ColorAtlas m_colorAtlas{ 1024, 1024 };
    ttf::FontStack m_fonts;
    std::unordered_map<u64, GlyphInfo> m_cache;
};

}

TextEngine* createTtfTextEngine() {
    return new TtfTextEngine();
}

}

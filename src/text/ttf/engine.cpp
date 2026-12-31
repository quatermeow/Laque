#include "core/flatmap.h"
#include "core/str.h"
#include "text/atlas.h"
#include "text/ttf/fallback.h"
#include "text/unicode.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace laque {

namespace {

inline bool isBoldWeight(Weight w) {
    return w == Weight::SemiBold || w == Weight::Bold;
}

u64 ttfCacheKey(u32 cp, TextFamily family, u32 qSize, bool bold, bool italic, u32 subBin) {
    u64 k = static_cast<u64>(cp)
        | (static_cast<u64>(qSize & 0xFFFFu) << 21)
        | (static_cast<u64>(static_cast<u8>(family) & 1u) << 37)
        | (bold ? (1ull << 38) : 0ull)
        | (italic ? (1ull << 39) : 0ull)
        | (static_cast<u64>(subBin & 3u) << 40);
    return hashInt(0x7F11B3u, k);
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

    void beginFrame() override {
        if (m_atlas.consumePendingReset()) m_cache.clear();
        if (m_colorAtlas.consumePendingReset()) m_cache.clear();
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

    bool loadFontStyled(Str path, TextFamily slot, Weight weight, bool italic) override {
        std::string p(path);
        std::vector<u8> bytes;
        if (!ttf::readFontFile(p.c_str(), bytes)) return false;
        return loadFontStyledFromMemory({ bytes.data(), static_cast<u32>(bytes.size()) }, slot, weight, italic);
    }

    bool loadFontStyledFromMemory(Span<const u8> data, TextFamily slot, Weight weight, bool italic) override {
        if (!m_fonts.setStyled(slot, weight, italic, data, 0)) return false;
        m_cache.clear();
        m_atlas.reset();
        return true;
    }

    bool loadFontFamily(Str familyName, TextFamily slot) override {
        if (!m_fonts.loadFamily(familyName, slot)) return false;
        m_cache.clear();
        m_atlas.reset();
        return true;
    }

    bool addFallbackFont(Str path) override {
        bool ok = m_fonts.addFallbackPath(path);
        if (ok) {
            m_cache.clear();
            m_atlas.reset();
        }
        return ok;
    }

    bool addFallbackFontFromMemory(Span<const u8> data) override {
        bool ok = m_fonts.addFallback(data, 0);
        if (ok) {
            m_cache.clear();
            m_atlas.reset();
        }
        return ok;
    }

    void clearCustomFonts(TextFamily slot) override {
        m_fonts.clearCustom(slot);
        m_cache.clear();
        m_atlas.reset();
    }

    void setRenderMode(FontRenderMode mode) override { m_renderMode = mode; }
    FontRenderMode renderMode() const override { return m_renderMode; }

    FontFaceMetrics faceMetrics(TextFamily family, f32 size, Weight weight, bool italic) override {
        const ttf::Font& f = m_fonts.primary(family, isBoldWeight(weight), italic);
        f32 px = size > 1.0f ? size : 13.0f;
        FontFaceMetrics m{};
        if (!f.valid()) {
            m.ascent = px * 0.8f;
            m.descent = px * 0.22f;
            m.capHeight = px * 0.72f;
            m.xHeight = px * 0.52f;
            m.underlinePos = px * 0.14f;
            m.underlineThick = px >= 18.0f ? 1.5f : 1.0f;
            m.strikePos = px * 0.28f;
            m.strikeThick = px >= 18.0f ? 1.5f : 1.0f;
            return m;
        }
        f32 sc = f.scaleForPx(px);
        m.ascent = static_cast<f32>(f.ascent()) * sc;
        m.descent = -static_cast<f32>(f.descent()) * sc;
        m.lineGap = static_cast<f32>(f.lineGap()) * sc;
        m.capHeight = static_cast<f32>(f.capHeight()) * sc;
        m.xHeight = static_cast<f32>(f.xHeight()) * sc;
        m.underlinePos = std::max(1.0f, -static_cast<f32>(f.underlinePos()) * sc);
        m.underlineThick = std::max(px >= 18.0f ? 1.5f : 1.0f, static_cast<f32>(f.underlineThick()) * sc);
        m.strikePos = std::max(1.0f, static_cast<f32>(f.strikePos()) * sc);
        m.strikeThick = std::max(px >= 18.0f ? 1.5f : 1.0f, static_cast<f32>(f.strikeThick()) * sc);
        m.valid = true;
        return m;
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
        if (text.empty()) {
            tm.height = tm.lineH;
            return tm;
        }

        f32 spAdv = glyphAdvanceOnly(' ', style.family, px, style.weight);
        bool rtl = hasRtlText(text);
        std::vector<u32> lineCps;
        std::vector<u32> visCps;
        f32 maxLineW = 0.0f;
        u32 lines = 1;

        auto flushLine = [&]() {
            const u32* cps = lineCps.data();
            u32 cnt = static_cast<u32>(lineCps.size());
            if (rtl && cnt > 0) {
                reorderBidiLine(cps, cnt, visCps);
                cps = visCps.data();
                cnt = static_cast<u32>(visCps.size());
            }
            f32 lineW = 0.0f;
            u16 prevGid = 0;
            u8 prevFontId = 255;
            size_t lastSpaceIdx = std::string::npos;
            f32 lastSpaceW = 0.0f;
            for (u32 i = 0; i < cnt; ++i) {
                u32 cp = cps[i];
                if (isZeroWidthCodepoint(cp) || isCombiningMark(cp)) continue;
                f32 adv = 0.0f;
                u16 curGid = 0;
                u8 curFontId = 255;
                if (cp == '\t') {
                    adv = spAdv * 4.0f;
                } else {
                    ttf::ResolvedGlyph rg = m_fonts.resolve(cp, style.family, bold, style.italic);
                    const ttf::Font* rf = rg.font ? rg.font : &pf;
                    f32 sc = rf->scaleForPx(px);
                    adv = static_cast<f32>(rf->advanceWidth(rg.gid)) * sc + style.tracking;
                    if (prevGid && rg.fontId == prevFontId && style.family != TextFamily::Mono) {
                        adv += static_cast<f32>(rf->kerning(prevGid, rg.gid)) * sc;
                    }
                    curGid = rg.gid;
                    curFontId = rg.fontId;
                }
                if (style.wrap && maxWidth > 16.0f && lineW > 0.0f && lineW + adv > maxWidth) {
                    if (lastSpaceIdx != std::string::npos && lastSpaceW > 0.0f && !isCjkWide(cp)) {
                        maxLineW = std::max(maxLineW, lastSpaceW);
                        lineW = (lineW - lastSpaceW) + adv;
                    } else {
                        maxLineW = std::max(maxLineW, lineW);
                        lineW = adv;
                    }
                    lastSpaceIdx = std::string::npos;
                    lastSpaceW = 0.0f;
                    ++lines;
                } else {
                    lineW += adv;
                }
                if (cp == ' ') {
                    lastSpaceIdx = i;
                    lastSpaceW = lineW;
                }
                prevGid = curGid;
                prevFontId = curFontId;
            }
            maxLineW = std::max(maxLineW, lineW);
            lineCps.clear();
        };

        size_t pos = 0;
        while (pos < text.size()) {
            u32 cp = utf8Decode(text, pos);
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
        return glyphSubpixel(cp, family, size, weight, false, 0.0f);
    }

    GlyphInfo glyphStyled(u32 cp, TextFamily family, f32 size, Weight weight, bool italic) override {
        return glyphSubpixel(cp, family, size, weight, italic, 0.0f);
    }

    GlyphInfo glyphSubpixel(u32 cp, TextFamily family, f32 size, Weight weight, bool italic, f32 subX) override {
        if (isZeroWidthCodepoint(cp)) return {};
        bool bold = isBoldWeight(weight);
        f32 sz = size > 1.0f ? size : 13.0f;
        u32 qSize = static_cast<u32>(std::floor(sz * m_dpi * 2.0f + 0.5f));
        if (qSize < 2u) qSize = 2u;
        u32 subBin = (m_dpi < 1.75f) ? quantizeSubpixelBin(subX) : 0u;
        u64 key = ttfCacheKey(cp, family, qSize, bold, italic, subBin);
        if (const GlyphInfo* hit = m_cache.find(key)) return *hit;

        ttf::ResolvedGlyph rg = m_fonts.resolve(cp, family, bold, italic);
        if (!rg.font || !rg.font->valid()) return {};

        f32 px = static_cast<f32>(qSize) * 0.5f;
        f32 sc = rg.font->scaleForPx(px);
        f32 invDpi = 1.0f / m_dpi;
        GlyphInfo gi{};
        gi.advance = static_cast<f32>(rg.font->advanceWidth(rg.gid)) * rg.font->scaleForPx(sz);
        if (rg.gid == 0 || cp <= 32) {
            m_cache.getOrInsert(key) = gi;
            return gi;
        }
        if (isEmojiCandidate(cp)) {
            std::vector<u8> rgba;
            u32 cw = 0, ch = 0;
            ttf::GlyphBox cbox{};
            if (rg.font->rasterizeColorGlyph(rg.gid, sc, px, rgba, cw, ch, cbox)) {
                AtlasRect car = m_colorAtlas.alloc(cw, ch);
                if (!car.ok && m_colorAtlas.grow()) car = m_colorAtlas.alloc(cw, ch);
                if (!car.ok) {
                    m_colorAtlas.markPendingReset();
                    return gi;
                }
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
                m_cache.getOrInsert(key) = gi;
                return gi;
            }
        }
        std::vector<ttf::Edge> edges;
        ttf::GlyphBox box{};
        f32 subOff = subpixelBinOffset(subBin);
        if (!rg.font->buildEdges(rg.gid, sc, subOff, rg.fauxItalic, edges, box)) {
            m_cache.getOrInsert(key) = gi;
            return gi;
        }
        std::vector<u8> alpha;
        u32 gw = 0, gh = 0;
        ttf::rasterizeEdges(edges, box, alpha, gw, gh, rg.fauxBold);
        AtlasRect ar = m_atlas.alloc(gw, gh);
        if (!ar.ok && m_atlas.grow()) ar = m_atlas.alloc(gw, gh);
        if (!ar.ok) {
            m_atlas.markPendingReset();
            return gi;
        }
        m_atlas.write(ar.x, ar.y, gw, gh, alpha.data(), gw);
        f32 aw = static_cast<f32>(m_atlas.width());
        f32 ah = static_cast<f32>(m_atlas.height());
        gi.x = static_cast<f32>(ar.x);
        gi.y = static_cast<f32>(ar.y);
        gi.w = static_cast<f32>(gw) * invDpi;
        gi.h = static_cast<f32>(gh) * invDpi;
        gi.bearingX = (static_cast<f32>(box.x0) - subOff) * invDpi;
        gi.bearingY = static_cast<f32>(-box.y0) * invDpi;
        gi.u0 = static_cast<f32>(ar.x) / aw;
        gi.v0 = static_cast<f32>(ar.y) / ah;
        gi.u1 = static_cast<f32>(ar.x + gw) / aw;
        gi.v1 = static_cast<f32>(ar.y + gh) / ah;
        gi.valid = true;
        m_cache.getOrInsert(key) = gi;
        return gi;
    }

    f32 glyphAdvance(u32 cp, TextFamily family, f32 size, Weight weight) override {
        return glyphAdvanceOnly(cp, family, size, weight);
    }

    f32 glyphAdvanceOnly(u32 cp, TextFamily family, f32 size, Weight weight) override {
        if (isZeroWidthCodepoint(cp) || isCombiningMark(cp)) return 0.0f;
        ttf::ResolvedGlyph rg = m_fonts.resolve(cp, family, isBoldWeight(weight), false);
        if (!rg.font || !rg.font->valid()) return size * 0.54f;
        return static_cast<f32>(rg.font->advanceWidth(rg.gid)) * rg.font->scaleForPx(size > 1.0f ? size : 13.0f);
    }

    f32 kerningPair(u32 leftCp, u32 rightCp, TextFamily family, f32 size, Weight weight) override {
        if (family == TextFamily::Mono) return 0.0f;
        bool bold = isBoldWeight(weight);
        ttf::ResolvedGlyph l = m_fonts.resolve(leftCp, family, bold, false);
        ttf::ResolvedGlyph r = m_fonts.resolve(rightCp, family, bold, false);
        if (!l.font || !r.font || l.fontId != r.fontId) return 0.0f;
        return static_cast<f32>(l.font->kerning(l.gid, r.gid)) * l.font->scaleForPx(size > 1.0f ? size : 13.0f);
    }

    bool shapeLine(Str utf8, const TextStyle& style, f32 startX, std::vector<ShapedGlyph>& out, f32& outAdvance) override {
        out.clear();
        outAdvance = 0.0f;
        if (utf8.empty()) return true;
        std::vector<u32> cps;
        size_t pos = 0;
        while (pos < utf8.size()) {
            u32 cp = utf8Decode(utf8, pos);
            if (cp == '\r' || cp == '\n') continue;
            cps.push_back(cp);
        }
        if (cps.empty()) return true;
        std::vector<u32> vis;
        const u32* seq = cps.data();
        u32 count = static_cast<u32>(cps.size());
        if (hasRtlText(utf8)) {
            reorderBidiLine(seq, count, vis);
            seq = vis.data();
            count = static_cast<u32>(vis.size());
        }
        f32 cx = startX;
        f32 spAdv = glyphAdvanceOnly(' ', style.family, style.size, style.weight);
        u32 prevCp = 0;
        for (u32 i = 0; i < count; ++i) {
            u32 cp = seq[i];
            if (isZeroWidthCodepoint(cp)) continue;
            if (cp == '\t') {
                cx += spAdv * 4.0f;
                prevCp = 0;
                continue;
            }
            if (prevCp != 0 && !isCombiningMark(cp)) {
                cx += kerningPair(prevCp, cp, style.family, style.size, style.weight);
            }
            f32 subX = (cx * m_dpi) - std::floor(cx * m_dpi);
            GlyphInfo gi = glyphSubpixel(cp, style.family, style.size, style.weight, style.italic, subX);
            if (gi.valid) {
                ShapedGlyph sg{};
                sg.glyph = gi;
                sg.x = isCombiningMark(cp) ? (cx - gi.w * 0.5f) : cx;
                sg.y = 0.0f;
                sg.cluster = i;
                sg.codepoint = cp;
                out.push_back(sg);
            }
            if (!isCombiningMark(cp)) {
                cx += gi.advance + style.tracking;
                prevCp = cp;
            }
        }
        outAdvance = cx - startX;
        return true;
    }

    const u8* atlasData() const override { return m_atlas.data(); }
    u32 atlasWidth() const override { return m_atlas.width(); }
    u32 atlasHeight() const override { return m_atlas.height(); }
    bool atlasDirty() const override { return m_atlas.dirty(); }
    bool atlasDirtyRect(u32& x0, u32& y0, u32& x1, u32& y1) const override { return m_atlas.dirtyRect(x0, y0, x1, y1); }
    void clearAtlasDirty() override { m_atlas.clearDirty(); }
    bool atlasWasReset() const override { return m_atlas.wasReset(); }
    void clearAtlasReset() override { m_atlas.clearReset(); }
    u32 atlasGeneration() const override { return m_atlas.generation(); }
    const u8* colorAtlasData() const override { return m_colorAtlas.data(); }
    u32 colorAtlasWidth() const override { return m_colorAtlas.width(); }
    u32 colorAtlasHeight() const override { return m_colorAtlas.height(); }
    bool colorAtlasDirty() const override { return m_colorAtlas.dirty(); }
    bool colorAtlasDirtyRect(u32& x0, u32& y0, u32& x1, u32& y1) const override { return m_colorAtlas.dirtyRect(x0, y0, x1, y1); }
    void clearColorAtlasDirty() override { m_colorAtlas.clearDirty(); }
    bool colorAtlasWasReset() const override { return m_colorAtlas.wasReset(); }
    void clearColorAtlasReset() override { m_colorAtlas.clearReset(); }

private:
    f32 m_dpi = 1.0f;
    FontRenderMode m_renderMode = FontRenderMode::Auto;
    GlyphAtlas m_atlas{ 2048, 2048, 4096 };
    ColorAtlas m_colorAtlas{ 1024, 1024, 4096 };
    ttf::FontStack m_fonts;
    FlatMap<GlyphInfo> m_cache;
};

}

TextEngine* createTtfTextEngine() {
    return new TtfTextEngine();
}

}

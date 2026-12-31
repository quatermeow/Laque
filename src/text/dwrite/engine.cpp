#include "text/dwrite/internal.h"
#include "core/str.h"
#include "text/unicode.h"
#include <cmath>

namespace laque {

namespace {

u64 glyphCacheKey(u32 cp, TextFamily family, f32 size, Weight weight, f32 dpi, bool italic, u32 subBin) {
    u32 pxSize = static_cast<u32>(std::floor(size * dpi * 2.0f + 0.5f));
    u64 key = static_cast<u64>(cp);
    key |= static_cast<u64>(pxSize & 0xFFFFu) << 21;
    key |= static_cast<u64>(static_cast<u8>(family) & 3u) << 37;
    key |= static_cast<u64>(static_cast<u8>(weight) & 7u) << 39;
    if (italic) key |= 1ull << 42;
    key |= static_cast<u64>(subBin & 3u) << 43;
    return hashInt(0xD4F15Au, key);
}

class DWriteTextEngine final : public TextEngine {
public:
    bool init(f32 dpiScale) override {
        m_st.dpi = dpiScale > 0.25f ? dpiScale : 1.0f;
        if (GetUserDefaultLocaleName(m_st.locale, LOCALE_NAME_MAX_LENGTH) == 0) {
            wcscpy_s(m_st.locale, L"en-US");
        }
        HRESULT hr = DWriteCreateFactory(
            DWRITE_FACTORY_TYPE_SHARED,
            __uuidof(IDWriteFactory),
            reinterpret_cast<IUnknown**>(&m_st.factory));
        if (FAILED(hr) || !m_st.factory) return false;
        m_st.factory->CreateTextAnalyzer(&m_st.analyzer);
        if (SUCCEEDED(m_st.factory->QueryInterface(__uuidof(IDWriteFactory2), reinterpret_cast<void**>(&m_st.factory2))) && m_st.factory2) {
            m_st.factory2->GetSystemFontFallback(&m_st.fallback);
        }
        hr = m_st.factory->GetSystemFontCollection(&m_st.sysFonts, FALSE);
        if (FAILED(hr) || !m_st.sysFonts) return false;
        if (!initDWriteFaces(m_st)) return false;
        m_st.ready = true;
        return true;
    }

    void shutdown() override {
        releaseDWriteFaces(m_st);
        if (m_st.emojiFace) { m_st.emojiFace->Release(); m_st.emojiFace = nullptr; }
        m_st.emojiAttempted = false;
        if (m_st.analyzer) { m_st.analyzer->Release(); m_st.analyzer = nullptr; }
        if (m_st.fallback) { m_st.fallback->Release(); m_st.fallback = nullptr; }
        if (m_st.factory2) { m_st.factory2->Release(); m_st.factory2 = nullptr; }
        if (m_st.sysFonts) { m_st.sysFonts->Release(); m_st.sysFonts = nullptr; }
        if (m_st.factory) { m_st.factory->Release(); m_st.factory = nullptr; }
        m_st.cache.clear();
        m_st.faceGlyphCache.clear();
        m_st.advanceCache.clear();
        m_st.kernCache.clear();
        m_st.shapeCache.clear();
        m_st.measureCache.clear();
        std::memset(m_st.asciiAdvValid, 0, sizeof(m_st.asciiAdvValid));
        m_st.ready = false;
    }

    void beginFrame() override {
        if (m_st.atlas.consumePendingReset()) {
            m_st.cache.clear();
            m_st.faceGlyphCache.clear();
            m_st.shapeCache.clear();
        }
        if (m_st.colorAtlas.consumePendingReset()) {
            m_st.cache.clear();
            m_st.faceGlyphCache.clear();
            m_st.shapeCache.clear();
        }
    }

    void setDpi(f32 dpiScale) override {
        f32 clamped = dpiScale > 0.25f ? dpiScale : 1.0f;
        if (std::fabs(clamped - m_st.dpi) > 0.01f) {
            m_st.dpi = clamped;
            m_st.cache.clear();
            m_st.faceGlyphCache.clear();
            m_st.advanceCache.clear();
            m_st.kernCache.clear();
            m_st.shapeCache.clear();
            m_st.measureCache.clear();
            std::memset(m_st.asciiAdvValid, 0, sizeof(m_st.asciiAdvValid));
            m_st.atlas.reset();
            m_st.colorAtlas.reset();
        }
    }

    const FaceSlot& pickFace(TextFamily family, Weight weight, bool italic = false) {
        return ensureDWriteFace(m_st, family, weight, italic);
    }

    f32 lineHeight(const TextStyle& style) override {
        f32 mult = style.lineHeight > 0.5f ? style.lineHeight : 1.38f;
        return std::ceil(style.size * mult);
    }

    f32 ascent(const TextStyle& style) override {
        const FaceSlot& fs = pickFace(style.family, style.weight, style.italic);
        f32 lh = lineHeight(style);
        f32 capH = style.size * fs.capHeightRatio;
        return std::floor((lh + capH) * 0.5f + 0.5f);
    }

    FontFaceMetrics faceMetrics(TextFamily family, f32 size, Weight weight, bool italic) override {
        const FaceSlot& fs = pickFace(family, weight, italic);
        FontFaceMetrics m{};
        m.ascent = size * fs.ascentRatio;
        m.descent = size * fs.descentRatio;
        m.lineGap = size * fs.lineGapRatio;
        m.capHeight = size * fs.capHeightRatio;
        m.xHeight = size * fs.xHeightRatio;
        m.underlinePos = std::max(1.0f, -size * fs.underlinePosRatio);
        m.underlineThick = std::max(size >= 18.0f ? 1.5f : 1.0f, size * fs.underlineThickRatio);
        m.strikePos = std::max(1.0f, size * fs.strikePosRatio);
        m.strikeThick = std::max(size >= 18.0f ? 1.5f : 1.0f, size * fs.strikeThickRatio);
        m.valid = fs.face != nullptr;
        return m;
    }

    GlyphInfo glyph(u32 cp, TextFamily family, f32 size, Weight weight) override {
        return glyphSubpixel(cp, family, size, weight, false, 0.0f);
    }

    GlyphInfo glyphStyled(u32 cp, TextFamily family, f32 size, Weight weight, bool italic) override {
        return glyphSubpixel(cp, family, size, weight, italic, 0.0f);
    }

    GlyphInfo glyphSubpixel(u32 cp, TextFamily family, f32 size, Weight weight, bool italic, f32 subX) override {
        if (!m_st.ready) return {};
        u32 subBin = (m_st.dpi < 1.75f) ? quantizeSubpixelBin(subX) : 0u;
        u64 key = glyphCacheKey(cp, family, size, weight, m_st.dpi, italic, subBin);
        if (const GlyphInfo* cached = m_st.cache.find(key)) {
            return *cached;
        }
        GlyphInfo info = rasterizeDWriteGlyph(m_st, cp, family, size, weight, italic, subX);
        if (info.valid || info.advance > 0.0f || isZeroWidthCodepoint(cp)) {
            m_st.cache.getOrInsert(key) = info;
        }
        return info;
    }

    f32 glyphAdvance(u32 cp, TextFamily family, f32 size, Weight weight) override {
        return glyphAdvanceOnly(cp, family, size, weight);
    }

    f32 glyphAdvanceOnly(u32 cp, TextFamily family, f32 size, Weight weight) override {
        if (!m_st.ready) return 0.0f;
        return measureDWriteAdvance(m_st, cp, family, size, weight);
    }

    f32 kerningPair(u32 leftCp, u32 rightCp, TextFamily family, f32 size, Weight weight) override {
        if (!m_st.ready) return 0.0f;
        return measureDWriteKerning(m_st, leftCp, rightCp, family, size, weight);
    }

    bool shapeLine(Str utf8, const TextStyle& style, f32 startX, std::vector<ShapedGlyph>& out, f32& outAdvance) override {
        if (!m_st.ready) return false;
        return shapeDWriteLine(m_st, utf8, style, startX, out, outAdvance);
    }

    TextMetrics measure(Str text, const TextStyle& style, f32 maxWidth) override {
        if (text.empty()) {
            const FaceSlot& fs = pickFace(style.family, style.weight, style.italic);
            f32 lh = lineHeight(style);
            f32 asc = ascent(style);
            return { 0.0f, lh, asc, style.size * fs.descentRatio, lh, style.size * fs.capHeightRatio };
        }

        bool canCache = text.size() <= 256u;
        u64 meta = 0;
        u64 ck = 0;
        u32 maxWQ = style.wrap ? static_cast<u32>(std::max(0.0f, maxWidth * 2.0f + 0.5f)) : 0u;
        if (canCache) {
            u32 sizeQ = static_cast<u32>(std::max(0.0f, style.size * 4.0f + 0.5f));
            u32 trkQ = static_cast<u32>(static_cast<i32>(style.tracking * 16.0f + 1024.5f) & 0xFFFFu);
            u32 lhQ = static_cast<u32>(std::max(0.0f, (style.lineHeight > 0.5f ? style.lineHeight : 1.38f) * 100.0f + 0.5f));
            meta = static_cast<u64>(sizeQ & 0xFFFFu)
                | (static_cast<u64>(static_cast<u8>(style.family) & 1u) << 16)
                | (static_cast<u64>(static_cast<u8>(style.weight) & 3u) << 17)
                | (style.italic ? (1ull << 19) : 0ull)
                | (style.wrap ? (1ull << 20) : 0ull)
                | (static_cast<u64>(trkQ & 0xFFFFu) << 21)
                | (static_cast<u64>(lhQ & 0x3FFu) << 37);
            ck = hashCombine(hashId(text, 0x91B2C3D4u), hashCombine(meta, maxWQ));
            if (const CachedMeasure* hit = m_st.measureCache.find(ck)) {
                if (hit->meta == meta && hit->maxWQ == maxWQ && hit->text == text) {
                    return hit->metrics;
                }
            }
        }

        const FaceSlot& fs = pickFace(style.family, style.weight, style.italic);
        f32 lh = lineHeight(style);
        f32 asc = ascent(style);
        f32 desc = style.size * fs.descentRatio;
        f32 capH = style.size * fs.capHeightRatio;

        f32 maxW = 0.0f;
        f32 curW = 0.0f;
        u32 lines = 1;
        f32 spAdv = glyphAdvanceOnly(' ', style.family, style.size, style.weight);
        size_t i = 0;
        size_t lastSpacePos = std::string_view::npos;
        f32 lastSpaceW = 0.0f;
        u32 prevCp = 0;

        while (i < text.size()) {
            size_t next = i;
            u32 cp = utf8Decode(text, next);
            if (cp == '\r' || isZeroWidthCodepoint(cp) || isCombiningMark(cp)) {
                i = next;
                continue;
            }
            if (cp == '\n') {
                if (curW > maxW) maxW = curW;
                curW = 0.0f;
                lastSpacePos = std::string_view::npos;
                lastSpaceW = 0.0f;
                prevCp = 0;
                ++lines;
                i = next;
                continue;
            }
            f32 adv = (cp == '\t')
                ? spAdv * 4.0f
                : (glyphAdvanceOnly(cp, style.family, style.size, style.weight) + style.tracking);
            if (prevCp != 0 && cp != '\t') {
                adv += kerningPair(prevCp, cp, style.family, style.size, style.weight);
            }
            if (style.wrap && maxWidth > 16.0f && curW > 0.0f && curW + adv > maxWidth) {
                if (lastSpacePos != std::string_view::npos && lastSpaceW > 0.0f && !isCjkWide(cp)) {
                    if (lastSpaceW > maxW) maxW = lastSpaceW;
                    curW = (curW - lastSpaceW) + adv;
                    lastSpacePos = std::string_view::npos;
                    lastSpaceW = 0.0f;
                } else {
                    if (curW > maxW) maxW = curW;
                    curW = adv;
                    lastSpacePos = std::string_view::npos;
                    lastSpaceW = 0.0f;
                }
                prevCp = cp;
                ++lines;
                i = next;
                continue;
            }
            curW += adv;
            prevCp = cp;
            if (cp == ' ') {
                lastSpacePos = i;
                lastSpaceW = curW;
            }
            i = next;
        }
        if (curW > maxW) maxW = curW;
        TextMetrics res{ maxW, static_cast<f32>(lines) * lh, asc, desc, lh, capH };
        if (canCache) {
            if (m_st.measureCache.size() > 4096u) m_st.measureCache.clear();
            CachedMeasure& dst = m_st.measureCache.getOrInsert(ck);
            dst.text.assign(text.data(), text.size());
            dst.metrics = res;
            dst.meta = meta;
            dst.maxWQ = maxWQ;
        }
        return res;
    }

    bool loadFont(Str path, TextFamily slot) override { return loadDWriteFontFile(m_st, path, slot); }
    bool loadFontFromMemory(Span<const u8> data, TextFamily slot) override { return loadDWriteFontMemory(m_st, data, slot); }
    bool loadFontStyled(Str path, TextFamily slot, Weight weight, bool italic) override {
        return loadDWriteFontStyled(m_st, path, slot, weight, italic);
    }
    bool loadFontStyledFromMemory(Span<const u8> data, TextFamily slot, Weight weight, bool italic) override {
        return loadDWriteFontStyledMemory(m_st, data, slot, weight, italic);
    }
    bool loadFontFamily(Str familyName, TextFamily slot) override { return loadDWriteFontFamily(m_st, familyName, slot); }
    bool addFallbackFont(Str path) override { return addDWriteFallbackFile(m_st, path); }
    bool addFallbackFontFromMemory(Span<const u8> data) override { return addDWriteFallbackMemory(m_st, data); }
    void clearCustomFonts(TextFamily slot) override { clearDWriteCustomFonts(m_st, slot); }
    void setRenderMode(FontRenderMode mode) override {
        if (m_st.renderMode != mode) {
            m_st.renderMode = mode;
            m_st.cache.clear();
            m_st.faceGlyphCache.clear();
            m_st.shapeCache.clear();
            m_st.atlas.reset();
        }
    }
    FontRenderMode renderMode() const override { return m_st.renderMode; }

    const u8* atlasData() const override { return m_st.atlas.data(); }
    u32 atlasWidth() const override { return m_st.atlas.width(); }
    u32 atlasHeight() const override { return m_st.atlas.height(); }
    bool atlasDirty() const override { return m_st.atlas.dirty(); }
    bool atlasDirtyRect(u32& x0, u32& y0, u32& x1, u32& y1) const override {
        return m_st.atlas.dirtyRect(x0, y0, x1, y1);
    }
    void clearAtlasDirty() override { m_st.atlas.clearDirty(); }
    bool atlasWasReset() const override { return m_st.atlas.wasReset(); }
    void clearAtlasReset() override { m_st.atlas.clearReset(); }
    u32 atlasGeneration() const override { return m_st.atlas.generation(); }
    const u8* colorAtlasData() const override { return m_st.colorAtlas.data(); }
    u32 colorAtlasWidth() const override { return m_st.colorAtlas.width(); }
    u32 colorAtlasHeight() const override { return m_st.colorAtlas.height(); }
    bool colorAtlasDirty() const override { return m_st.colorAtlas.dirty(); }
    bool colorAtlasDirtyRect(u32& x0, u32& y0, u32& x1, u32& y1) const override {
        return m_st.colorAtlas.dirtyRect(x0, y0, x1, y1);
    }
    void clearColorAtlasDirty() override { m_st.colorAtlas.clearDirty(); }
    bool colorAtlasWasReset() const override { return m_st.colorAtlas.wasReset(); }
    void clearColorAtlasReset() override { m_st.colorAtlas.clearReset(); }

private:
    DWriteState m_st{};
};

}

TextEngine* createDWriteTextEngine() {
    return new DWriteTextEngine();
}

}

#include "text/dwrite/internal.h"
#include "core/str.h"

#include <cmath>

namespace laque {

namespace {

u64 glyphCacheKey(u32 cp, TextFamily family, f32 size, Weight weight, f32 dpi, bool italic) {
    u32 pxSize = static_cast<u32>(std::floor(size * dpi * 2.0f + 0.5f));
    u64 key = static_cast<u64>(cp);
    key |= static_cast<u64>(pxSize & 0xFFFFu) << 21;
    key |= static_cast<u64>(static_cast<u8>(family) & 3u) << 37;
    key |= static_cast<u64>(static_cast<u8>(weight) & 7u) << 39;
    if (italic) key |= 1ull << 42;
    return hashInt(0xD4F15Au, key);
}

class DWriteTextEngine final : public TextEngine {
public:
    bool init(f32 dpiScale) override {
        m_st.dpi = dpiScale > 0.25f ? dpiScale : 1.0f;
        HRESULT hr = DWriteCreateFactory(
            DWRITE_FACTORY_TYPE_SHARED,
            __uuidof(IDWriteFactory),
            reinterpret_cast<IUnknown**>(&m_st.factory));
        if (FAILED(hr) || !m_st.factory) return false;
        hr = m_st.factory->GetSystemFontCollection(&m_st.sysFonts, FALSE);
        if (FAILED(hr) || !m_st.sysFonts) return false;
        if (!initDWriteFaces(m_st)) return false;
        m_st.ready = true;
        return true;
    }

    void shutdown() override {
        releaseDWriteFaces(m_st);
        if (m_st.sysFonts) {
            m_st.sysFonts->Release();
            m_st.sysFonts = nullptr;
        }
        if (m_st.factory) {
            m_st.factory->Release();
            m_st.factory = nullptr;
        }
        m_st.cache.clear();
        m_st.ready = false;
    }

    void setDpi(f32 dpiScale) override {
        f32 clamped = dpiScale > 0.25f ? dpiScale : 1.0f;
        if (std::fabs(clamped - m_st.dpi) > 0.01f) {
            m_st.dpi = clamped;
            m_st.cache.clear();
            m_st.atlas.reset();
        }
    }

    const FaceSlot& pickFace(TextFamily family, Weight weight) const {
        return m_st.faces[static_cast<u32>(family) & 1u][static_cast<u32>(weight) & 3u];
    }

    f32 lineHeight(const TextStyle& style) override {
        f32 mult = style.lineHeight > 0.5f ? style.lineHeight : 1.38f;
        return std::ceil(style.size * mult);
    }

    f32 ascent(const TextStyle& style) override {
        const FaceSlot& fs = pickFace(style.family, style.weight);
        f32 lh = lineHeight(style);
        f32 capH = style.size * fs.capHeightRatio;
        return std::floor((lh + capH) * 0.5f + 0.5f);
    }

    GlyphInfo glyph(u32 cp, TextFamily family, f32 size, Weight weight) override {
        return glyphStyled(cp, family, size, weight, false);
    }

    GlyphInfo glyphStyled(u32 cp, TextFamily family, f32 size, Weight weight, bool italic) override {
        if (!m_st.ready) return {};
        u64 key = glyphCacheKey(cp, family, size, weight, m_st.dpi, italic);
        if (const GlyphInfo* cached = m_st.cache.find(key)) {
            return *cached;
        }
        GlyphInfo info = rasterizeDWriteGlyph(m_st, cp, family, size, weight, italic);
        m_st.cache.getOrInsert(key) = info;
        return info;
    }

    f32 glyphAdvance(u32 cp, TextFamily family, f32 size, Weight weight) override {
        return glyph(cp, family, size, weight).advance;
    }

    TextMetrics measure(Str text, const TextStyle& style, f32 maxWidth) override {
        f32 lh = lineHeight(style);
        f32 asc = ascent(style);
        f32 desc = style.size * pickFace(style.family, style.weight).descentRatio;
        f32 capH = style.size * pickFace(style.family, style.weight).capHeightRatio;
        if (text.empty()) return { 0.0f, lh, asc, desc, lh, capH };

        f32 maxW = 0.0f;
        f32 curW = 0.0f;
        u32 lines = 1;
        f32 spAdv = glyphAdvance(' ', style.family, style.size, style.weight);
        size_t i = 0;
        size_t lastSpacePos = std::string_view::npos;
        f32 lastSpaceW = 0.0f;

        while (i < text.size()) {
            size_t next = i;
            u32 cp = utf8Decode(text, next);
            if (cp == '\r') {
                i = next;
                continue;
            }
            if (cp == '\n') {
                if (curW > maxW) maxW = curW;
                curW = 0.0f;
                lastSpacePos = std::string_view::npos;
                ++lines;
                i = next;
                continue;
            }
            f32 adv = (cp == '\t') ? spAdv * 4.0f : glyphAdvance(cp, style.family, style.size, style.weight) + style.tracking;
            if (style.wrap && maxWidth > 16.0f && curW > 0.0f && curW + adv > maxWidth) {
                if (lastSpacePos != std::string_view::npos && lastSpaceW > 0.0f) {
                    if (lastSpaceW > maxW) maxW = lastSpaceW;
                    curW = (curW - lastSpaceW) + adv;
                    lastSpacePos = std::string_view::npos;
                    lastSpaceW = 0.0f;
                } else {
                    if (curW > maxW) maxW = curW;
                    curW = adv;
                }
                ++lines;
                i = next;
                continue;
            }
            curW += adv;
            if (cp == ' ') {
                lastSpacePos = i;
                lastSpaceW = curW;
            }
            i = next;
        }
        if (curW > maxW) maxW = curW;
        return { maxW, static_cast<f32>(lines) * lh, asc, desc, lh, capH };
    }

    bool loadFont(Str path, TextFamily slot) override {
        return loadDWriteFontFile(m_st, path, slot);
    }
    bool loadFontFromMemory(Span<const u8> data, TextFamily slot) override {
        return loadDWriteFontMemory(m_st, data, slot);
    }
    const u8* atlasData() const override { return m_st.atlas.data(); }
    u32 atlasWidth() const override { return m_st.atlas.width(); }
    u32 atlasHeight() const override { return m_st.atlas.height(); }
    bool atlasDirty() const override { return m_st.atlas.dirty(); }
    void clearAtlasDirty() override { m_st.atlas.clearDirty(); }
    bool atlasWasReset() const override { return m_st.atlas.wasReset(); }
    void clearAtlasReset() override { m_st.atlas.clearReset(); }

private:
    DWriteState m_st{};
};

}

TextEngine* createDWriteTextEngine() {
    return new DWriteTextEngine();
}

}

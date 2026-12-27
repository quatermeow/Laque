#include "render/null/renderer.h"
#include "core/str.h"

namespace laque {

namespace {

class NullRenderer final : public Renderer {
public:
    bool init(void*, u32, u32, bool) override { return true; }
    void shutdown() override {}
    void resize(u32, u32) override {}
    void render(const DrawList&) override {}
    void present(bool) override {}
    bool saveSnapshot(Str) override { return false; }
};

class NullTextEngine final : public TextEngine {
public:
    bool init(f32 dpiScale) override {
        m_dpi = dpiScale;
        return true;
    }
    void shutdown() override {}
    void setDpi(f32 dpiScale) override { m_dpi = dpiScale; }
    f32 lineHeight(const TextStyle& style) override {
        return style.size * (style.lineHeight > 0.5f ? style.lineHeight : 1.38f);
    }
    f32 ascent(const TextStyle& style) override { return style.size * 0.85f; }
    f32 glyphAdvance(u32, TextFamily family, f32 size, Weight) override {
        return size * (family == TextFamily::Mono ? 0.6f : 0.52f);
    }
    TextMetrics measure(Str text, const TextStyle& style, f32 maxWidth) override {
        f32 lh = lineHeight(style);
        f32 adv = glyphAdvance('M', style.family, style.size, style.weight);
        f32 maxW = 0.0f;
        f32 curW = 0.0f;
        u32 lines = 1;
        size_t pos = 0;
        while (pos < text.size()) {
            u32 cp = utf8Decode(text, pos);
            if (cp == '\n') {
                if (curW > maxW) maxW = curW;
                curW = 0.0f;
                ++lines;
                continue;
            }
            if (maxWidth > 1.0f && curW > 0.0f && curW + adv > maxWidth) {
                if (curW > maxW) maxW = curW;
                curW = adv;
                ++lines;
                continue;
            }
            curW += adv + style.tracking;
        }
        if (curW > maxW) maxW = curW;
        return { maxW, static_cast<f32>(lines) * lh, ascent(style), style.size * 0.2f, lh, style.size * 0.72f };
    }
    GlyphInfo glyph(u32 cp, TextFamily family, f32 size, Weight weight) override {
        GlyphInfo g{};
        g.advance = glyphAdvance(cp, family, size, weight);
        g.valid = false;
        return g;
    }
    const u8* atlasData() const override { return nullptr; }
    u32 atlasWidth() const override { return 0; }
    u32 atlasHeight() const override { return 0; }
    bool atlasDirty() const override { return false; }
    void clearAtlasDirty() override {}
    bool atlasWasReset() const override { return false; }
    void clearAtlasReset() override {}

private:
    f32 m_dpi = 1.0f;
};

}

Renderer* createNullRenderer() {
    return new NullRenderer();
}

TextEngine* createNullTextEngine() {
    return new NullTextEngine();
}

}

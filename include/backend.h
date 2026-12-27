#pragma once

#include "draw.h"
#include "input.h"
#include "style.h"
#include "types.h"

namespace laque {

enum class Backend : u8 {
    Auto,
    D3D11,
    D3D12,
    D3D9,
    OpenGL,
    Vulkan,
    Null,
};

inline Str backendName(Backend b) {
    switch (b) {
    case Backend::Auto: return "Auto";
    case Backend::D3D11: return "D3D11";
    case Backend::D3D12: return "D3D12";
    case Backend::D3D9: return "D3D9";
    case Backend::OpenGL: return "OpenGL";
    case Backend::Vulkan: return "Vulkan";
    case Backend::Null: return "Null";
    }
    return "Unknown";
}

struct WindowDesc {
    Str title = "Laque";
    i32 width = 1280;
    i32 height = 800;
    i32 minWidth = 640;
    i32 minHeight = 420;
    bool frameless = false;
    bool darkTitlebar = true;
    bool resizable = true;
    bool overlay = false;
};

using HitTestFn = HitZone (*)(void* user, f32 x, f32 y);

class Platform {
public:
    virtual ~Platform() = default;
    virtual bool create(const WindowDesc& desc) = 0;
    virtual void destroy() = 0;
    virtual bool shouldClose() const = 0;
    virtual void requestClose() = 0;
    virtual void minimize() = 0;
    virtual void toggleMaximize() = 0;
    virtual bool isMaximized() const = 0;
    virtual void pollEvents() = 0;
    virtual void waitEvents(u32 timeoutMs) = 0;
    virtual u32 popEvents(Event* out, u32 capacity) = 0;
    virtual Vec2 clientSize() const = 0;
    virtual f32 dpiScale() const = 0;
    virtual void setCursor(Cursor cursor) = 0;
    virtual void setTitle(Str title) = 0;
    virtual Str clipboard() = 0;
    virtual void setClipboard(Str text) = 0;
    virtual void setHitTest(HitTestFn fn, void* user) = 0;
    virtual void setOverlayVisible(bool visible) = 0;
    virtual bool isKeyDownGlobal(Key key) const = 0;
    virtual void* nativeHandle() const = 0;
    virtual f64 timeSeconds() const = 0;
};

struct GlyphInfo {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 w = 0.0f;
    f32 h = 0.0f;
    f32 advance = 0.0f;
    f32 bearingX = 0.0f;
    f32 bearingY = 0.0f;
    f32 u0 = 0.0f;
    f32 v0 = 0.0f;
    f32 u1 = 0.0f;
    f32 v1 = 0.0f;
    bool valid = false;
};

struct TextMetrics {
    f32 width = 0.0f;
    f32 height = 0.0f;
    f32 ascent = 0.0f;
    f32 descent = 0.0f;
    f32 lineH = 0.0f;
};

class TextEngine {
public:
    virtual ~TextEngine() = default;
    virtual bool init(f32 dpiScale) = 0;
    virtual void shutdown() = 0;
    virtual void setDpi(f32 dpiScale) = 0;
    virtual TextMetrics measure(Str text, const TextStyle& style, f32 maxWidth) = 0;
    virtual f32 lineHeight(const TextStyle& style) = 0;
    virtual f32 ascent(const TextStyle& style) = 0;
    virtual GlyphInfo glyph(u32 codepoint, TextFamily family, f32 size, Weight weight) = 0;
    virtual f32 glyphAdvance(u32 codepoint, TextFamily family, f32 size, Weight weight) = 0;
    virtual bool loadFont(Str path, TextFamily slot) { (void)path; (void)slot; return false; }
    virtual const u8* atlasData() const = 0;
    virtual u32 atlasWidth() const = 0;
    virtual u32 atlasHeight() const = 0;
    virtual bool atlasDirty() const = 0;
    virtual void clearAtlasDirty() = 0;
    virtual bool atlasWasReset() const = 0;
    virtual void clearAtlasReset() = 0;
};

class Renderer {
public:
    virtual ~Renderer() = default;
    virtual bool init(void* nativeWindow, u32 width, u32 height, bool transparent = false) = 0;
    virtual void shutdown() = 0;
    virtual void resize(u32 width, u32 height) = 0;
    virtual void render(const DrawList& list) = 0;
    virtual void present(bool vsync) = 0;
    virtual bool saveSnapshot(Str path) = 0;
    virtual TextureId createTextureRgba(u32 width, u32 height, const u8* rgba) {
        (void)width; (void)height; (void)rgba; return kNoTexture;
    }
    virtual TextureId loadTexture(Str path) { (void)path; return kNoTexture; }
    virtual Vec2 textureSize(TextureId tex) const { (void)tex; return {}; }
    virtual void destroyTexture(TextureId tex) { (void)tex; }
    virtual ShaderId createShader(Str hlslPixelSrc, Str entry = "psMain") {
        (void)hlslPixelSrc; (void)entry; return kNoShader;
    }
    virtual ShaderId createShaderGlsl(Str glslFragSrc) {
        (void)glslFragSrc; return kNoShader;
    }
    virtual ShaderId createShaderBuiltin(u32 builtinId) {
        (void)builtinId; return kNoShader;
    }
    virtual void destroyShader(ShaderId shader) { (void)shader; }
    virtual Str lastShaderError() const { return {}; }
};

}

#pragma once

#include "a11y.h"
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

enum class PlatformKind : u8 {
    Windows,
    Linux,
    MacOS,
    Headless,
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

inline Str platformName(PlatformKind p) {
    switch (p) {
    case PlatformKind::Windows: return "Windows";
    case PlatformKind::Linux: return "Linux";
    case PlatformKind::MacOS: return "macOS";
    case PlatformKind::Headless: return "Headless";
    }
    return "Unknown";
}

inline constexpr PlatformKind currentPlatform() {
#if defined(_WIN32)
    return PlatformKind::Windows;
#elif defined(__APPLE__)
    return PlatformKind::MacOS;
#elif defined(__linux__)
    return PlatformKind::Linux;
#else
    return PlatformKind::Headless;
#endif
}

inline constexpr bool isBackendSupported(Backend b) {
    if (b == Backend::Auto || b == Backend::Null) return true;
#if defined(_WIN32)
    return b == Backend::D3D11 || b == Backend::D3D12 || b == Backend::D3D9 ||
           b == Backend::OpenGL || b == Backend::Vulkan;
#elif defined(__linux__)
    return b == Backend::OpenGL || b == Backend::Vulkan;
#elif defined(__APPLE__)
    return b == Backend::OpenGL;
#else
    return false;
#endif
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
    bool alwaysOnTop = false;
    bool clickThrough = false;
    bool startMaximized = false;
    bool primary = true;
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
    virtual bool hasClipboardText() { return !clipboard().empty(); }
    virtual void setHitTest(HitTestFn fn, void* user) = 0;
    virtual void setOverlayVisible(bool visible) = 0;
    virtual void setAlwaysOnTop(bool top) { (void)top; }
    virtual void setClickThrough(bool enabled) { (void)enabled; }
    virtual void setWindowOpacity(f32 opacity) { (void)opacity; }
    virtual void setWindowPos(i32 x, i32 y) { (void)x; (void)y; }
    virtual Vec2 windowPos() const { return {}; }
    virtual Vec2 screenSize() const { return clientSize(); }
    virtual Rect workArea() const { Vec2 s = screenSize(); return { 0.0f, 0.0f, s.x, s.y }; }
    virtual void focusWindow() {}
    virtual bool isFocused() const { return true; }
    virtual bool isMinimized() const { return false; }
    virtual void setMinSize(i32 w, i32 h) { (void)w; (void)h; }
    virtual bool isKeyDownGlobal(Key key) const = 0;
    virtual void* nativeHandle() const = 0;
    virtual f64 timeSeconds() const = 0;
    virtual Span<const Str> droppedFiles() const { return {}; }
    virtual void clearDroppedFiles() {}
    virtual Str imeText() const { return {}; }
    virtual u32 imeCursor() const { return 0; }
    virtual void setImeRect(Rect r) { (void)r; }
    virtual Str openFileDialog(Str title, Str filter = {}) { (void)title; (void)filter; return {}; }
    virtual Str saveFileDialog(Str title, Str defaultName = {}, Str filter = {}) {
        (void)title; (void)defaultName; (void)filter; return {};
    }
    virtual Str pickFolderDialog(Str title = {}) { (void)title; return {}; }
    virtual bool openUrl(Str url) { (void)url; return false; }
    virtual bool revealPath(Str path) { (void)path; return false; }
    virtual void updateAccessibility(Span<const A11yNode> nodes) { (void)nodes; }
    virtual bool accessibilityRequested() const { return false; }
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
    f32 capHeight = 0.0f;
};

class TextEngine {
public:
    virtual ~TextEngine() = default;
    virtual bool init(f32 dpiScale) = 0;
    virtual void shutdown() = 0;
    virtual void setDpi(f32 dpiScale) = 0;
    virtual TextMetrics measure(Str text, const TextStyle& style, f32 maxWidth = 0.0f) = 0;
    virtual f32 lineHeight(const TextStyle& style) = 0;
    virtual f32 ascent(const TextStyle& style) = 0;
    virtual GlyphInfo glyph(u32 codepoint, TextFamily family, f32 size, Weight weight) = 0;
    virtual GlyphInfo glyphStyled(u32 codepoint, TextFamily family, f32 size, Weight weight, bool italic) {
        (void)italic;
        return glyph(codepoint, family, size, weight);
    }
    virtual f32 glyphAdvance(u32 codepoint, TextFamily family, f32 size, Weight weight) = 0;
    virtual bool loadFont(Str path, TextFamily slot) { (void)path; (void)slot; return false; }
    virtual bool loadFontFromMemory(Span<const u8> data, TextFamily slot) {
        (void)data; (void)slot; return false;
    }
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
    virtual TextureId loadTextureFromMemory(Span<const u8> data) { (void)data; return kNoTexture; }
    virtual bool setExternalTarget(void* targetView, u32 width, u32 height) {
        (void)targetView; (void)width; (void)height; return false;
    }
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

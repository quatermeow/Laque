#pragma once

#include "backend.h"
#include "icons.h"
#include "input.h"
#include "style.h"
#include "theme.h"
#include <functional>

namespace laque {

struct Response {
    Id id = kNoId;
    Rect rect = {};
    bool hovered = false;
    bool pressed = false;
    bool clicked = false;
    bool doubleClicked = false;
    bool rightClicked = false;
    bool focused = false;
    bool changed = false;
    bool dragged = false;
    Vec2 dragDelta = {};
};

struct FrameStats {
    f32 frameMs = 0.0f;
    f32 fps = 0.0f;
    u32 nodes = 0;
    u32 quads = 0;
    u32 glyphs = 0;
    u32 tris = 0;
    u32 blurPasses = 0;
};

struct ScrollState {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 contentW = 0.0f;
    f32 contentH = 0.0f;
    f32 viewW = 0.0f;
    f32 viewH = 0.0f;
};

struct ContextImpl;

class Context {
public:
    Context(Platform& platform, Renderer& renderer, TextEngine& text);
    ~Context();

    Context(const Context&) = delete;
    Context& operator=(const Context&) = delete;

    void pushEvent(const Event& ev);
    void beginFrame(f32 width, f32 height, f32 dpiScale, f32 dt);
    void endFrame();
    const DrawList& drawList() const;

    const Theme& theme() const;
    void setTheme(const Theme& t);
    const BloomConfig& bloom() const;
    void setBloom(const BloomConfig& cfg);

    TextureId createTextureRgba(u32 width, u32 height, const u8* rgba);
    TextureId loadTexture(Str path);
    Vec2 textureSize(TextureId tex) const;
    void destroyTexture(TextureId tex);
    ShaderId createShader(Str hlslPixelSrc, Str entry = "psMain");
    ShaderId createShaderGlsl(Str glslFragSrc);
    ShaderId createShaderBuiltin(u32 builtinId);
    void destroyShader(ShaderId shader);
    Str lastShaderError() const;
    bool loadFont(Str path, TextFamily slot);

    Vec2 viewport() const;
    f32 dpiScale() const;
    f32 deltaTime() const;
    f64 time() const;
    bool needsRedraw() const;
    void requestRedraw();
    const FrameStats& stats() const;

    void pushId(Id id);
    void pushId(Str key);
    void pushId(i32 index);
    void popId();
    Id makeId(Str key);
    Id autoId();

    f32 anim(Id id, f32 target, AnimSpec spec = AnimSpec::timed(0.16f));
    Color animColor(Id id, Color target, AnimSpec spec = AnimSpec::timed(0.16f));
    f32 hoverAnim(Id id);
    f32 activeAnim(Id id);
    f32 focusAnim(Id id);

    bool hovered(Id id) const;
    bool pressed(Id id) const;
    bool clicked(Id id) const;
    bool focused(Id id) const;
    void setFocus(Id id);
    void clearFocus();
    Id focusedId() const;
    Rect prevRect(Id id) const;

    Vec2 mousePos() const;
    Vec2 mouseDelta() const;
    Vec2 wheelDelta() const;
    bool mouseDown(MouseBtn btn = MouseBtn::Left) const;
    bool mouseClicked(MouseBtn btn = MouseBtn::Left) const;
    bool mouseDoubleClicked() const;
    bool keyPressed(Key key, u8 mods = ModNone) const;
    bool keyDown(Key key) const;
    u8 modifiers() const;
    Span<const u32> textInputs() const;

    ScrollState scrollState(Id id) const;
    void setScrollY(Id id, f32 y);
    void setScrollX(Id id, f32 x);

    void setCursor(Cursor c);
    void setPlatform(Platform* p);
    Str clipboard() const;
    void setClipboard(Str text);
    HitZone hitTestWindow(f32 x, f32 y, f32 resizeBorder) const;

    u32 beginNode(Id id, const Style& style);
    void endNode();
    u32 addTextNode(Id id, Str text, const TextStyle& style, Span<const TextSpan> spans = {});
    u32 addIconNode(Id id, Icon icon, f32 size, Color color);
    u32 addCustomNode(Id id, const Style& style, std::function<void(Context&, Rect, Rect, Vec4, u8)> drawFn);

    void emitQuad(const QuadInst& q, u8 layer = 0);
    void emitRect(Rect r, Color bg, Radius rad = {}, Border bdr = {}, u8 layer = 0);
    void emitBorderRect(Rect r, Border bdr, Radius rad = {}, u8 layer = 0);
    void emitShadow(Rect r, Shadow shd, Radius rad = {}, bool inset = false, u8 layer = 0);
    void emitText(Str text, Vec2 pos, const TextStyle& style, Rect clip, f32 clipRad = 0.0f, u8 layer = 0);
    void emitTextSpans(Span<const TextSpan> spans, Vec2 pos, const TextStyle& style, Rect clip, f32 clipRad = 0.0f, u8 layer = 0);
    void emitIcon(Icon icon, Rect r, Color color, Rect clip, u8 layer = 0);
    void emitTri(const TriVert& a, const TriVert& b, const TriVert& c, u8 layer = 0);
    void emitBlur(Rect r, f32 radius, u8 layer = 0);
    void emitImage(TextureId tex, Rect r, Rect clip, Vec4 clipRad = {}, Radius rad = {}, ImageFit fit = ImageFit::Cover, Color tint = Color::white(), f32 emissive = 0.0f, u8 layer = 0);
    void emitShader(ShaderId shader, Rect r, Rect clip, Vec4 clipRad = {}, Radius rad = {}, const ShaderParams& params = {}, f32 opacity = 1.0f, f32 emissive = 0.0f, u8 layer = 0, TextureId tex = kNoTexture);

    TextEngine& textEngine();
    Response queryResponse(Id id) const;
    void registerDragValue(Id id, f32* value, f32 minV, f32 maxV, bool vertical);

    using Fn = std::function<void()>;

    Response box(Id id, const Style& style, const Fn& children = {});
    Response box(Str key, const Style& style, const Fn& children = {});
    Response box(const Style& style, const Fn& children = {});

    Response row(Id id, const Style& style, const Fn& children = {});
    Response row(Str key, const Style& style, const Fn& children = {});
    Response row(const Style& style, const Fn& children = {});

    Response col(Id id, const Style& style, const Fn& children = {});
    Response col(Str key, const Style& style, const Fn& children = {});
    Response col(const Style& style, const Fn& children = {});

    Response scroll(Id id, const Style& style, const Fn& children);
    Response scroll(Str key, const Style& style, const Fn& children);

    using CanvasFn = std::function<void(Context&, Rect, Rect, Vec4, u8)>;
    Response canvas(Id id, const Style& style, CanvasFn drawFn);
    Response canvas(Str key, const Style& style, CanvasFn drawFn);
    Response canvas(const Style& style, CanvasFn drawFn);

    void virtualList(Id id, i32 count, f32 itemH, const Style& style, const std::function<void(i32)>& rowFn);
    void virtualList(Str key, i32 count, f32 itemH, const Style& style, const std::function<void(i32)>& rowFn);

    void overlay(u8 layer, Color backdrop, const Fn& children, bool* dismiss = nullptr);
    void spacer(f32 weight = 1.0f);
    void divider(bool vertical = false, f32 thickness = 1.0f, Color color = Color::transparent());

    void text(Str value, const TextStyle& style = {});
    void richText(Span<const TextSpan> spans, const TextStyle& style = {});
    void icon(Icon glyph, f32 size = 16.0f, Color color = Color::transparent());
    Response image(Id id, TextureId tex, const Style& style = {}, ImageFit fit = ImageFit::Cover, Color tint = Color::white());
    Response image(Str key, TextureId tex, const Style& style = {}, ImageFit fit = ImageFit::Cover, Color tint = Color::white());
    Response image(TextureId tex, const Style& style = {}, ImageFit fit = ImageFit::Cover, Color tint = Color::white());
    Response shaderSurface(Id id, ShaderId shader, const Style& style, const ShaderParams& params = {}, TextureId tex = kNoTexture);
    Response shaderSurface(Str key, ShaderId shader, const Style& style, const ShaderParams& params = {}, TextureId tex = kNoTexture);
    Response shaderSurface(ShaderId shader, const Style& style, const ShaderParams& params = {}, TextureId tex = kNoTexture);

    ContextImpl& impl() { return *m_impl; }
    const ContextImpl& impl() const { return *m_impl; }

private:
    ContextImpl* m_impl = nullptr;
};

}

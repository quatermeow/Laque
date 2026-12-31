#pragma once

#include "a11y.h"
#include "backend.h"
#include "icons.h"
#include "input.h"
#include "shortcuts.h"
#include "state.h"
#include "style.h"
#include "theme.h"
#include <functional>

namespace laque {

struct SvgDoc;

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
    u32 drawCmds = 0;
    u32 arenaBytes = 0;
    u32 arenaPeakBytes = 0;
    u32 arenaPages = 0;
    u32 dupIds = 0;
};

struct ScrollState {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 contentW = 0.0f;
    f32 contentH = 0.0f;
    f32 viewW = 0.0f;
    f32 viewH = 0.0f;
};

struct DragPayload {
    Id sourceId = kNoId;
    Str tag = {};
    const void* data = nullptr;
    u32 size = 0;
    u64 value = 0;
};

struct DebugNodeInfo {
    Id id = kNoId;
    Rect rect = {};
    Pad pad = {};
    Margin margin = {};
    Border border = {};
    u8 layer = 0;
    LayoutMode layout = LayoutMode::Flex;
    Position pos = Position::Flow;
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
    TextureId loadTextureFromMemory(Span<const u8> data);
    Vec2 textureSize(TextureId tex) const;
    bool updateTextureRgba(TextureId tex, u32 width, u32 height, const u8* rgba);
    TextureId createTextureFloat(u32 width, u32 height, const f32* rgba);
    bool updateTextureFloat(TextureId tex, u32 width, u32 height, const f32* rgba);
    void destroyTexture(TextureId tex);
    ShaderId createShader(Str hlslPixelSrc, Str entry = "psMain");
    ShaderId createShaderGlsl(Str glslFragSrc);
    ShaderId createShaderBuiltin(u32 builtinId);
    void destroyShader(ShaderId shader);
    Str lastShaderError() const;
    bool loadFont(Str path, TextFamily slot);
    bool loadFontFromMemory(Span<const u8> data, TextFamily slot);
    bool loadFontStyled(Str path, TextFamily slot, Weight weight, bool italic = false);
    bool loadFontStyledFromMemory(Span<const u8> data, TextFamily slot, Weight weight, bool italic = false);
    bool loadFontFamily(Str familyName, TextFamily slot);
    bool addFallbackFont(Str path);
    bool addFallbackFontFromMemory(Span<const u8> data);
    void clearCustomFonts(TextFamily slot);
    void setFontRenderMode(FontRenderMode mode);
    FontRenderMode fontRenderMode() const;

    Vec2 viewport() const;
    f32 dpiScale() const;
    f32 deltaTime() const;
    f64 time() const;
    bool needsRedraw() const;
    void requestRedraw();
    void requestRedrawAfter(f32 seconds);
    u32 nextWakeMs(u32 maxMs = 500) const;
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
    MotionState evalMotion(Id id, const Motion& hover, const Motion& active = {}, const Motion& idle = {});

    bool hovered(Id id) const;
    bool pressed(Id id) const;
    bool clicked(Id id) const;
    bool focused(Id id) const;
    void setFocus(Id id);
    void clearFocus();
    Id focusedId() const;
    Id hoveredId() const;
    Id activeId() const;
    void focusNext();
    void focusPrev();
    Rect prevRect(Id id) const;
    bool wantCaptureMouse() const;
    bool wantCaptureKeyboard() const;
    bool isItemHovered() const;
    bool isItemClicked() const;
    bool isItemActive() const;
    bool isItemFocused() const;
    Response lastResponse() const;

    Vec2 mousePos() const;
    Vec2 mouseDelta() const;
    Vec2 wheelDelta() const;
    bool mouseDown(MouseBtn btn = MouseBtn::Left) const;
    bool mouseClicked(MouseBtn btn = MouseBtn::Left) const;
    bool mouseDoubleClicked() const;
    bool keyPressed(Key key, u8 mods = ModNone) const;
    bool keyPressedAny(Key key) const;
    bool keyDown(Key key) const;
    u8 modifiers() const;
    Span<const u32> textInputs() const;

    void setShortcutScope(ShortcutScope scope);
    ShortcutScope shortcutScope() const;
    void setTextInputFocused(bool focused);
    bool isTextInputFocused() const;
    void consumeKey(Key key);
    bool isKeyConsumed(Key key) const;
    bool shortcut(Key key, u8 mods = ModNone, ShortcutScope scope = ShortcutScope::Global, bool allowInText = false);
    bool shortcut(const Shortcut& sc, ShortcutScope scope = ShortcutScope::Global, bool allowInText = false);
    bool shortcut(Id id, const Shortcut& sc, ShortcutScope scope = ShortcutScope::Global, bool allowInText = false);
    void registerShortcut(Id id, const Shortcut& sc, ShortcutScope scope = ShortcutScope::Global,
        Str label = {}, bool allowInText = false);
    bool shortcutTriggered(Id id);
    ShortcutMap& shortcuts();
    const ShortcutMap& shortcuts() const;

    void setA11yEnabled(bool enabled);
    bool a11yEnabled() const;
    void setA11y(Id id, A11yRole role, Str name = {}, Str value = {},
        bool checked = false, bool hasChecked = false, bool disabled = false);
    Span<const A11yNode> a11yNodes() const;
    bool findA11yNode(Id id, A11yNode& out) const;
    bool findA11yByName(Str name, A11yNode& out, A11yRole role = A11yRole::None) const;
    bool a11yFocusedNode(A11yNode& out) const;
    void dumpA11yJson(std::string& out) const;
    void auditUiJson(std::string& out) const;
    void injectClick(Id id);
    bool injectClickByName(Str name, A11yRole role = A11yRole::None);
    void injectHover(Id id);
    void injectMove(f32 x, f32 y);
    void injectScroll(f32 x, f32 y, f32 dy, f32 dx = 0.0f);
    void injectDrag(f32 x0, f32 y0, f32 x1, f32 y1, i32 steps = 4);
    void injectKey(Key key, u8 mods = ModNone);
    void injectText(Str utf8);
    void setStrictIds(bool enabled);
    bool strictIds() const;
    bool isTouchActive() const;
    f32 pinchDelta() const;
    Pad safeAreaInsets() const;

    StateStore& stateStore();
    const StateStore& stateStore() const;
    void setEventLogEnabled(bool enabled);
    bool eventLogEnabled() const;
    void logEvent(Str text);
    u32 eventLogCount() const;
    Str eventLogItem(u32 idx) const;
    void clearEventLog();
    void virtualListVar(Id id, i32 count, f32 estItemH, const Style& style,
        const std::function<f32(i32)>& heightFn, const std::function<void(i32)>& rowFn);
    void virtualListVar(Str key, i32 count, f32 estItemH, const Style& style,
        const std::function<f32(i32)>& heightFn, const std::function<void(i32)>& rowFn);

    ScrollState scrollState(Id id) const;
    void setScrollY(Id id, f32 y);
    void setScrollX(Id id, f32 x);
    void scrollIntoView(Id id, f32 padding = 8.0f);
    void setInspectorEnabled(bool enabled);
    bool inspectorEnabled() const;
    bool inspectPoint(Vec2 pt, DebugNodeInfo& out) const;

    void setCursor(Cursor c);
    void setPlatform(Platform* p);
    bool hasClipboardText() const;
    Str clipboard() const;
    void setClipboard(Str text);
    Span<const Str> droppedFiles() const;
    void clearDroppedFiles();
    Str imeText() const;
    u32 imeCursor() const;
    void setImeRect(Rect r);
    Str openFileDialog(Str title, Str filter = {});
    Str saveFileDialog(Str title, Str defaultName = {}, Str filter = {});
    Str pickFolderDialog(Str title = {});
    bool openUrl(Str url);
    bool revealPath(Str path);
    void setWindowTitle(Str title);
    void setAlwaysOnTop(bool top);
    void setClickThrough(bool enabled);
    void setWindowOpacity(f32 opacity);
    void setWindowPos(i32 x, i32 y);
    Vec2 windowPos() const;
    Vec2 screenSize() const;
    Rect workArea() const;
    void minimizeWindow();
    void toggleMaximizeWindow();
    bool isWindowMaximized() const;
    bool isWindowMinimized() const;
    bool isWindowFocused() const;
    void focusWindow();
    void setMinWindowSize(i32 w, i32 h);
    void requestClose();
    HitZone hitTestWindow(f32 x, f32 y, f32 resizeBorder) const;

    u32 beginNode(Id id, const Style& style);
    void endNode();
    u32 addTextNode(Id id, Str text, const TextStyle& style, Span<const TextSpan> spans = {});
    u32 addIconNode(Id id, Icon icon, f32 size, Color color);
    u32 addCustomNode(Id id, const Style& style, std::function<void(Context&, Rect, Rect, Vec4, u8)> drawFn);

    void emitQuad(const QuadInst& q, u8 layer = 0);
    void emitRect(Rect r, Color bg, Radius rad = {}, Border bdr = {}, u8 layer = 0);
    void emitGradientRect(Rect r, Gradient grad, Radius rad = {}, Border bdr = {}, u8 layer = 0);
    void emitBorderRect(Rect r, Border bdr, Radius rad = {}, u8 layer = 0);
    void emitShadow(Rect r, Shadow shd, Radius rad = {}, bool inset = false, u8 layer = 0);
    void emitText(Str text, Vec2 pos, const TextStyle& style, Rect clip = {}, f32 clipRad = 0.0f, u8 layer = 0);
    void emitText(Str text, Vec2 pos, const TextStyle& style, Rect clip, Vec4 clipRad, u8 layer = 0);
    void emitTextCentered(Str text, Rect box, const TextStyle& style, Rect clip = {}, f32 clipRad = 0.0f, u8 layer = 0);
    void emitTextCentered(Str text, Rect box, const TextStyle& style, Rect clip, Vec4 clipRad, u8 layer = 0);
    void emitTextInRect(Str text, Rect box, const TextStyle& style, VAlign valign = VAlign::Middle, u8 layer = 0);
    void emitTextSpans(Span<const TextSpan> spans, Vec2 pos, const TextStyle& style, Rect clip = {}, f32 clipRad = 0.0f, u8 layer = 0);
    void emitTextSpans(Span<const TextSpan> spans, Vec2 pos, const TextStyle& style, Rect clip, Vec4 clipRad, u8 layer = 0);
    void emitIcon(Icon icon, Rect r, Color color, Rect clip = {}, u8 layer = 0);
    void emitIcon(Icon icon, Rect r, Color color, Rect clip, Vec4 clipRad, u8 layer = 0);
    void emitIconTransformed(Icon icon, Rect r, Color color, f32 rotDeg, Vec2 scale, f32 strokeMul = 1.0f, f32 emissive = 0.0f, u8 layer = 0);
    void emitTri(const TriVert& a, const TriVert& b, const TriVert& c, u8 layer = 0);
    void emitLine(Vec2 a, Vec2 b, f32 width, Color color, Rect clip = {}, Vec4 clipRad = {}, u8 layer = 0, f32 aa = 0.8f, f32 emissive = 0.0f);
    void emitLineDashed(Vec2 a, Vec2 b, f32 width, Color color, f32 dashLen = 6.0f, f32 gapLen = 4.0f, Rect clip = {}, Vec4 clipRad = {}, u8 layer = 0, f32 aa = 0.8f);
    void emitPolyline(Span<const Vec2> pts, f32 width, Color color, bool closed = false, Rect clip = {}, Vec4 clipRad = {}, u8 layer = 0, f32 aa = 0.8f, f32 emissive = 0.0f);
    void emitCircle(Vec2 center, f32 radius, Color color, i32 segs = 24, Rect clip = {}, Vec4 clipRad = {}, u8 layer = 0, f32 aa = 0.8f, f32 emissive = 0.0f);
    void emitRing(Vec2 center, f32 radius, f32 width, Color color, i32 segs = 28, Rect clip = {}, Vec4 clipRad = {}, u8 layer = 0, f32 aa = 0.8f, f32 emissive = 0.0f);
    void emitArc(Vec2 center, f32 radius, f32 startRad, f32 endRad, f32 width, Color color, i32 segs = 24, Rect clip = {}, Vec4 clipRad = {}, u8 layer = 0, f32 aa = 0.8f, f32 emissive = 0.0f);
    void emitTriangle(Vec2 a, Vec2 b, Vec2 c, Color color, u8 layer = 0, f32 emissive = 0.0f);
    void emitBezier(Vec2 p0, Vec2 c1, Vec2 c2, Vec2 p1, f32 width, Color color, i32 segs = 20, u8 layer = 0, f32 aa = 0.8f, f32 emissive = 0.0f);
    void emitQuadBezier(Vec2 p0, Vec2 c, Vec2 p1, f32 width, Color color, i32 segs = 16, u8 layer = 0, f32 aa = 0.8f, f32 emissive = 0.0f);
    void emitBlur(Rect r, f32 radius, u8 layer = 0);
    void emitBlur(Rect r, const BlurStyle& style, Radius rad = {}, u8 layer = 0);
    void emitGlow(Rect r, const GlowStyle& glow, Radius rad = {}, u8 layer = 0);
    void emitGlowCircle(Vec2 center, f32 radius, const GlowStyle& glow, u8 layer = 0);
    void emitImage(TextureId tex, Rect r, Radius rad = {}, Color tint = Color::white(), ImageFit fit = ImageFit::Cover, u8 layer = 0);
    void emitImage(TextureId tex, Rect r, Rect clip, Vec4 clipRad, Radius rad = {}, ImageFit fit = ImageFit::Cover, Color tint = Color::white(), f32 emissive = 0.0f, u8 layer = 0);
    void emitSvg(const SvgDoc& doc, Rect dst, Rect clip = {}, Vec4 clipRad = {}, f32 opacity = 1.0f, u8 layer = 0);
    TextureId createSvgTexture(const SvgDoc& doc, u32 width, u32 height);
    TextureId loadSvgTexture(Str path, u32 width = 0, u32 height = 0);
    void emitShader(ShaderId shader, Rect r, Rect clip, Vec4 clipRad = {}, Radius rad = {}, const ShaderParams& params = {}, f32 opacity = 1.0f, f32 emissive = 0.0f, u8 layer = 0, TextureId tex = kNoTexture);

    TextMetrics measureText(Str text, const TextStyle& style = {}, f32 maxWidth = 0.0f);
    void pushClip(Rect rect, Radius rad = {});
    void popClip();
    void withClip(Rect rect, Radius rad, const std::function<void()>& fn);
    Rect currentClip() const;
    Vec4 currentClipRad() const;

    void pushOpacity(f32 opacity);
    void popOpacity();
    void withOpacity(f32 opacity, const std::function<void()>& fn);
    f32 currentOpacity() const;
    void withBlendMode(BlendMode mode, const std::function<void()>& fn);

    void pushDisabled(bool disabled);
    void popDisabled();
    void withDisabled(bool disabled, const std::function<void()>& fn);
    bool isDisabled() const;

    void pushTransform(Vec2 translate, f32 rotDeg = 0.0f, Vec2 scale = { 1.0f, 1.0f });
    void popTransform();
    void withTransform(Vec2 translate, f32 rotDeg, Vec2 scale, const std::function<void()>& fn);
    Vec2 transformPoint(Vec2 p) const;

    TextEngine& textEngine();
    Response queryResponse(Id id) const;
    Response hit(Id id, Rect rect, Cursor cursor = Cursor::Hand, bool focusable = false, u8 layer = 0);
    void registerDragValue(Id id, f32* value, f32 minV, f32 maxV, bool vertical, bool invert = false);

    bool beginDragSource(Id id, Str tag, const void* data, u32 size, const std::function<void()>& preview = {});
    bool beginDragValueSource(Id id, Str tag, u64 value, const std::function<void()>& preview = {});
    bool acceptDragTarget(Id id, Str tag, DragPayload& out);
    bool isDraggingPayload(Str tag = {}) const;
    DragPayload activePayload() const;
    void cancelDragPayload();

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

    Response gridBox(Id id, const Style& style, Span<const GridTrack> cols, Span<const GridTrack> rows, const Fn& children = {});
    Response gridBox(Str key, const Style& style, Span<const GridTrack> cols, Span<const GridTrack> rows, const Fn& children = {});
    Response gridBox(const Style& style, Span<const GridTrack> cols, Span<const GridTrack> rows, const Fn& children = {});

    Response scroll(Id id, const Style& style, const Fn& children);
    Response scroll(Str key, const Style& style, const Fn& children);
    Response scrollX(Id id, const Style& style, const Fn& children);
    Response scrollX(Str key, const Style& style, const Fn& children);
    Response scrollXY(Id id, const Style& style, const Fn& children);
    Response scrollXY(Str key, const Style& style, const Fn& children);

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
    void textf(const TextStyle& style, const char* fmt, ...);
    void textf(const char* fmt, ...);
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

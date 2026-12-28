#pragma once

#include "core/arena.h"
#include "core/flatmap.h"
#include "layout/node.h"
#include <backend.h>
#include <context.h>
#include <draw.h>
#include <theme.h>
#include <deque>
#include <string>
#include <vector>

namespace laque {

constexpr u8 kMaxLayers = 6;

struct AnimTrack {
    f32 value = 0.0f;
    f32 velocity = 0.0f;
    f32 target = 0.0f;
    f32 start = 0.0f;
    f32 elapsed = 0.0f;
    bool init = false;
    u32 lastFrame = 0;
};

struct ColorTrack {
    Color value = Color::transparent();
    Color start = Color::transparent();
    Color target = Color::transparent();
    f32 elapsed = 0.0f;
    bool init = false;
    u32 lastFrame = 0;
};

struct WidgetState {
    Rect rect = {};
    Rect clip = {};
    Vec4 clipRad = {};
    u8 layer = 0;
    bool interactive = false;
    bool focusable = false;
    bool caption = false;
    bool scrollX = false;
    bool scrollY = false;
    Cursor cursor = Cursor::Arrow;
    f32 sx = 0.0f;
    f32 sy = 0.0f;
    f32 velX = 0.0f;
    f32 velY = 0.0f;
    f32 contentW = 0.0f;
    f32 contentH = 0.0f;
    f32 viewW = 0.0f;
    f32 viewH = 0.0f;
    f32 hoverAnim = 0.0f;
    f32 activeAnim = 0.0f;
    f32 focusAnim = 0.0f;
    Id scrollParent = kNoId;
    f32 barAnimV = 0.0f;
    f32 barAnimH = 0.0f;
    u32 lastFrame = 0;
};

struct HitEntry {
    Id id = kNoId;
    Rect rect = {};
    Rect clip = {};
    Vec4 clipRad = {};
    u8 layer = 0;
    bool interactive = false;
    bool focusable = false;
    bool caption = false;
    bool scrollX = false;
    bool scrollY = false;
    Cursor cursor = Cursor::Arrow;
};

struct LayerBuckets {
    std::vector<QuadInst> quads;
    std::vector<GlyphInst> glyphs;
    std::vector<TriVert> tris;
    std::vector<ShaderCall> shaderCalls;
    std::vector<DrawCmd> cmds;

    void clear() {
        quads.clear();
        glyphs.clear();
        tris.clear();
        shaderCalls.clear();
        cmds.clear();
    }
};

struct ClipEntry {
    Rect rect = {};
    Vec4 rad = {};
};

struct Transform2D {
    Vec2 translate = {};
    f32 rotRad = 0.0f;
    Vec2 scale = { 1.0f, 1.0f };
};

struct DragValue {
    Id id = kNoId;
    f32* ptr = nullptr;
    f32 minV = 0.0f;
    f32 maxV = 0.0f;
    bool vertical = false;
    f32 startVal = 0.0f;
    f32 startPos = 0.0f;
};

struct ContextImpl {
    Context* owner = nullptr;
    Platform* platform = nullptr;
    Renderer* renderer = nullptr;
    TextEngine* text = nullptr;

    Theme theme = obsidianDark();
    BloomConfig bloom{};
    Arena arena{ 262144 };
    NodeTree tree{};

    FlatMap<WidgetState> states;
    FlatMap<AnimTrack> anims;
    FlatMap<ColorTrack> colorAnims;
    std::vector<HitEntry> hits;
    std::vector<HitEntry> prevHits;
    std::vector<u32> layerStack;
    std::vector<ClipEntry> clipStack;
    std::vector<f32> opacityStack;
    std::vector<bool> disabledStack;
    std::vector<Transform2D> transformStack;
    std::vector<Id> idStack;
    Response lastResp{};
    std::vector<u32> textChars;
    std::vector<Event> events;
    std::vector<Event> frameEvents;
    std::vector<DragValue> dragValues;
    std::vector<std::function<void(Context&, Rect, Rect, Vec4, u8)>> customDraws;

    LayerBuckets buckets[kMaxLayers];
    std::vector<QuadInst> outQuads;
    std::vector<GlyphInst> outGlyphs;
    std::vector<TriVert> outTris;
    std::vector<ShaderCall> outShaderCalls;
    std::vector<DrawCmd> outCmds;
    DrawList drawList{};
    FrameStats stats{};

    u32 frame = 1;
    u32 autoCounter = 1;
    f32 viewW = 1280.0f;
    f32 viewH = 800.0f;
    f32 dpi = 1.0f;
    f32 dt = 1.0f / 60.0f;
    f64 totalTime = 0.0;
    f32 fpsSmooth = 60.0f;

    Vec2 mouse = { -1000.0f, -1000.0f };
    Vec2 prevMouse = { -1000.0f, -1000.0f };
    Vec2 mouseDelta = {};
    Vec2 wheel = {};
    bool mouseDownState[3] = {};
    bool mousePressedState[3] = {};
    bool mouseReleasedState[3] = {};
    bool doubleClick = false;
    f64 lastClickTime = -10.0;
    Vec2 lastClickPos = {};
    u8 mods = 0;
    bool keyDownState[128] = {};
    bool keyPressedState[128] = {};
    bool keyPressedWithMods[128] = {};
    bool keyConsumedState[128] = {};
    ShortcutScope activeShortcutScope = ShortcutScope::Global;
    ShortcutMap shortcutMap;
    bool a11yEnabledFlag = false;
    bool strictIdsFlag = false;
    bool prevSoftKbd = false;
    i32 primaryTouchId = -1;
    i32 secondaryTouchId = -1;
    Vec2 primaryTouchPos = {};
    Vec2 secondaryTouchPos = {};
    f32 prevPinchDist = 0.0f;
    f32 pinchDelta = 0.0f;
    bool touchDragging = false;
    bool touchScrollLocked = false;
    Vec2 touchStartPos = {};
    Vec2 touchVel = {};
    Id touchScrollId = kNoId;
    bool touchActive = false;
    std::vector<A11yNode> a11yFrame;
    std::vector<A11yNode> a11yPrev;
    std::deque<std::string> a11yNames;
    std::deque<std::string> a11yValues;
    std::deque<std::string> a11yPrevNames;
    std::deque<std::string> a11yPrevValues;
    StateStore stateStore;
    std::deque<std::string> uiEventLog;

    Id hoveredId = kNoId;
    Id pressedId = kNoId;
    Id clickedId = kNoId;
    Id rightClickedId = kNoId;
    Id doubleClickedId = kNoId;
    Id focusedId = kNoId;
    Id activeDragId = kNoId;
    Id activeBarId = kNoId;
    bool activeBarHoriz = false;
    f32 activeBarGrab = 0.0f;
    Id hoveredBarId = kNoId;
    bool hoveredBarHoriz = false;
    Vec2 dragStartMouse = {};
    f32 dragStartVal = 0.0f;
    Cursor activeCursor = Cursor::Arrow;
    std::string clipScratch;

    bool redrawRequested = true;
    bool animating = false;
    bool eventLogOn = false;
    f64 nextWakeTime = 1e30;
    u32 dupIdCount = 0;
    u32 blurPasses = 0;
    bool blurBuiltForLayer[kMaxLayers] = {};
    u32 rootLayerOffset = 0;
    bool hasRoot = false;
    f32 caretBlinkAccum = 0.0f;
    bool hasFocusedText = false;

    Id dragSrcId = kNoId;
    Id dragCandidateId = kNoId;
    Vec2 dragCandidateStart = {};
    std::string dragTag;
    const void* dragData = nullptr;
    u32 dragDataSize = 0;
    u64 dragValue = 0;
    bool dragActive = false;
    std::function<void()> dragPreviewFn;
    bool dragDropReady = false;
    std::vector<u32> windowOrder;
    bool inspectEnabled = false;
    std::vector<DebugNodeInfo> debugNodes;
    std::vector<DebugNodeInfo> prevDebugNodes;

    void processFrameEvents();
    void updateHitTesting();
    void updateScrollInertia();
    void updateWidgetAnims();
    void emitTree(u32 idx, Rect clip, Vec4 clipRad, f32 opacity, Rect stickyView = {}, Rect parentFlowRect = {}, bool inScroll = false, Id scrollParentId = kNoId);
    void flushBuckets();
    void pruneStaleState();
};

void emitQuadRaw(ContextImpl& ctx, const QuadInst& q, u8 layer);
void emitGlyphRaw(ContextImpl& ctx, const GlyphInst& g, u8 layer);
void emitTriRaw(ContextImpl& ctx, const TriVert& a, const TriVert& b, const TriVert& c, u8 layer);
void emitBlurRaw(ContextImpl& ctx, Rect r, f32 radius, u8 layer);
void emitShaderRaw(ContextImpl& ctx, const ShaderCall& call, u8 layer);
void emitPushLayerRaw(ContextImpl& ctx, f32 opacity, u8 layer, u8 blendMode = 0);
void emitPopLayerRaw(ContextImpl& ctx, u8 layer);

void emitIconGeometry(ContextImpl& ctx, Icon icon, Rect r, Color color, Rect clip, Vec4 clipRad, u8 layer);
void emitIconGeometryXform(ContextImpl& ctx, Icon icon, Rect r, Color color, Rect clip, Vec4 clipRad, f32 rotDeg, Vec2 scale, f32 strokeMul, f32 emissive, u8 layer);
void emitStyledText(ContextImpl& ctx, Str text, Vec2 pos, const TextStyle& style, Rect clip, Vec4 clipRad, u8 layer);
void emitStyledTextSpans(ContextImpl& ctx, Span<const TextSpan> spans, Vec2 pos, const TextStyle& style, Rect clip, Vec4 clipRad, u8 layer);
Vec2 applyTransformStack(const ContextImpl& ctx, Vec2 p);
void finalizeDragDrop(ContextImpl& ctx);
void finalizeAccessibility(ContextImpl& ctx);

}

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
    bool invert = false;
    f32 startVal = 0.0f;
    f32 startPos = 0.0f;
};

inline Theme coreDefaultTheme() {
    Theme t{};
    t.name = "Obsidian";
    t.dark = true;
    t.bg = Color::hex(0x0C0C0E);
    t.chrome = Color::hex(0x111114);
    t.surfaceAlt = Color::hex(0x141418);
    t.surface = Color::hex(0x19191E);
    t.elevated = Color::hex(0x23232A);
    t.glass = Color::rgba(20, 20, 25, 224);
    t.border = Color::rgba(116, 116, 128, 22);
    t.borderStrong = Color::rgba(150, 150, 165, 32);
    t.rim = Color::rgba(165, 165, 180, 14);
    t.text = Color::hex(0xECECEF);
    t.muted = Color::hex(0x9898A4);
    t.subtle = Color::hex(0x646470);
    t.accent = Color::hex(0xE8E9EE);
    t.accentHover = Color::hex(0xFFFFFF);
    t.accentSoft = Color::rgba(160, 162, 176, 14);
    t.accentText = Color::hex(0x111114);
    t.hoverBg = Color::rgba(125, 125, 140, 12);
    t.activeBg = Color::rgba(148, 148, 164, 18);
    t.selection = Color::rgba(150, 165, 210, 32);
    t.ok = Color::hex(0x4ADE80);
    t.warn = Color::hex(0xF5B942);
    t.err = Color::hex(0xF87171);
    t.info = Color::hex(0x60A5FA);
    t.shadow = Color::rgba(0, 0, 0, 178);
    t.codeBg = Color::hex(0x0D0D10);
    t.codeLine = Color::rgba(110, 110, 122, 7);
    t.codeGutter = Color::hex(0x52525C);
    t.synKeyword = Color::hex(0xF48FB1);
    t.synType = Color::hex(0x88C8F7);
    t.synFunc = Color::hex(0xE2E8F0);
    t.synString = Color::hex(0x96DFAC);
    t.synNumber = Color::hex(0xF7C97E);
    t.synPreproc = Color::hex(0xB794F4);
    t.synComment = Color::hex(0x5F5F6B);
    t.synPunct = Color::hex(0x8C8C98);
    return t;
}

struct BatchedQuad {
    u16 depth = 0;
    u8 sub = 0;
    u8 pad = 0;
    QuadInst q{};
};

struct BatchedGlyph {
    u16 depth = 0;
    u16 pad = 0;
    GlyphInst g{};
};

struct ContextImpl {
    Context* owner = nullptr;
    Platform* platform = nullptr;
    Renderer* renderer = nullptr;
    TextEngine* text = nullptr;

    Theme theme = coreDefaultTheme();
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
    std::vector<ShapedGlyph> shapedScratch;
    std::vector<WidgetState*> nodeStatePtrs;

    LayerBuckets buckets[kMaxLayers];
    std::vector<BatchedQuad> batchQuads;
    std::vector<BatchedGlyph> batchGlyphs;
    std::vector<u32> batchOrder;
    bool batchActive = false;
    u8 batchLayer = 0;
    u16 batchDepth = 0;
    u16 batchMaxDepth = 0;
    std::vector<QuadInst> outQuads;
    std::vector<GlyphInst> outGlyphs;
    std::vector<TriVert> outTris;
    std::vector<ShaderCall> outShaderCalls;
    std::vector<DrawCmd> outCmds;
    DrawList drawList{};
    FrameStats stats{};

    TextureId colorEmojiTex = kNoTexture;
    u32 colorEmojiW = 0;
    u32 colorEmojiH = 0;
    TextureId iconTex = kNoTexture;
    std::vector<u8> iconAtlasRgba;
    u8 iconCached[64] = {};
    bool iconAtlasDirty = false;
    bool iconAtlasNeedsPatch = false;
    bool iconAtlasDisabled = false;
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
    void emitTree(u32 idx, Rect clip, Vec4 clipRad, f32 opacity, Rect stickyView = {}, Rect parentFlowRect = {}, bool inScroll = false, Id scrollParentId = kNoId, u16 depth = 0);
    void flushBatch();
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
void syncColorEmojiAtlas(ContextImpl& ctx);
void syncIconAtlas(ContextImpl& ctx);
bool tryEmitIconFromAtlas(ContextImpl& ctx, Icon icon, Rect r, Color color, Rect clip, Vec4 clipRad, f32 rotDeg, Vec2 scale, f32 emissive, u8 layer);

}

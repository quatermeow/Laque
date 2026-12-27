#include "ui/internal.h"
#include <cstdlib>

namespace laque {

Context::Context(Platform& platform, Renderer& renderer, TextEngine& text)
    : m_impl(new ContextImpl()) {
    m_impl->owner = this;
    m_impl->platform = &platform;
    m_impl->renderer = &renderer;
    m_impl->text = &text;
    m_impl->nodeStorage = static_cast<LayoutNode*>(std::malloc(sizeof(LayoutNode) * kMaxNodes));
    if (!m_impl->nodeStorage) std::abort();
}

Context::~Context() {
    if (m_impl) {
        std::free(m_impl->nodeStorage);
        delete m_impl;
        m_impl = nullptr;
    }
}

void Context::pushEvent(const Event& ev) {
    m_impl->events.push_back(ev);
    m_impl->redrawRequested = true;
}

void Context::beginFrame(f32 width, f32 height, f32 dpiScale, f32 dt) {
    ContextImpl& c = *m_impl;
    ++c.frame;
    c.autoCounter = 1;
    c.viewW = width > 1.0f ? width : 1.0f;
    c.viewH = height > 1.0f ? height : 1.0f;
    c.dpi = dpiScale > 0.25f ? dpiScale : 1.0f;
    c.dt = clampf(dt, 0.0001f, 0.1f);
    c.totalTime += c.dt;
    f32 instFps = 1.0f / (c.dt > 0.001f ? c.dt : 0.001f);
    c.fpsSmooth = lerpf(c.fpsSmooth, instFps, 0.08f);

    c.arena.reset();
    c.tree.reset(c.nodeStorage, kMaxNodes);
    c.idStack.clear();
    c.layerStack.clear();
    c.layerStack.push_back(0);
    c.clipStack.clear();
    c.opacityStack.clear();
    c.disabledStack.clear();
    c.transformStack.clear();
    c.lastResp = {};
    c.dragValues.clear();
    c.customDraws.clear();
    c.prevHits.swap(c.hits);
    c.hits.clear();

    for (u8 i = 0; i < kMaxLayers; ++i) {
        c.buckets[i].clear();
        c.blurBuiltForLayer[i] = false;
    }
    c.outQuads.clear();
    c.outGlyphs.clear();
    c.outTris.clear();
    c.outShaderCalls.clear();
    c.outCmds.clear();

    c.redrawRequested = false;
    c.animating = false;
    c.blurPasses = 0;
    c.hasRoot = false;
    c.hasFocusedText = false;
    c.activeCursor = Cursor::Arrow;

    if (c.text) c.text->setDpi(c.dpi);
    c.processFrameEvents();
    c.updateHitTesting();
    c.updateScrollInertia();
    c.updateWidgetAnims();
}

void Context::endFrame() {
    ContextImpl& c = *m_impl;
    if (c.tree.root != kInvalidIndex) {
        measureWidths(c.tree, *c.text, c.arena, c.tree.root);
        arrangeWidths(c.tree, c.arena, c.tree.root, 0.0f, c.viewW);
        measureHeights(c.tree, *c.text, c.arena, c.tree.root);
        arrangeHeights(c.tree, c.arena, c.tree.root, 0.0f, c.viewH);

        for (u32 i = 0; i < c.tree.count; ++i) {
            LayoutNode& n = c.tree.get(i);
            if (n.id == kNoId) continue;
            WidgetState& ws = c.states.getOrInsert(n.id);
            ws.rect = { n.rectX, n.rectY, n.rectW, n.rectH };
            ws.layer = n.layer;
            ws.interactive = n.style.interactive;
            ws.focusable = n.style.focusable;
            ws.caption = n.style.caption;
            ws.scrollX = n.style.scrollX;
            ws.scrollY = n.style.scrollY;
            ws.cursor = n.style.cursor;
            ws.contentW = n.contentW;
            ws.contentH = n.contentH;
            ws.viewW = n.rectW - n.style.border.l - n.style.border.r;
            ws.viewH = n.rectH - n.style.border.t - n.style.border.b;
            f32 maxSX = ws.contentW > ws.viewW ? ws.contentW - ws.viewW : 0.0f;
            f32 maxSY = ws.contentH > ws.viewH ? ws.contentH - ws.viewH : 0.0f;
            ws.sx = clampf(ws.sx, 0.0f, maxSX);
            ws.sy = clampf(ws.sy, 0.0f, maxSY);
            ws.lastFrame = c.frame;
        }

        Rect fullClip = { 0.0f, 0.0f, c.viewW, c.viewH };
        c.emitTree(c.tree.root, fullClip, Vec4{}, 1.0f);
    }

    if (c.activeDragId != kNoId && c.mouseDownState[0]) {
        for (const auto& dv : c.dragValues) {
            if (dv.id == c.activeDragId && dv.ptr) {
                f32 delta = dv.vertical ? (c.mouse.y - c.dragStartMouse.y) : (c.mouse.x - c.dragStartMouse.x);
                *dv.ptr = clampf(c.dragStartVal + delta, dv.minV, dv.maxV);
                c.redrawRequested = true;
            }
        }
    }

    if (c.platform) c.platform->setCursor(c.activeCursor);
    finalizeDragDrop(c);
    c.flushBuckets();

    c.drawList.width = c.viewW;
    c.drawList.height = c.viewH;
    c.drawList.dpiScale = c.dpi;
    c.drawList.time = static_cast<f32>(c.totalTime);
    c.drawList.mouse = c.mouse;
    c.drawList.clearColor = c.theme.bg;
    c.drawList.bloom = c.bloom;
    c.drawList.quads = c.outQuads.data();
    c.drawList.quadCount = static_cast<u32>(c.outQuads.size());
    c.drawList.glyphs = c.outGlyphs.data();
    c.drawList.glyphCount = static_cast<u32>(c.outGlyphs.size());
    c.drawList.tris = c.outTris.data();
    c.drawList.triCount = static_cast<u32>(c.outTris.size());
    c.drawList.cmds = c.outCmds.data();
    c.drawList.cmdCount = static_cast<u32>(c.outCmds.size());
    c.drawList.shaderCalls = c.outShaderCalls.data();
    c.drawList.shaderCallCount = static_cast<u32>(c.outShaderCalls.size());
    if (c.text) {
        c.drawList.atlasData = c.text->atlasData();
        c.drawList.atlasW = c.text->atlasWidth();
        c.drawList.atlasH = c.text->atlasHeight();
        c.drawList.atlasDirty = c.text->atlasDirty();
    }

    c.stats.nodes = c.tree.count;
    c.stats.quads = c.drawList.quadCount;
    c.stats.glyphs = c.drawList.glyphCount;
    c.stats.tris = c.drawList.triCount;
    c.stats.blurPasses = c.blurPasses;
    c.stats.fps = c.fpsSmooth;
    c.stats.frameMs = c.dt * 1000.0f;

    c.pruneStaleState();
}

const DrawList& Context::drawList() const { return m_impl->drawList; }
const Theme& Context::theme() const { return m_impl->theme; }
void Context::setTheme(const Theme& t) { m_impl->theme = t; m_impl->redrawRequested = true; }
const BloomConfig& Context::bloom() const { return m_impl->bloom; }
void Context::setBloom(const BloomConfig& cfg) { m_impl->bloom = cfg; m_impl->redrawRequested = true; }

TextureId Context::createTextureRgba(u32 width, u32 height, const u8* rgba) {
    return m_impl->renderer ? m_impl->renderer->createTextureRgba(width, height, rgba) : kNoTexture;
}
TextureId Context::loadTexture(Str path) {
    return m_impl->renderer ? m_impl->renderer->loadTexture(path) : kNoTexture;
}
TextureId Context::loadTextureFromMemory(Span<const u8> data) {
    return m_impl->renderer ? m_impl->renderer->loadTextureFromMemory(data) : kNoTexture;
}
Vec2 Context::textureSize(TextureId tex) const {
    return m_impl->renderer ? m_impl->renderer->textureSize(tex) : Vec2{};
}
void Context::destroyTexture(TextureId tex) {
    if (m_impl->renderer) m_impl->renderer->destroyTexture(tex);
}
ShaderId Context::createShader(Str hlslPixelSrc, Str entry) {
    return m_impl->renderer ? m_impl->renderer->createShader(hlslPixelSrc, entry) : kNoShader;
}
ShaderId Context::createShaderGlsl(Str glslFragSrc) {
    return m_impl->renderer ? m_impl->renderer->createShaderGlsl(glslFragSrc) : kNoShader;
}
ShaderId Context::createShaderBuiltin(u32 builtinId) {
    return m_impl->renderer ? m_impl->renderer->createShaderBuiltin(builtinId) : kNoShader;
}
void Context::destroyShader(ShaderId shader) {
    if (m_impl->renderer) m_impl->renderer->destroyShader(shader);
}
Str Context::lastShaderError() const {
    return m_impl->renderer ? m_impl->renderer->lastShaderError() : Str{};
}
bool Context::loadFont(Str path, TextFamily slot) {
    bool ok = m_impl->text ? m_impl->text->loadFont(path, slot) : false;
    if (ok) m_impl->redrawRequested = true;
    return ok;
}
bool Context::loadFontFromMemory(Span<const u8> data, TextFamily slot) {
    bool ok = m_impl->text ? m_impl->text->loadFontFromMemory(data, slot) : false;
    if (ok) m_impl->redrawRequested = true;
    return ok;
}
Vec2 Context::viewport() const { return { m_impl->viewW, m_impl->viewH }; }
f32 Context::dpiScale() const { return m_impl->dpi; }
f32 Context::deltaTime() const { return m_impl->dt; }
f64 Context::time() const { return m_impl->totalTime; }
bool Context::needsRedraw() const { return m_impl->redrawRequested || m_impl->animating; }
void Context::requestRedraw() { m_impl->redrawRequested = true; }
const FrameStats& Context::stats() const { return m_impl->stats; }

void Context::pushId(Id id) {
    Id base = m_impl->idStack.empty() ? 14695981039346656037ull : m_impl->idStack.back();
    m_impl->idStack.push_back(hashCombine(base, id));
}

void Context::pushId(Str key) { pushId(hashId(key)); }
void Context::pushId(i32 index) { pushId(hashInt(0x71A2u, static_cast<u64>(index))); }

void Context::popId() {
    if (!m_impl->idStack.empty()) m_impl->idStack.pop_back();
}

Id Context::makeId(Str key) {
    Id base = m_impl->idStack.empty() ? 14695981039346656037ull : m_impl->idStack.back();
    return hashId(key, base);
}

Id Context::autoId() {
    Id base = m_impl->idStack.empty() ? 14695981039346656037ull : m_impl->idStack.back();
    return hashInt(base, m_impl->autoCounter++);
}

bool Context::hovered(Id id) const { return m_impl->hoveredId == id; }
bool Context::pressed(Id id) const { return m_impl->pressedId == id; }
bool Context::clicked(Id id) const { return m_impl->clickedId == id; }
bool Context::focused(Id id) const { return m_impl->focusedId == id; }
void Context::setFocus(Id id) { m_impl->focusedId = id; m_impl->redrawRequested = true; }
void Context::clearFocus() { m_impl->focusedId = kNoId; m_impl->redrawRequested = true; }
Id Context::focusedId() const { return m_impl->focusedId; }
Id Context::hoveredId() const { return m_impl->hoveredId; }
Id Context::activeId() const { return m_impl->activeDragId != kNoId ? m_impl->activeDragId : m_impl->pressedId; }

Rect Context::prevRect(Id id) const {
    const WidgetState* s = m_impl->states.find(id);
    return s ? s->rect : Rect{};
}

Vec2 Context::mousePos() const { return m_impl->mouse; }
Vec2 Context::mouseDelta() const { return m_impl->mouseDelta; }
Vec2 Context::wheelDelta() const { return m_impl->wheel; }
bool Context::mouseDown(MouseBtn btn) const { return m_impl->mouseDownState[static_cast<u8>(btn)]; }
bool Context::mouseClicked(MouseBtn btn) const { return m_impl->mousePressedState[static_cast<u8>(btn)]; }
bool Context::mouseDoubleClicked() const { return m_impl->doubleClick; }

bool Context::keyPressed(Key key, u8 requiredMods) const {
    u32 idx = static_cast<u32>(key);
    if (idx >= 128) return false;
    if (!m_impl->keyPressedState[idx]) return false;
    return m_impl->mods == requiredMods;
}

bool Context::keyPressedAny(Key key) const {
    u32 idx = static_cast<u32>(key);
    return idx < 128 ? m_impl->keyPressedState[idx] : false;
}

bool Context::keyDown(Key key) const {
    u32 idx = static_cast<u32>(key);
    return idx < 128 ? m_impl->keyDownState[idx] : false;
}

u8 Context::modifiers() const { return m_impl->mods; }
Span<const u32> Context::textInputs() const {
    return { m_impl->textChars.data(), static_cast<u32>(m_impl->textChars.size()) };
}

ScrollState Context::scrollState(Id id) const {
    const WidgetState* s = m_impl->states.find(id);
    if (!s) return {};
    return { s->sx, s->sy, s->contentW, s->contentH, s->viewW, s->viewH };
}

void Context::setScrollY(Id id, f32 y) {
    WidgetState& s = m_impl->states.getOrInsert(id);
    f32 maxY = s.contentH > s.viewH ? s.contentH - s.viewH : 0.0f;
    s.sy = clampf(y, 0.0f, maxY);
    s.velY = 0.0f;
    m_impl->redrawRequested = true;
}

void Context::setScrollX(Id id, f32 x) {
    WidgetState& s = m_impl->states.getOrInsert(id);
    f32 maxX = s.contentW > s.viewW ? s.contentW - s.viewW : 0.0f;
    s.sx = clampf(x, 0.0f, maxX);
    s.velX = 0.0f;
    m_impl->redrawRequested = true;
}

void Context::setCursor(Cursor c) { m_impl->activeCursor = c; }
void Context::setPlatform(Platform* p) { m_impl->platform = p; }

bool Context::hasClipboardText() const {
    return m_impl->platform ? m_impl->platform->hasClipboardText() : false;
}

Str Context::clipboard() const {
    if (!m_impl->platform) return {};
    return m_impl->platform->clipboard();
}

void Context::setClipboard(Str text) {
    if (m_impl->platform) m_impl->platform->setClipboard(text);
}

Span<const Str> Context::droppedFiles() const {
    return m_impl->platform ? m_impl->platform->droppedFiles() : Span<const Str>{};
}

void Context::clearDroppedFiles() {
    if (m_impl->platform) m_impl->platform->clearDroppedFiles();
}

Str Context::imeText() const {
    return m_impl->platform ? m_impl->platform->imeText() : Str{};
}

u32 Context::imeCursor() const {
    return m_impl->platform ? m_impl->platform->imeCursor() : 0;
}

void Context::setImeRect(Rect r) {
    if (m_impl->platform) m_impl->platform->setImeRect(r);
}

Str Context::openFileDialog(Str title, Str filter) {
    return m_impl->platform ? m_impl->platform->openFileDialog(title, filter) : Str{};
}

Str Context::saveFileDialog(Str title, Str defaultName, Str filter) {
    return m_impl->platform ? m_impl->platform->saveFileDialog(title, defaultName, filter) : Str{};
}

Str Context::pickFolderDialog(Str title) {
    return m_impl->platform ? m_impl->platform->pickFolderDialog(title) : Str{};
}

bool Context::openUrl(Str url) {
    return m_impl->platform ? m_impl->platform->openUrl(url) : false;
}

bool Context::revealPath(Str path) {
    return m_impl->platform ? m_impl->platform->revealPath(path) : false;
}

void Context::setWindowTitle(Str title) {
    if (m_impl->platform) m_impl->platform->setTitle(title);
}

void Context::setAlwaysOnTop(bool top) {
    if (m_impl->platform) m_impl->platform->setAlwaysOnTop(top);
}

void Context::setClickThrough(bool enabled) {
    if (m_impl->platform) m_impl->platform->setClickThrough(enabled);
}

void Context::setWindowOpacity(f32 opacity) {
    if (m_impl->platform) m_impl->platform->setWindowOpacity(opacity);
}

void Context::setWindowPos(i32 x, i32 y) {
    if (m_impl->platform) m_impl->platform->setWindowPos(x, y);
}

Vec2 Context::windowPos() const {
    return m_impl->platform ? m_impl->platform->windowPos() : Vec2{};
}

Vec2 Context::screenSize() const {
    return m_impl->platform ? m_impl->platform->screenSize() : viewport();
}

Rect Context::workArea() const {
    return m_impl->platform ? m_impl->platform->workArea() : Rect{ 0.0f, 0.0f, m_impl->viewW, m_impl->viewH };
}

void Context::minimizeWindow() {
    if (m_impl->platform) m_impl->platform->minimize();
}

void Context::toggleMaximizeWindow() {
    if (m_impl->platform) m_impl->platform->toggleMaximize();
}

bool Context::isWindowMaximized() const {
    return m_impl->platform ? m_impl->platform->isMaximized() : false;
}

bool Context::isWindowMinimized() const {
    return m_impl->platform ? m_impl->platform->isMinimized() : false;
}

bool Context::isWindowFocused() const {
    return m_impl->platform ? m_impl->platform->isFocused() : true;
}

void Context::focusWindow() {
    if (m_impl->platform) m_impl->platform->focusWindow();
}

void Context::setMinWindowSize(i32 w, i32 h) {
    if (m_impl->platform) m_impl->platform->setMinSize(w, h);
}

void Context::requestClose() {
    if (m_impl->platform) m_impl->platform->requestClose();
}

TextEngine& Context::textEngine() { return *m_impl->text; }

Response Context::queryResponse(Id id) const {
    ContextImpl& c = *m_impl;
    Response r{};
    r.id = id;
    if (const WidgetState* s = c.states.find(id)) r.rect = s->rect;
    r.hovered = (c.hoveredId == id);
    r.pressed = (c.pressedId == id);
    r.clicked = (c.clickedId == id);
    r.doubleClicked = (c.doubleClickedId == id);
    r.rightClicked = (c.rightClickedId == id);
    r.focused = (c.focusedId == id);
    r.dragged = (c.activeDragId == id && c.mouseDownState[0]);
    r.dragDelta = r.dragged ? c.mouseDelta : Vec2{};
    c.lastResp = r;
    return r;
}

void Context::registerDragValue(Id id, f32* value, f32 minV, f32 maxV, bool vertical) {
    ContextImpl& c = *m_impl;
    if (c.pressedId == id && c.mousePressedState[0]) {
        c.activeDragId = id;
        c.dragStartMouse = c.mouse;
        c.dragStartVal = value ? *value : 0.0f;
    }
    DragValue dv{};
    dv.id = id;
    dv.ptr = value;
    dv.minV = minV;
    dv.maxV = maxV;
    dv.vertical = vertical;
    dv.startVal = c.dragStartVal;
    c.dragValues.push_back(dv);
}

}

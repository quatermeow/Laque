#include "capi/internal.h"
#include "platform/null/platform.h"
#include "render/null/renderer.h"
#include "render/registry.h"
#include <cstring>

struct LqHeadless {
    laque::Platform* plat = nullptr;
    laque::Renderer* ren = nullptr;
    laque::TextEngine* txt = nullptr;
    laque::Context* ctx = nullptr;
};

namespace laque::capi {

Style toStyle(const LqStyle* s) {
    Style out{};
    if (!s) return out;
    out.dir = static_cast<Dir>(s->dir <= 3 ? s->dir : 0);
    out.layout = s->layout ? LayoutMode::Grid : LayoutMode::Flex;
    out.wrap = static_cast<WrapMode>(s->wrap <= 2 ? s->wrap : 0);
    out.justify = static_cast<Justify>(s->justify <= 5 ? s->justify : 0);
    out.align = static_cast<Align>(s->align <= 4 ? s->align : 0);
    out.selfAlign = static_cast<AlignSelf>(s->alignSelf <= 5 ? s->alignSelf : 0);
    out.pos = static_cast<Position>(s->pos <= 2 ? s->pos : 0);
    out.blend = static_cast<BlendMode>(s->blendMode <= 4 ? s->blendMode : 0);
    out.cursor = static_cast<Cursor>(s->cursor <= 6 ? s->cursor : 0);
    out.layer = s->layer;
    out.gridCols = s->gridCols;
    out.gridRows = s->gridRows;
    out.colSpan = s->colSpan > 0 ? s->colSpan : 1;
    out.rowSpan = s->rowSpan > 0 ? s->rowSpan : 1;
    if (s->growW) out.w = Size::grow(1.0f);
    else if (s->w > 0.0f) out.w = Size::px(s->w);
    if (s->growH) out.h = Size::grow(1.0f);
    else if (s->h > 0.0f) out.h = Size::px(s->h);
    out.minW = s->minW; out.minH = s->minH;
    out.maxW = s->maxW; out.maxH = s->maxH;
    out.growVal = s->flexGrow;
    out.shrink = s->flexShrink;
    out.pad = { s->padT, s->padR, s->padB, s->padL };
    out.margin = { s->marginT, s->marginR, s->marginB, s->marginL, false, false, false, false };
    out.gap = s->gap; out.rGap = s->rowGap; out.cGap = s->colGap;
    out.x = s->left; out.y = s->top; out.right = s->right; out.bottom = s->bottom;
    out.hasLeft = s->hasLeft != 0; out.hasTop = s->hasTop != 0;
    out.hasRight = s->hasRight != 0; out.hasBottom = s->hasBottom != 0;
    out.stickyTop = s->stickyTop; out.stickyBottom = s->stickyBottom;
    out.stickyLeft = s->stickyLeft; out.stickyRight = s->stickyRight;
    out.hasStickyTop = s->hasStickyTop != 0; out.hasStickyBottom = s->hasStickyBottom != 0;
    out.hasStickyLeft = s->hasStickyLeft != 0; out.hasStickyRight = s->hasStickyRight != 0;
    out.radius = Radius::all(s->radius);
    out.cornerSmooth = s->cornerSmooth;
    if (s->borderW > 0.0f) out.border = Border::all(s->borderW, toCol(s->borderColor));
    out.bg = toCol(s->bg);
    if (s->gradKind != 0) {
        out.grad = { static_cast<GradKind>(s->gradKind <= 2 ? s->gradKind : 0), toCol(s->gradFrom), toCol(s->gradTo), s->gradAngleDeg };
    }
    if (s->outlineW > 0.0f) {
        out.outlineWidth = s->outlineW;
        out.outlineOffset = s->outlineOffset;
        out.outlineColor = toCol(s->outlineColor);
    }
    out.shadow = toShadow(s->shadow);
    out.insetShadow = toShadow(s->insetShadow);
    out.blur = s->blur;
    out.opacity = s->opacity;
    out.clip = s->clip != 0;
    out.scrollX = s->scrollX != 0;
    out.scrollY = s->scrollY != 0;
    out.interactive = s->interactive != 0;
    out.focusable = s->focusable != 0;
    out.display = s->displayNone ? Display::None : Display::Auto;
    out.visibility = s->visibilityHidden ? Visibility::Hidden : Visibility::Visible;
    out.pointer = s->pointerEventsNone ? PointerEvents::None : PointerEvents::Auto;
    return out;
}

TextStyle toTextStyle(const LqTextStyle* s) {
    TextStyle out{};
    if (!s) return out;
    if (s->size > 0.0f) out.size = s->size;
    out.family = s->family ? TextFamily::Mono : TextFamily::Sans;
    out.weight = static_cast<Weight>(s->weight <= 3 ? s->weight : 0);
    out.align = static_cast<TextAlign>(s->align <= 2 ? s->align : 0);
    out.wrap = s->wrap != 0;
    out.ellipsis = s->ellipsis != 0;
    out.color = toCol(s->color);
    return out;
}

}

using namespace laque::capi;

extern "C" {

uint32_t lqAbiVersion(void) { return LAQUE_C_ABI_VERSION; }

LqAppConfig lqDefaultAppConfig(void) {
    LqAppConfig c{};
    c.structSize = sizeof(LqAppConfig);
    c.title = "Laque"; c.width = 1280; c.height = 800; c.minWidth = 760; c.minHeight = 480;
    c.frameless = 1; c.vsync = 1; c.darkTitlebar = 1; c.resizable = 1;
    return c;
}

LqStyle lqDefaultStyle(void) {
    LqStyle s{};
    s.structSize = sizeof(LqStyle);
    s.colSpan = 1; s.rowSpan = 1; s.flexShrink = 1.0f;
    s.rowGap = -1.0f; s.colGap = -1.0f; s.opacity = 1.0f;
    s.gradAngleDeg = 90.0f;
    return s;
}

LqTextStyle lqDefaultTextStyle(void) {
    LqTextStyle t{};
    t.structSize = sizeof(LqTextStyle);
    t.size = 13.0f;
    return t;
}

LqColor lqColorHex(uint32_t rgb, float alpha) {
    laque::Color c = laque::Color::hex(rgb, alpha);
    return { c.r, c.g, c.b, c.a };
}

LqStr lqStrFromCStr(const char* s) {
    if (!s) return { "", 0 };
    return { s, std::strlen(s) };
}

LqApp* lqAppCreate(void) { return reinterpret_cast<LqApp*>(new laque::App()); }
void lqAppDestroy(LqApp* app) { delete reinterpret_cast<laque::App*>(app); }

int32_t lqAppInit(LqApp* app, const LqAppConfig* config) {
    if (!app) return 0;
    laque::AppConfig cfg{};
    if (config && (config->structSize == 0 || config->structSize >= offsetof(LqAppConfig, backend) + 1)) {
        if (config->title) cfg.title = config->title;
        if (config->width > 0) cfg.width = config->width;
        if (config->height > 0) cfg.height = config->height;
        if (config->minWidth > 0) cfg.minWidth = config->minWidth;
        if (config->minHeight > 0) cfg.minHeight = config->minHeight;
        cfg.frameless = config->frameless != 0;
        cfg.vsync = config->vsync != 0;
        cfg.darkTitlebar = config->darkTitlebar != 0;
        cfg.resizable = config->resizable != 0;
        cfg.overlay = config->overlay != 0;
        cfg.alwaysOnTop = config->alwaysOnTop != 0;
        cfg.clickThrough = config->clickThrough != 0;
        cfg.startMaximized = config->startMaximized != 0;
        cfg.backend = static_cast<laque::Backend>(config->backend <= 9 ? config->backend : 0);
    }
    return reinterpret_cast<laque::App*>(app)->init(cfg) ? 1 : 0;
}

void lqAppRun(LqApp* app, LqFrameFn build, void* user) {
    if (!app || !build) return;
    reinterpret_cast<laque::App*>(app)->run([build, user](laque::Context& ui) {
        build(reinterpret_cast<LqContext*>(&ui), user);
    });
}

void lqAppRenderFrame(LqApp* app, LqFrameFn build, void* user) {
    if (!app || !build) return;
    reinterpret_cast<laque::App*>(app)->renderFrame([build, user](laque::Context& ui) {
        build(reinterpret_cast<LqContext*>(&ui), user);
    });
}

LqContext* lqAppContext(LqApp* app) {
    return app ? reinterpret_cast<LqContext*>(&reinterpret_cast<laque::App*>(app)->context()) : nullptr;
}

uint8_t lqAppActiveBackend(const LqApp* app) {
    return app ? static_cast<uint8_t>(reinterpret_cast<const laque::App*>(app)->activeBackend()) : 0;
}

void lqAppRequestClose(LqApp* app) {
    if (app) reinterpret_cast<laque::App*>(app)->platform().requestClose();
}

int32_t lqAppSaveSnapshot(LqApp* app, const char* path) {
    if (!app || !path) return 0;
    return reinterpret_cast<laque::App*>(app)->saveSnapshot(cstr(path)) ? 1 : 0;
}

LqHeadless* lqHeadlessCreate(float width, float height, float dpiScale) {
    auto* h = new LqHeadless();
    h->plat = laque::createNullPlatform();
    h->ren = laque::createNullRenderer();
    h->txt = laque::createNullTextEngine();
    laque::WindowDesc wd{};
    wd.width = static_cast<laque::i32>(width > 1.0f ? width : 1280.0f);
    wd.height = static_cast<laque::i32>(height > 1.0f ? height : 800.0f);
    h->plat->create(wd);
    h->txt->init(dpiScale > 0.25f ? dpiScale : 1.0f);
    h->ren->init(nullptr, static_cast<laque::u32>(wd.width), static_cast<laque::u32>(wd.height), false);
    h->ctx = new laque::Context(*h->plat, *h->ren, *h->txt);
    return h;
}

void lqHeadlessDestroy(LqHeadless* h) {
    if (!h) return;
    delete h->ctx;
    if (h->ren) { h->ren->shutdown(); delete h->ren; }
    if (h->txt) { h->txt->shutdown(); delete h->txt; }
    if (h->plat) { h->plat->destroy(); delete h->plat; }
    delete h;
}

LqContext* lqHeadlessContext(LqHeadless* h) {
    return h ? reinterpret_cast<LqContext*>(h->ctx) : nullptr;
}

void lqHeadlessSetSize(LqHeadless* h, float width, float height, float dpiScale) {
    if (!h || !h->ren || !h->txt) return;
    h->ren->resize(static_cast<laque::u32>(width > 1.0f ? width : 1.0f), static_cast<laque::u32>(height > 1.0f ? height : 1.0f));
    h->txt->setDpi(dpiScale > 0.25f ? dpiScale : 1.0f);
}

void lqBeginFrame(LqContext* ui, float width, float height, float dpiScale, float dt) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->beginFrame(width, height, dpiScale, dt);
}

void lqEndFrame(LqContext* ui) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->endFrame();
}

void lqPushEvent(LqContext* ui, const LqEvent* ev) {
    if (!ui || !ev) return;
    laque::Event e{};
    e.kind = static_cast<laque::EventKind>(ev->kind);
    e.x = ev->x; e.y = ev->y; e.dx = ev->dx; e.dy = ev->dy;
    e.button = static_cast<laque::MouseBtn>(ev->button <= 2 ? ev->button : 0);
    e.key = static_cast<laque::Key>(ev->key);
    e.mods = ev->mods;
    e.codepoint = ev->codepoint;
    e.repeat = ev->repeat != 0;
    e.pointerId = ev->pointerId;
    e.pressure = ev->pressure;
    reinterpret_cast<laque::Context*>(ui)->pushEvent(e);
}

const char* lqPlatformName(void) { return laque::platformName(laque::currentPlatform()).data(); }
const char* lqBackendName(uint8_t backend) { return laque::backendName(static_cast<laque::Backend>(backend <= 9 ? backend : 0)).data(); }
int32_t lqIsBackendSupported(uint8_t backend) { return laque::isBackendSupported(static_cast<laque::Backend>(backend <= 9 ? backend : 0)) ? 1 : 0; }
int32_t lqNeedsRedraw(const LqContext* ui) { return ui && reinterpret_cast<const laque::Context*>(ui)->needsRedraw() ? 1 : 0; }
void lqViewport(const LqContext* ui, float* outW, float* outH) {
    if (!ui) return;
    laque::Vec2 v = reinterpret_cast<const laque::Context*>(ui)->viewport();
    if (outW) *outW = v.x;
    if (outH) *outH = v.y;
}
float lqDpiScale(const LqContext* ui) { return ui ? reinterpret_cast<const laque::Context*>(ui)->dpiScale() : 1.0f; }
double lqTimeSeconds(const LqContext* ui) { return ui ? reinterpret_cast<const laque::Context*>(ui)->time() : 0.0; }

LqFrameStats lqGetFrameStats(const LqContext* ui) {
    if (!ui) return {};
    const auto& s = reinterpret_cast<const laque::Context*>(ui)->stats();
    return { s.frameMs, s.fps, s.nodes, s.quads, s.glyphs, s.tris, s.blurPasses, s.drawCmds, s.dupIds };
}

void lqSetThemePreset(LqContext* ui, int32_t preset) {
    if (!ui) return;
    auto& c = *reinterpret_cast<laque::Context*>(ui);
    if (preset == 1) c.setTheme(laque::midnightIndigo());
    else if (preset == 2) c.setTheme(laque::paperLight());
    else if (preset == 3) c.setTheme(laque::slateGray());
    else c.setTheme(laque::obsidianDark());
}

void lqSetWindowTitle(LqContext* ui, const char* title) {
    if (ui && title) reinterpret_cast<laque::Context*>(ui)->setWindowTitle(cstr(title));
}
LqStr lqGetClipboard(const LqContext* ui) {
    if (!ui) return { "", 0 };
    laque::Str s = reinterpret_cast<const laque::Context*>(ui)->clipboard();
    return { s.data(), s.size() };
}
void lqSetClipboard(LqContext* ui, const char* text) {
    if (ui && text) reinterpret_cast<laque::Context*>(ui)->setClipboard(cstr(text));
}
int32_t lqIsTouchActive(const LqContext* ui) { return ui && reinterpret_cast<const laque::Context*>(ui)->isTouchActive() ? 1 : 0; }
float lqPinchDelta(const LqContext* ui) { return ui ? reinterpret_cast<const laque::Context*>(ui)->pinchDelta() : 0.0f; }
LqPad lqSafeAreaInsets(const LqContext* ui) {
    if (!ui) return {};
    laque::Pad p = reinterpret_cast<const laque::Context*>(ui)->safeAreaInsets();
    return { p.t, p.r, p.b, p.l };
}

void lqSetA11yEnabled(LqContext* ui, int32_t enabled) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->setA11yEnabled(enabled != 0);
}
size_t lqDumpA11yJson(const LqContext* ui, char* outBuf, size_t outCap) {
    if (!ui) return 0;
    std::string json;
    reinterpret_cast<const laque::Context*>(ui)->dumpA11yJson(json);
    if (outBuf && outCap > 0) {
        size_t n = json.size() < outCap - 1 ? json.size() : outCap - 1;
        std::memcpy(outBuf, json.data(), n);
        outBuf[n] = '\0';
    }
    return json.size();
}
size_t lqAuditUiJson(const LqContext* ui, char* outBuf, size_t outCap) {
    if (!ui) return 0;
    std::string json;
    reinterpret_cast<const laque::Context*>(ui)->auditUiJson(json);
    if (outBuf && outCap > 0) {
        size_t n = json.size() < outCap - 1 ? json.size() : outCap - 1;
        std::memcpy(outBuf, json.data(), n);
        outBuf[n] = '\0';
    }
    return json.size();
}
uint64_t lqFindA11yIdByName(const LqContext* ui, const char* name, uint8_t role) {
    if (!ui || !name) return 0;
    laque::A11yNode n{};
    auto r = static_cast<laque::A11yRole>(role <= 17 ? role : 0);
    return reinterpret_cast<const laque::Context*>(ui)->findA11yByName(cstr(name), n, r) ? n.id : 0;
}
void lqInjectClick(LqContext* ui, uint64_t id) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->injectClick(id);
}
int32_t lqInjectClickByName(LqContext* ui, const char* name, uint8_t role) {
    if (!ui || !name) return 0;
    auto r = static_cast<laque::A11yRole>(role <= 17 ? role : 0);
    return reinterpret_cast<laque::Context*>(ui)->injectClickByName(cstr(name), r) ? 1 : 0;
}
void lqInjectHover(LqContext* ui, uint64_t id) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->injectHover(id);
}
void lqInjectMove(LqContext* ui, float x, float y) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->injectMove(x, y);
}
void lqInjectScroll(LqContext* ui, float x, float y, float dy, float dx) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->injectScroll(x, y, dy, dx);
}
void lqInjectDrag(LqContext* ui, float x0, float y0, float x1, float y1, int32_t steps) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->injectDrag(x0, y0, x1, y1, steps);
}
void lqInjectKey(LqContext* ui, uint16_t key, uint8_t mods) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->injectKey(static_cast<laque::Key>(key), mods);
}
void lqInjectText(LqContext* ui, const char* utf8) {
    if (ui && utf8) reinterpret_cast<laque::Context*>(ui)->injectText(cstr(utf8));
}
void lqSetStrictIds(LqContext* ui, int32_t enabled) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->setStrictIds(enabled != 0);
}

void lqPushId(LqContext* ui, const char* key) { if (ui && key) reinterpret_cast<laque::Context*>(ui)->pushId(cstr(key)); }
void lqPushIdInt(LqContext* ui, int32_t index) { if (ui) reinterpret_cast<laque::Context*>(ui)->pushId(index); }
void lqPopId(LqContext* ui) { if (ui) reinterpret_cast<laque::Context*>(ui)->popId(); }
uint64_t lqMakeId(LqContext* ui, const char* key) { return (ui && key) ? reinterpret_cast<laque::Context*>(ui)->makeId(cstr(key)) : 0; }
LqResponse lqLastResponse(const LqContext* ui) { return ui ? fromResp(reinterpret_cast<const laque::Context*>(ui)->lastResponse()) : LqResponse{}; }
void lqSetFocus(LqContext* ui, uint64_t id) { if (ui) reinterpret_cast<laque::Context*>(ui)->setFocus(id); }
void lqClearFocus(LqContext* ui) { if (ui) reinterpret_cast<laque::Context*>(ui)->clearFocus(); }
float lqScrollY(const LqContext* ui, uint64_t id) { return ui ? reinterpret_cast<const laque::Context*>(ui)->scrollState(id).y : 0.0f; }
void lqSetScrollY(LqContext* ui, uint64_t id, float y) { if (ui) reinterpret_cast<laque::Context*>(ui)->setScrollY(id, y); }

}

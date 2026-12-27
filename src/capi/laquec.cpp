#include <laquec.h>
#include <laque.h>

namespace {

laque::Color toCol(LqColor c) { return { c.r, c.g, c.b, c.a }; }
LqRect fromRect(laque::Rect r) { return { r.x, r.y, r.w, r.h }; }

laque::Style toStyle(const LqStyle* s) {
    laque::Style out{};
    if (!s) return out;
    out.dir = static_cast<laque::Dir>(s->dir <= 3 ? s->dir : 0);
    out.layout = s->layout ? laque::LayoutMode::Grid : laque::LayoutMode::Flex;
    out.wrap = static_cast<laque::WrapMode>(s->wrap <= 2 ? s->wrap : 0);
    out.justify = static_cast<laque::Justify>(s->justify <= 5 ? s->justify : 0);
    out.align = static_cast<laque::Align>(s->align <= 4 ? s->align : 0);
    out.gridCols = s->gridCols;
    out.gridRows = s->gridRows;
    out.colSpan = s->colSpan > 0 ? s->colSpan : 1;
    out.rowSpan = s->rowSpan > 0 ? s->rowSpan : 1;
    if (s->growW) out.w = laque::Size::grow(1.0f);
    else if (s->w > 0.0f) out.w = laque::Size::px(s->w);
    if (s->growH) out.h = laque::Size::grow(1.0f);
    else if (s->h > 0.0f) out.h = laque::Size::px(s->h);
    out.pad = { s->padT, s->padR, s->padB, s->padL };
    out.gap = s->gap;
    out.rGap = s->rowGap;
    out.cGap = s->colGap;
    out.radius = laque::Radius::all(s->radius);
    out.cornerSmooth = s->cornerSmooth;
    if (s->borderW > 0.0f) out.border = laque::Border::all(s->borderW, toCol(s->borderColor));
    out.bg = toCol(s->bg);
    out.blur = s->blur;
    out.opacity = s->opacity;
    out.clip = s->clip != 0;
    out.interactive = s->interactive != 0;
    return out;
}

laque::TextStyle toTextStyle(const LqTextStyle* s) {
    laque::TextStyle out{};
    if (!s) return out;
    if (s->size > 0.0f) out.size = s->size;
    out.family = s->family ? laque::TextFamily::Mono : laque::TextFamily::Sans;
    out.weight = static_cast<laque::Weight>(s->weight <= 3 ? s->weight : 0);
    out.align = static_cast<laque::TextAlign>(s->align <= 2 ? s->align : 0);
    out.wrap = s->wrap != 0;
    out.ellipsis = s->ellipsis != 0;
    out.color = toCol(s->color);
    return out;
}

LqResponse fromResp(const laque::Response& r) {
    return { r.id, fromRect(r.rect), r.hovered ? 1 : 0, r.pressed ? 1 : 0, r.clicked ? 1 : 0, r.focused ? 1 : 0, r.changed ? 1 : 0 };
}

laque::Str cstr(const char* s) { return laque::strFromCStr(s); }

}

extern "C" {

LqAppConfig lqDefaultAppConfig(void) {
    LqAppConfig c{};
    c.title = "Laque"; c.width = 1280; c.height = 800; c.minWidth = 760; c.minHeight = 480;
    c.frameless = 1; c.vsync = 1; c.darkTitlebar = 1; c.resizable = 1;
    return c;
}

LqStyle lqDefaultStyle(void) {
    LqStyle s{};
    s.colSpan = 1; s.rowSpan = 1; s.rowGap = -1.0f; s.colGap = -1.0f; s.opacity = 1.0f;
    return s;
}

LqTextStyle lqDefaultTextStyle(void) {
    LqTextStyle t{};
    t.size = 13.0f; t.color = { 0.0f, 0.0f, 0.0f, 0.0f };
    return t;
}

LqColor lqColorHex(uint32_t rgb, float alpha) {
    laque::Color c = laque::Color::hex(rgb, alpha);
    return { c.r, c.g, c.b, c.a };
}

LqApp* lqAppCreate(void) { return reinterpret_cast<LqApp*>(new laque::App()); }
void lqAppDestroy(LqApp* app) { delete reinterpret_cast<laque::App*>(app); }

int32_t lqAppInit(LqApp* app, const LqAppConfig* config) {
    if (!app) return 0;
    laque::AppConfig cfg{};
    if (config) {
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
        cfg.backend = static_cast<laque::Backend>(config->backend <= 6 ? config->backend : 0);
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

const char* lqPlatformName(void) {
    laque::Str s = laque::platformName(laque::currentPlatform());
    return s.data();
}

const char* lqBackendName(uint8_t backend) {
    laque::Str s = laque::backendName(static_cast<laque::Backend>(backend <= 6 ? backend : 0));
    return s.data();
}

int32_t lqNeedsRedraw(const LqContext* ui) {
    return ui && reinterpret_cast<const laque::Context*>(ui)->needsRedraw() ? 1 : 0;
}

void lqViewport(const LqContext* ui, float* outW, float* outH) {
    if (!ui) return;
    laque::Vec2 v = reinterpret_cast<const laque::Context*>(ui)->viewport();
    if (outW) *outW = v.x;
    if (outH) *outH = v.y;
}

void lqSetThemePreset(LqContext* ui, int32_t preset) {
    if (!ui) return;
    auto& c = *reinterpret_cast<laque::Context*>(ui);
    if (preset == 1) c.setTheme(laque::midnightIndigo());
    else if (preset == 2) c.setTheme(laque::paperLight());
    else if (preset == 3) c.setTheme(laque::slateGray());
    else c.setTheme(laque::obsidianDark());
}

void lqBeginBox(LqContext* ui, const char* key, const LqStyle* style) {
    if (!ui) return;
    auto& c = *reinterpret_cast<laque::Context*>(ui);
    c.beginNode(key && key[0] ? c.makeId(cstr(key)) : laque::kNoId, toStyle(style));
}
void lqBeginRow(LqContext* ui, const char* key, const LqStyle* style) {
    if (!ui) return;
    laque::Style s = toStyle(style); s.dir = laque::Dir::Row;
    auto& c = *reinterpret_cast<laque::Context*>(ui);
    c.beginNode(key && key[0] ? c.makeId(cstr(key)) : laque::kNoId, s);
}
void lqBeginCol(LqContext* ui, const char* key, const LqStyle* style) {
    if (!ui) return;
    laque::Style s = toStyle(style); s.dir = laque::Dir::Col;
    auto& c = *reinterpret_cast<laque::Context*>(ui);
    c.beginNode(key && key[0] ? c.makeId(cstr(key)) : laque::kNoId, s);
}
void lqBeginGrid(LqContext* ui, const char* key, const LqStyle* style) {
    if (!ui) return;
    laque::Style s = toStyle(style); s.layout = laque::LayoutMode::Grid;
    auto& c = *reinterpret_cast<laque::Context*>(ui);
    c.beginNode(key && key[0] ? c.makeId(cstr(key)) : laque::kNoId, s);
}
void lqBeginScroll(LqContext* ui, const char* key, const LqStyle* style) {
    if (!ui) return;
    laque::Style s = toStyle(style); s.scrollY = true; s.clip = true;
    auto& c = *reinterpret_cast<laque::Context*>(ui);
    c.beginNode(key && key[0] ? c.makeId(cstr(key)) : laque::kNoId, s);
}
void lqEnd(LqContext* ui) { if (ui) reinterpret_cast<laque::Context*>(ui)->endNode(); }
void lqSpacer(LqContext* ui, float weight) { if (ui) reinterpret_cast<laque::Context*>(ui)->spacer(weight); }
void lqDivider(LqContext* ui, int32_t vertical, float thickness) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->divider(vertical != 0, thickness);
}

void lqText(LqContext* ui, const char* text, const LqTextStyle* style) {
    if (ui && text) reinterpret_cast<laque::Context*>(ui)->text(cstr(text), toTextStyle(style));
}
LqResponse lqButton(LqContext* ui, const char* label, int32_t variant) {
    if (!ui || !label) return {};
    laque::ButtonStyle bs{};
    bs.variant = static_cast<laque::BtnVariant>(variant >= 0 && variant <= 4 ? variant : 0);
    return fromResp(laque::button(*reinterpret_cast<laque::Context*>(ui), cstr(label), bs));
}
int32_t lqToggle(LqContext* ui, const char* label, int32_t* value) {
    if (!ui || !label || !value) return 0;
    bool b = *value != 0;
    bool ch = laque::toggle(*reinterpret_cast<laque::Context*>(ui), cstr(label), b);
    *value = b ? 1 : 0;
    return ch ? 1 : 0;
}
int32_t lqCheckbox(LqContext* ui, const char* label, int32_t* value) {
    if (!ui || !label || !value) return 0;
    bool b = *value != 0;
    bool ch = laque::checkbox(*reinterpret_cast<laque::Context*>(ui), cstr(label), b);
    *value = b ? 1 : 0;
    return ch ? 1 : 0;
}
int32_t lqSlider(LqContext* ui, const char* key, float* value, float minV, float maxV, float width) {
    if (!ui || !key || !value) return 0;
    return laque::slider(*reinterpret_cast<laque::Context*>(ui), cstr(key), *value, minV, maxV, width) ? 1 : 0;
}
void lqProgressBar(LqContext* ui, float value01, float height, LqColor color) {
    if (ui) laque::progressBar(*reinterpret_cast<laque::Context*>(ui), value01, height, toCol(color));
}

void lqEmitRect(LqContext* ui, LqRect rect, LqColor bg, float radius, float cornerSmooth, uint8_t layer) {
    if (!ui) return;
    auto& c = *reinterpret_cast<laque::Context*>(ui);
    laque::QuadInst q{};
    q.x = rect.x; q.y = rect.y; q.w = rect.w; q.h = rect.h;
    q.radTL = radius; q.radTR = radius; q.radBR = radius; q.radBL = radius;
    q.cornerSmooth = cornerSmooth;
    q.bg0 = toCol(bg).pack(); q.bg1 = q.bg0;
    q.opacity = c.currentOpacity();
    q.kind = laque::QuadSolid;
    c.emitQuad(q, layer);
}
void lqEmitLine(LqContext* ui, float x0, float y0, float x1, float y1, float width, LqColor color, uint8_t layer) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->emitLine({ x0, y0 }, { x1, y1 }, width, toCol(color), {}, {}, layer);
}
void lqEmitCircle(LqContext* ui, float cx, float cy, float radius, LqColor color, uint8_t layer) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->emitCircle({ cx, cy }, radius, toCol(color), 24, {}, {}, layer);
}

}

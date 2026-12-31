#include "capi/internal.h"

using namespace laque::capi;

extern "C" {

uint32_t lqLoadTexture(LqContext* ui, const char* path) {
    return (ui && path) ? reinterpret_cast<laque::Context*>(ui)->loadTexture(cstr(path)) : 0u;
}
uint32_t lqCreateTextureRgba(LqContext* ui, uint32_t w, uint32_t h, const uint8_t* rgba) {
    return (ui && rgba) ? reinterpret_cast<laque::Context*>(ui)->createTextureRgba(w, h, rgba) : 0u;
}
void lqDestroyTexture(LqContext* ui, uint32_t tex) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->destroyTexture(tex);
}
int32_t lqLoadFont(LqContext* ui, const char* path, uint8_t family) {
    if (!ui || !path) return 0;
    return reinterpret_cast<laque::Context*>(ui)->loadFont(cstr(path), family ? laque::TextFamily::Mono : laque::TextFamily::Sans) ? 1 : 0;
}
int32_t lqLoadFontStyled(LqContext* ui, const char* path, uint8_t family, uint8_t weight, int32_t italic) {
    if (!ui || !path) return 0;
    auto wt = weight <= 3 ? static_cast<laque::Weight>(weight) : laque::Weight::Regular;
    return reinterpret_cast<laque::Context*>(ui)->loadFontStyled(cstr(path), family ? laque::TextFamily::Mono : laque::TextFamily::Sans, wt, italic != 0) ? 1 : 0;
}
int32_t lqLoadFontMemory(LqContext* ui, const uint8_t* data, uint32_t size, uint8_t family) {
    if (!ui || !data || size == 0) return 0;
    return reinterpret_cast<laque::Context*>(ui)->loadFontFromMemory({ data, size }, family ? laque::TextFamily::Mono : laque::TextFamily::Sans) ? 1 : 0;
}
int32_t lqLoadFontFamily(LqContext* ui, const char* familyName, uint8_t family) {
    if (!ui || !familyName) return 0;
    return reinterpret_cast<laque::Context*>(ui)->loadFontFamily(cstr(familyName), family ? laque::TextFamily::Mono : laque::TextFamily::Sans) ? 1 : 0;
}
int32_t lqAddFallbackFont(LqContext* ui, const char* path) {
    if (!ui || !path) return 0;
    return reinterpret_cast<laque::Context*>(ui)->addFallbackFont(cstr(path)) ? 1 : 0;
}
void lqClearCustomFonts(LqContext* ui, uint8_t family) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->clearCustomFonts(family ? laque::TextFamily::Mono : laque::TextFamily::Sans);
}
void lqSetFontRenderMode(LqContext* ui, uint8_t mode) {
    if (ui && mode <= 2) reinterpret_cast<laque::Context*>(ui)->setFontRenderMode(static_cast<laque::FontRenderMode>(mode));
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
void lqEmitGradientRect(LqContext* ui, LqRect rect, uint8_t gradKind, float angleDeg, LqColor from, LqColor to, float radius, uint8_t layer) {
    if (!ui) return;
    laque::Gradient g{ static_cast<laque::GradKind>(gradKind <= 2 ? gradKind : 1), toCol(from), toCol(to), angleDeg };
    reinterpret_cast<laque::Context*>(ui)->emitGradientRect(toRect(rect), g, laque::Radius::all(radius), {}, layer);
}
void lqEmitBorderRect(LqContext* ui, LqRect rect, float borderW, LqColor borderColor, float radius, uint8_t layer) {
    if (!ui) return;
    reinterpret_cast<laque::Context*>(ui)->emitBorderRect(toRect(rect), laque::Border::all(borderW, toCol(borderColor)), laque::Radius::all(radius), layer);
}
void lqEmitShadow(LqContext* ui, LqRect rect, LqShadow shd, float radius, int32_t inset, uint8_t layer) {
    if (!ui) return;
    reinterpret_cast<laque::Context*>(ui)->emitShadow(toRect(rect), toShadow(shd), laque::Radius::all(radius), inset != 0, layer);
}
void lqEmitLine(LqContext* ui, float x0, float y0, float x1, float y1, float width, LqColor color, uint8_t layer) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->emitLine({ x0, y0 }, { x1, y1 }, width, toCol(color), {}, {}, layer);
}
void lqEmitCircle(LqContext* ui, float cx, float cy, float radius, LqColor color, uint8_t layer) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->emitCircle({ cx, cy }, radius, toCol(color), 24, {}, {}, layer);
}
void lqEmitRing(LqContext* ui, float cx, float cy, float radius, float width, LqColor color, uint8_t layer) {
    if (ui) reinterpret_cast<laque::Context*>(ui)->emitRing({ cx, cy }, radius, width, toCol(color), 28, {}, {}, layer);
}
void lqEmitText(LqContext* ui, const char* text, float x, float y, const LqTextStyle* style, uint8_t layer) {
    if (ui && text) reinterpret_cast<laque::Context*>(ui)->emitText(cstr(text), { x, y }, toTextStyle(style), {}, 0.0f, layer);
}
void lqEmitImage(LqContext* ui, uint32_t tex, LqRect rect, float radius, uint8_t fit, LqColor tint, uint8_t layer) {
    if (!ui || tex == 0) return;
    auto f = static_cast<laque::ImageFit>(fit <= 2 ? fit : 1);
    reinterpret_cast<laque::Context*>(ui)->emitImage(tex, toRect(rect), laque::Radius::all(radius), toCol(tint), f, layer);
}

}

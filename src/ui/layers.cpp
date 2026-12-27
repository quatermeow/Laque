#include "ui/internal.h"
#include <cmath>

namespace laque {

void emitPushLayerRaw(ContextImpl& ctx, f32 opacity, u8 layer, u8 blendMode) {
    if (layer >= kMaxLayers) layer = kMaxLayers - 1;
    DrawCmd cmd{};
    cmd.kind = CmdKind::PushLayer;
    cmd.layer = layer;
    cmd.layerOpacity = clampf(opacity, 0.0f, 1.0f);
    cmd.blendMode = blendMode;
    ctx.buckets[layer].cmds.push_back(cmd);
}

void emitPopLayerRaw(ContextImpl& ctx, u8 layer) {
    if (layer >= kMaxLayers) layer = kMaxLayers - 1;
    DrawCmd cmd{};
    cmd.kind = CmdKind::PopLayer;
    cmd.layer = layer;
    ctx.buckets[layer].cmds.push_back(cmd);
}

Vec2 applyTransformStack(const ContextImpl& ctx, Vec2 p) {
    if (ctx.transformStack.empty()) return p;
    Vec2 out = p;
    for (size_t i = ctx.transformStack.size(); i > 0; --i) {
        const Transform2D& t = ctx.transformStack[i - 1];
        out.x *= t.scale.x;
        out.y *= t.scale.y;
        if (std::fabs(t.rotRad) > 0.0001f) {
            f32 c = std::cos(t.rotRad);
            f32 s = std::sin(t.rotRad);
            f32 rx = out.x * c - out.y * s;
            f32 ry = out.x * s + out.y * c;
            out = { rx, ry };
        }
        out.x += t.translate.x;
        out.y += t.translate.y;
    }
    return out;
}

void Context::pushOpacity(f32 opacity) {
    f32 cur = currentOpacity();
    m_impl->opacityStack.push_back(cur * clampf(opacity, 0.0f, 1.0f));
}

void Context::popOpacity() {
    if (!m_impl->opacityStack.empty()) m_impl->opacityStack.pop_back();
}

void Context::withOpacity(f32 opacity, const std::function<void()>& fn) {
    pushOpacity(opacity);
    if (fn) fn();
    popOpacity();
}

void Context::withBlendMode(BlendMode mode, const std::function<void()>& fn) {
    if (!fn) return;
    u8 layer = m_impl->layerStack.empty() ? 0 : static_cast<u8>(m_impl->layerStack.back());
    emitPushLayerRaw(*m_impl, currentOpacity(), layer, static_cast<u8>(mode));
    fn();
    emitPopLayerRaw(*m_impl, layer);
}

f32 Context::currentOpacity() const {
    return m_impl->opacityStack.empty() ? 1.0f : m_impl->opacityStack.back();
}

void Context::pushDisabled(bool disabled) {
    bool cur = isDisabled();
    m_impl->disabledStack.push_back(cur || disabled);
}

void Context::popDisabled() {
    if (!m_impl->disabledStack.empty()) m_impl->disabledStack.pop_back();
}

void Context::withDisabled(bool disabled, const std::function<void()>& fn) {
    pushDisabled(disabled);
    if (fn) fn();
    popDisabled();
}

bool Context::isDisabled() const {
    return !m_impl->disabledStack.empty() && m_impl->disabledStack.back();
}

void Context::pushTransform(Vec2 translate, f32 rotDeg, Vec2 scale) {
    m_impl->transformStack.push_back({ translate, rotDeg * 0.0174532925f, scale });
}

void Context::popTransform() {
    if (!m_impl->transformStack.empty()) m_impl->transformStack.pop_back();
}

void Context::withTransform(Vec2 translate, f32 rotDeg, Vec2 scale, const std::function<void()>& fn) {
    pushTransform(translate, rotDeg, scale);
    if (fn) fn();
    popTransform();
}

Vec2 Context::transformPoint(Vec2 p) const {
    return applyTransformStack(*m_impl, p);
}

bool Context::wantCaptureMouse() const {
    return m_impl->hoveredId != kNoId || m_impl->pressedId != kNoId || m_impl->activeDragId != kNoId;
}

bool Context::wantCaptureKeyboard() const {
    return m_impl->focusedId != kNoId || m_impl->hasFocusedText;
}

bool Context::isItemHovered() const { return m_impl->lastResp.hovered; }
bool Context::isItemClicked() const { return m_impl->lastResp.clicked; }
bool Context::isItemActive() const { return m_impl->lastResp.pressed || m_impl->lastResp.dragged; }
bool Context::isItemFocused() const { return m_impl->lastResp.focused; }
Response Context::lastResponse() const { return m_impl->lastResp; }

void Context::focusNext() {
    ContextImpl& c = *m_impl;
    const auto& list = c.prevHits;
    Id first = kNoId;
    bool foundCur = (c.focusedId == kNoId);
    for (const HitEntry& h : list) {
        if (!h.focusable || h.id == kNoId) continue;
        if (first == kNoId) first = h.id;
        if (foundCur) {
            c.focusedId = h.id;
            c.redrawRequested = true;
            scrollIntoView(c.focusedId);
            return;
        }
        if (h.id == c.focusedId) foundCur = true;
    }
    if (first != kNoId) {
        c.focusedId = first;
        c.redrawRequested = true;
        scrollIntoView(c.focusedId);
    }
}

void Context::focusPrev() {
    ContextImpl& c = *m_impl;
    const auto& list = c.prevHits;
    Id last = kNoId;
    bool foundCur = (c.focusedId == kNoId);
    for (size_t i = list.size(); i > 0; --i) {
        const HitEntry& h = list[i - 1];
        if (!h.focusable || h.id == kNoId) continue;
        if (last == kNoId) last = h.id;
        if (foundCur) {
            c.focusedId = h.id;
            c.redrawRequested = true;
            scrollIntoView(c.focusedId);
            return;
        }
        if (h.id == c.focusedId) foundCur = true;
    }
    if (last != kNoId) {
        c.focusedId = last;
        c.redrawRequested = true;
        scrollIntoView(c.focusedId);
    }
}

void Context::emitBlur(Rect r, const BlurStyle& style, Radius rad, u8 layer) {
    Vec2 p = applyTransformStack(*m_impl, { r.x, r.y });
    r.x = p.x; r.y = p.y;
    if (r.empty() || style.radius <= 0.5f) return;
    if (!m_impl->blurBuiltForLayer[layer < kMaxLayers ? layer : kMaxLayers - 1] || style.perElement) {
        emitBlurRaw(*m_impl, r, style.radius, layer);
        m_impl->blurBuiltForLayer[layer < kMaxLayers ? layer : kMaxLayers - 1] = true;
    }
    Rect cl = currentClip();
    Vec4 cr = currentClipRad();
    QuadInst q{};
    q.x = r.x; q.y = r.y; q.w = r.w; q.h = r.h;
    q.clipX = cl.x; q.clipY = cl.y; q.clipW = cl.w; q.clipH = cl.h;
    q.clipRadTL = cr.x; q.clipRadTR = cr.y; q.clipRadBR = cr.z; q.clipRadBL = cr.w;
    q.radTL = rad.tl; q.radTR = rad.tr; q.radBR = rad.br; q.radBL = rad.bl;
    q.bg0 = style.tint.pack();
    q.shdBlur = style.radius;
    f32 lvl = clampf(std::log2(style.radius > 1.0f ? style.radius : 1.0f) - 1.5f, 0.0f, 4.0f);
    q.shdSpread = lvl - std::floor(lvl);
    q.blurSat = style.saturation;
    q.blurGrain = style.grain;
    q.blurBright = style.brightness;
    q.blurContrast = style.contrast;
    q.blurVibrancy = style.vibrancy;
    q.blurTintMix = style.tintMix;
    q.opacity = style.opacity * currentOpacity();
    q.kind = QuadBackdrop;
    emitQuadRaw(*m_impl, q, layer);
}

void Context::emitGlow(Rect r, const GlowStyle& glow, Radius rad, u8 layer) {
    Vec2 p = applyTransformStack(*m_impl, { r.x, r.y });
    r.x = p.x; r.y = p.y;
    if (r.empty() || glow.intensity <= 0.001f || glow.radius <= 0.0f) return;
    Rect cl = currentClip();
    Vec4 cr = currentClipRad();
    QuadInst q{};
    q.x = r.x; q.y = r.y; q.w = r.w; q.h = r.h;
    q.clipX = cl.x; q.clipY = cl.y; q.clipW = cl.w; q.clipH = cl.h;
    q.clipRadTL = cr.x; q.clipRadTR = cr.y; q.clipRadBR = cr.z; q.clipRadBL = cr.w;
    q.radTL = rad.tl; q.radTR = rad.tr; q.radBR = rad.br; q.radBL = rad.bl;
    q.shadowColor = glow.color.mulAlpha(glow.intensity).pack();
    q.shdOx = glow.offset.x;
    q.shdOy = glow.offset.y;
    q.shdBlur = glow.radius;
    q.shdSpread = glow.spread;
    q.emissive = glow.emissive;
    q.opacity = currentOpacity();
    q.kind = QuadShadow;
    emitQuadRaw(*m_impl, q, layer);
}

void Context::emitGlowCircle(Vec2 center, f32 radius, const GlowStyle& glow, u8 layer) {
    if (radius <= 0.0f) return;
    Rect r{ center.x - radius, center.y - radius, radius * 2.0f, radius * 2.0f };
    emitGlow(r, glow, Radius::pill(), layer);
}

}

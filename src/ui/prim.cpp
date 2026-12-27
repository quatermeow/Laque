#include "ui/internal.h"
#include <cmath>

namespace laque {

namespace {

constexpr f32 kTwoPi = 6.2831853071f;

TriVert mkVert(Vec2 p, u32 col, Rect clip, Vec4 cr, f32 em) {
    return { p.x, p.y, col, clip.x, clip.y, clip.w, clip.h, cr.x, cr.y, cr.z, cr.w, em };
}

void pushSeg(ContextImpl& impl, Vec2 a, Vec2 b, f32 hw, f32 aa, u32 col, u32 zero, Rect cl, Vec4 cr, f32 em, u8 layer) {
    f32 dx = b.x - a.x;
    f32 dy = b.y - a.y;
    f32 len = std::sqrt(dx * dx + dy * dy);
    if (len < 1e-3f) return;
    Vec2 n{ -dy / len, dx / len };
    Vec2 a0 = a + n * hw, a1 = a - n * hw;
    Vec2 b0 = b + n * hw, b1 = b - n * hw;
    emitTriRaw(impl, mkVert(a0, col, cl, cr, em), mkVert(b0, col, cl, cr, em), mkVert(b1, col, cl, cr, em), layer);
    emitTriRaw(impl, mkVert(a0, col, cl, cr, em), mkVert(b1, col, cl, cr, em), mkVert(a1, col, cl, cr, em), layer);
    if (aa > 0.01f) {
        Vec2 ao0 = a + n * (hw + aa), ao1 = a - n * (hw + aa);
        Vec2 bo0 = b + n * (hw + aa), bo1 = b - n * (hw + aa);
        emitTriRaw(impl, mkVert(a0, col, cl, cr, em), mkVert(ao0, zero, cl, cr, em), mkVert(bo0, zero, cl, cr, em), layer);
        emitTriRaw(impl, mkVert(a0, col, cl, cr, em), mkVert(bo0, zero, cl, cr, em), mkVert(b0, col, cl, cr, em), layer);
        emitTriRaw(impl, mkVert(a1, col, cl, cr, em), mkVert(b1, col, cl, cr, em), mkVert(bo1, zero, cl, cr, em), layer);
        emitTriRaw(impl, mkVert(a1, col, cl, cr, em), mkVert(bo1, zero, cl, cr, em), mkVert(ao1, zero, cl, cr, em), layer);
    }
}

void pushCap(ContextImpl& impl, Vec2 cen, f32 rad, f32 aa, u32 col, u32 zero, Rect cl, Vec4 cr, f32 em, u8 layer) {
    constexpr i32 segs = 10;
    for (i32 i = 0; i < segs; ++i) {
        f32 a0 = static_cast<f32>(i) * kTwoPi / segs;
        f32 a1 = static_cast<f32>(i + 1) * kTwoPi / segs;
        Vec2 d0{ std::cos(a0), std::sin(a0) };
        Vec2 d1{ std::cos(a1), std::sin(a1) };
        Vec2 p0 = cen + d0 * rad, p1 = cen + d1 * rad;
        emitTriRaw(impl, mkVert(cen, col, cl, cr, em), mkVert(p0, col, cl, cr, em), mkVert(p1, col, cl, cr, em), layer);
        if (aa > 0.01f) {
            Vec2 q0 = cen + d0 * (rad + aa), q1 = cen + d1 * (rad + aa);
            emitTriRaw(impl, mkVert(p0, col, cl, cr, em), mkVert(q0, zero, cl, cr, em), mkVert(q1, zero, cl, cr, em), layer);
            emitTriRaw(impl, mkVert(p0, col, cl, cr, em), mkVert(q1, zero, cl, cr, em), mkVert(p1, col, cl, cr, em), layer);
        }
    }
}

}

TextMetrics Context::measureText(Str text, const TextStyle& style, f32 maxWidth) {
    if (!m_impl->text) return {};
    return m_impl->text->measure(text, style, maxWidth);
}

void Context::pushClip(Rect rect, Radius rad) {
    Rect base = currentClip();
    Rect inter = intersectRect(base, rect);
    m_impl->clipStack.push_back({ inter, rad.vec4() });
}

void Context::popClip() {
    if (!m_impl->clipStack.empty()) m_impl->clipStack.pop_back();
}

void Context::withClip(Rect rect, Radius rad, const std::function<void()>& fn) {
    pushClip(rect, rad);
    if (fn) fn();
    popClip();
}

Rect Context::currentClip() const {
    if (!m_impl->clipStack.empty()) return m_impl->clipStack.back().rect;
    return { 0.0f, 0.0f, m_impl->viewW, m_impl->viewH };
}

Vec4 Context::currentClipRad() const {
    if (!m_impl->clipStack.empty()) return m_impl->clipStack.back().rad;
    return {};
}

void Context::emitTextCentered(Str text, Rect box, const TextStyle& style, Rect clip, f32 clipRad, u8 layer) {
    Rect cl = clip.empty() ? currentClip() : clip;
    Vec4 cr = clip.empty() ? currentClipRad() : Vec4{ clipRad, clipRad, clipRad, clipRad };
    emitTextCentered(text, box, style, cl, cr, layer);
}

void Context::emitTextCentered(Str text, Rect box, const TextStyle& style, Rect clip, Vec4 clipRad, u8 layer) {
    if (text.empty()) return;
    Rect cl = clip.empty() ? currentClip() : clip;
    Vec4 cr = clip.empty() ? currentClipRad() : clipRad;
    TextStyle ts = style;
    ts.color = ts.color.mulAlpha(currentOpacity());
    TextMetrics m = measureText(text, ts, 0.0f);
    f32 x = box.x + (box.w - m.width) * 0.5f;
    f32 y = box.y + (box.h - m.lineH) * 0.5f;
    emitStyledText(*m_impl, text, applyTransformStack(*m_impl, { x, y }), ts, cl, cr, layer);
}

void Context::emitTextInRect(Str text, Rect box, const TextStyle& style, VAlign valign, u8 layer) {
    if (text.empty()) return;
    TextStyle ts = style;
    ts.color = ts.color.mulAlpha(currentOpacity());
    TextMetrics m = measureText(text, ts, 0.0f);
    f32 x = box.x;
    if (ts.align == TextAlign::Center) x = box.x + (box.w - m.width) * 0.5f;
    else if (ts.align == TextAlign::Right) x = box.right() - m.width;
    f32 y = box.y;
    if (valign == VAlign::Middle) y = box.y + (box.h - m.capHeight) * 0.5f - (m.ascent - m.capHeight);
    else if (valign == VAlign::Bottom) y = box.bottom() - m.ascent;
    Vec2 pt = { std::floor(x + 0.5f), std::floor(y + 0.5f) };
    emitStyledText(*m_impl, text, applyTransformStack(*m_impl, pt), ts, currentClip(), currentClipRad(), layer);
}

void Context::emitGradientRect(Rect r, Gradient grad, Radius rad, Border bdr, u8 layer) {
    Vec2 tp = applyTransformStack(*m_impl, { r.x, r.y });
    r.x = tp.x; r.y = tp.y;
    Rect cl = currentClip();
    Vec4 cr = currentClipRad();
    QuadInst q{};
    q.x = r.x; q.y = r.y; q.w = r.w; q.h = r.h;
    q.clipX = cl.x; q.clipY = cl.y; q.clipW = cl.w; q.clipH = cl.h;
    q.clipRadTL = cr.x; q.clipRadTR = cr.y; q.clipRadBR = cr.z; q.clipRadBL = cr.w;
    q.radTL = rad.tl; q.radTR = rad.tr; q.radBR = rad.br; q.radBL = rad.bl;
    q.bdrT = bdr.t; q.bdrR = bdr.r; q.bdrB = bdr.b; q.bdrL = bdr.l;
    q.bg0 = grad.from.pack(); q.bg1 = grad.to.pack();
    q.borderColor = bdr.color.pack();
    f32 ang = grad.angleDeg * 0.0174532925f;
    q.gradX = std::cos(ang); q.gradY = std::sin(ang);
    q.gradMode = grad.kind == GradKind::Radial ? 2.0f : (grad.kind == GradKind::Linear ? 1.0f : 0.0f);
    q.opacity = currentOpacity();
    q.kind = QuadSolid;
    emitQuadRaw(*m_impl, q, layer);
}

Response Context::hit(Id id, Rect rect, Cursor cursor, bool focusable, u8 layer) {
    ContextImpl& c = *m_impl;
    if (id != kNoId && !isDisabled()) {
        u8 curLayer = c.layerStack.empty() ? 0 : static_cast<u8>(c.layerStack.back());
        u8 effLayer = layer > curLayer ? layer : curLayer;
        HitEntry h{};
        h.id = id; h.rect = rect; h.clip = currentClip(); h.clipRad = currentClipRad();
        h.layer = effLayer; h.interactive = true; h.focusable = focusable; h.cursor = cursor;
        c.hits.push_back(h);
        WidgetState& ws = c.states.getOrInsert(id);
        ws.rect = rect; ws.clip = h.clip; ws.clipRad = h.clipRad; ws.layer = effLayer;
        ws.interactive = true; ws.focusable = focusable; ws.cursor = cursor; ws.lastFrame = c.frame;
    }
    return queryResponse(id);
}

void Context::emitLine(Vec2 a, Vec2 b, f32 width, Color color, Rect clip, Vec4 clipRad, u8 layer, f32 aa, f32 emissive) {
    color = color.mulAlpha(currentOpacity());
    if (!color.visible() || width <= 0.0f) return;
    Rect cl = clip.empty() ? currentClip() : clip;
    Vec4 cr = clip.empty() ? currentClipRad() : clipRad;
    pushSeg(*m_impl, applyTransformStack(*m_impl, a), applyTransformStack(*m_impl, b), width * 0.5f, aa, color.pack(), color.withAlpha(0.0f).pack(), cl, cr, emissive, layer);
}

void Context::emitLineDashed(Vec2 a, Vec2 b, f32 width, Color color, f32 dashLen, f32 gapLen, Rect clip, Vec4 clipRad, u8 layer, f32 aa) {
    color = color.mulAlpha(currentOpacity());
    if (!color.visible() || width <= 0.0f || dashLen <= 0.1f) return;
    a = applyTransformStack(*m_impl, a);
    b = applyTransformStack(*m_impl, b);
    f32 dx = b.x - a.x, dy = b.y - a.y;
    f32 len = std::sqrt(dx * dx + dy * dy);
    if (len < 0.5f) return;
    Vec2 dir{ dx / len, dy / len };
    Rect cl = clip.empty() ? currentClip() : clip;
    Vec4 cr = clip.empty() ? currentClipRad() : clipRad;
    u32 col = color.pack(), zero = color.withAlpha(0.0f).pack();
    f32 step = dashLen + (gapLen > 0.0f ? gapLen : 0.0f);
    f32 hw = width * 0.5f;
    for (f32 t = 0.0f; t < len; t += step) {
        f32 t1 = t + dashLen < len ? t + dashLen : len;
        pushSeg(*m_impl, a + dir * t, a + dir * t1, hw, aa, col, zero, cl, cr, 0.0f, layer);
    }
}

void Context::emitPolyline(Span<const Vec2> pts, f32 width, Color color, bool closed, Rect clip, Vec4 clipRad, u8 layer, f32 aa, f32 emissive) {
    color = color.mulAlpha(currentOpacity());
    if (!color.visible() || width <= 0.0f || pts.count < 2) return;
    Rect cl = clip.empty() ? currentClip() : clip;
    Vec4 cr = clip.empty() ? currentClipRad() : clipRad;
    u32 col = color.pack(), zero = color.withAlpha(0.0f).pack();
    f32 hw = width * 0.5f;
    u32 segs = closed ? pts.count : pts.count - 1;
    for (u32 i = 0; i < segs; ++i) {
        Vec2 p0 = applyTransformStack(*m_impl, pts[i]);
        Vec2 p1 = applyTransformStack(*m_impl, pts[(i + 1) % pts.count]);
        pushSeg(*m_impl, p0, p1, hw, aa, col, zero, cl, cr, emissive, layer);
    }
    if (hw >= 0.75f) {
        for (u32 i = 0; i < pts.count; ++i) {
            pushCap(*m_impl, applyTransformStack(*m_impl, pts[i]), hw, aa, col, zero, cl, cr, emissive, layer);
        }
    }
}

void Context::emitCircle(Vec2 center, f32 radius, Color color, i32 segs, Rect clip, Vec4 clipRad, u8 layer, f32 aa, f32 emissive) {
    color = color.mulAlpha(currentOpacity());
    if (!color.visible() || radius <= 0.0f) return;
    center = applyTransformStack(*m_impl, center);
    Rect cl = clip.empty() ? currentClip() : clip;
    Vec4 cr = clip.empty() ? currentClipRad() : clipRad;
    u32 col = color.pack(), zero = color.withAlpha(0.0f).pack();
    i32 n = segs < 8 ? 8 : segs;
    for (i32 i = 0; i < n; ++i) {
        f32 a0 = static_cast<f32>(i) * kTwoPi / static_cast<f32>(n);
        f32 a1 = static_cast<f32>(i + 1) * kTwoPi / static_cast<f32>(n);
        Vec2 d0{ std::cos(a0), std::sin(a0) }, d1{ std::cos(a1), std::sin(a1) };
        Vec2 p0 = center + d0 * radius, p1 = center + d1 * radius;
        emitTriRaw(*m_impl, mkVert(center, col, cl, cr, emissive), mkVert(p0, col, cl, cr, emissive), mkVert(p1, col, cl, cr, emissive), layer);
        if (aa > 0.01f) {
            Vec2 q0 = center + d0 * (radius + aa), q1 = center + d1 * (radius + aa);
            emitTriRaw(*m_impl, mkVert(p0, col, cl, cr, emissive), mkVert(q0, zero, cl, cr, emissive), mkVert(q1, zero, cl, cr, emissive), layer);
            emitTriRaw(*m_impl, mkVert(p0, col, cl, cr, emissive), mkVert(q1, zero, cl, cr, emissive), mkVert(p1, col, cl, cr, emissive), layer);
        }
    }
}

void Context::emitRing(Vec2 center, f32 radius, f32 width, Color color, i32 segs, Rect clip, Vec4 clipRad, u8 layer, f32 aa, f32 emissive) {
    emitArc(center, radius, 0.0f, kTwoPi, width, color, segs, clip, clipRad, layer, aa, emissive);
}

void Context::emitArc(Vec2 center, f32 radius, f32 startRad, f32 endRad, f32 width, Color color, i32 segs, Rect clip, Vec4 clipRad, u8 layer, f32 aa, f32 emissive) {
    color = color.mulAlpha(currentOpacity());
    if (!color.visible() || radius <= 0.0f || width <= 0.0f) return;
    f32 sweep = endRad - startRad;
    if (std::fabs(sweep) < 1e-4f) return;
    center = applyTransformStack(*m_impl, center);
    Rect cl = clip.empty() ? currentClip() : clip;
    Vec4 cr = clip.empty() ? currentClipRad() : clipRad;
    u32 col = color.pack(), zero = color.withAlpha(0.0f).pack();
    i32 n = segs < 4 ? 4 : segs;
    f32 hw = width * 0.5f, rIn = radius - hw > 0.0f ? radius - hw : 0.0f, rOut = radius + hw;
    for (i32 i = 0; i < n; ++i) {
        f32 a0 = startRad + sweep * static_cast<f32>(i) / static_cast<f32>(n);
        f32 a1 = startRad + sweep * static_cast<f32>(i + 1) / static_cast<f32>(n);
        Vec2 d0{ std::cos(a0), std::sin(a0) }, d1{ std::cos(a1), std::sin(a1) };
        Vec2 i0 = center + d0 * rIn, i1 = center + d1 * rIn, o0 = center + d0 * rOut, o1 = center + d1 * rOut;
        emitTriRaw(*m_impl, mkVert(i0, col, cl, cr, emissive), mkVert(o0, col, cl, cr, emissive), mkVert(o1, col, cl, cr, emissive), layer);
        emitTriRaw(*m_impl, mkVert(i0, col, cl, cr, emissive), mkVert(o1, col, cl, cr, emissive), mkVert(i1, col, cl, cr, emissive), layer);
        if (aa > 0.01f) {
            Vec2 oo0 = center + d0 * (rOut + aa), oo1 = center + d1 * (rOut + aa);
            emitTriRaw(*m_impl, mkVert(o0, col, cl, cr, emissive), mkVert(oo0, zero, cl, cr, emissive), mkVert(oo1, zero, cl, cr, emissive), layer);
            emitTriRaw(*m_impl, mkVert(o0, col, cl, cr, emissive), mkVert(oo1, zero, cl, cr, emissive), mkVert(o1, col, cl, cr, emissive), layer);
            if (rIn > aa) {
                Vec2 ii0 = center + d0 * (rIn - aa), ii1 = center + d1 * (rIn - aa);
                emitTriRaw(*m_impl, mkVert(ii0, zero, cl, cr, emissive), mkVert(i0, col, cl, cr, emissive), mkVert(i1, col, cl, cr, emissive), layer);
                emitTriRaw(*m_impl, mkVert(ii0, zero, cl, cr, emissive), mkVert(i1, col, cl, cr, emissive), mkVert(ii1, zero, cl, cr, emissive), layer);
            }
        }
    }
}

void Context::emitTriangle(Vec2 a, Vec2 b, Vec2 c, Color color, u8 layer, f32 emissive) {
    color = color.mulAlpha(currentOpacity());
    if (!color.visible()) return;
    Rect cl = currentClip();
    Vec4 cr = currentClipRad();
    u32 col = color.pack();
    emitTriRaw(*m_impl,
        mkVert(applyTransformStack(*m_impl, a), col, cl, cr, emissive),
        mkVert(applyTransformStack(*m_impl, b), col, cl, cr, emissive),
        mkVert(applyTransformStack(*m_impl, c), col, cl, cr, emissive), layer);
}

void Context::emitBezier(Vec2 p0, Vec2 c1, Vec2 c2, Vec2 p1, f32 width, Color color, i32 segs, u8 layer, f32 aa, f32 emissive) {
    color = color.mulAlpha(currentOpacity());
    if (!color.visible() || width <= 0.0f) return;
    i32 n = segs < 4 ? 4 : segs;
    Rect cl = currentClip();
    Vec4 cr = currentClipRad();
    u32 col = color.pack(), zero = color.withAlpha(0.0f).pack();
    f32 hw = width * 0.5f;
    Vec2 prev = applyTransformStack(*m_impl, p0);
    for (i32 i = 1; i <= n; ++i) {
        f32 t = static_cast<f32>(i) / static_cast<f32>(n);
        f32 u = 1.0f - t;
        Vec2 pt = p0 * (u * u * u) + c1 * (3.0f * u * u * t) + c2 * (3.0f * u * t * t) + p1 * (t * t * t);
        Vec2 cur = applyTransformStack(*m_impl, pt);
        pushSeg(*m_impl, prev, cur, hw, aa, col, zero, cl, cr, emissive, layer);
        prev = cur;
    }
}

void Context::emitQuadBezier(Vec2 p0, Vec2 c, Vec2 p1, f32 width, Color color, i32 segs, u8 layer, f32 aa, f32 emissive) {
    color = color.mulAlpha(currentOpacity());
    if (!color.visible() || width <= 0.0f) return;
    i32 n = segs < 4 ? 4 : segs;
    Rect cl = currentClip();
    Vec4 cr = currentClipRad();
    u32 col = color.pack(), zero = color.withAlpha(0.0f).pack();
    f32 hw = width * 0.5f;
    Vec2 prev = applyTransformStack(*m_impl, p0);
    for (i32 i = 1; i <= n; ++i) {
        f32 t = static_cast<f32>(i) / static_cast<f32>(n);
        f32 u = 1.0f - t;
        Vec2 pt = p0 * (u * u) + c * (2.0f * u * t) + p1 * (t * t);
        Vec2 cur = applyTransformStack(*m_impl, pt);
        pushSeg(*m_impl, prev, cur, hw, aa, col, zero, cl, cr, emissive, layer);
        prev = cur;
    }
}

}

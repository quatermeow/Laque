#include "ui/internal.h"
#include <cmath>

namespace laque {

f32 Context::anim(Id id, f32 target, AnimSpec spec) {
    ContextImpl& c = *m_impl;
    bool inserted = false;
    AnimTrack& tr = c.anims.getOrInsert(id, &inserted);
    tr.lastFrame = c.frame;
    if (inserted || !tr.init) {
        tr.init = true;
        tr.value = target;
        tr.start = target;
        tr.target = target;
        tr.velocity = 0.0f;
        tr.elapsed = 0.0f;
        return tr.value;
    }

    f32 dt = clampf(c.dt, 0.0f, 0.05f);
    if (spec.isSpring) {
        tr.target = target;
        f32 k = spec.stiffness > 1.0f ? spec.stiffness : 280.0f;
        f32 d = spec.damping > 0.1f ? spec.damping : 28.0f;
        f32 steps = dt > 0.016f ? 2.0f : 1.0f;
        f32 sub = dt / steps;
        for (f32 s = 0.0f; s < steps; s += 1.0f) {
            f32 force = (tr.target - tr.value) * k - tr.velocity * d;
            tr.velocity += force * sub;
            tr.value += tr.velocity * sub;
        }
        if (std::fabs(tr.target - tr.value) < 0.002f && std::fabs(tr.velocity) < 0.01f) {
            tr.value = tr.target;
            tr.velocity = 0.0f;
        } else {
            c.animating = true;
        }
        return tr.value;
    }

    if (std::fabs(tr.target - target) > 0.0001f) {
        tr.start = tr.value;
        tr.target = target;
        tr.elapsed = 0.0f;
    }
    f32 dur = spec.duration > 0.001f ? spec.duration : 0.001f;
    if (tr.elapsed < dur) {
        tr.elapsed += dt;
        f32 p = clampf(tr.elapsed / dur, 0.0f, 1.0f);
        tr.value = lerpf(tr.start, tr.target, evalEase(spec.ease, p));
        if (p < 1.0f) {
            c.animating = true;
        } else {
            tr.value = tr.target;
        }
    } else {
        tr.value = tr.target;
    }
    return tr.value;
}

Color Context::animColor(Id id, Color target, AnimSpec spec) {
    ContextImpl& c = *m_impl;
    bool inserted = false;
    ColorTrack& tr = c.colorAnims.getOrInsert(id, &inserted);
    tr.lastFrame = c.frame;
    if (inserted || !tr.init) {
        tr.init = true;
        tr.value = target;
        tr.start = target;
        tr.target = target;
        tr.elapsed = 0.0f;
        return tr.value;
    }

    auto diff = [](Color a, Color b) -> f32 {
        return std::fabs(a.r - b.r) + std::fabs(a.g - b.g) +
               std::fabs(a.b - b.b) + std::fabs(a.a - b.a);
    };

    if (diff(tr.target, target) > 0.002f) {
        tr.start = tr.value;
        tr.target = target;
        tr.elapsed = 0.0f;
    }

    f32 dur = spec.duration > 0.001f ? spec.duration : 0.14f;
    if (tr.elapsed < dur) {
        tr.elapsed += clampf(c.dt, 0.0f, 0.05f);
        f32 p = clampf(tr.elapsed / dur, 0.0f, 1.0f);
        tr.value = Color::lerpOklab(tr.start, tr.target, evalEase(spec.ease, p));
        if (p < 1.0f) {
            c.animating = true;
        } else {
            tr.value = tr.target;
        }
    } else {
        tr.value = tr.target;
    }
    return tr.value;
}

f32 Context::hoverAnim(Id id) {
    const WidgetState* s = m_impl->states.find(id);
    return s ? s->hoverAnim : 0.0f;
}

f32 Context::activeAnim(Id id) {
    const WidgetState* s = m_impl->states.find(id);
    return s ? s->activeAnim : 0.0f;
}

f32 Context::focusAnim(Id id) {
    const WidgetState* s = m_impl->states.find(id);
    return s ? s->focusAnim : 0.0f;
}

MotionState Context::evalMotion(Id id, const Motion& hover, const Motion& active, const Motion& idle) {
    ContextImpl& c = *m_impl;
    MotionState out{};
    f32 hv = anim(hashCombine(id, hashId("mhv")), hovered(id) ? 1.0f : 0.0f, hover.spec);
    f32 ac = anim(hashCombine(id, hashId("mac")), pressed(id) ? 1.0f : 0.0f, active.spec);
    f32 t = static_cast<f32>(c.totalTime);

    auto applyPreset = [&](IconAnim preset, f32 spd, f32 w) {
        if (w <= 0.001f || preset == IconAnim::None) return;
        f32 ph = t * spd;
        switch (preset) {
        case IconAnim::Spin:
            out.rotDeg += ph * 180.0f * w;
            c.animating = true;
            break;
        case IconAnim::Pulse: {
            f32 s = 1.0f + std::sin(ph * 6.0f) * 0.14f * w;
            out.scaleX *= s; out.scaleY *= s;
            c.animating = true;
            break;
        }
        case IconAnim::Bounce:
            out.offset.y -= std::fabs(std::sin(ph * 5.2f)) * 5.0f * w;
            c.animating = true;
            break;
        case IconAnim::Shake:
            out.offset.x += std::sin(ph * 26.0f) * 3.0f * w;
            out.rotDeg += std::sin(ph * 26.0f) * 6.0f * w;
            c.animating = true;
            break;
        case IconAnim::Tilt:
            out.rotDeg += (hover.rotDeg != 0.0f ? hover.rotDeg : 12.0f) * w;
            break;
        case IconAnim::Pop: {
            f32 s = lerpf(1.0f, hover.scaleX > 0.01f ? hover.scaleX : 1.15f, w);
            out.scaleX *= s; out.scaleY *= s;
            break;
        }
        case IconAnim::FlipX:
            out.scaleX *= lerpf(1.0f, std::cos(ph * 3.6f), w);
            c.animating = true;
            break;
        case IconAnim::FlipY:
            out.scaleY *= lerpf(1.0f, std::cos(ph * 3.6f), w);
            c.animating = true;
            break;
        case IconAnim::Breathe: {
            f32 s = 1.0f + std::sin(ph * 2.4f) * 0.07f * w;
            out.scaleX *= s; out.scaleY *= s;
            out.glow += (0.5f + 0.5f * std::sin(ph * 2.4f)) * 0.45f * w;
            c.animating = true;
            break;
        }
        case IconAnim::None:
            break;
        }
    };

    out.offset = out.offset + idle.offset + hover.offset * hv + active.offset * ac;
    out.scaleX = idle.scaleX * lerpf(1.0f, hover.scaleX, hv) * lerpf(1.0f, active.scaleX, ac);
    out.scaleY = idle.scaleY * lerpf(1.0f, hover.scaleY, hv) * lerpf(1.0f, active.scaleY, ac);
    if (hover.preset != IconAnim::Tilt) out.rotDeg += hover.rotDeg * hv;
    out.rotDeg += idle.rotDeg + active.rotDeg * ac;
    out.strokeMul = idle.strokeMul * lerpf(1.0f, hover.strokeMul, hv) * lerpf(1.0f, active.strokeMul, ac);
    out.opacity = clampf(idle.opacity * lerpf(1.0f, hover.opacity, hv) * lerpf(1.0f, active.opacity, ac), 0.0f, 1.0f);
    out.glow = idle.glow + hover.glow * hv + active.glow * ac;
    if (hover.tint.visible() && hv > 0.001f) out.tint = hover.tint.mulAlpha(hv);
    if (active.tint.visible() && ac > 0.001f) out.tint = active.tint.mulAlpha(ac);

    applyPreset(idle.preset, idle.speed, 1.0f);
    applyPreset(hover.preset, hover.speed, hv);
    applyPreset(active.preset, active.speed, ac);
    return out;
}

void ContextImpl::updateWidgetAnims() {
    f32 dtClamped = clampf(dt, 0.0f, 0.05f);
    f32 rate = 1.0f - std::exp(-dtClamped * 18.0f);
    auto* entries = states.entries();
    u32 cap = states.capacity();
    for (u32 i = 0; i < cap; ++i) {
        if (!entries[i].used) continue;
        if (entries[i].value.lastFrame + 2 < frame) continue;
        Id id = entries[i].key;
        WidgetState& ws = entries[i].value;
        f32 ht = (hoveredId == id) ? 1.0f : 0.0f;
        f32 at = (pressedId == id) ? 1.0f : 0.0f;
        f32 ft = (focusedId == id) ? 1.0f : 0.0f;

        ws.hoverAnim = lerpf(ws.hoverAnim, ht, rate);
        ws.activeAnim = lerpf(ws.activeAnim, at, rate);
        ws.focusAnim = lerpf(ws.focusAnim, ft, rate);

        if (std::fabs(ws.hoverAnim - ht) < 0.005f) ws.hoverAnim = ht;
        else animating = true;
        if (std::fabs(ws.activeAnim - at) < 0.005f) ws.activeAnim = at;
        else animating = true;
        if (std::fabs(ws.focusAnim - ft) < 0.005f) ws.focusAnim = ft;
        else animating = true;
    }
}

void ContextImpl::pruneStaleState() {
    if ((frame & 63u) != 0u) return;
    u32 cur = frame;
    states.eraseIf([cur](Id, const WidgetState& ws) { return cur > ws.lastFrame + 180; });
    anims.eraseIf([cur](Id, const AnimTrack& tr) { return cur > tr.lastFrame + 180; });
    colorAnims.eraseIf([cur](Id, const ColorTrack& tr) { return cur > tr.lastFrame + 180; });
}

}

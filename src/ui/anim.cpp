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

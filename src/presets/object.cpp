#include "core/flatmap.h"
#include "ui/internal.h"
#include <object.h>
#include <cmath>
#include <cstdio>

namespace laque {

namespace {

struct GizmoDrag {
    Vec2 startMouse = {};
    Vec2 startPos = {};
    Vec2 startSize = {};
    f32 startRot = 0.0f;
    i32 mode = 0;
};

FlatMap<GizmoDrag>& gizmoMap() {
    static FlatMap<GizmoDrag> map;
    return map;
}

f32 snapVal(f32 v, f32 step) {
    return step > 1.0f ? std::floor(v / step + 0.5f) * step : v;
}

Radius effectiveRadius(const ObjectStyle& st, Vec2 sz) {
    if (st.kind == ObjKind::Circle || st.kind == ObjKind::Pill) return Radius::pill();
    f32 maxR = std::min(sz.x, sz.y) * 0.5f;
    return { std::min(st.radius.tl, maxR), std::min(st.radius.tr, maxR), std::min(st.radius.br, maxR), std::min(st.radius.bl, maxR) };
}

}

bool transformGizmo(Context& ui, Id id, ObjectState& state, Rect bounds, f32 snapGrid, Vec2 minSize, Vec2 maxSize) {
    if (!state.visible || state.locked) return false;
    bool changed = false;
    Rect r{ state.pos.x, state.pos.y, state.size.x, state.size.y };
    Color acc = ui.theme().accent;
    u8 ly = state.layer < 5 ? static_cast<u8>(state.layer + 1) : state.layer;

    ui.emitBorderRect(r.outset(2.0f), Border::all(1.25f, acc.withAlpha(0.9f)), Radius::all(4.0f), ly);

    Vec2 corners[4] = {
        { r.x - 2.0f, r.y - 2.0f },
        { r.right() + 2.0f, r.y - 2.0f },
        { r.right() + 2.0f, r.bottom() + 2.0f },
        { r.x - 2.0f, r.bottom() + 2.0f },
    };
    Cursor cursors[4] = { Cursor::ResizeNWSE, Cursor::ResizeNESW, Cursor::ResizeNWSE, Cursor::ResizeNESW };
    for (int i = 0; i < 4; ++i) {
        Id hid = hashInt(hashCombine(id, hashId("gz_c")), i + 1);
        Rect hr{ corners[i].x - 5.0f, corners[i].y - 5.0f, 10.0f, 10.0f };
        Response rsp = ui.hit(hid, hr, cursors[i], false, ly);
        GizmoDrag& gd = gizmoMap().getOrInsert(hid);
        if (rsp.pressed && ui.mouseClicked(MouseBtn::Left)) {
            gd.startMouse = ui.mousePos();
            gd.startPos = state.pos;
            gd.startSize = state.size;
            gd.mode = i + 1;
        }
        if (rsp.pressed && ui.mouseDown(MouseBtn::Left) && gd.mode == i + 1) {
            Vec2 d = ui.mousePos() - gd.startMouse;
            f32 nx = gd.startPos.x, ny = gd.startPos.y, nw = gd.startSize.x, nh = gd.startSize.y;
            if (i == 0 || i == 3) { nx += d.x; nw -= d.x; } else { nw += d.x; }
            if (i == 0 || i == 1) { ny += d.y; nh -= d.y; } else { nh += d.y; }
            nw = clampf(snapVal(nw, snapGrid), minSize.x, maxSize.x);
            nh = clampf(snapVal(nh, snapGrid), minSize.y, maxSize.y);
            if (i == 0 || i == 3) nx = gd.startPos.x + (gd.startSize.x - nw);
            if (i == 0 || i == 1) ny = gd.startPos.y + (gd.startSize.y - nh);
            if (!bounds.empty()) {
                nx = clampf(nx, bounds.x, std::max(bounds.x, bounds.right() - nw));
                ny = clampf(ny, bounds.y, std::max(bounds.y, bounds.bottom() - nh));
            }
            if (std::fabs(nx - state.pos.x) > 0.1f || std::fabs(ny - state.pos.y) > 0.1f ||
                std::fabs(nw - state.size.x) > 0.1f || std::fabs(nh - state.size.y) > 0.1f) {
                state.pos = { nx, ny };
                state.size = { nw, nh };
                changed = true;
                ui.requestRedraw();
            }
        } else if (!ui.mouseDown(MouseBtn::Left)) {
            gd.mode = 0;
        }
        ui.emitRect(hr, Color::white(), Radius::all(2.5f), Border::all(1.5f, acc), ly);
    }

    Vec2 rotTop{ r.cx(), r.y - 24.0f };
    ui.emitLine({ r.cx(), r.y - 2.0f }, rotTop, 1.25f, acc.withAlpha(0.85f), {}, {}, ly);
    Id rid = hashCombine(id, hashId("gz_rot"));
    Rect rhr{ rotTop.x - 7.0f, rotTop.y - 7.0f, 14.0f, 14.0f };
    Response rr = ui.hit(rid, rhr, Cursor::Hand, false, ly);
    GizmoDrag& rgd = gizmoMap().getOrInsert(rid);
    if (rr.pressed && ui.mouseClicked(MouseBtn::Left)) {
        rgd.mode = 10;
        rgd.startRot = state.rotDeg;
    }
    if (rr.pressed && ui.mouseDown(MouseBtn::Left) && rgd.mode == 10) {
        Vec2 m = ui.mousePos();
        f32 ang = std::atan2(m.y - r.cy(), m.x - r.cx()) * 57.2957795f + 90.0f;
        if (ui.modifiers() & ModShift) ang = std::floor(ang / 15.0f + 0.5f) * 15.0f;
        while (ang > 180.0f) ang -= 360.0f;
        while (ang < -180.0f) ang += 360.0f;
        if (std::fabs(ang - state.rotDeg) > 0.1f) {
            state.rotDeg = ang;
            changed = true;
            ui.requestRedraw();
        }
        char buf[24];
        std::snprintf(buf, sizeof(buf), "%.0f deg", state.rotDeg);
        ui.emitRect({ rotTop.x + 12.0f, rotTop.y - 10.0f, 52.0f, 20.0f }, Color::hex(0x111218, 0.92f), Radius::all(4.0f), Border::all(1.0f, acc.withAlpha(0.5f)), ly);
        ui.emitTextInRect(buf, { rotTop.x + 12.0f, rotTop.y - 10.0f, 52.0f, 20.0f }, TextStyle{}.mono().sz(10.0f).mid().col(Color::white()), VAlign::Middle, ly);
    } else if (!ui.mouseDown(MouseBtn::Left)) {
        rgd.mode = 0;
    }
    ui.emitCircle(rotTop, 5.5f, rr.pressed ? acc : Color::white(), 18, {}, {}, ly);
    ui.emitRing(rotTop, 5.5f, 1.5f, acc, 18, {}, {}, ly);
    return changed;
}

ObjectResult object(Context& ui, Id id, ObjectState& state, const ObjectStyle& st) {
    ObjectResult out{};
    if (!state.visible) return out;

    Rect base{ state.pos.x, state.pos.y, state.size.x, state.size.y };
    out.resp = ui.hit(id, base, st.draggable && !state.locked ? Cursor::Hand : Cursor::Arrow, st.selectable, state.layer);
    if (st.selectable && out.resp.clicked && !state.selected) {
        state.selected = true;
        out.selectedChanged = true;
    }

    if (st.draggable && !state.locked) {
        GizmoDrag& gd = gizmoMap().getOrInsert(id);
        if (out.resp.pressed && ui.mouseClicked(MouseBtn::Left)) {
            gd.startMouse = ui.mousePos();
            gd.startPos = state.pos;
            gd.mode = 99;
        }
        if (out.resp.pressed && ui.mouseDown(MouseBtn::Left) && gd.mode == 99) {
            Vec2 d = ui.mousePos() - gd.startMouse;
            f32 nx = snapVal(gd.startPos.x + d.x, st.snapGrid);
            f32 ny = snapVal(gd.startPos.y + d.y, st.snapGrid);
            if (!st.bounds.empty()) {
                nx = clampf(nx, st.bounds.x, std::max(st.bounds.x, st.bounds.right() - state.size.x));
                ny = clampf(ny, st.bounds.y, std::max(st.bounds.y, st.bounds.bottom() - state.size.y));
            }
            if (std::fabs(nx - state.pos.x) > 0.1f || std::fabs(ny - state.pos.y) > 0.1f) {
                state.pos = { nx, ny };
                out.moved = true;
                ui.requestRedraw();
            }
        } else if (!ui.mouseDown(MouseBtn::Left)) {
            gd.mode = 0;
        }
    }

    MotionState ms = ui.evalMotion(id, st.hover, st.active, st.idle);
    Rect r{ state.pos.x + ms.offset.x, state.pos.y + ms.offset.y, state.size.x, state.size.y };
    Vec2 sc{ state.scale.x * ms.scaleX, state.scale.y * ms.scaleY };
    f32 rotDeg = state.rotDeg + ms.rotDeg;
    f32 op = clampf(st.opacity * ms.opacity, 0.0f, 1.0f);
    Radius rad = effectiveRadius(st, { r.w, r.h });
    u8 ly = state.layer;

    if (st.useGlow || ms.glow > 0.01f) {
        GlowStyle g = st.useGlow ? st.glow : GlowStyle::accent(ui.theme().accent);
        g.emissive += ms.glow;
        g.intensity = clampf(g.intensity + ms.glow * 0.35f, 0.0f, 1.0f);
        QuadInst gq{};
        gq.x = r.x; gq.y = r.y; gq.w = r.w; gq.h = r.h;
        gq.radTL = rad.tl; gq.radTR = rad.tr; gq.radBR = rad.br; gq.radBL = rad.bl;
        gq.shadowColor = g.color.mulAlpha(g.intensity).pack();
        gq.shdOx = g.offset.x; gq.shdOy = g.offset.y; gq.shdBlur = g.radius; gq.shdSpread = g.spread;
        gq.emissive = g.emissive; gq.opacity = op;
        gq.rotRad = rotDeg * 0.0174532925f; gq.scaleX = sc.x; gq.scaleY = sc.y;
        gq.kind = QuadShadow;
        ui.emitQuad(gq, ly);
    }
    if (st.shadow.visible()) ui.emitShadow(r, st.shadow, rad, false, ly);
    if (st.useBlur) {
        ui.emitBlur(r, st.blur, rad, ly);
        auto& qv = ui.impl().buckets[ly < kMaxLayers ? ly : kMaxLayers - 1].quads;
        if (!qv.empty() && qv.back().kind == QuadBackdrop) {
            qv.back().rotRad = rotDeg * 0.0174532925f;
            qv.back().scaleX = sc.x;
            qv.back().scaleY = sc.y;
        }
    }

    if (st.kind == ObjKind::Shader && st.shader != kNoShader) {
        ui.emitShader(st.shader, r, ui.currentClip(), ui.currentClipRad(), rad, st.shaderParams, op, ms.glow, ly, st.shaderTex);
        if (st.border.any()) ui.emitBorderRect(r, st.border, rad, ly);
    } else if (st.kind == ObjKind::Image && st.texture != kNoTexture) {
        ui.emitImage(st.texture, r, rad, st.imageTint.mulAlpha(op), st.imageFit, ly);
        if (st.border.any()) ui.emitBorderRect(r, st.border, rad, ly);
    } else if (st.kind == ObjKind::Icon) {
        if (st.fill.visible() && st.fill.a > 0.01f) {
            QuadInst q{};
            q.x = r.x; q.y = r.y; q.w = r.w; q.h = r.h;
            q.radTL = rad.tl; q.radTR = rad.tr; q.radBR = rad.br; q.radBL = rad.bl;
            q.bdrT = st.border.t; q.bdrR = st.border.r; q.bdrB = st.border.b; q.bdrL = st.border.l;
            q.bg0 = q.bg1 = st.fill.pack(); q.borderColor = st.border.color.pack();
            q.opacity = op; q.rotRad = rotDeg * 0.0174532925f; q.scaleX = sc.x; q.scaleY = sc.y; q.kind = QuadSolid;
            ui.emitQuad(q, ly);
        }
        Color ic = ms.tint.visible() ? Color::lerpOklab(st.iconColor, ms.tint.withAlpha(1.0f), ms.tint.a) : st.iconColor;
        f32 side = std::min(r.w, r.h) * (st.fill.visible() ? 0.56f : 1.0f);
        Rect ir{ r.cx() - side * 0.5f, r.cy() - side * 0.5f, side, side };
        ui.emitIconTransformed(st.icon, ir, ic.mulAlpha(op), rotDeg, sc, ms.strokeMul, ms.glow, ly);
    } else if (st.kind == ObjKind::Text) {
        if (st.fill.visible() || st.border.any()) ui.emitRect(r, st.fill.mulAlpha(op), rad, st.border, ly);
        TextStyle ts = st.textStyle;
        if (ms.tint.visible()) ts.color = Color::lerpOklab(ts.color, ms.tint.withAlpha(1.0f), ms.tint.a);
        ts.color = ts.color.mulAlpha(op);
        ts.emissive += ms.glow;
        ui.emitTextInRect(st.text, r, ts, VAlign::Middle, ly);
    } else {
        bool hasGrad = (st.kind == ObjKind::Gradient || st.grad.kind != GradKind::None);
        if (!st.useBlur || hasGrad || st.border.any()) {
            QuadInst q{};
            q.x = r.x; q.y = r.y; q.w = r.w; q.h = r.h;
            q.radTL = rad.tl; q.radTR = rad.tr; q.radBR = rad.br; q.radBL = rad.bl;
            q.bdrT = st.border.t; q.bdrR = st.border.r; q.bdrB = st.border.b; q.bdrL = st.border.l;
            q.borderColor = st.border.color.pack();
            if (hasGrad) {
                q.bg0 = st.grad.from.pack();
                q.bg1 = st.grad.to.pack();
                f32 ang = st.grad.angleDeg * 0.0174532925f;
                q.gradX = std::cos(ang); q.gradY = std::sin(ang);
                q.gradMode = st.grad.kind == GradKind::Radial ? 2.0f : 1.0f;
            } else if (!st.useBlur) {
                Color bg = ms.tint.visible() ? Color::lerpOklab(st.fill, ms.tint.withAlpha(1.0f), ms.tint.a) : st.fill;
                q.bg0 = q.bg1 = bg.pack();
            }
            q.opacity = op;
            q.rotRad = rotDeg * 0.0174532925f;
            q.scaleX = sc.x;
            q.scaleY = sc.y;
            q.emissive = ms.glow;
            q.kind = QuadSolid;
            ui.emitQuad(q, ly);
        }
        if (!st.text.empty()) ui.emitTextInRect(st.text, r, st.textStyle, VAlign::Middle, ly);
    }

    if (st.insetShadow.visible()) ui.emitShadow(r, st.insetShadow, rad, true, ly);
    if ((st.showGizmo || state.selected) && (st.resizable || st.rotatable)) {
        if (transformGizmo(ui, id, state, st.bounds, st.snapGrid, st.minSize, st.maxSize)) {
            out.resized = true;
            out.rotated = true;
        }
    }
    return out;
}

ObjectResult object(Context& ui, Str key, ObjectState& state, const ObjectStyle& style) {
    return object(ui, ui.makeId(key), state, style);
}

void objectBoard(Context& ui, Id id, const Style& style, bool showGrid, f32 gridStep, const Context::Fn& children) {
    Color gridCol = ui.theme().dark ? Color::rgba(255, 255, 255, 14) : Color::rgba(0, 0, 0, 14);
    ui.canvas(id, style, [showGrid, gridStep, gridCol](Context& c, Rect r, Rect clip, Vec4 cr, u8 ly) {
        if (!showGrid || gridStep < 6.0f) return;
        for (f32 x = r.x; x <= r.right(); x += gridStep) {
            c.emitLine({ x, r.y }, { x, r.bottom() }, 1.0f, gridCol, clip, cr, ly, 0.5f);
        }
        for (f32 y = r.y; y <= r.bottom(); y += gridStep) {
            c.emitLine({ r.x, y }, { r.right(), y }, 1.0f, gridCol, clip, cr, ly, 0.5f);
        }
    });
    if (children) children();
}

void objectBoard(Context& ui, Str key, const Style& style, bool showGrid, f32 gridStep, const Context::Fn& children) {
    objectBoard(ui, ui.makeId(key), style, showGrid, gridStep, children);
}

}

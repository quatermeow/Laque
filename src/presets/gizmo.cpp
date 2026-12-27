#include <gizmo.h>
#include <algorithm>
#include <cmath>

namespace laque {

namespace {

f32 dot3(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 sub3(Vec3 a, Vec3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
Vec3 add3(Vec3 a, Vec3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
Vec3 mul3(Vec3 a, f32 s) { return { a.x * s, a.y * s, a.z * s }; }
Vec3 cross3(Vec3 a, Vec3 b) {
    return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}
Vec3 norm3(Vec3 a) {
    f32 l = std::sqrt(dot3(a, a));
    return l > 1e-5f ? mul3(a, 1.0f / l) : Vec3{ 0.0f, 0.0f, 0.0f };
}

bool projectPt(Vec3 p, const Mat4& vp, Rect view, Vec2& out) {
    Vec4 clip = vp.mulVec4({ p.x, p.y, p.z, 1.0f });
    if (clip.w <= 0.001f) return false;
    f32 nx = clip.x / clip.w;
    f32 ny = clip.y / clip.w;
    out = { view.x + (nx * 0.5f + 0.5f) * view.w, view.y + (0.5f - ny * 0.5f) * view.h };
    return true;
}

f32 distToSeg(Vec2 p, Vec2 a, Vec2 b) {
    Vec2 ab = { b.x - a.x, b.y - a.y };
    f32 l2 = ab.x * ab.x + ab.y * ab.y;
    if (l2 < 1e-4f) return std::hypot(p.x - a.x, p.y - a.y);
    f32 t = clampf(((p.x - a.x) * ab.x + (p.y - a.y) * ab.y) / l2, 0.0f, 1.0f);
    return std::hypot(p.x - (a.x + ab.x * t), p.y - (a.y + ab.y * t));
}

}

Mat4 Mat4::identity() {
    Mat4 r{};
    r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
    return r;
}

Mat4 Mat4::mul(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int c = 0; c < 4; ++c) {
        for (int row = 0; row < 4; ++row) {
            r.m[c * 4 + row] =
                a.m[0 * 4 + row] * b.m[c * 4 + 0] +
                a.m[1 * 4 + row] * b.m[c * 4 + 1] +
                a.m[2 * 4 + row] * b.m[c * 4 + 2] +
                a.m[3 * 4 + row] * b.m[c * 4 + 3];
        }
    }
    return r;
}

Mat4 Mat4::perspective(f32 fovRad, f32 aspect, f32 zNear, f32 zFar) {
    f32 f = 1.0f / std::tan(fovRad * 0.5f);
    Mat4 r{};
    r.m[0] = f / std::max(aspect, 0.001f);
    r.m[5] = f;
    r.m[10] = -(zFar + zNear) / (zFar - zNear);
    r.m[11] = -1.0f;
    r.m[14] = -(2.0f * zFar * zNear) / (zFar - zNear);
    return r;
}

Mat4 Mat4::lookAt(Vec3 eye, Vec3 target, Vec3 up) {
    Vec3 f = norm3(sub3(target, eye));
    Vec3 s = norm3(cross3(f, up));
    Vec3 u = cross3(s, f);
    Mat4 r = Mat4::identity();
    r.m[0] = s.x; r.m[4] = s.y; r.m[8] = s.z;
    r.m[1] = u.x; r.m[5] = u.y; r.m[9] = u.z;
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
    r.m[12] = -dot3(s, eye);
    r.m[13] = -dot3(u, eye);
    r.m[14] = dot3(f, eye);
    return r;
}

Vec4 Mat4::mulVec4(Vec4 v) const {
    return {
        m[0] * v.x + m[4] * v.y + m[8] * v.z + m[12] * v.w,
        m[1] * v.x + m[5] * v.y + m[9] * v.z + m[13] * v.w,
        m[2] * v.x + m[6] * v.y + m[10] * v.z + m[14] * v.w,
        m[3] * v.x + m[7] * v.y + m[11] * v.z + m[15] * v.w,
    };
}

GizmoResult transformGizmo3D(Context& ui, Id id, Rect viewport, const Mat4& view, const Mat4& proj,
    GizmoMode mode, Vec3& position, Vec3& rotationDeg, Vec3& scale) {
    GizmoResult res{};
    if (viewport.empty()) return res;
    Mat4 vp = Mat4::mul(proj, view);
    Vec2 origin{};
    if (!projectPt(position, vp, viewport, origin)) return res;

    const Vec3 axes[3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
    const Color colors[3] = { Color::hex(0xEF4444), Color::hex(0x22C55E), Color::hex(0x3B82F6) };
    Vec2 tips[3] = {};
    bool valid[3] = {};
    for (int i = 0; i < 3; ++i) {
        valid[i] = projectPt(add3(position, mul3(axes[i], 1.25f)), vp, viewport, tips[i]);
    }

    std::string stKey = "gzax_" + std::to_string(id);
    i32 dragAx = ui.stateStore().getInt(stKey, -1);
    Vec2 mouse = ui.mousePos();
    i32 hovAx = -1;
    f32 bestD = 12.0f;
    for (int i = 0; i < 3; ++i) {
        if (!valid[i]) continue;
        f32 d = distToSeg(mouse, origin, tips[i]);
        if (d < bestD) { bestD = d; hovAx = i; }
    }

    if (dragAx < 0 && hovAx >= 0 && ui.mouseClicked(MouseBtn::Left) && viewport.contains(mouse)) {
        dragAx = hovAx;
    }
    if (dragAx >= 0) {
        if (ui.mouseDown(MouseBtn::Left) && valid[dragAx]) {
            Vec2 dir2 = { tips[dragAx].x - origin.x, tips[dragAx].y - origin.y };
            f32 len = std::hypot(dir2.x, dir2.y);
            if (len > 2.0f) {
                f32 delta = (ui.mouseDelta().x * dir2.x + ui.mouseDelta().y * dir2.y) / (len * len);
                f32 mag = delta * 1.25f;
                if (std::fabs(mag) > 0.0001f) {
                    if (mode == GizmoMode::Translate) {
                        if (dragAx == 0) position.x += mag;
                        else if (dragAx == 1) position.y += mag;
                        else position.z += mag;
                    } else if (mode == GizmoMode::Rotate) {
                        f32 deg = mag * 45.0f;
                        if (dragAx == 0) rotationDeg.x += deg;
                        else if (dragAx == 1) rotationDeg.y += deg;
                        else rotationDeg.z += deg;
                    } else {
                        if (dragAx == 0) scale.x = std::max(0.05f, scale.x + mag);
                        else if (dragAx == 1) scale.y = std::max(0.05f, scale.y + mag);
                        else scale.z = std::max(0.05f, scale.z + mag);
                    }
                    res.changed = true;
                }
            }
            res.active = true;
            res.activeAxis = dragAx;
            ui.requestRedraw();
        } else {
            dragAx = -1;
        }
    }
    ui.stateStore().setInt(stKey, dragAx);

    for (int i = 0; i < 3; ++i) {
        if (!valid[i]) continue;
        bool hot = (dragAx == i || (dragAx < 0 && hovAx == i));
        Color col = hot ? Color::hex(0xFACC15) : colors[i];
        ui.emitLine(origin, tips[i], hot ? 3.2f : 2.2f, col, viewport, {}, 2);
        if (mode == GizmoMode::Scale) {
            ui.emitRect({ tips[i].x - 4.0f, tips[i].y - 4.0f, 8.0f, 8.0f }, col, Radius::all(1.5f), {}, 2);
        } else if (mode == GizmoMode::Rotate) {
            ui.emitRing(origin, 42.0f + static_cast<f32>(i) * 2.0f, hot ? 2.4f : 1.5f, col.withAlpha(0.75f), 28, viewport, {}, 2);
        } else {
            ui.emitCircle(tips[i], hot ? 5.5f : 4.2f, col, 14, viewport, {}, 2);
        }
    }
    ui.emitCircle(origin, 4.5f, Color::white(), 12, viewport, {}, 2);
    return res;
}

i32 viewCube(Context& ui, Id id, Rect rect, const Mat4& view, Vec3& outCamDir) {
    Vec2 cen = { rect.cx(), rect.cy() };
    f32 rad = std::min(rect.w, rect.h) * 0.36f;
    const Vec3 dirs[6] = { { 1,0,0 }, { -1,0,0 }, { 0,1,0 }, { 0,-1,0 }, { 0,0,1 }, { 0,0,-1 } };
    const char* names[6] = { "X", "-X", "Y", "-Y", "Z", "-Z" };
    const Color cols[6] = {
        Color::hex(0xEF4444), Color::hex(0x7F1D1D),
        Color::hex(0x22C55E), Color::hex(0x14532D),
        Color::hex(0x3B82F6), Color::hex(0x1E3A8A),
    };
    ui.emitCircle(cen, rad + 10.0f, Color::rgba(12, 14, 20, 145), 24, {}, {}, 2);
    i32 picked = -1;
    Vec2 mouse = ui.mousePos();
    i32 order[6] = { 0, 1, 2, 3, 4, 5 };
    f32 zs[6] = {};
    for (int i = 0; i < 6; ++i) zs[i] = view.mulVec4({ dirs[i].x, dirs[i].y, dirs[i].z, 0.0f }).z;
    for (int i = 0; i < 6; ++i) {
        for (int j = i + 1; j < 6; ++j) {
            if (zs[order[j]] < zs[order[i]]) std::swap(order[i], order[j]);
        }
    }
    for (int k = 0; k < 6; ++k) {
        int i = order[k];
        Vec4 rv = view.mulVec4({ dirs[i].x, dirs[i].y, dirs[i].z, 0.0f });
        Vec2 p = { cen.x + rv.x * rad, cen.y - rv.y * rad };
        f32 sz = rv.z >= 0.0f ? 10.5f : 7.5f;
        bool hov = std::hypot(mouse.x - p.x, mouse.y - p.y) <= sz + 2.0f;
        ui.emitLine(cen, p, rv.z >= 0.0f ? 2.0f : 1.0f, cols[i].withAlpha(rv.z >= 0.0f ? 0.9f : 0.45f), {}, {}, 2);
        ui.emitCircle(p, hov ? sz + 2.0f : sz, cols[i], 14, {}, {}, 2);
        ui.emitTextCentered(names[i], { p.x - sz, p.y - sz, sz * 2.0f, sz * 2.0f },
            TextStyle{}.sz(8.5f).wt(Weight::Bold).col(Color::white()), {}, 0.0f, 2);
        if (hov && ui.mouseClicked(MouseBtn::Left)) {
            outCamDir = dirs[i];
            picked = i;
        }
    }
    (void)id;
    return picked;
}

}

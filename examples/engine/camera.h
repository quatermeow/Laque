#pragma once

#include "engine.h"
#include <algorithm>
#include <cmath>

namespace eng {

using namespace laque;

inline constexpr f32 kDegToRad = 0.0174532925f;
inline constexpr f32 kNear = 0.2f;

struct V3 {
    f32 x = 0.0f, y = 0.0f, z = 0.0f;
    V3 operator+(const V3& o) const { return { x + o.x, y + o.y, z + o.z }; }
    V3 operator-(const V3& o) const { return { x - o.x, y - o.y, z - o.z }; }
    V3 operator*(f32 s) const { return { x * s, y * s, z * s }; }
};

f32 dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 cross3(V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
f32 len3(V3 a) { return std::sqrt(dot3(a, a)); }
V3 norm3(V3 a) { f32 l = len3(a); return l > 1e-6f ? a * (1.0f / l) : V3{ 0, 1, 0 }; }

V3 rotEulerXYZ(V3 p, Vec3 deg) {
    f32 rx = deg.x * kDegToRad;
    f32 ry = deg.y * kDegToRad;
    f32 rz = deg.z * kDegToRad;
    f32 cx = std::cos(rx), sx = std::sin(rx);
    f32 cy = std::cos(ry), sy = std::sin(ry);
    f32 cz = std::cos(rz), sz = std::sin(rz);
    V3 a{ p.x, p.y * cx - p.z * sx, p.y * sx + p.z * cx };
    V3 b{ a.x * cy + a.z * sy, a.y, -a.x * sy + a.z * cy };
    return { b.x * cz - b.y * sz, b.x * sz + b.y * cz, b.z };
}

V3 invRotEulerXYZ(V3 p, Vec3 deg) {
    f32 rx = -deg.x * kDegToRad;
    f32 ry = -deg.y * kDegToRad;
    f32 rz = -deg.z * kDegToRad;
    f32 cx = std::cos(rx), sx = std::sin(rx);
    f32 cy = std::cos(ry), sy = std::sin(ry);
    f32 cz = std::cos(rz), sz = std::sin(rz);
    V3 a{ p.x * cz - p.y * sz, p.x * sz + p.y * cz, p.z };
    V3 b{ a.x * cy + a.z * sy, a.y, -a.x * sy + a.z * cy };
    return { b.x, b.y * cx - b.z * sx, b.y * sx + b.z * cx };
}

struct Camera {
    V3 pos;
    V3 target;
    V3 right;
    V3 up;
    V3 forward;
    f32 focal;
    Rect vr;

    static Camera build(const EngineState& st, Rect r) {
        Camera c{};
        c.vr = r;
        c.target = { st.camTarget.x, st.camTarget.y, st.camTarget.z };
        f32 cp = std::cos(st.camPitch), sp = std::sin(st.camPitch);
        f32 cy = std::cos(st.camYaw), sy = std::sin(st.camYaw);
        V3 offset{ sy * cp * st.camDist, sp * st.camDist, cy * cp * st.camDist };
        c.pos = c.target + offset;
        c.forward = norm3(c.target - c.pos);
        V3 worldUp{ 0.0f, 1.0f, 0.0f };
        c.right = norm3(cross3(c.forward, worldUp));
        c.up = cross3(c.right, c.forward);
        c.focal = r.h * 0.98f;
        return c;
    }

    V3 toView(V3 w) const {
        V3 d = w - pos;
        return { dot3(d, right), dot3(d, up), dot3(d, forward) };
    }

    Vec2 projView(V3 v) const {
        f32 invZ = 1.0f / std::max(v.z, kNear);
        return { vr.cx() + v.x * invZ * focal, vr.cy() - v.y * invZ * focal };
    }

    bool project(V3 w, Vec2& out, f32& outZ) const {
        V3 v = toView(w);
        outZ = v.z;
        if (v.z < kNear) return false;
        out = projView(v);
        return true;
    }

    V3 rayDir(f32 px, f32 py) const {
        f32 nx = (px - vr.cx()) / focal;
        f32 ny = -(py - vr.cy()) / focal;
        return norm3(forward + right * nx + up * ny);
    }
};

struct RayHit {
    bool hit = false;
    f32 t = 1e9f;
    V3 n = { 0, 1, 0 };
};

RayHit intersectBoxLocal(V3 ro, V3 rd, V3 halfExt) {
    f32 tMin = -1e9f;
    f32 tMax = 1e9f;
    V3 nMin{ 0, 1, 0 };
    auto slab = [&](f32 o, f32 d, f32 h, V3 nNeg, V3 nPos) -> bool {
        if (std::fabs(d) < 1e-6f) return (o >= -h && o <= h);
        f32 inv = 1.0f / d;
        f32 t1 = (-h - o) * inv;
        f32 t2 = (h - o) * inv;
        V3 n = nNeg;
        if (t1 > t2) { std::swap(t1, t2); n = nPos; }
        if (t1 > tMin) { tMin = t1; nMin = n; }
        if (t2 < tMax) tMax = t2;
        return tMin <= tMax;
    };
    if (!slab(ro.x, rd.x, halfExt.x, { -1, 0, 0 }, { 1, 0, 0 })) return {};
    if (!slab(ro.y, rd.y, halfExt.y, { 0, -1, 0 }, { 0, 1, 0 })) return {};
    if (!slab(ro.z, rd.z, halfExt.z, { 0, 0, -1 }, { 0, 0, 1 })) return {};
    if (tMin > 0.001f) return { true, tMin, nMin };
    return {};
}

RayHit intersectSphereLocal(V3 ro, V3 rd, f32 rad) {
    f32 b = dot3(ro, rd);
    f32 c = dot3(ro, ro) - rad * rad;
    f32 disc = b * b - c;
    if (disc < 0.0f) return {};
    f32 t = -b - std::sqrt(disc);
    if (t <= 0.001f) return {};
    return { true, t, norm3(ro + rd * t) };
}

RayHit intersectEntity(const Entity& e, V3 ro, V3 rd) {
    V3 rel = ro - V3{ e.pos.x, e.pos.y, e.pos.z };
    V3 lro = invRotEulerXYZ(rel, e.rot);
    V3 lrd = invRotEulerXYZ(rd, e.rot);
    if (e.meshType == 4) {
        f32 rad = std::max(0.05f, std::min({ e.scale.x, e.scale.y, e.scale.z }) * 0.5f);
        RayHit h = intersectSphereLocal(lro, lrd, rad);
        if (h.hit) h.n = norm3(rotEulerXYZ(h.n, e.rot));
        return h;
    }
    V3 half{ std::max(0.02f, e.scale.x * 0.5f), std::max(0.02f, e.scale.y * 0.5f), std::max(0.02f, e.scale.z * 0.5f) };
    RayHit h = intersectBoxLocal(lro, lrd, half);
    if (h.hit) h.n = norm3(rotEulerXYZ(h.n, e.rot));
    return h;
}

}

#pragma once

#include "ui/internal.h"
#include <cmath>

namespace laque {

struct IconPen {
    ContextImpl& ctx;
    Rect r;
    Rect clip;
    Vec4 clipRad;
    u8 layer;
    Color col;
    u32 packed;
    u32 packedZero;
    f32 scale;
    f32 rotCos = 1.0f;
    f32 rotSin = 0.0f;
    f32 sx = 1.0f;
    f32 sy = 1.0f;
    f32 strokeMul = 1.0f;
    f32 emissive = 0.0f;

    Vec2 map(f32 x, f32 y) const {
        f32 lx = (x - 12.0f) * scale * sx;
        f32 ly = (y - 12.0f) * scale * sy;
        return { r.cx() + lx * rotCos - ly * rotSin, r.cy() + lx * rotSin + ly * rotCos };
    }
    TriVert vert(Vec2 p, u32 c) const {
        return { p.x, p.y, c, clip.x, clip.y, clip.w, clip.h, clipRad.x, clipRad.y, clipRad.z, clipRad.w, emissive };
    }
    void tri(Vec2 a, Vec2 b, Vec2 c, u32 ca, u32 cb, u32 cc) const {
        emitTriRaw(ctx, vert(a, ca), vert(b, cb), vert(c, cc), layer);
    }

    void disc(f32 x, f32 y, f32 rad) const {
        Vec2 center = map(x, y);
        f32 rr = rad * scale * (std::fabs(sx) + std::fabs(sy)) * 0.5f;
        f32 aa = 0.75f;
        const int segs = 12;
        for (int i = 0; i < segs; ++i) {
            f32 a0 = static_cast<f32>(i) * 6.2831853f / segs;
            f32 a1 = static_cast<f32>(i + 1) * 6.2831853f / segs;
            Vec2 d0 = { std::cos(a0), std::sin(a0) };
            Vec2 d1 = { std::cos(a1), std::sin(a1) };
            Vec2 p0 = center + d0 * rr;
            Vec2 p1 = center + d1 * rr;
            Vec2 q0 = center + d0 * (rr + aa);
            Vec2 q1 = center + d1 * (rr + aa);
            tri(center, p0, p1, packed, packed, packed);
            tri(p0, q0, q1, packed, packedZero, packedZero);
            tri(p0, q1, p1, packed, packedZero, packed);
        }
    }

    void line(f32 x0, f32 y0, f32 x1, f32 y1, f32 w = 1.65f) const {
        Vec2 a = map(x0, y0);
        Vec2 b = map(x1, y1);
        Vec2 d = b - a;
        f32 len = std::sqrt(d.x * d.x + d.y * d.y);
        f32 sw = w * strokeMul;
        if (len < 0.001f) { disc(x0, y0, sw * 0.5f); return; }
        Vec2 n = { -d.y / len, d.x / len };
        f32 hw = (sw * scale * (std::fabs(sx) + std::fabs(sy)) * 0.5f) * 0.5f;
        f32 aa = 0.75f;
        Vec2 a0 = a + n * hw; Vec2 a1 = a - n * hw;
        Vec2 b0 = b + n * hw; Vec2 b1 = b - n * hw;
        Vec2 ao0 = a + n * (hw + aa); Vec2 ao1 = a - n * (hw + aa);
        Vec2 bo0 = b + n * (hw + aa); Vec2 bo1 = b - n * (hw + aa);
        tri(a0, b0, b1, packed, packed, packed);
        tri(a0, b1, a1, packed, packed, packed);
        tri(a0, ao0, bo0, packed, packedZero, packedZero);
        tri(a0, bo0, b0, packed, packedZero, packed);
        tri(a1, b1, bo1, packed, packed, packedZero);
        tri(a1, bo1, ao1, packed, packedZero, packedZero);
        disc(x0, y0, sw * 0.5f);
        disc(x1, y1, sw * 0.5f);
    }

    void ring(f32 cx, f32 cy, f32 rad, f32 w = 1.6f, int segs = 18) const {
        for (int i = 0; i < segs; ++i) {
            f32 a0 = static_cast<f32>(i) * 6.2831853f / segs;
            f32 a1 = static_cast<f32>(i + 1) * 6.2831853f / segs;
            line(cx + std::cos(a0) * rad, cy + std::sin(a0) * rad,
                 cx + std::cos(a1) * rad, cy + std::sin(a1) * rad, w);
        }
    }

    void box(f32 x0, f32 y0, f32 x1, f32 y1, f32 w = 1.6f) const {
        line(x0, y0, x1, y0, w); line(x1, y0, x1, y1, w);
        line(x1, y1, x0, y1, w); line(x0, y1, x0, y0, w);
    }

    void fillTri(f32 x0, f32 y0, f32 x1, f32 y1, f32 x2, f32 y2) const {
        tri(map(x0, y0), map(x1, y1), map(x2, y2), packed, packed, packed);
    }

    void poly(const f32* pts, int count, f32 w = 1.6f, bool closed = false) const {
        for (int i = 0; i < count - 1; ++i) {
            line(pts[i * 2], pts[i * 2 + 1], pts[i * 2 + 2], pts[i * 2 + 3], w);
        }
        if (closed && count > 2) {
            line(pts[(count - 1) * 2], pts[(count - 1) * 2 + 1], pts[0], pts[1], w);
        }
    }
};

bool emitExtraIcon(const IconPen& p, Icon icon);

}

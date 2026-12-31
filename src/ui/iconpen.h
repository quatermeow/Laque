#pragma once

#include "ui/internal.h"
#include <cmath>

namespace laque {

namespace {

template <int N>
struct UnitCircleLut {
    f32 cx[N];
    f32 sy[N];
    UnitCircleLut() {
        for (int i = 0; i < N; ++i) {
            f32 a = static_cast<f32>(i) * 6.283185307179586f / static_cast<f32>(N);
            cx[i] = std::cos(a);
            sy[i] = std::sin(a);
        }
    }
};

inline void unitCircleDir(int segs, int i, f32& c, f32& s) {
    static const UnitCircleLut<4> lut4;
    static const UnitCircleLut<6> lut6;
    static const UnitCircleLut<10> lut10;
    static const UnitCircleLut<12> lut12;
    static const UnitCircleLut<14> lut14;
    static const UnitCircleLut<16> lut16;
    static const UnitCircleLut<18> lut18;
    int idx = i % segs;
    switch (segs) {
    case 4: c = lut4.cx[idx]; s = lut4.sy[idx]; return;
    case 6: c = lut6.cx[idx]; s = lut6.sy[idx]; return;
    case 10: c = lut10.cx[idx]; s = lut10.sy[idx]; return;
    case 12: c = lut12.cx[idx]; s = lut12.sy[idx]; return;
    case 14: c = lut14.cx[idx]; s = lut14.sy[idx]; return;
    case 16: c = lut16.cx[idx]; s = lut16.sy[idx]; return;
    case 18: c = lut18.cx[idx]; s = lut18.sy[idx]; return;
    default: {
        f32 a = static_cast<f32>(i) * 6.283185307179586f / static_cast<f32>(segs);
        c = std::cos(a);
        s = std::sin(a);
        return;
    }
    }
}

}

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
    u8* rasterAlpha = nullptr;
    u32 rasterW = 0;
    u32 rasterH = 0;
    u32 rasterStride = 0;

    static void rasterTriAlpha(u8* buf, u32 rw, u32 rh, u32 stride, Vec2 a, Vec2 b, Vec2 c, u8 aa, u8 ab, u8 ac) {
        f32 minX = std::min(a.x, std::min(b.x, c.x));
        f32 minY = std::min(a.y, std::min(b.y, c.y));
        f32 maxX = std::max(a.x, std::max(b.x, c.x));
        f32 maxY = std::max(a.y, std::max(b.y, c.y));
        i32 x0 = static_cast<i32>(std::floor(minX));
        i32 y0 = static_cast<i32>(std::floor(minY));
        i32 x1 = static_cast<i32>(std::ceil(maxX));
        i32 y1 = static_cast<i32>(std::ceil(maxY));
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 >= static_cast<i32>(rw)) x1 = static_cast<i32>(rw) - 1;
        if (y1 >= static_cast<i32>(rh)) y1 = static_cast<i32>(rh) - 1;
        f32 area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        if (std::fabs(area) < 1e-6f) return;
        f32 invA = 1.0f / area;
        for (i32 py = y0; py <= y1; ++py) {
            f32 fy = static_cast<f32>(py) + 0.5f;
            u8* row = buf + static_cast<size_t>(py) * stride;
            for (i32 px = x0; px <= x1; ++px) {
                f32 fx = static_cast<f32>(px) + 0.5f;
                f32 w0 = ((b.x - fx) * (c.y - fy) - (b.y - fy) * (c.x - fx)) * invA;
                f32 w1 = ((c.x - fx) * (a.y - fy) - (c.y - fy) * (a.x - fx)) * invA;
                f32 w2 = 1.0f - w0 - w1;
                if (w0 >= -0.001f && w1 >= -0.001f && w2 >= -0.001f) {
                    f32 cov = w0 * static_cast<f32>(aa) + w1 * static_cast<f32>(ab) + w2 * static_cast<f32>(ac);
                    u8 v = cov <= 0.0f ? 0u : (cov >= 255.0f ? 255u : static_cast<u8>(cov + 0.5f));
                    if (v > row[px]) row[px] = v;
                }
            }
        }
    }

    Vec2 map(f32 x, f32 y) const {
        f32 lx = (x - 12.0f) * scale * sx;
        f32 ly = (y - 12.0f) * scale * sy;
        return { r.cx() + lx * rotCos - ly * rotSin, r.cy() + lx * rotSin + ly * rotCos };
    }
    void pushTri(TriVert*& dst, Vec2 a, Vec2 b, Vec2 c, u32 ca, u32 cb, u32 cc) const {
        if (rasterAlpha) {
            rasterTriAlpha(rasterAlpha, rasterW, rasterH, rasterStride, a, b, c,
                static_cast<u8>(ca >> 24), static_cast<u8>(cb >> 24), static_cast<u8>(cc >> 24));
            return;
        }
        dst[0] = { a.x, a.y, ca, clip.x, clip.y, clip.w, clip.h, clipRad.x, clipRad.y, clipRad.z, clipRad.w, emissive };
        dst[1] = { b.x, b.y, cb, clip.x, clip.y, clip.w, clip.h, clipRad.x, clipRad.y, clipRad.z, clipRad.w, emissive };
        dst[2] = { c.x, c.y, cc, clip.x, clip.y, clip.w, clip.h, clipRad.x, clipRad.y, clipRad.z, clipRad.w, emissive };
        dst += 3;
    }
    TriVert* allocTris(u32 triCount) const {
        if (rasterAlpha) return nullptr;
        u8 l = layer >= kMaxLayers ? kMaxLayers - 1 : layer;
        LayerBuckets& bk = ctx.buckets[l];
        u32 offset = static_cast<u32>(bk.tris.size());
        u32 vertCount = triCount * 3u;
        bk.tris.resize(offset + vertCount);
        if (!bk.cmds.empty() && bk.cmds.back().kind == CmdKind::Tris && bk.cmds.back().layer == l) {
            bk.cmds.back().count += vertCount;
        } else {
            DrawCmd cmd{};
            cmd.kind = CmdKind::Tris;
            cmd.layer = l;
            cmd.offset = offset;
            cmd.count = vertCount;
            bk.cmds.push_back(cmd);
        }
        return bk.tris.data() + offset;
    }
    void tri(Vec2 a, Vec2 b, Vec2 c, u32 ca, u32 cb, u32 cc) const {
        TriVert* dst = allocTris(1u);
        pushTri(dst, a, b, c, ca, cb, cc);
    }

    void disc(f32 x, f32 y, f32 rad) const {
        Vec2 center = map(x, y);
        f32 rr = rad * scale * (std::fabs(sx) + std::fabs(sy)) * 0.5f;
        f32 aa = 0.75f;
        int segs = rr <= 1.6f ? 4 : (rr <= 3.0f ? 6 : 10);
        TriVert* dst = allocTris(static_cast<u32>(segs * 3));
        f32 c0 = 0.0f, s0 = 0.0f;
        unitCircleDir(segs, 0, c0, s0);
        Vec2 p0 = { center.x + c0 * rr, center.y + s0 * rr };
        Vec2 q0 = { center.x + c0 * (rr + aa), center.y + s0 * (rr + aa) };
        for (int i = 0; i < segs; ++i) {
            f32 c1 = 0.0f, s1 = 0.0f;
            unitCircleDir(segs, i + 1, c1, s1);
            Vec2 p1 = { center.x + c1 * rr, center.y + s1 * rr };
            Vec2 q1 = { center.x + c1 * (rr + aa), center.y + s1 * (rr + aa) };
            pushTri(dst, center, p0, p1, packed, packed, packed);
            pushTri(dst, p0, q0, q1, packed, packedZero, packedZero);
            pushTri(dst, p0, q1, p1, packed, packedZero, packed);
            p0 = p1;
            q0 = q1;
        }
    }

    void lineNoCap(f32 x0, f32 y0, f32 x1, f32 y1, f32 w = 1.65f) const {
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
        TriVert* dst = allocTris(6u);
        pushTri(dst, a0, b0, b1, packed, packed, packed);
        pushTri(dst, a0, b1, a1, packed, packed, packed);
        pushTri(dst, a0, ao0, bo0, packed, packedZero, packedZero);
        pushTri(dst, a0, bo0, b0, packed, packedZero, packedZero);
        pushTri(dst, a1, b1, bo1, packed, packed, packedZero);
        pushTri(dst, a1, bo1, ao1, packed, packedZero, packedZero);
    }

    void line(f32 x0, f32 y0, f32 x1, f32 y1, f32 w = 1.65f) const {
        f32 sw = w * strokeMul;
        lineNoCap(x0, y0, x1, y1, w);
        disc(x0, y0, sw * 0.5f);
        disc(x1, y1, sw * 0.5f);
    }

    void ring(f32 cx, f32 cy, f32 rad, f32 w = 1.6f, int segs = 16) const {
        f32 sAvg = scale * (std::fabs(sx) + std::fabs(sy)) * 0.5f;
        f32 rr = rad * sAvg;
        f32 hw = (w * strokeMul * sAvg) * 0.5f;
        f32 aa = 0.75f;
        f32 rIn = rr - hw > 0.0f ? rr - hw : 0.0f;
        f32 rInAA = rIn - aa > 0.0f ? rIn - aa : 0.0f;
        f32 rOut = rr + hw;
        f32 rOutAA = rOut + aa;
        Vec2 center = map(cx, cy);
        TriVert* dst = allocTris(static_cast<u32>(segs * 6));
        f32 c0 = 0.0f, s0 = 0.0f;
        unitCircleDir(segs, 0, c0, s0);
        Vec2 d0 = { c0, s0 };
        Vec2 i0 = center + d0 * rIn;
        Vec2 o0 = center + d0 * rOut;
        Vec2 ia0 = center + d0 * rInAA;
        Vec2 oa0 = center + d0 * rOutAA;
        for (int i = 0; i < segs; ++i) {
            f32 c1 = 0.0f, s1 = 0.0f;
            unitCircleDir(segs, i + 1, c1, s1);
            Vec2 d1 = { c1, s1 };
            Vec2 i1 = center + d1 * rIn;
            Vec2 o1 = center + d1 * rOut;
            Vec2 ia1 = center + d1 * rInAA;
            Vec2 oa1 = center + d1 * rOutAA;
            pushTri(dst, i0, o0, o1, packed, packed, packed);
            pushTri(dst, i0, o1, i1, packed, packed, packed);
            pushTri(dst, o0, oa0, oa1, packed, packedZero, packedZero);
            pushTri(dst, o0, oa1, o1, packed, packedZero, packedZero);
            pushTri(dst, ia0, i0, i1, packedZero, packed, packed);
            pushTri(dst, ia0, i1, ia1, packedZero, packed, packedZero);
            i0 = i1; o0 = o1; ia0 = ia1; oa0 = oa1;
        }
    }

    void box(f32 x0, f32 y0, f32 x1, f32 y1, f32 w = 1.6f) const {
        const f32 pts[] = { x0, y0, x1, y0, x1, y1, x0, y1 };
        poly(pts, 4, w, true);
    }

    void fillTri(f32 x0, f32 y0, f32 x1, f32 y1, f32 x2, f32 y2) const {
        tri(map(x0, y0), map(x1, y1), map(x2, y2), packed, packed, packed);
    }

    void poly(const f32* pts, int count, f32 w = 1.6f, bool closed = false) const {
        f32 sw = w * strokeMul;
        for (int i = 0; i < count - 1; ++i) {
            lineNoCap(pts[i * 2], pts[i * 2 + 1], pts[i * 2 + 2], pts[i * 2 + 3], w);
        }
        if (closed && count > 2) {
            lineNoCap(pts[(count - 1) * 2], pts[(count - 1) * 2 + 1], pts[0], pts[1], w);
        }
        for (int i = 0; i < count; ++i) {
            disc(pts[i * 2], pts[i * 2 + 1], sw * 0.5f);
        }
    }
};

bool emitExtraIcon(const IconPen& p, Icon icon);
void emitIconShapes(const IconPen& p, Icon icon);

}

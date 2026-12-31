#include <context.h>
#include <path.h>
#include <cmath>

namespace laque {

namespace {

constexpr f32 kPi = 3.1415926535f;
constexpr f32 kTwoPi = 6.2831853071f;

f32 signedArea(const std::vector<Vec2>& v) {
    f32 a = 0.0f;
    size_t n = v.size();
    for (size_t i = 0; i < n; ++i) {
        const Vec2& p = v[i];
        const Vec2& q = v[(i + 1) % n];
        a += p.x * q.y - q.x * p.y;
    }
    return a * 0.5f;
}

f32 cross2(Vec2 a, Vec2 b, Vec2 c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

bool pointInTri(Vec2 p, Vec2 a, Vec2 b, Vec2 c) {
    f32 c1 = cross2(a, b, p);
    f32 c2 = cross2(b, c, p);
    f32 c3 = cross2(c, a, p);
    bool hasNeg = (c1 < -1e-4f) || (c2 < -1e-4f) || (c3 < -1e-4f);
    bool hasPos = (c1 > 1e-4f) || (c2 > 1e-4f) || (c3 > 1e-4f);
    return !(hasNeg && hasPos);
}

void cleanPolygon(const std::vector<Vec2>& src, std::vector<Vec2>& dst) {
    dst.clear();
    dst.reserve(src.size());
    for (size_t i = 0; i < src.size(); ++i) {
        if (!dst.empty()) {
            Vec2 d = src[i] - dst.back();
            if (d.x * d.x + d.y * d.y < 1e-3f) continue;
        }
        dst.push_back(src[i]);
    }
    if (dst.size() > 1) {
        Vec2 d = dst.front() - dst.back();
        if (d.x * d.x + d.y * d.y < 1e-3f) dst.pop_back();
    }
}

bool isConvexCcw(const std::vector<Vec2>& poly) {
    size_t n = poly.size();
    if (n < 3) return false;
    for (size_t i = 0; i < n; ++i) {
        if (cross2(poly[i], poly[(i + 1) % n], poly[(i + 2) % n]) < -1e-4f) return false;
    }
    return true;
}

void triangulate(const std::vector<Vec2>& raw, std::vector<Vec2>& poly, std::vector<u32>& outIdx) {
    outIdx.clear();
    cleanPolygon(raw, poly);
    size_t pn = poly.size();
    if (pn < 3) return;
    if (signedArea(poly) < 0.0f) {
        for (size_t i = 0; i < pn / 2; ++i) {
            Vec2 tmp = poly[i];
            poly[i] = poly[pn - 1 - i];
            poly[pn - 1 - i] = tmp;
        }
    }

    if (isConvexCcw(poly)) {
        outIdx.reserve((pn - 2) * 3);
        for (u32 i = 1; i + 1 < static_cast<u32>(pn); ++i) {
            outIdx.push_back(0);
            outIdx.push_back(i);
            outIdx.push_back(i + 1);
        }
        return;
    }

    static thread_local std::vector<u32> idx;
    idx.resize(pn);
    for (size_t i = 0; i < pn; ++i) idx[i] = static_cast<u32>(i);

    size_t guard = pn * pn + 16;
    while (idx.size() > 3 && guard-- > 0) {
        bool clipped = false;
        size_t n = idx.size();
        for (size_t i = 0; i < n; ++i) {
            u32 i0 = idx[(i + n - 1) % n];
            u32 i1 = idx[i];
            u32 i2 = idx[(i + 1) % n];
            Vec2 a = poly[i0];
            Vec2 b = poly[i1];
            Vec2 c = poly[i2];
            if (cross2(a, b, c) <= 1e-4f) continue;

            bool empty = true;
            for (size_t j = 0; j < n; ++j) {
                u32 ij = idx[j];
                if (ij == i0 || ij == i1 || ij == i2) continue;
                if (pointInTri(poly[ij], a, b, c)) {
                    empty = false;
                    break;
                }
            }
            if (!empty) continue;

            outIdx.push_back(i0);
            outIdx.push_back(i1);
            outIdx.push_back(i2);
            idx.erase(idx.begin() + static_cast<std::ptrdiff_t>(i));
            clipped = true;
            break;
        }
        if (!clipped) break;
    }

    if (idx.size() == 3) {
        outIdx.push_back(idx[0]);
        outIdx.push_back(idx[1]);
        outIdx.push_back(idx[2]);
    }
}

TriVert makeVert(Vec2 p, Color c, Rect clip, Vec4 clipRad, f32 emissive) {
    return { p.x, p.y, c.pack(), clip.x, clip.y, clip.w, clip.h, clipRad.x, clipRad.y, clipRad.z, clipRad.w, emissive };
}

void emitSegAA(Context& ui, Vec2 a, Vec2 b, f32 hw, f32 aa, Color c, Rect clip, Vec4 clipRad, f32 emissive, u8 layer) {
    Vec2 d = b - a;
    f32 len = std::sqrt(d.x * d.x + d.y * d.y);
    if (len < 1e-3f) return;
    Vec2 n{ -d.y / len, d.x / len };
    Color z = c.withAlpha(0.0f);
    Vec2 a0 = a + n * hw;
    Vec2 a1 = a - n * hw;
    Vec2 b0 = b + n * hw;
    Vec2 b1 = b - n * hw;
    Vec2 ao0 = a + n * (hw + aa);
    Vec2 ao1 = a - n * (hw + aa);
    Vec2 bo0 = b + n * (hw + aa);
    Vec2 bo1 = b - n * (hw + aa);

    ui.emitTri(makeVert(a0, c, clip, clipRad, emissive), makeVert(b0, c, clip, clipRad, emissive), makeVert(b1, c, clip, clipRad, emissive), layer);
    ui.emitTri(makeVert(a0, c, clip, clipRad, emissive), makeVert(b1, c, clip, clipRad, emissive), makeVert(a1, c, clip, clipRad, emissive), layer);
    if (aa > 0.01f) {
        ui.emitTri(makeVert(a0, c, clip, clipRad, emissive), makeVert(ao0, z, clip, clipRad, emissive), makeVert(bo0, z, clip, clipRad, emissive), layer);
        ui.emitTri(makeVert(a0, c, clip, clipRad, emissive), makeVert(bo0, z, clip, clipRad, emissive), makeVert(b0, c, clip, clipRad, emissive), layer);
        ui.emitTri(makeVert(a1, c, clip, clipRad, emissive), makeVert(b1, c, clip, clipRad, emissive), makeVert(bo1, z, clip, clipRad, emissive), layer);
        ui.emitTri(makeVert(a1, c, clip, clipRad, emissive), makeVert(bo1, z, clip, clipRad, emissive), makeVert(ao1, z, clip, clipRad, emissive), layer);
    }
}

void emitCap(Context& ui, Vec2 center, f32 rad, f32 aa, Color c, Rect clip, Vec4 clipRad, f32 emissive, u8 layer) {
    const int segs = 10;
    Color z = c.withAlpha(0.0f);
    for (int i = 0; i < segs; ++i) {
        f32 a0 = static_cast<f32>(i) * kTwoPi / segs;
        f32 a1 = static_cast<f32>(i + 1) * kTwoPi / segs;
        Vec2 d0{ std::cos(a0), std::sin(a0) };
        Vec2 d1{ std::cos(a1), std::sin(a1) };
        Vec2 p0 = center + d0 * rad;
        Vec2 p1 = center + d1 * rad;
        ui.emitTri(makeVert(center, c, clip, clipRad, emissive), makeVert(p0, c, clip, clipRad, emissive), makeVert(p1, c, clip, clipRad, emissive), layer);
        if (aa > 0.01f) {
            Vec2 q0 = center + d0 * (rad + aa);
            Vec2 q1 = center + d1 * (rad + aa);
            ui.emitTri(makeVert(p0, c, clip, clipRad, emissive), makeVert(q0, z, clip, clipRad, emissive), makeVert(q1, z, clip, clipRad, emissive), layer);
            ui.emitTri(makeVert(p0, c, clip, clipRad, emissive), makeVert(q1, z, clip, clipRad, emissive), makeVert(p1, c, clip, clipRad, emissive), layer);
        }
    }
}

}

void Path::clear() {
    pts.clear();
    closed = false;
}

Path& Path::moveTo(Vec2 p) {
    pts.clear();
    closed = false;
    pts.push_back(p);
    return *this;
}

Path& Path::moveTo(f32 x, f32 y) {
    return moveTo({ x, y });
}

Path& Path::lineTo(Vec2 p) {
    pts.push_back(p);
    return *this;
}

Path& Path::lineTo(f32 x, f32 y) {
    return lineTo({ x, y });
}

Path& Path::quadTo(Vec2 c, Vec2 p, i32 steps) {
    if (pts.empty()) return moveTo(p);
    Vec2 s = pts.back();
    i32 n = steps < 2 ? 2 : steps;
    for (i32 i = 1; i <= n; ++i) {
        f32 t = static_cast<f32>(i) / static_cast<f32>(n);
        f32 u = 1.0f - t;
        pts.push_back({
            u * u * s.x + 2.0f * u * t * c.x + t * t * p.x,
            u * u * s.y + 2.0f * u * t * c.y + t * t * p.y,
        });
    }
    return *this;
}

Path& Path::cubicTo(Vec2 c1, Vec2 c2, Vec2 p, i32 steps) {
    if (pts.empty()) return moveTo(p);
    Vec2 s = pts.back();
    i32 n = steps < 2 ? 2 : steps;
    for (i32 i = 1; i <= n; ++i) {
        f32 t = static_cast<f32>(i) / static_cast<f32>(n);
        f32 u = 1.0f - t;
        f32 u2 = u * u;
        f32 t2 = t * t;
        pts.push_back({
            u2 * u * s.x + 3.0f * u2 * t * c1.x + 3.0f * u * t2 * c2.x + t2 * t * p.x,
            u2 * u * s.y + 3.0f * u2 * t * c1.y + 3.0f * u * t2 * c2.y + t2 * t * p.y,
        });
    }
    return *this;
}

Path& Path::circle(Vec2 center, f32 radius, i32 segs) {
    return ellipse(center, radius, radius, segs);
}

Path& Path::ellipse(Vec2 center, f32 rx, f32 ry, i32 segs) {
    clear();
    i32 n = segs < 6 ? 6 : segs;
    pts.reserve(static_cast<size_t>(n));
    for (i32 i = 0; i < n; ++i) {
        f32 a = static_cast<f32>(i) * kTwoPi / static_cast<f32>(n);
        pts.push_back({ center.x + std::cos(a) * rx, center.y + std::sin(a) * ry });
    }
    closed = true;
    return *this;
}

Path& Path::roundedRect(Rect r, f32 radius, i32 cornerSegs) {
    clear();
    f32 rad = clampf(radius, 0.0f, std::min(r.w, r.h) * 0.5f);
    i32 n = cornerSegs < 2 ? 2 : cornerSegs;
    struct Corner { f32 cx, cy, start; };
    const Corner cs[] = {
        { r.right() - rad, r.y + rad, -kPi * 0.5f },
        { r.right() - rad, r.bottom() - rad, 0.0f },
        { r.x + rad, r.bottom() - rad, kPi * 0.5f },
        { r.x + rad, r.y + rad, kPi },
    };
    for (const auto& c : cs) {
        for (i32 i = 0; i <= n; ++i) {
            f32 a = c.start + (kPi * 0.5f) * static_cast<f32>(i) / static_cast<f32>(n);
            pts.push_back({ c.cx + std::cos(a) * rad, c.cy + std::sin(a) * rad });
        }
    }
    closed = true;
    return *this;
}

Path& Path::close() {
    closed = true;
    return *this;
}

void Path::fill(Context& ui, Color color, Rect clip, u8 layer, Vec4 clipRad, f32 emissive) const {
    if (!color.visible() || pts.size() < 3) return;
    static thread_local std::vector<Vec2> poly;
    static thread_local std::vector<u32> idx;
    triangulate(pts, poly, idx);
    for (size_t i = 0; i + 2 < idx.size(); i += 3) {
        ui.emitTri(makeVert(poly[idx[i]], color, clip, clipRad, emissive),
                   makeVert(poly[idx[i + 1]], color, clip, clipRad, emissive),
                   makeVert(poly[idx[i + 2]], color, clip, clipRad, emissive), layer);
    }
    for (size_t i = 0; i < poly.size(); ++i) {
        emitSegAA(ui, poly[i], poly[(i + 1) % poly.size()], 0.25f, 0.55f, color, clip, clipRad, emissive, layer);
    }
}

void Path::fillGrad(Context& ui, Vec2 p0, Vec2 p1, Color c0, Color c1, Rect clip, u8 layer, Vec4 clipRad, f32 emissive) const {
    if ((!c0.visible() && !c1.visible()) || pts.size() < 3) return;
    static thread_local std::vector<Vec2> poly;
    static thread_local std::vector<u32> idx;
    triangulate(pts, poly, idx);
    Vec2 d = p1 - p0;
    f32 len2 = d.x * d.x + d.y * d.y;
    auto sample = [&](Vec2 p) -> Color {
        if (len2 < 1e-4f) return c0;
        f32 t = clampf(((p.x - p0.x) * d.x + (p.y - p0.y) * d.y) / len2, 0.0f, 1.0f);
        return Color::lerp(c0, c1, t);
    };
    for (size_t i = 0; i + 2 < idx.size(); i += 3) {
        Vec2 a = poly[idx[i]];
        Vec2 b = poly[idx[i + 1]];
        Vec2 c = poly[idx[i + 2]];
        ui.emitTri(makeVert(a, sample(a), clip, clipRad, emissive),
                   makeVert(b, sample(b), clip, clipRad, emissive),
                   makeVert(c, sample(c), clip, clipRad, emissive), layer);
    }
}

void Path::fillRadial(Context& ui, Vec2 center, f32 radius, Color inner, Color outer, Rect clip, u8 layer, Vec4 clipRad, f32 emissive) const {
    if ((!inner.visible() && !outer.visible()) || pts.size() < 3) return;
    static thread_local std::vector<Vec2> poly;
    static thread_local std::vector<u32> idx;
    triangulate(pts, poly, idx);
    f32 invR = radius > 0.01f ? 1.0f / radius : 0.0f;
    auto sample = [&](Vec2 p) -> Color {
        Vec2 d = p - center;
        f32 t = clampf(std::sqrt(d.x * d.x + d.y * d.y) * invR, 0.0f, 1.0f);
        return Color::lerp(inner, outer, t);
    };
    for (size_t i = 0; i + 2 < idx.size(); i += 3) {
        Vec2 a = poly[idx[i]];
        Vec2 b = poly[idx[i + 1]];
        Vec2 c = poly[idx[i + 2]];
        ui.emitTri(makeVert(a, sample(a), clip, clipRad, emissive),
                   makeVert(b, sample(b), clip, clipRad, emissive),
                   makeVert(c, sample(c), clip, clipRad, emissive), layer);
    }
}

void Path::stroke(Context& ui, f32 width, Color color, Rect clip, u8 layer, f32 aa, Vec4 clipRad, f32 emissive) const {
    if (!color.visible() || pts.size() < 2 || width <= 0.0f) return;
    f32 hw = width * 0.5f;
    size_t count = closed ? pts.size() : pts.size() - 1;
    for (size_t i = 0; i < count; ++i) {
        emitSegAA(ui, pts[i], pts[(i + 1) % pts.size()], hw, aa, color, clip, clipRad, emissive, layer);
    }
    if (hw >= 0.75f) {
        for (size_t i = 0; i < pts.size(); ++i) {
            emitCap(ui, pts[i], hw, aa, color, clip, clipRad, emissive, layer);
        }
    }
}

}

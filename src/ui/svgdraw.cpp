#include <context.h>
#include <path.h>
#include <svg.h>
#include <algorithm>
#include <cmath>

namespace laque {

namespace svg {

SvgMat computeViewTransform(const SvgDoc& doc, Rect dst) {
    if (dst.w <= 0.0f || dst.h <= 0.0f) return SvgMat::identity();
    Vec2 nat = doc.size();
    f32 sx = doc.hasViewBox ? doc.viewBox.x : 0.0f;
    f32 sy = doc.hasViewBox ? doc.viewBox.y : 0.0f;
    f32 sw = doc.hasViewBox ? doc.viewBox.w : nat.x;
    f32 sh = doc.hasViewBox ? doc.viewBox.h : nat.y;
    if (sw <= 0.0f || sh <= 0.0f) return { 1, 0, 0, 1, dst.x, dst.y };
    f32 rx = dst.w / sw, ry = dst.h / sh;
    if (doc.aspect == SvgAspect::None) {
        return { rx, 0, 0, ry, dst.x - sx * rx, dst.y - sy * ry };
    }
    f32 sc = (doc.aspect == SvgAspect::Slice) ? std::max(rx, ry) : std::min(rx, ry);
    f32 ox = dst.x + (dst.w - sw * sc) * 0.5f - sx * sc;
    f32 oy = dst.y + (dst.h - sh * sc) * 0.5f - sy * sc;
    return { sc, 0, 0, sc, ox, oy };
}

Color sampleGrad(const SvgDoc&, const SvgGrad& g, Vec2 localPt, Rect bbox) {
    if (g.stops.empty()) return Color::black();
    if (g.stops.size() == 1) return g.stops[0].color;
    Vec2 p = localPt;
    if (!g.userSpace && bbox.w > 1e-4f && bbox.h > 1e-4f) {
        p = { (localPt.x - bbox.x) / bbox.w, (localPt.y - bbox.y) / bbox.h };
    }
    f32 t = 0.0f;
    if (g.kind == SvgGradKind::Linear) {
        f32 dx = g.x2 - g.x1, dy = g.y2 - g.y1;
        f32 l2 = dx * dx + dy * dy;
        t = l2 > 1e-6f ? ((p.x - g.x1) * dx + (p.y - g.y1) * dy) / l2 : 0.0f;
    } else {
        f32 dx = p.x - g.cx, dy = p.y - g.cy;
        t = g.r > 1e-5f ? std::sqrt(dx * dx + dy * dy) / g.r : 0.0f;
    }
    if (g.spread == SvgSpread::Repeat) {
        t = t - std::floor(t);
    } else if (g.spread == SvgSpread::Reflect) {
        t = std::fmod(std::fabs(t), 2.0f);
        if (t > 1.0f) t = 2.0f - t;
    } else {
        t = clampf(t, 0.0f, 1.0f);
    }
    if (t <= g.stops.front().offset) return g.stops.front().color;
    if (t >= g.stops.back().offset) return g.stops.back().color;
    for (size_t i = 1; i < g.stops.size(); ++i) {
        if (t <= g.stops[i].offset) {
            const SvgStop& a = g.stops[i - 1];
            const SvgStop& b = g.stops[i];
            f32 span = b.offset - a.offset;
            f32 u = span > 1e-5f ? (t - a.offset) / span : 0.0f;
            return {
                a.color.r + (b.color.r - a.color.r) * u,
                a.color.g + (b.color.g - a.color.g) * u,
                a.color.b + (b.color.b - a.color.b) * u,
                a.color.a + (b.color.a - a.color.a) * u
            };
        }
    }
    return g.stops.back().color;
}

}

namespace {

struct Edge2D {
    f32 minY, maxY, xAtMinY, dxDy;
    i32 dir;
};

struct ScanHit { f32 x; i32 dir; };

void buildEdges(const std::vector<SvgSubPath>& sps, const SvgMat& xf, std::vector<Edge2D>& edges, Rect& localBox, Rect& devBox) {
    edges.clear();
    bool hasL = false, hasD = false;
    for (const auto& sp : sps) {
        size_t n = sp.pts.size();
        if (n < 2) continue;
        size_t cnt = sp.closed ? n : n - 1;
        for (size_t i = 0; i < cnt; ++i) {
            Vec2 lp0 = sp.pts[i], lp1 = sp.pts[(i + 1) % n];
            if (!hasL) { localBox = { lp0.x, lp0.y, 0, 0 }; hasL = true; }
            else {
                f32 x0 = std::min(localBox.x, lp0.x), y0 = std::min(localBox.y, lp0.y);
                f32 x1 = std::max(localBox.right(), lp0.x), y1 = std::max(localBox.bottom(), lp0.y);
                localBox = { x0, y0, x1 - x0, y1 - y0 };
            }
            Vec2 p0 = xf.map(lp0), p1 = xf.map(lp1);
            if (!hasD) { devBox = { p0.x, p0.y, 0, 0 }; hasD = true; }
            else {
                f32 x0 = std::min(devBox.x, p0.x), y0 = std::min(devBox.y, p0.y);
                f32 x1 = std::max(devBox.right(), p0.x), y1 = std::max(devBox.bottom(), p0.y);
                devBox = { x0, y0, x1 - x0, y1 - y0 };
            }
            f32 dy = p1.y - p0.y;
            if (std::fabs(dy) <= 1e-4f) continue;
            if (p0.y < p1.y) edges.push_back({ p0.y, p1.y, p0.x, (p1.x - p0.x) / dy, 1 });
            else edges.push_back({ p1.y, p0.y, p1.x, (p0.x - p1.x) / (-dy), -1 });
        }
    }
    std::sort(edges.begin(), edges.end(), [](const Edge2D& a, const Edge2D& b) { return a.minY < b.minY; });
}

void collectScanHits(const std::vector<Edge2D>& sortedEdges, f32 py, std::vector<ScanHit>& hits) {
    hits.clear();
    for (const auto& e : sortedEdges) {
        if (e.minY > py) break;
        if (e.maxY <= py) continue;
        hits.push_back({ e.xAtMinY + (py - e.minY) * e.dxDy, e.dir });
    }
    std::sort(hits.begin(), hits.end(), [](const ScanHit& a, const ScanHit& b) { return a.x < b.x; });
}

void blendPixel(u8* dst, Color src, f32 cov) {
    f32 sa = clampf(src.a * cov, 0.0f, 1.0f);
    if (sa <= 0.001f) return;
    f32 dr = dst[0] / 255.0f, dg = dst[1] / 255.0f, db = dst[2] / 255.0f, da = dst[3] / 255.0f;
    f32 oa = sa + da * (1.0f - sa);
    f32 inv = oa > 1e-5f ? 1.0f / oa : 0.0f;
    dst[0] = static_cast<u8>(clampf((src.r * sa + dr * da * (1.0f - sa)) * inv, 0.0f, 1.0f) * 255.0f + 0.5f);
    dst[1] = static_cast<u8>(clampf((src.g * sa + dg * da * (1.0f - sa)) * inv, 0.0f, 1.0f) * 255.0f + 0.5f);
    dst[2] = static_cast<u8>(clampf((src.b * sa + db * da * (1.0f - sa)) * inv, 0.0f, 1.0f) * 255.0f + 0.5f);
    dst[3] = static_cast<u8>(clampf(oa, 0.0f, 1.0f) * 255.0f + 0.5f);
}

SvgMat invertMat(const SvgMat& m) {
    f32 det = m.a * m.d - m.b * m.c;
    if (std::fabs(det) < 1e-6f) return SvgMat::identity();
    f32 id = 1.0f / det;
    return { m.d * id, -m.b * id, -m.c * id, m.a * id, (m.c * m.f - m.d * m.e) * id, (m.b * m.e - m.a * m.f) * id };
}

void strokeSegBox(std::vector<f32>& cov, i32 bx0, i32 by0, i32 bw, i32 bh, Vec2 a, Vec2 b, f32 halfW, SvgLineCap cap) {
    f32 pad = halfW + 1.5f;
    i32 x0 = std::max(bx0, static_cast<i32>(std::floor(std::min(a.x, b.x) - pad)));
    i32 y0 = std::max(by0, static_cast<i32>(std::floor(std::min(a.y, b.y) - pad)));
    i32 x1 = std::min(bx0 + bw - 1, static_cast<i32>(std::ceil(std::max(a.x, b.x) + pad)));
    i32 y1 = std::min(by0 + bh - 1, static_cast<i32>(std::ceil(std::max(a.y, b.y) + pad)));
    f32 vx = b.x - a.x, vy = b.y - a.y;
    f32 len2 = vx * vx + vy * vy;
    f32 len = std::sqrt(len2);
    for (i32 y = y0; y <= y1; ++y) {
        f32* row = cov.data() + static_cast<size_t>(y - by0) * bw;
        for (i32 x = x0; x <= x1; ++x) {
            f32 px = static_cast<f32>(x) + 0.5f, py = static_cast<f32>(y) + 0.5f;
            f32 d = 0.0f;
            if (len < 1e-4f) {
                d = std::hypot(px - a.x, py - a.y);
            } else {
                f32 t = ((px - a.x) * vx + (py - a.y) * vy) / len2;
                if (cap == SvgLineCap::Butt && (t < 0.0f || t > 1.0f)) continue;
                if (cap == SvgLineCap::Square) {
                    f32 ext = halfW / len;
                    if (t < -ext || t > 1.0f + ext) continue;
                }
                t = clampf(t, 0.0f, 1.0f);
                d = std::hypot(px - (a.x + vx * t), py - (a.y + vy * t));
            }
            f32 c = clampf(halfW + 0.5f - d, 0.0f, 1.0f);
            if (c > row[x - bx0]) row[x - bx0] = c;
        }
    }
}

void strokeJointBox(std::vector<f32>& cov, i32 bx0, i32 by0, i32 bw, i32 bh, Vec2 p, f32 halfW) {
    f32 pad = halfW + 1.5f;
    i32 x0 = std::max(bx0, static_cast<i32>(std::floor(p.x - pad)));
    i32 y0 = std::max(by0, static_cast<i32>(std::floor(p.y - pad)));
    i32 x1 = std::min(bx0 + bw - 1, static_cast<i32>(std::ceil(p.x + pad)));
    i32 y1 = std::min(by0 + bh - 1, static_cast<i32>(std::ceil(p.y + pad)));
    for (i32 y = y0; y <= y1; ++y) {
        f32* row = cov.data() + static_cast<size_t>(y - by0) * bw;
        for (i32 x = x0; x <= x1; ++x) {
            f32 c = clampf(halfW + 0.5f - std::hypot(x + 0.5f - p.x, y + 0.5f - p.y), 0.0f, 1.0f);
            if (c > row[x - bx0]) row[x - bx0] = c;
        }
    }
}

void buildClipMask(const SvgClipPath& cp, const SvgMat& vt, i32 x0, i32 y0, i32 w, i32 h,
    std::vector<Edge2D>& edges, std::vector<ScanHit>& hits, std::vector<f32>& outMask) {
    outMask.assign(static_cast<size_t>(w) * h, 0.0f);
    Rect lb{}, db{};
    buildEdges(cp.subpaths, SvgMat::mul(vt, cp.xform), edges, lb, db);
    if (edges.empty()) return;
    for (i32 y = 0; y < h; ++y) {
        collectScanHits(edges, static_cast<f32>(y0 + y) + 0.5f, hits);
        i32 wnd = 0;
        f32* row = outMask.data() + static_cast<size_t>(y) * w;
        for (size_t hi = 0; hi + 1 < hits.size(); ++hi) {
            wnd += hits[hi].dir;
            bool inside = (cp.fillRule == SvgFillRule::EvenOdd) ? ((wnd & 1) != 0) : (wnd != 0);
            if (!inside) continue;
            i32 ix0 = std::max(0, static_cast<i32>(std::floor(hits[hi].x - x0)));
            i32 ix1 = std::min(w - 1, static_cast<i32>(std::floor(hits[hi + 1].x - x0)));
            for (i32 x = ix0; x <= ix1; ++x) row[x] = 1.0f;
        }
    }
}

}

bool rasterizeSvg(const SvgDoc& doc, u32 width, u32 height, std::vector<u8>& outRgba) {
    outRgba.clear();
    if (doc.shapes.empty() || width == 0 || height == 0) return false;
    outRgba.assign(static_cast<size_t>(width) * height * 4u, 0u);
    SvgMat vt = svg::computeViewTransform(doc, { 0, 0, static_cast<f32>(width), static_cast<f32>(height) });

    std::vector<Edge2D> edges, clipEdges;
    std::vector<ScanHit> hits;
    std::vector<f32> covRow, strokeCov, clipMask;
    std::vector<SvgSubPath> dashed;
    hits.reserve(64);

    for (const auto& sh : doc.shapes) {
        if (!sh.visible || sh.opacity <= 0.001f) continue;
        SvgMat xf = SvgMat::mul(vt, sh.xform);
        SvgMat invXf = invertMat(xf);
        Rect localBox{}, devBox{};
        buildEdges(sh.subpaths, xf, edges, localBox, devBox);

        f32 scale = std::sqrt(std::fabs(xf.a * xf.d - xf.b * xf.c));
        f32 halfW = std::max(0.5f, sh.strokeWidth * scale * 0.5f);
        i32 pad = static_cast<i32>(std::ceil(halfW + 2.0f));
        i32 bx0 = std::max(0, static_cast<i32>(std::floor(devBox.x)) - pad);
        i32 by0 = std::max(0, static_cast<i32>(std::floor(devBox.y)) - pad);
        i32 bx1 = std::min(static_cast<i32>(width) - 1, static_cast<i32>(std::ceil(devBox.right())) + pad);
        i32 by1 = std::min(static_cast<i32>(height) - 1, static_cast<i32>(std::ceil(devBox.bottom())) + pad);
        if (bx1 < bx0 || by1 < by0) continue;
        i32 bw = bx1 - bx0 + 1, bh = by1 - by0 + 1;

        const SvgClipPath* clip = !sh.clipId.empty() ? doc.findClip(sh.clipId) : nullptr;
        if (clip) buildClipMask(*clip, vt, bx0, by0, bw, bh, clipEdges, hits, clipMask);

        if (sh.fill.kind != SvgPaint::None && !edges.empty()) {
            const SvgGrad* grad = (sh.fill.kind == SvgPaint::Grad) ? doc.findGrad(sh.fill.gradId) : nullptr;
            f32 alphaMul = sh.opacity * sh.fillOpacity;
            i32 fy0 = std::max(bx0 ? 0 : 0, std::max(by0, static_cast<i32>(std::floor(devBox.y))));
            i32 fy1 = std::min(by1, static_cast<i32>(std::ceil(devBox.bottom())));
            i32 fx0 = std::max(bx0, static_cast<i32>(std::floor(devBox.x)));
            i32 fx1 = std::min(bx1, static_cast<i32>(std::ceil(devBox.right())));
            covRow.resize(static_cast<size_t>(fx1 - fx0 + 1));
            constexpr i32 kSub = 4;
            for (i32 y = fy0; y <= fy1; ++y) {
                std::fill(covRow.begin(), covRow.end(), 0.0f);
                for (i32 sy = 0; sy < kSub; ++sy) {
                    f32 py = static_cast<f32>(y) + (static_cast<f32>(sy) + 0.5f) / static_cast<f32>(kSub);
                    collectScanHits(edges, py, hits);
                    i32 wnd = 0;
                    for (size_t hi = 0; hi + 1 < hits.size(); ++hi) {
                        wnd += hits[hi].dir;
                        bool inside = (sh.fillRule == SvgFillRule::EvenOdd) ? ((wnd & 1) != 0) : (wnd != 0);
                        if (!inside) continue;
                        f32 sx0 = std::max(hits[hi].x, static_cast<f32>(fx0));
                        f32 sx1 = std::min(hits[hi + 1].x, static_cast<f32>(fx1 + 1));
                        if (sx1 <= sx0) continue;
                        i32 ix0 = static_cast<i32>(std::floor(sx0));
                        i32 ix1 = static_cast<i32>(std::floor(sx1));
                        for (i32 px = ix0; px <= ix1 && px <= fx1; ++px) {
                            f32 l = std::max(sx0, static_cast<f32>(px));
                            f32 r = std::min(sx1, static_cast<f32>(px + 1));
                            if (r > l) covRow[px - fx0] += (r - l) / static_cast<f32>(kSub);
                        }
                    }
                }
                for (i32 x = fx0; x <= fx1; ++x) {
                    f32 c = covRow[x - fx0];
                    if (clip) c *= clipMask[static_cast<size_t>(y - by0) * bw + (x - bx0)];
                    if (c <= 0.001f) continue;
                    Color col = grad ? svg::sampleGrad(doc, *grad, invXf.map({ x + 0.5f, y + 0.5f }), localBox) : sh.fill.color;
                    col.a *= alphaMul;
                    blendPixel(outRgba.data() + (static_cast<size_t>(y) * width + x) * 4u, col, c);
                }
            }
        }

        if (sh.stroke.kind != SvgPaint::None && sh.strokeWidth > 0.0f) {
            const std::vector<SvgSubPath>* useSub = &sh.subpaths;
            if (!sh.dashArray.empty()) {
                svg::applyDashPattern(sh.subpaths, sh.dashArray, sh.dashOffset, dashed);
                useSub = &dashed;
            }
            strokeCov.assign(static_cast<size_t>(bw) * bh, 0.0f);
            for (const auto& sp : *useSub) {
                size_t n = sp.pts.size();
                if (n < 2) continue;
                size_t cnt = sp.closed ? n : n - 1;
                for (size_t i = 0; i < cnt; ++i) {
                    Vec2 pa = xf.map(sp.pts[i]);
                    Vec2 pb = xf.map(sp.pts[(i + 1) % n]);
                    strokeSegBox(strokeCov, bx0, by0, bw, bh, pa, pb, halfW, sh.lineCap);
                    if (sp.closed || i > 0) strokeJointBox(strokeCov, bx0, by0, bw, bh, pa, halfW);
                }
            }
            Color sc = sh.stroke.color;
            if (sh.stroke.kind == SvgPaint::Grad) {
                if (const SvgGrad* g = doc.findGrad(sh.stroke.gradId)) sc = svg::sampleGrad(doc, *g, { localBox.cx(), localBox.cy() }, localBox);
            }
            sc.a *= sh.opacity * sh.strokeOpacity;
            for (i32 y = 0; y < bh; ++y) {
                for (i32 x = 0; x < bw; ++x) {
                    f32 c = strokeCov[static_cast<size_t>(y) * bw + x];
                    if (clip) c *= clipMask[static_cast<size_t>(y) * bw + x];
                    if (c > 0.001f) blendPixel(outRgba.data() + (static_cast<size_t>(by0 + y) * width + (bx0 + x)) * 4u, sc, c);
                }
            }
        }
    }
    return true;
}

void Context::emitSvg(const SvgDoc& doc, Rect dst, Rect clip, Vec4 clipRad, f32 opacity, u8 layer) {
    if (doc.shapes.empty() || dst.w <= 0.0f || dst.h <= 0.0f) return;
    SvgMat vt = svg::computeViewTransform(doc, dst);
    Rect c = clip.empty() ? currentClip() : clip;
    Vec4 cr = clip.empty() ? currentClipRad() : clipRad;
    f32 opMul = opacity * currentOpacity();
    std::vector<Edge2D> fEdges;
    std::vector<ScanHit> hits;
    std::vector<SvgSubPath> dashed;
    hits.reserve(64);

    for (const auto& sh : doc.shapes) {
        if (!sh.visible || sh.opacity <= 0.001f) continue;
        SvgMat xf = SvgMat::mul(vt, sh.xform);
        f32 scale = std::sqrt(std::fabs(xf.a * xf.d - xf.b * xf.c));
        Rect localBox{}, devBox{};
        buildEdges(sh.subpaths, xf, fEdges, localBox, devBox);

        auto emitPathFill = [&](const Path& path) {
            if (sh.fill.kind == SvgPaint::Grad) {
                if (const SvgGrad* g = doc.findGrad(sh.fill.gradId); g && g->stops.size() >= 2) {
                    Color c0 = g->stops.front().color;
                    Color c1 = g->stops.back().color;
                    c0.a *= sh.opacity * sh.fillOpacity * opMul;
                    c1.a *= sh.opacity * sh.fillOpacity * opMul;
                    if (g->kind == SvgGradKind::Linear) {
                        Vec2 p0 = g->userSpace ? xf.map({ g->x1, g->y1 }) : xf.map({ localBox.x + g->x1 * localBox.w, localBox.y + g->y1 * localBox.h });
                        Vec2 p1 = g->userSpace ? xf.map({ g->x2, g->y2 }) : xf.map({ localBox.x + g->x2 * localBox.w, localBox.y + g->y2 * localBox.h });
                        path.fillGrad(*this, p0, p1, c0, c1, c, layer, cr, 0.0f);
                    } else {
                        Vec2 ctr = g->userSpace ? xf.map({ g->cx, g->cy }) : xf.map({ localBox.x + g->cx * localBox.w, localBox.y + g->cy * localBox.h });
                        f32 rad = g->userSpace ? g->r * scale : g->r * std::max(localBox.w, localBox.h) * scale;
                        path.fillRadial(*this, ctr, std::max(1.0f, rad), c0, c1, c, layer, cr, 0.0f);
                    }
                    return;
                }
            }
            Color fc = sh.fill.color;
            fc.a *= sh.opacity * sh.fillOpacity * opMul;
            path.fill(*this, fc, c, layer, cr, 0.0f);
        };

        if (sh.fill.kind != SvgPaint::None) {
            if (sh.subpaths.size() > 1 && !fEdges.empty()) {
                const SvgGrad* grad = (sh.fill.kind == SvgPaint::Grad) ? doc.findGrad(sh.fill.gradId) : nullptr;
                SvgMat invXf = invertMat(xf);
                f32 aMul = sh.opacity * sh.fillOpacity * opMul;
                f32 yStart = std::floor(devBox.y), yEnd = std::ceil(devBox.bottom());
                auto mkV = [&](Vec2 pt, Color col) -> TriVert {
                    return { pt.x, pt.y, col.pack(), c.x, c.y, c.w, c.h, cr.x, cr.y, cr.z, cr.w, 0.0f };
                };
                for (f32 py = yStart; py < yEnd; py += 1.0f) {
                    f32 my = py + 0.5f;
                    collectScanHits(fEdges, my, hits);
                    i32 wnd = 0;
                    for (size_t hi = 0; hi + 1 < hits.size(); ++hi) {
                        wnd += hits[hi].dir;
                        bool inside = (sh.fillRule == SvgFillRule::EvenOdd) ? ((wnd & 1) != 0) : (wnd != 0);
                        if (!inside) continue;
                        f32 x0 = hits[hi].x, x1 = hits[hi + 1].x;
                        if (x1 <= x0 + 0.05f) continue;
                        f32 spanStep = grad ? 6.0f : (x1 - x0);
                        for (f32 sx = x0; sx < x1; sx += spanStep) {
                            f32 ex = std::min(x1, sx + spanStep);
                            Color cL = grad ? svg::sampleGrad(doc, *grad, invXf.map({ sx, my }), localBox) : sh.fill.color;
                            Color cR = grad ? svg::sampleGrad(doc, *grad, invXf.map({ ex, my }), localBox) : sh.fill.color;
                            cL.a *= aMul; cR.a *= aMul;
                            Vec2 p0{ sx, py }, p1{ ex, py }, p2{ ex, py + 1.0f }, p3{ sx, py + 1.0f };
                            emitTri(mkV(p0, cL), mkV(p1, cR), mkV(p2, cR), layer);
                            emitTri(mkV(p0, cL), mkV(p2, cR), mkV(p3, cL), layer);
                        }
                    }
                }
            } else {
                for (const auto& sp : sh.subpaths) {
                    if (sp.pts.empty()) continue;
                    Path p;
                    p.moveTo(xf.map(sp.pts[0]));
                    for (size_t i = 1; i < sp.pts.size(); ++i) p.lineTo(xf.map(sp.pts[i]));
                    if (sp.closed) p.close();
                    emitPathFill(p);
                }
            }
        }

        if (sh.stroke.kind != SvgPaint::None && sh.strokeWidth > 0.0f) {
            const std::vector<SvgSubPath>* useSub = &sh.subpaths;
            if (!sh.dashArray.empty()) {
                svg::applyDashPattern(sh.subpaths, sh.dashArray, sh.dashOffset, dashed);
                useSub = &dashed;
            }
            Color sc = sh.stroke.color;
            if (sh.stroke.kind == SvgPaint::Grad) {
                if (const SvgGrad* g = doc.findGrad(sh.stroke.gradId)) sc = svg::sampleGrad(doc, *g, { localBox.cx(), localBox.cy() }, localBox);
            }
            sc.a *= sh.opacity * sh.strokeOpacity * opMul;
            for (const auto& sp : *useSub) {
                if (sp.pts.empty()) continue;
                Path p;
                p.moveTo(xf.map(sp.pts[0]));
                for (size_t i = 1; i < sp.pts.size(); ++i) p.lineTo(xf.map(sp.pts[i]));
                if (sp.closed) p.close();
                p.stroke(*this, std::max(0.5f, sh.strokeWidth * scale), sc, c, layer, 0.8f, cr, 0.0f);
            }
        }
    }
}

TextureId Context::createSvgTexture(const SvgDoc& doc, u32 width, u32 height) {
    std::vector<u8> rgba;
    if (!rasterizeSvg(doc, width, height, rgba)) return kNoTexture;
    return createTextureRgba(width, height, rgba.data());
}

TextureId Context::loadSvgTexture(Str path, u32 width, u32 height) {
    SvgDoc doc;
    if (!loadSvgFile(path, doc)) return kNoTexture;
    Vec2 nat = doc.size();
    u32 w = width > 0 ? width : static_cast<u32>(std::max(1.0f, std::ceil(nat.x)));
    u32 h = height > 0 ? height : static_cast<u32>(std::max(1.0f, std::ceil(nat.y)));
    return createSvgTexture(doc, w, h);
}

}

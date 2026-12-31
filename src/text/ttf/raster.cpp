#include "text/ttf/font.h"
#include <algorithm>
#include <cmath>

namespace laque::ttf {

namespace {

void addSpanCoverage(f32* row, u32 w, f32 x0, f32 x1, f32 ySpan, f32 dir, f32* delta) {
    if (ySpan <= 0.0f) return;
    f32 dx = x1 - x0;
    if (x0 > x1) std::swap(x0, x1);
    f32 signedArea = dir * ySpan;

    if (x1 <= 0.0f) {
        delta[0] += signedArea;
        return;
    }
    if (x0 >= static_cast<f32>(w)) {
        return;
    }

    i32 ix0 = static_cast<i32>(std::floor(std::max(x0, 0.0f)));
    i32 ix1 = static_cast<i32>(std::floor(std::min(x1, static_cast<f32>(w) - 0.0001f)));
    if (x0 < 0.0f) {
        delta[0] += signedArea;
        if (ix1 == 0 && std::fabs(dx) < 1e-5f) return;
    }

    if (ix0 == ix1) {
        f32 xm = 0.5f * (std::max(x0, 0.0f) + std::min(x1, static_cast<f32>(w)));
        f32 frac = static_cast<f32>(ix0 + 1) - xm;
        row[ix0] += signedArea * frac;
        delta[ix0 + 1] += signedArea;
        return;
    }

    if (x0 >= 0.0f) {
        f32 f0 = static_cast<f32>(ix0 + 1) - x0;
        f32 t0 = (x1 - x0) > 1e-6f ? f0 / (x1 - x0) : 1.0f;
        f32 sy0 = ySpan * t0;
        row[ix0] += dir * sy0 * (0.5f * f0);
        delta[ix0 + 1] += dir * sy0;
    }

    for (i32 xi = std::max(ix0 + 1, 0); xi < ix1; ++xi) {
        f32 tSpan = (x1 - x0) > 1e-6f ? 1.0f / (x1 - x0) : 0.0f;
        f32 sy = ySpan * tSpan;
        row[xi] += dir * sy * 0.5f;
        delta[xi + 1] += dir * sy;
    }

    f32 xClip1 = std::min(x1, static_cast<f32>(w));
    if (ix1 >= 0 && ix1 < static_cast<i32>(w)) {
        f32 f1 = xClip1 - static_cast<f32>(ix1);
        f32 t1 = (x1 - x0) > 1e-6f ? f1 / (x1 - x0) : 0.0f;
        f32 sy1 = ySpan * t1;
        row[ix1] += dir * sy1 * (1.0f - 0.5f * f1);
        delta[ix1 + 1] += dir * sy1;
    }
}

}

void rasterizeEdges(const std::vector<Edge>& edges, const GlyphBox& box, std::vector<u8>& outAlpha, u32& outW, u32& outH, bool fauxBold) {
    u32 padX = fauxBold ? 1u : 0u;
    outW = static_cast<u32>(box.x1 - box.x0) + padX;
    outH = static_cast<u32>(box.y1 - box.y0);
    outAlpha.assign(static_cast<size_t>(outW) * outH, 0u);
    if (edges.empty() || outW == 0 || outH == 0) return;

    std::vector<f32> rowCover(outW, 0.0f);
    std::vector<f32> rowDelta(outW + 2u, 0.0f);

    for (u32 py = 0; py < outH; ++py) {
        std::fill(rowCover.begin(), rowCover.end(), 0.0f);
        std::fill(rowDelta.begin(), rowDelta.end(), 0.0f);
        f32 scanTop = static_cast<f32>(box.y0 + static_cast<i32>(py));
        f32 scanBot = scanTop + 1.0f;

        for (const Edge& e : edges) {
            f32 y0 = e.y0, y1 = e.y1;
            f32 x0 = e.x0, x1 = e.x1;
            f32 dir = 1.0f;
            if (y0 > y1) {
                std::swap(y0, y1);
                std::swap(x0, x1);
                dir = -1.0f;
            }
            if (y1 <= scanTop || y0 >= scanBot) continue;

            f32 dy = y1 - y0;
            if (dy <= 1e-6f) continue;
            f32 invDy = (x1 - x0) / dy;

            f32 cy0 = std::max(y0, scanTop);
            f32 cy1 = std::min(y1, scanBot);
            f32 cx0 = x0 + (cy0 - y0) * invDy - static_cast<f32>(box.x0);
            f32 cx1 = x0 + (cy1 - y0) * invDy - static_cast<f32>(box.x0);

            if (cx0 <= 0.0f && cx1 <= 0.0f) {
                rowDelta[0] += dir * (cy1 - cy0);
                continue;
            }
            addSpanCoverage(rowCover.data(), outW, cx0, cx1, cy1 - cy0, dir, rowDelta.data());
        }

        f32 winding = 0.0f;
        u8* dst = outAlpha.data() + static_cast<size_t>(py) * outW;
        for (u32 px = 0; px < outW; ++px) {
            winding += rowDelta[px];
            f32 cov = std::fabs(winding + rowCover[px]);
            if (cov > 1.0f) cov = 1.0f;
            dst[px] = static_cast<u8>(cov * 255.0f + 0.5f);
        }
    }

    if (fauxBold && outW >= 2u) {
        for (u32 py = 0; py < outH; ++py) {
            u8* row = outAlpha.data() + static_cast<size_t>(py) * outW;
            for (u32 px = outW - 1u; px >= 1u; --px) {
                u32 v = static_cast<u32>(row[px]) + static_cast<u32>(row[px - 1u]) * 3u / 4u;
                row[px] = static_cast<u8>(v > 255u ? 255u : v);
            }
        }
    }
}

}

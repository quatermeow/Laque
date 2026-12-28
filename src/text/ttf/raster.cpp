#include "text/ttf/font.h"
#include <algorithm>
#include <cmath>

namespace laque::ttf {

void rasterizeEdges(const std::vector<Edge>& edges, const GlyphBox& box, std::vector<u8>& outAlpha, u32& outW, u32& outH) {
    outW = static_cast<u32>(box.x1 - box.x0);
    outH = static_cast<u32>(box.y1 - box.y0);
    outAlpha.assign(static_cast<size_t>(outW) * outH, 0u);
    if (edges.empty() || outW == 0 || outH == 0) return;

    constexpr i32 kSubY = 4;
    std::vector<f32> rowDelta(outW + 1u, 0.0f);

    for (u32 py = 0; py < outH; ++py) {
        std::fill(rowDelta.begin(), rowDelta.end(), 0.0f);
        for (i32 sy = 0; sy < kSubY; ++sy) {
            f32 scanY = static_cast<f32>(box.y0 + static_cast<i32>(py)) + (static_cast<f32>(sy) + 0.5f) / static_cast<f32>(kSubY);
            f32 yWeight = 1.0f / static_cast<f32>(kSubY);
            for (const Edge& e : edges) {
                f32 y0 = e.y0, y1 = e.y1;
                f32 x0 = e.x0, x1 = e.x1;
                f32 dir = 1.0f;
                if (y0 > y1) {
                    std::swap(y0, y1);
                    std::swap(x0, x1);
                    dir = -1.0f;
                }
                if (scanY < y0 || scanY >= y1) continue;
                f32 t = (scanY - y0) / (y1 - y0);
                f32 ix = x0 + t * (x1 - x0) - static_cast<f32>(box.x0);
                if (ix <= 0.0f) {
                    rowDelta[0] += dir * yWeight;
                } else if (ix < static_cast<f32>(outW)) {
                    u32 xi = static_cast<u32>(ix);
                    f32 frac = ix - static_cast<f32>(xi);
                    rowDelta[xi] += dir * yWeight * (1.0f - frac);
                    rowDelta[xi + 1u] += dir * yWeight * frac;
                }
            }
        }
        f32 winding = 0.0f;
        u8* dst = outAlpha.data() + static_cast<size_t>(py) * outW;
        for (u32 px = 0; px < outW; ++px) {
            winding += rowDelta[px];
            f32 cov = std::fabs(winding);
            if (cov > 1.0f) cov = 1.0f;
            dst[px] = static_cast<u8>(cov * 255.0f + 0.5f);
        }
    }
}

}

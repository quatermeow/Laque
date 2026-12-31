#include "text/ttf/bitmap.h"
#include "text/ttf/font.h"
#include "text/unicode.h"
#include <algorithm>
#include <cmath>

namespace laque::ttf {

namespace {

inline u16 colrU16(const u8* p, size_t off, size_t sz) {
    if (off + 2 > sz) return 0;
    return static_cast<u16>((static_cast<u16>(p[off]) << 8) | p[off + 1]);
}

inline u32 colrU32(const u8* p, size_t off, size_t sz) {
    if (off + 4 > sz) return 0;
    return (static_cast<u32>(p[off]) << 24) |
           (static_cast<u32>(p[off + 1]) << 16) |
           (static_cast<u32>(p[off + 2]) << 8) |
           static_cast<u32>(p[off + 3]);
}

constexpr u32 mkTag(char a, char b, char c, char d) {
    return (static_cast<u32>(static_cast<u8>(a)) << 24) |
           (static_cast<u32>(static_cast<u8>(b)) << 16) |
           (static_cast<u32>(static_cast<u8>(c)) << 8) |
           static_cast<u32>(static_cast<u8>(d));
}

}

bool Font::rasterizeColorGlyph(u16 gid, f32 scale, f32 targetPx, std::vector<u8>& outRgba, u32& outW, u32& outH, GlyphBox& outBox) const {
    outRgba.clear();
    outW = 0;
    outH = 0;
    outBox = {};
    if (!m_valid || gid == 0) return false;

    const u8* p = m_data.data();
    size_t sz = m_data.size();

    if ((m_cbdtOff && m_cblcOff) || m_sbixOff) {
        i32 bx = 0, by = 0;
        if (decodeBitmapColorGlyph(p, sz, m_cbdtOff, m_cbdtLen, m_cblcOff, m_cblcLen,
                m_sbixOff, m_sbixLen, m_numGlyphs, gid, targetPx, outRgba, outW, outH, bx, by)) {
            outBox.x0 = bx;
            outBox.y0 = -by;
            outBox.x1 = bx + static_cast<i32>(outW);
            outBox.y1 = -by + static_cast<i32>(outH);
            outBox.ok = true;
            return true;
        }
    }

    u32 colrLen = 0, cpalLen = 0;
    u32 colrOff = findTable(mkTag('C', 'O', 'L', 'R'), colrLen);
    u32 cpalOff = findTable(mkTag('C', 'P', 'A', 'L'), cpalLen);
    if (!colrOff || colrLen < 14 || !cpalOff || cpalLen < 14) return false;

    u16 numBase = colrU16(p, colrOff + 2, sz);
    u32 baseOff = colrOff + colrU32(p, colrOff + 4, sz);
    u32 layerOff = colrOff + colrU32(p, colrOff + 8, sz);
    u16 numLayers = colrU16(p, colrOff + 12, sz);
    if (numBase == 0 || numLayers == 0 || baseOff + static_cast<size_t>(numBase) * 6u > sz) return false;

    u16 firstLayer = 0, count = 0;
    bool found = false;
    u32 lo = 0, hi = numBase;
    while (lo < hi) {
        u32 mid = lo + (hi - lo) / 2u;
        size_t bo = baseOff + static_cast<size_t>(mid) * 6u;
        u16 bg = colrU16(p, bo, sz);
        if (gid < bg) hi = mid;
        else if (gid > bg) lo = mid + 1;
        else {
            firstLayer = colrU16(p, bo + 2, sz);
            count = colrU16(p, bo + 4, sz);
            found = true;
            break;
        }
    }
    if (!found || count == 0 || firstLayer + count > numLayers) return false;

    u16 numPalEntries = colrU16(p, cpalOff + 2, sz);
    u32 colorRecOff = cpalOff + colrU32(p, cpalOff + 8, sz);
    u16 pal0Off = colrU16(p, cpalOff + 12, sz);
    if (numPalEntries == 0) return false;

    struct LayerBuf {
        std::vector<u8> alpha;
        GlyphBox box;
        u32 w, h;
        f32 r, g, b, a;
    };
    std::vector<LayerBuf> layers;
    bool hasBox = false;
    GlyphBox total{};
    std::vector<Edge> edges;

    for (u16 i = 0; i < count; ++i) {
        size_t lo2 = layerOff + static_cast<size_t>(firstLayer + i) * 4u;
        if (lo2 + 4 > sz) break;
        u16 lgid = colrU16(p, lo2, sz);
        u16 pidx = colrU16(p, lo2 + 2, sz);
        GlyphBox lb{};
        edges.clear();
        if (!buildEdges(lgid, scale, 0.0f, false, edges, lb)) continue;
        std::vector<u8> alpha;
        u32 lw = 0, lh = 0;
        rasterizeEdges(edges, lb, alpha, lw, lh, false);
        if (lw == 0 || lh == 0) continue;

        f32 r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
        if (pidx != 0xFFFFu) {
            size_t co = colorRecOff + static_cast<size_t>(pal0Off + pidx) * 4u;
            if (co + 4 <= sz) {
                b = srgbUnitToLin(p[co + 0] / 255.0f);
                g = srgbUnitToLin(p[co + 1] / 255.0f);
                r = srgbUnitToLin(p[co + 2] / 255.0f);
                a = p[co + 3] / 255.0f;
            }
        }
        if (!hasBox) { total = lb; hasBox = true; }
        else {
            total.x0 = std::min(total.x0, lb.x0);
            total.y0 = std::min(total.y0, lb.y0);
            total.x1 = std::max(total.x1, lb.x1);
            total.y1 = std::max(total.y1, lb.y1);
        }
        layers.push_back({ std::move(alpha), lb, lw, lh, r, g, b, a });
    }
    if (!hasBox || layers.empty()) return false;

    outW = static_cast<u32>(total.x1 - total.x0);
    outH = static_cast<u32>(total.y1 - total.y0);
    if (outW == 0 || outH == 0 || outW > 256 || outH > 256) return false;
    outBox = total;
    std::vector<f32> accum(static_cast<size_t>(outW) * outH * 4u, 0.0f);
    for (const auto& l : layers) {
        i32 ox = l.box.x0 - total.x0;
        i32 oy = l.box.y0 - total.y0;
        for (u32 y = 0; y < l.h; ++y) {
            for (u32 x = 0; x < l.w; ++x) {
                f32 sa = l.a * (l.alpha[static_cast<size_t>(y) * l.w + x] / 255.0f);
                if (sa <= 0.001f) continue;
                size_t di = (static_cast<size_t>(oy + y) * outW + (ox + x)) * 4u;
                f32 inv = 1.0f - sa;
                accum[di + 0u] = l.r * sa + accum[di + 0u] * inv;
                accum[di + 1u] = l.g * sa + accum[di + 1u] * inv;
                accum[di + 2u] = l.b * sa + accum[di + 2u] * inv;
                accum[di + 3u] = sa + accum[di + 3u] * inv;
            }
        }
    }
    outRgba.assign(static_cast<size_t>(outW) * outH * 4u, 0u);
    for (size_t i = 0; i < static_cast<size_t>(outW) * outH; ++i) {
        size_t k = i * 4u;
        f32 a = accum[k + 3u];
        if (a > 1e-4f) {
            outRgba[k + 0u] = static_cast<u8>(linUnitToSrgb(accum[k + 0u] / a) * 255.0f + 0.5f);
            outRgba[k + 1u] = static_cast<u8>(linUnitToSrgb(accum[k + 1u] / a) * 255.0f + 0.5f);
            outRgba[k + 2u] = static_cast<u8>(linUnitToSrgb(accum[k + 2u] / a) * 255.0f + 0.5f);
            outRgba[k + 3u] = static_cast<u8>(clampf(a, 0.0f, 1.0f) * 255.0f + 0.5f);
        }
    }
    return true;
}

}

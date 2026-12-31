#include "text/ttf/bitmap.h"
#include "render/pngcodec.h"
#include <geom.h>
#include <algorithm>
#include <cmath>

namespace laque::ttf {

namespace {

inline u16 bmU16(const u8* p, size_t off, size_t sz) {
    if (off + 2 > sz) return 0;
    return static_cast<u16>((static_cast<u16>(p[off]) << 8) | p[off + 1]);
}

inline std::int16_t bmI16(const u8* p, size_t off, size_t sz) {
    return static_cast<std::int16_t>(bmU16(p, off, sz));
}

inline u32 bmU32(const u8* p, size_t off, size_t sz) {
    if (off + 4 > sz) return 0;
    return (static_cast<u32>(p[off]) << 24) |
           (static_cast<u32>(p[off + 1]) << 16) |
           (static_cast<u32>(p[off + 2]) << 8) |
           static_cast<u32>(p[off + 3]);
}

constexpr u32 makeTag(char a, char b, char c, char d) {
    return (static_cast<u32>(static_cast<u8>(a)) << 24) |
           (static_cast<u32>(static_cast<u8>(b)) << 16) |
           (static_cast<u32>(static_cast<u8>(c)) << 8) |
           static_cast<u32>(static_cast<u8>(d));
}

void resampleRgba(const u8* src, u32 sw, u32 sh, u32 dw, u32 dh, std::vector<u8>& dst) {
    dst.assign(static_cast<size_t>(dw) * dh * 4u, 0u);
    if (!src || sw == 0 || sh == 0 || dw == 0 || dh == 0) return;
    for (u32 y = 0; y < dh; ++y) {
        f32 sy = (static_cast<f32>(y) + 0.5f) * static_cast<f32>(sh) / static_cast<f32>(dh) - 0.5f;
        i32 y0 = static_cast<i32>(std::floor(sy));
        f32 fy = sy - static_cast<f32>(y0);
        i32 y1 = std::min<i32>(std::max<i32>(y0 + 1, 0), static_cast<i32>(sh) - 1);
        y0 = std::min<i32>(std::max<i32>(y0, 0), static_cast<i32>(sh) - 1);
        for (u32 x = 0; x < dw; ++x) {
            f32 sx = (static_cast<f32>(x) + 0.5f) * static_cast<f32>(sw) / static_cast<f32>(dw) - 0.5f;
            i32 x0 = static_cast<i32>(std::floor(sx));
            f32 fx = sx - static_cast<f32>(x0);
            i32 x1 = std::min<i32>(std::max<i32>(x0 + 1, 0), static_cast<i32>(sw) - 1);
            x0 = std::min<i32>(std::max<i32>(x0, 0), static_cast<i32>(sw) - 1);
            const u8* p00 = src + (static_cast<size_t>(y0) * sw + x0) * 4u;
            const u8* p10 = src + (static_cast<size_t>(y0) * sw + x1) * 4u;
            const u8* p01 = src + (static_cast<size_t>(y1) * sw + x0) * 4u;
            const u8* p11 = src + (static_cast<size_t>(y1) * sw + x1) * 4u;
            u8* o = dst.data() + (static_cast<size_t>(y) * dw + x) * 4u;
            f32 w00 = (1.0f - fx) * (1.0f - fy);
            f32 w10 = fx * (1.0f - fy);
            f32 w01 = (1.0f - fx) * fy;
            f32 w11 = fx * fy;
            f32 a = p00[3] * w00 + p10[3] * w10 + p01[3] * w01 + p11[3] * w11;
            if (a > 0.5f) {
                for (int c = 0; c < 3; ++c) {
                    f32 pre = (p00[c] * p00[3] * w00 + p10[c] * p10[3] * w10 + p01[c] * p01[3] * w01 + p11[c] * p11[3] * w11) / a;
                    o[c] = static_cast<u8>(clampf(pre + 0.5f, 0.0f, 255.0f));
                }
                o[3] = static_cast<u8>(clampf(a + 0.5f, 0.0f, 255.0f));
            }
        }
    }
}

bool decodeSbix(const u8* data, size_t size, u32 sbixOff, u32 sbixLen, u16 numGlyphs,
    u16 gid, f32 targetPx, std::vector<u8>& outRgba, u32& outW, u32& outH,
    i32& outBearingX, i32& outBearingY) {
    if (!sbixOff || sbixLen < 8 || gid >= numGlyphs) return false;
    u32 numStrikes = bmU32(data, sbixOff + 4u, size);
    if (numStrikes == 0 || sbixOff + 8u + static_cast<size_t>(numStrikes) * 4u > size) return false;

    u32 bestStrikeOff = 0;
    u32 bestPpem = 0;
    for (u32 i = 0; i < numStrikes; ++i) {
        u32 so = sbixOff + bmU32(data, sbixOff + 8u + static_cast<size_t>(i) * 4u, size);
        if (so + 4u + static_cast<size_t>(numGlyphs + 1u) * 4u > size) continue;
        u16 ppem = bmU16(data, so, size);
        if (ppem == 0) continue;
        if (bestPpem == 0) {
            bestPpem = ppem;
            bestStrikeOff = so;
        } else if (bestPpem < static_cast<u32>(targetPx) && ppem > bestPpem) {
            bestPpem = ppem;
            bestStrikeOff = so;
        } else if (ppem >= static_cast<u32>(targetPx) && (bestPpem < static_cast<u32>(targetPx) || ppem < bestPpem)) {
            bestPpem = ppem;
            bestStrikeOff = so;
        }
    }
    if (!bestStrikeOff || bestPpem == 0) return false;

    size_t go = bestStrikeOff + 4u + static_cast<size_t>(gid) * 4u;
    u32 d0 = bmU32(data, go, size);
    u32 d1 = bmU32(data, go + 4u, size);
    if (d1 <= d0 + 8u || bestStrikeOff + d1 > size) return false;
    size_t rec = bestStrikeOff + d0;
    std::int16_t ox = bmI16(data, rec, size);
    std::int16_t oy = bmI16(data, rec + 2u, size);
    u32 type = bmU32(data, rec + 4u, size);
    if (type != makeTag('p', 'n', 'g', ' ')) return false;

    std::vector<u8> raw;
    u32 rw = 0, rh = 0;
    if (!png::decodeRgba({ data + rec + 8u, static_cast<u32>(d1 - d0 - 8u) }, rw, rh, raw)) return false;
    if (rw == 0 || rh == 0) return false;

    f32 sc = targetPx / static_cast<f32>(bestPpem);
    u32 dw = std::max<u32>(1u, static_cast<u32>(std::round(static_cast<f32>(rw) * sc)));
    u32 dh = std::max<u32>(1u, static_cast<u32>(std::round(static_cast<f32>(rh) * sc)));
    if (dw > 256 || dh > 256) return false;
    if (dw == rw && dh == rh) outRgba.swap(raw);
    else resampleRgba(raw.data(), rw, rh, dw, dh, outRgba);
    outW = dw;
    outH = dh;
    outBearingX = static_cast<i32>(std::round(static_cast<f32>(ox) * sc));
    outBearingY = static_cast<i32>(std::round(static_cast<f32>(oy) * sc + static_cast<f32>(dh)));
    return true;
}

bool decodeCbdt(const u8* data, size_t size, u32 cbdtOff, u32 cbdtLen, u32 cblcOff, u32 cblcLen,
    u16 gid, f32 targetPx, std::vector<u8>& outRgba, u32& outW, u32& outH,
    i32& outBearingX, i32& outBearingY) {
    if (!cbdtOff || cbdtLen < 8 || !cblcOff || cblcLen < 8) return false;
    u32 numSizes = bmU32(data, cblcOff + 4u, size);
    if (numSizes == 0) return false;

    u32 bestIdx = numSizes;
    u32 bestPpem = 0;
    for (u32 i = 0; i < numSizes; ++i) {
        size_t bo = cblcOff + 8u + static_cast<size_t>(i) * 48u;
        if (bo + 48u > size) break;
        u16 startG = bmU16(data, bo + 40u, size);
        u16 endG = bmU16(data, bo + 42u, size);
        if (gid < startG || gid > endG) continue;
        u32 ppem = data[bo + 45u];
        if (ppem == 0) continue;
        if (bestIdx == numSizes) { bestIdx = i; bestPpem = ppem; }
        else if (bestPpem < static_cast<u32>(targetPx) && ppem > bestPpem) { bestIdx = i; bestPpem = ppem; }
        else if (ppem >= static_cast<u32>(targetPx) && (bestPpem < static_cast<u32>(targetPx) || ppem < bestPpem)) { bestIdx = i; bestPpem = ppem; }
    }
    if (bestIdx == numSizes || bestPpem == 0) return false;

    size_t bo = cblcOff + 8u + static_cast<size_t>(bestIdx) * 48u;
    u32 idxSubArrOff = cblcOff + bmU32(data, bo, size);
    u32 numSubTables = bmU32(data, bo + 8u, size);
    for (u32 si = 0; si < numSubTables; ++si) {
        size_t ao = idxSubArrOff + static_cast<size_t>(si) * 8u;
        if (ao + 8u > size) break;
        u16 firstG = bmU16(data, ao, size);
        u16 lastG = bmU16(data, ao + 2u, size);
        if (gid < firstG || gid > lastG) continue;
        u32 subOff = idxSubArrOff + bmU32(data, ao + 4u, size);
        if (subOff + 8u > size) return false;
        u16 idxFmt = bmU16(data, subOff, size);
        u16 imgFmt = bmU16(data, subOff + 2u, size);
        u32 imgBase = cbdtOff + bmU32(data, subOff + 4u, size);
        if (imgFmt != 17 && imgFmt != 18 && imgFmt != 19) return false;

        u32 gOff0 = 0, gOff1 = 0;
        u32 rel = static_cast<u32>(gid - firstG);
        if (idxFmt == 1) {
            size_t o = subOff + 8u + static_cast<size_t>(rel) * 4u;
            gOff0 = bmU32(data, o, size);
            gOff1 = bmU32(data, o + 4u, size);
        } else if (idxFmt == 3) {
            size_t o = subOff + 8u + static_cast<size_t>(rel) * 2u;
            gOff0 = bmU16(data, o, size);
            gOff1 = bmU16(data, o + 2u, size);
        } else {
            return false;
        }
        if (gOff1 <= gOff0 || imgBase + gOff1 > size) return false;
        size_t rec = imgBase + gOff0;
        size_t recLen = static_cast<size_t>(gOff1 - gOff0);
        i32 bx = 0, by = 0;
        size_t hdr = 0;
        if (imgFmt == 17 && recLen >= 9u) {
            bx = static_cast<std::int8_t>(data[rec + 2u]);
            by = static_cast<std::int8_t>(data[rec + 3u]);
            hdr = 5u;
        } else if (imgFmt == 18 && recLen >= 12u) {
            bx = static_cast<std::int8_t>(data[rec + 2u]);
            by = static_cast<std::int8_t>(data[rec + 3u]);
            hdr = 8u;
        } else if (imgFmt == 19 && recLen >= 4u) {
            hdr = 0u;
        } else {
            return false;
        }
        u32 pngLen = bmU32(data, rec + hdr, size);
        if (pngLen == 0 || hdr + 4u + pngLen > recLen) return false;
        std::vector<u8> raw;
        u32 rw = 0, rh = 0;
        if (!png::decodeRgba({ data + rec + hdr + 4u, pngLen }, rw, rh, raw)) return false;
        if (rw == 0 || rh == 0) return false;
        f32 sc = targetPx / static_cast<f32>(bestPpem);
        u32 dw = std::max<u32>(1u, static_cast<u32>(std::round(static_cast<f32>(rw) * sc)));
        u32 dh = std::max<u32>(1u, static_cast<u32>(std::round(static_cast<f32>(rh) * sc)));
        if (dw > 256 || dh > 256) return false;
        if (dw == rw && dh == rh) outRgba.swap(raw);
        else resampleRgba(raw.data(), rw, rh, dw, dh, outRgba);
        outW = dw;
        outH = dh;
        outBearingX = static_cast<i32>(std::round(static_cast<f32>(bx) * sc));
        outBearingY = (imgFmt == 19)
            ? static_cast<i32>(std::round(static_cast<f32>(dh) * 0.82f))
            : static_cast<i32>(std::round(static_cast<f32>(by) * sc));
        return true;
    }
    return false;
}

}

bool decodeBitmapColorGlyph(const u8* data, size_t size,
    u32 cbdtOff, u32 cbdtLen, u32 cblcOff, u32 cblcLen,
    u32 sbixOff, u32 sbixLen, u16 numGlyphs,
    u16 gid, f32 targetPx,
    std::vector<u8>& outRgba, u32& outW, u32& outH,
    i32& outBearingX, i32& outBearingY) {
    outRgba.clear();
    outW = 0;
    outH = 0;
    outBearingX = 0;
    outBearingY = 0;
    if (!data || size < 16 || targetPx <= 0.0f) return false;
    if (cbdtOff && cblcOff && decodeCbdt(data, size, cbdtOff, cbdtLen, cblcOff, cblcLen, gid, targetPx, outRgba, outW, outH, outBearingX, outBearingY)) {
        return true;
    }
    if (sbixOff && decodeSbix(data, size, sbixOff, sbixLen, numGlyphs, gid, targetPx, outRgba, outW, outH, outBearingX, outBearingY)) {
        return true;
    }
    return false;
}

}

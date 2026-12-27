#pragma once

#include <draw.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace laque::vk {

struct VkTexSlot {
    u32 w = 0;
    u32 h = 0;
    std::vector<u8> rgba;
};

inline f32 vkHash21(f32 x, f32 y) {
    f32 px = std::fmod(x * 123.34f, 1.0f); if (px < 0.0f) px += 1.0f;
    f32 py = std::fmod(y * 456.21f, 1.0f); if (py < 0.0f) py += 1.0f;
    f32 d = px * (px + 45.32f) + py * (py + 45.32f);
    px += d; py += d;
    f32 r = std::fmod(px * py, 1.0f);
    return r < 0.0f ? r + 1.0f : r;
}

inline f32 vkNoise(f32 x, f32 y) {
    f32 ix = std::floor(x), iy = std::floor(y);
    f32 fx = x - ix, fy = y - iy;
    f32 ux = fx * fx * (3.0f - 2.0f * fx);
    f32 uy = fy * fy * (3.0f - 2.0f * fy);
    f32 a = vkHash21(ix, iy), b = vkHash21(ix + 1.0f, iy);
    f32 c = vkHash21(ix, iy + 1.0f), d = vkHash21(ix + 1.0f, iy + 1.0f);
    return lerpf(lerpf(a, b, ux), lerpf(c, d, ux), uy);
}

inline f32 vkFbm(f32 x, f32 y) {
    f32 v = 0.0f, a = 0.5f;
    for (int i = 0; i < 3; ++i) {
        v += a * vkNoise(x, y);
        f32 nx = x * 1.6f + y * 1.2f + 11.7f;
        f32 ny = -x * 1.2f + y * 1.6f + 7.3f;
        x = nx; y = ny; a *= 0.5f;
    }
    return v;
}

inline f32 vkFrac(f32 v) {
    f32 f = v - std::floor(v);
    return f < 0.0f ? f + 1.0f : f;
}

inline f32 vkSmooth(f32 e0, f32 e1, f32 x) {
    f32 t = clampf((x - e0) / std::max(e1 - e0, 1e-4f), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline void rasterFxShader(u8* fb, u32 w, u32 h, const DrawList& list, const ShaderCall& call, u32 fxKind) {
    f32 sx = static_cast<f32>(w) / std::max(list.width, 1.0f);
    f32 sy = static_cast<f32>(h) / std::max(list.height, 1.0f);
    i32 x0 = std::max(0, static_cast<i32>(std::floor(std::max(call.rect.x, call.clip.x) * sx)));
    i32 y0 = std::max(0, static_cast<i32>(std::floor(std::max(call.rect.y, call.clip.y) * sy)));
    i32 x1 = std::min(static_cast<i32>(w), static_cast<i32>(std::ceil(std::min(call.rect.right(), call.clip.right()) * sx)));
    i32 y1 = std::min(static_cast<i32>(h), static_cast<i32>(std::ceil(std::min(call.rect.bottom(), call.clip.bottom()) * sy)));
    f32 hx = call.rect.w * 0.5f, hy = call.rect.h * 0.5f;
    f32 asp = call.rect.w / std::max(call.rect.h, 1.0f);
    f32 t = list.time;
    f32 sp = std::max(call.params.p2.x, 0.05f);
    f32 amt = call.params.p2.y > 0.001f ? call.params.p2.y : 1.0f;

    f32 ar = call.params.p0.w > 0.01f ? call.params.p0.x : 0.24f;
    f32 ag = call.params.p0.w > 0.01f ? call.params.p0.y : 0.56f;
    f32 ab = call.params.p0.w > 0.01f ? call.params.p0.z : 1.0f;
    f32 br = call.params.p1.w > 0.01f ? call.params.p1.x : 0.55f;
    f32 bg = call.params.p1.w > 0.01f ? call.params.p1.y : 0.28f;
    f32 bb = call.params.p1.w > 0.01f ? call.params.p1.z : 0.96f;

    for (i32 y = y0; y < y1; ++y) {
        f32 ly = (static_cast<f32>(y) + 0.5f) / sy - call.rect.y;
        f32 v = clampf(ly / std::max(call.rect.h, 1.0f), 0.0f, 1.0f);
        for (i32 x = x0; x < x1; ++x) {
            f32 lx = (static_cast<f32>(x) + 0.5f) / sx - call.rect.x;
            f32 px = lx - hx, py = ly - hy;
            f32 rad = px > 0.0f ? (py > 0.0f ? call.radius.z : call.radius.y) : (py > 0.0f ? call.radius.w : call.radius.x);
            rad = std::min(rad, std::min(hx, hy));
            f32 qx = std::fabs(px) - hx + rad, qy = std::fabs(py) - hy + rad;
            f32 d = std::min(std::max(qx, qy), 0.0f) + std::sqrt(std::max(qx, 0.0f) * std::max(qx, 0.0f) + std::max(qy, 0.0f) * std::max(qy, 0.0f)) - rad;
            f32 mask = clampf(0.5f - d * sx, 0.0f, 1.0f) * call.opacity;
            if (mask <= 0.002f) continue;

            f32 u = clampf(lx / std::max(call.rect.w, 1.0f), 0.0f, 1.0f);
            f32 r = 0.04f, g = 0.05f, b = 0.07f, a = 1.0f;
            if (fxKind == 0u) {
                f32 sxp = (u - 0.5f) * asp, syp = v - 0.5f;
                f32 c0x = std::sin(t * sp * 0.35f) * 0.4f, c0y = std::cos(t * sp * 0.28f) * 0.25f;
                f32 c1x = std::cos(t * sp * 0.3f) * 0.45f, c1y = std::sin(t * sp * 0.24f) * 0.28f;
                f32 g0 = std::exp(-((sxp - c0x) * (sxp - c0x) + (syp - c0y) * (syp - c0y)) * 2.8f);
                f32 g1 = std::exp(-((sxp - c1x) * (sxp - c1x) + (syp - c1y) * (syp - c1y)) * 2.4f);
                f32 n = vkFbm(sxp * 1.6f + t * sp * 0.2f, syp * 1.6f);
                r = 0.08f + (ar * (g0 * 0.85f + n * 0.22f) + br * (g1 * 0.7f)) * amt;
                g = 0.10f + (ag * (g0 * 0.85f + n * 0.22f) + bg * (g1 * 0.7f)) * amt;
                b = 0.15f + (ab * (g0 * 0.85f + n * 0.22f) + bb * (g1 * 0.7f)) * amt;
            } else if (fxKind == 1u) {
                f32 diag = u * 0.78f + v * 0.62f;
                f32 sheen = std::sin(diag * 10.0f - t * sp * 0.65f) * 0.5f + 0.5f;
                f32 ph = 6.2831853f * (sheen * 0.36f);
                f32 ir = 0.54f + 0.26f * std::cos(ph + 0.38f);
                f32 ig = 0.56f + 0.24f * std::cos(ph + 1.76f);
                f32 ib = 0.64f + 0.32f * std::cos(ph + 3.52f);
                f32 st = std::exp(-std::pow((diag - 0.65f) * 6.0f, 2.0f)) * 0.55f;
                r = 0.12f + ir * (0.28f + st); g = 0.14f + ig * (0.28f + st); b = 0.19f + ib * (0.28f + st);
            } else if (fxKind == 2u) {
                f32 stepPx = call.params.p2.x > 4.0f ? call.params.p2.x : 22.0f;
                f32 dx = (vkFrac(lx / stepPx) - 0.5f) * stepPx;
                f32 dy = (vkFrac(ly / stepPx) - 0.5f) * stepPx;
                f32 m = 1.0f - vkSmooth(0.9f, 2.1f, std::sqrt(dx * dx + dy * dy));
                r = ar + br * m * 0.45f; g = ag + bg * m * 0.45f; b = ab + bb * m * 0.45f;
            } else if (fxKind == 3u) {
                f32 hor = 0.38f;
                if (v < hor) {
                    f32 f = std::pow(clampf(v / hor, 0.0f, 1.0f), 2.4f) * 0.42f;
                    r = 0.08f + br * f; g = 0.10f + bg * f; b = 0.16f + bb * f;
                } else {
                    f32 z = std::max(v - hor, 0.01f);
                    f32 gx = std::fabs(vkFrac(((u - 0.5f) * asp / z) - 0.5f) - 0.5f);
                    f32 gy = std::fabs(vkFrac((0.42f / z + t * 0.9f) - 0.5f) - 0.5f);
                    f32 lm = 1.0f - vkSmooth(0.015f, 0.055f, std::min(gx, gy));
                    f32 glow = std::exp(-z * 8.0f) * 0.4f;
                    r = 0.08f + br * (lm * vkSmooth(0.0f, 0.16f, z) * 0.8f + glow);
                    g = 0.10f + bg * (lm * vkSmooth(0.0f, 0.16f, z) * 0.8f + glow);
                    b = 0.16f + bb * (lm * vkSmooth(0.0f, 0.16f, z) * 0.8f + glow);
                }
            } else if (fxKind == 4u) {
                f32 q = vkFbm((u - 0.5f) * asp * 2.5f, (v - 0.5f) * 2.5f + t * 0.2f);
                f32 f = vkFbm((u - 0.5f) * asp * 2.5f + q * 2.0f, (v - 0.5f) * 2.5f - q * 1.4f);
                r = lerpf(0.08f, ar, clampf(f * 1.3f, 0.0f, 1.0f)) + br * std::pow(f, 2.2f) * 0.65f;
                g = lerpf(0.10f, ag, clampf(f * 1.3f, 0.0f, 1.0f)) + bg * std::pow(f, 2.2f) * 0.65f;
                b = lerpf(0.14f, ab, clampf(f * 1.3f, 0.0f, 1.0f)) + bb * std::pow(f, 2.2f) * 0.65f;
            } else if (fxKind == 5u) {
                f32 cx = (u - 0.5f) * 2.0f, cy = (v - 0.5f) * 2.0f;
                f32 rr = std::sqrt(cx * cx + cy * cy);
                f32 ring = 1.0f - vkSmooth(0.08f, 0.14f, std::fabs(rr - 0.74f));
                f32 arc = vkFrac((std::atan2(cy, cx) + t * 5.0f) / 6.2831853f);
                r = ar; g = ag; b = ab; a = ring * std::max(vkSmooth(0.15f, 0.96f, arc), 0.15f);
            } else {
                f32 lp = (u - 0.5f) * asp, lq = v - 0.5f;
                f32 rr = std::sqrt(lp * lp + lq * lq), lr = 0.32f;
                f32 inside = 1.0f - vkSmooth(lr - 0.01f, lr + 0.008f, rr);
                f32 hh = std::sqrt(std::max(0.0f, 1.0f - (rr * rr) / (lr * lr)));
                f32 ux = (lp - lp * (1.0f - hh) * 0.45f * inside) / asp + 0.5f;
                f32 uy = (lq - lq * (1.0f - hh) * 0.45f * inside) + 0.5f;
                f32 gr = vkSmooth(0.92f, 0.99f, std::max(std::cos(ux * 58.0f), std::cos(uy * 34.0f)));
                f32 rim = std::exp(-std::pow((rr - lr) * 28.0f, 2.0f)) * 0.65f;
                f32 st = vkSmooth(0.75f, 0.98f, std::sin((ux * 2.2f - uy * 1.4f) * 9.0f));
                r = 0.10f + gr * 0.24f + ar * st * 0.38f + rim * 0.85f;
                g = 0.12f + gr * 0.24f + ag * st * 0.38f + rim * 0.90f;
                b = 0.16f + gr * 0.24f + ab * st * 0.38f + rim * 1.0f;
            }
            u8* dst = fb + (static_cast<size_t>(y) * w + static_cast<size_t>(x)) * 4u;
            f32 al = clampf(a * mask, 0.0f, 1.0f);
            f32 inv = 1.0f - al;
            dst[2] = static_cast<u8>(clampf(r * al + (static_cast<f32>(dst[2]) / 255.0f) * inv, 0.0f, 1.0f) * 255.0f + 0.5f);
            dst[1] = static_cast<u8>(clampf(g * al + (static_cast<f32>(dst[1]) / 255.0f) * inv, 0.0f, 1.0f) * 255.0f + 0.5f);
            dst[0] = static_cast<u8>(clampf(b * al + (static_cast<f32>(dst[0]) / 255.0f) * inv, 0.0f, 1.0f) * 255.0f + 0.5f);
            dst[3] = 255u;
        }
    }
}

inline void boxBlurBgra(const u8* src, std::vector<u8>& dst, u32 w, u32 h) {
    dst.resize(static_cast<size_t>(w) * h * 4u);
    std::vector<u8> tmp(dst.size());
    constexpr i32 rad = 5;
    for (u32 y = 0; y < h; ++y) {
        for (u32 x = 0; x < w; ++x) {
            u32 sr = 0, sg = 0, sb = 0, cnt = 0;
            for (i32 dx = -rad; dx <= rad; ++dx) {
                i32 sx = std::clamp(static_cast<i32>(x) + dx * 2, 0, static_cast<i32>(w) - 1);
                const u8* p = src + (static_cast<size_t>(y) * w + static_cast<size_t>(sx)) * 4u;
                sb += p[0]; sg += p[1]; sr += p[2]; ++cnt;
            }
            u8* d = tmp.data() + (static_cast<size_t>(y) * w + static_cast<size_t>(x)) * 4u;
            d[0] = static_cast<u8>(sb / cnt); d[1] = static_cast<u8>(sg / cnt); d[2] = static_cast<u8>(sr / cnt); d[3] = 255u;
        }
    }
    for (u32 y = 0; y < h; ++y) {
        for (u32 x = 0; x < w; ++x) {
            u32 sr = 0, sg = 0, sb = 0, cnt = 0;
            for (i32 dy = -rad; dy <= rad; ++dy) {
                i32 sy = std::clamp(static_cast<i32>(y) + dy * 2, 0, static_cast<i32>(h) - 1);
                const u8* p = tmp.data() + (static_cast<size_t>(sy) * w + static_cast<size_t>(x)) * 4u;
                sb += p[0]; sg += p[1]; sr += p[2]; ++cnt;
            }
            u8* d = dst.data() + (static_cast<size_t>(y) * w + static_cast<size_t>(x)) * 4u;
            d[0] = static_cast<u8>(sb / cnt); d[1] = static_cast<u8>(sg / cnt); d[2] = static_cast<u8>(sr / cnt); d[3] = 255u;
        }
    }
}

}

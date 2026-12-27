#pragma once

#include "render/core/plan.h"
#include "render/vulkan/fxraster.h"

namespace laque::vk {

inline f32 sdRoundBox2D(f32 px, f32 py, f32 hx, f32 hy, f32 rtl, f32 rtr, f32 rbr, f32 rbl, f32 smooth = 0.0f) {
    f32 r = px > 0.0f ? (py > 0.0f ? rbr : rtr) : (py > 0.0f ? rbl : rtl);
    f32 maxR = std::min(hx, hy);
    if (r > maxR) r = maxR;
    f32 qx = std::fabs(px) - hx + r;
    f32 qy = std::fabs(py) - hy + r;
    f32 dx = qx > 0.0f ? qx : 0.0f;
    f32 dy = qy > 0.0f ? qy : 0.0f;
    if (smooth > 0.001f) {
        f32 k = lerpf(2.0f, 4.2f, clampf(smooth, 0.0f, 1.0f));
        f32 dist = std::pow(std::max(std::pow(dx, k) + std::pow(dy, k), 1e-12f), 1.0f / k);
        return std::min(std::max(qx, qy), 0.0f) + dist - r;
    }
    return std::min(std::max(qx, qy), 0.0f) + std::sqrt(dx * dx + dy * dy) - r;
}

inline f32 srgbToLin(f32 c) {
    c = clampf(c, 0.0f, 1.0f);
    return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
}
inline f32 linToSrgb(f32 c) {
    c = clampf(c, 0.0f, 1.0f);
    return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
}

inline void blendPixelBgra(u8* dst, f32 r, f32 g, f32 b, f32 a) {
    if (a <= 0.002f) return;
    if (a > 1.0f) a = 1.0f;
    f32 inv = 1.0f - a;
    f32 sr = srgbToLin(r), sg = srgbToLin(g), sb = srgbToLin(b);
    f32 dr = srgbToLin(static_cast<f32>(dst[2]) / 255.0f);
    f32 dg = srgbToLin(static_cast<f32>(dst[1]) / 255.0f);
    f32 db = srgbToLin(static_cast<f32>(dst[0]) / 255.0f);
    dst[2] = static_cast<u8>(linToSrgb(sr * a + dr * inv) * 255.0f + 0.5f);
    dst[1] = static_cast<u8>(linToSrgb(sg * a + dg * inv) * 255.0f + 0.5f);
    dst[0] = static_cast<u8>(linToSrgb(sb * a + db * inv) * 255.0f + 0.5f);
    dst[3] = 255u;
}

inline void rasterDrawList(u8* fb, u32 w, u32 h, const DrawList& list,
    const std::vector<VkTexSlot>& textures, const std::vector<u32>& fxKinds) {
    u8 cr = static_cast<u8>(clampf(list.clearColor.r, 0.0f, 1.0f) * 255.0f);
    u8 cg = static_cast<u8>(clampf(list.clearColor.g, 0.0f, 1.0f) * 255.0f);
    u8 cb = static_cast<u8>(clampf(list.clearColor.b, 0.0f, 1.0f) * 255.0f);
    for (u32 i = 0; i < w * h; ++i) {
        fb[i * 4u + 0u] = cb; fb[i * 4u + 1u] = cg; fb[i * 4u + 2u] = cr; fb[i * 4u + 3u] = 255u;
    }

    std::vector<u8> blurBuf;
    bool blurValid = false;
    f32 sx = static_cast<f32>(w) / std::max(list.width, 1.0f);
    f32 sy = static_cast<f32>(h) / std::max(list.height, 1.0f);
    auto colCh = [](u32 v, int sh) { return static_cast<f32>((v >> sh) & 255u) / 255.0f; };

    auto drawQuad = [&](const QuadInst& q) {
        f32 pad = q.kind == QuadShadow ? (q.shdBlur * 1.15f + 2.0f) : 0.0f;
        i32 x0 = std::max(0, static_cast<i32>(std::floor(std::max(q.x - pad, q.clipX) * sx)));
        i32 y0 = std::max(0, static_cast<i32>(std::floor(std::max(q.y - pad, q.clipY) * sy)));
        i32 x1 = std::min(static_cast<i32>(w), static_cast<i32>(std::ceil(std::min(q.x + q.w + pad, q.clipX + q.clipW) * sx)));
        i32 y1 = std::min(static_cast<i32>(h), static_cast<i32>(std::ceil(std::min(q.y + q.h + pad, q.clipY + q.clipH) * sy)));
        f32 hx = q.w * 0.5f, hy = q.h * 0.5f;

        if (q.kind == QuadShadow) {
            f32 sr = colCh(q.shadowColor, 0), sg = colCh(q.shadowColor, 8), sb = colCh(q.shadowColor, 16), sa = colCh(q.shadowColor, 24);
            f32 bl = std::max(q.shdBlur, 1.0f);
            for (i32 y = y0; y < y1; ++y) {
                f32 ly = (static_cast<f32>(y) + 0.5f) / sy - (q.y + q.shdOy);
                for (i32 x = x0; x < x1; ++x) {
                    f32 lx = (static_cast<f32>(x) + 0.5f) / sx - (q.x + q.shdOx);
                    f32 d = sdRoundBox2D(lx - hx, ly - hy, hx + q.shdSpread, hy + q.shdSpread, q.radTL, q.radTR, q.radBR, q.radBL);
                    f32 a = (1.0f - vkSmooth(-bl * 0.4f, bl * 1.1f, d)) * sa * q.opacity;
                    if (a > 0.002f) blendPixelBgra(fb + (static_cast<size_t>(y) * w + static_cast<size_t>(x)) * 4u, sr, sg, sb, a);
                }
            }
            return;
        }
        if (q.kind == QuadInsetShadow) {
            f32 sr = colCh(q.shadowColor, 0), sg = colCh(q.shadowColor, 8), sb = colCh(q.shadowColor, 16), sa = colCh(q.shadowColor, 24);
            for (i32 y = y0; y < y1; ++y) {
                f32 ly = (static_cast<f32>(y) + 0.5f) / sy - q.y;
                for (i32 x = x0; x < x1; ++x) {
                    f32 lx = (static_cast<f32>(x) + 0.5f) / sx - q.x;
                    f32 om = clampf(0.5f - sdRoundBox2D(lx - hx, ly - hy, hx, hy, q.radTL, q.radTR, q.radBR, q.radBL, q.cornerSmooth) * sx, 0.0f, 1.0f);
                    f32 im = clampf(0.5f - sdRoundBox2D(lx - q.shdOx - hx, ly - q.shdOy - hy, hx, hy, q.radTL, q.radTR, q.radBR, q.radBL) * sx, 0.0f, 1.0f);
                    f32 a = clampf(om - im, 0.0f, 1.0f) * sa * q.opacity;
                    if (a > 0.002f) blendPixelBgra(fb + (static_cast<size_t>(y) * w + static_cast<size_t>(x)) * 4u, sr, sg, sb, a);
                }
            }
            return;
        }
        f32 r0 = colCh(q.bg0, 0), g0 = colCh(q.bg0, 8), b0 = colCh(q.bg0, 16), a0 = colCh(q.bg0, 24);
        f32 r1 = colCh(q.bg1, 0), g1 = colCh(q.bg1, 8), b1 = colCh(q.bg1, 16), a1 = colCh(q.bg1, 24);
        f32 br = colCh(q.borderColor, 0), bg = colCh(q.borderColor, 8), bb = colCh(q.borderColor, 16), ba = colCh(q.borderColor, 24);
        bool hasBdr = (q.bdrT + q.bdrR + q.bdrB + q.bdrL) > 0.001f;
        const VkTexSlot* tex = (q.kind == QuadImage && q.texId != kNoTexture && q.texId <= textures.size() && !textures[q.texId - 1].rgba.empty()) ? &textures[q.texId - 1] : nullptr;
        for (i32 y = y0; y < y1; ++y) {
            f32 ly = (static_cast<f32>(y) + 0.5f) / sy - q.y;
            for (i32 x = x0; x < x1; ++x) {
                f32 lx = (static_cast<f32>(x) + 0.5f) / sx - q.x;
                f32 om = clampf(0.5f - sdRoundBox2D(lx - hx, ly - hy, hx, hy, q.radTL, q.radTR, q.radBR, q.radBL, q.cornerSmooth) * sx, 0.0f, 1.0f);
                if (om <= 0.001f) continue;
                u8* p = fb + (static_cast<size_t>(y) * w + static_cast<size_t>(x)) * 4u;
                f32 fr = r0, fg = g0, fbv = b0, fa = a0;
                if (q.kind == QuadBackdrop && blurValid) {
                    const u8* bp = blurBuf.data() + (static_cast<size_t>(y) * w + static_cast<size_t>(x)) * 4u;
                    fr = static_cast<f32>(bp[2]) / 255.0f;
                    fg = static_cast<f32>(bp[1]) / 255.0f;
                    fbv = static_cast<f32>(bp[0]) / 255.0f;
                    rcore::gradeGlassCpu(fr, fg, fbv, q, static_cast<f32>(x), static_cast<f32>(y));
                    fa = 1.0f;
                } else if (tex) {
                    f32 u = lerpf(q.u0, q.u1, clampf(lx / std::max(q.w, 1.0f), 0.0f, 1.0f));
                    f32 v = lerpf(q.v0, q.v1, clampf(ly / std::max(q.h, 1.0f), 0.0f, 1.0f));
                    u32 tx = std::min(tex->w - 1u, static_cast<u32>(u * static_cast<f32>(tex->w)));
                    u32 ty = std::min(tex->h - 1u, static_cast<u32>(v * static_cast<f32>(tex->h)));
                    const u8* tp = tex->rgba.data() + (static_cast<size_t>(ty) * tex->w + tx) * 4u;
                    fr = (static_cast<f32>(tp[0]) / 255.0f) * r0;
                    fg = (static_cast<f32>(tp[1]) / 255.0f) * g0;
                    fbv = (static_cast<f32>(tp[2]) / 255.0f) * b0;
                    fa = (static_cast<f32>(tp[3]) / 255.0f) * a0;
                } else if (q.gradMode > 0.5f) {
                    f32 nx = lx / std::max(q.w, 1.0f) - 0.5f, ny = ly / std::max(q.h, 1.0f) - 0.5f;
                    f32 t = q.gradMode < 1.5f ? clampf(nx * q.gradX + ny * q.gradY + 0.5f, 0.0f, 1.0f) : clampf(std::sqrt(nx * nx + ny * ny) * 2.0f, 0.0f, 1.0f);
                    fr = lerpf(r0, r1, t); fg = lerpf(g0, g1, t); fbv = lerpf(b0, b1, t); fa = lerpf(a0, a1, t);
                }
                if (hasBdr) {
                    f32 ix = std::max((q.w - q.bdrL - q.bdrR) * 0.5f, 0.0f), iy = std::max((q.h - q.bdrT - q.bdrB) * 0.5f, 0.0f);
                    f32 im = clampf(0.5f - sdRoundBox2D(lx - (q.bdrL + ix), ly - (q.bdrT + iy), ix, iy, std::max(0.0f, q.radTL - 1.0f), std::max(0.0f, q.radTR - 1.0f), std::max(0.0f, q.radBR - 1.0f), std::max(0.0f, q.radBL - 1.0f), q.cornerSmooth) * sx, 0.0f, 1.0f);
                    blendPixelBgra(p, fr, fg, fbv, fa * im * q.opacity);
                    blendPixelBgra(p, br, bg, bb, ba * clampf(om - im, 0.0f, 1.0f) * q.opacity);
                } else {
                    blendPixelBgra(p, fr, fg, fbv, fa * om * q.opacity);
                }
            }
        }
    };

    auto drawGlyph = [&](const GlyphInst& g) {
        if (!list.atlasData || list.atlasW == 0 || list.atlasH == 0) return;
        i32 x0 = std::max(0, static_cast<i32>(std::floor(std::max(g.x, g.clipX) * sx)));
        i32 y0 = std::max(0, static_cast<i32>(std::floor(std::max(g.y, g.clipY) * sy)));
        i32 x1 = std::min(static_cast<i32>(w), static_cast<i32>(std::ceil(std::min(g.x + g.w, g.clipX + g.clipW) * sx)));
        i32 y1 = std::min(static_cast<i32>(h), static_cast<i32>(std::ceil(std::min(g.y + g.h, g.clipY + g.clipH) * sy)));
        f32 crg = colCh(g.color, 0), cgg = colCh(g.color, 8), cbg = colCh(g.color, 16), cag = colCh(g.color, 24);
        for (i32 y = y0; y < y1; ++y) {
            f32 v = clampf(((static_cast<f32>(y) + 0.5f) / sy - g.y) / std::max(g.h, 0.001f), 0.0f, 1.0f);
            u32 ay = std::min(list.atlasH - 1u, static_cast<u32>(lerpf(g.v0, g.v1, v) * static_cast<f32>(list.atlasH)));
            for (i32 x = x0; x < x1; ++x) {
                f32 px = (static_cast<f32>(x) + 0.5f) / sx;
                f32 py = (static_cast<f32>(y) + 0.5f) / sy;
                f32 chx = g.clipW * 0.5f, chy = g.clipH * 0.5f;
                f32 dc = sdRoundBox2D(px - (g.clipX + chx), py - (g.clipY + chy), chx, chy, g.clipRadTL, g.clipRadTR, g.clipRadBR, g.clipRadBL);
                if (dc > 0.5f) continue;
                f32 u = clampf((px - g.x) / std::max(g.w, 0.001f), 0.0f, 1.0f);
                u32 ax = std::min(list.atlasW - 1u, static_cast<u32>(lerpf(g.u0, g.u1, u) * static_cast<f32>(list.atlasW)));
                f32 cov = static_cast<f32>(list.atlasData[static_cast<size_t>(ay) * list.atlasW + ax]) / 255.0f;
                f32 cm = clampf(0.5f - dc, 0.0f, 1.0f);
                if (cov * cm > 0.01f) blendPixelBgra(fb + (static_cast<size_t>(y) * w + static_cast<size_t>(x)) * 4u, crg, cgg, cbg, cag * cov * cm);
            }
        }
    };

    auto drawTri = [&](const TriVert& a, const TriVert& b, const TriVert& c) {
        i32 x0 = std::max(0, static_cast<i32>(std::floor(std::max(std::min({ a.x, b.x, c.x }), a.clipX) * sx)));
        i32 y0 = std::max(0, static_cast<i32>(std::floor(std::max(std::min({ a.y, b.y, c.y }), a.clipY) * sy)));
        i32 x1 = std::min(static_cast<i32>(w), static_cast<i32>(std::ceil(std::min(std::max({ a.x, b.x, c.x }), a.clipX + a.clipW) * sx)));
        i32 y1 = std::min(static_cast<i32>(h), static_cast<i32>(std::ceil(std::min(std::max({ a.y, b.y, c.y }), a.clipY + a.clipH) * sy)));
        f32 denom = (b.y - c.y) * (a.x - c.x) + (c.x - b.x) * (a.y - c.y);
        if (std::fabs(denom) < 1e-4f) return;
        f32 inv = 1.0f / denom;
        for (i32 y = y0; y < y1; ++y) {
            f32 py = (static_cast<f32>(y) + 0.5f) / sy;
            for (i32 x = x0; x < x1; ++x) {
                f32 px = (static_cast<f32>(x) + 0.5f) / sx;
                f32 l1 = ((b.y - c.y) * (px - c.x) + (c.x - b.x) * (py - c.y)) * inv;
                f32 l2 = ((c.y - a.y) * (px - c.x) + (a.x - c.x) * (py - c.y)) * inv;
                f32 l3 = 1.0f - l1 - l2;
                if (l1 < 0.0f || l2 < 0.0f || l3 < 0.0f) continue;
                blendPixelBgra(fb + (static_cast<size_t>(y) * w + static_cast<size_t>(x)) * 4u,
                    colCh(a.color, 0) * l1 + colCh(b.color, 0) * l2 + colCh(c.color, 0) * l3,
                    colCh(a.color, 8) * l1 + colCh(b.color, 8) * l2 + colCh(c.color, 8) * l3,
                    colCh(a.color, 16) * l1 + colCh(b.color, 16) * l2 + colCh(c.color, 16) * l3,
                    colCh(a.color, 24) * l1 + colCh(b.color, 24) * l2 + colCh(c.color, 24) * l3);
            }
        }
    };

    rcore::LayerOpTable ops;
    rcore::resolveLayerOpacities(list, ops);
    for (u32 i = 0; i < list.cmdCount; ++i) {
        const DrawCmd& cmd = list.cmds[i];
        if (cmd.kind == CmdKind::Quads) {
            for (u32 k = 0; k < cmd.count; ++k) {
                u32 idx = cmd.offset + k;
                QuadInst q = list.quads[idx];
                q.opacity *= ops.quadOp[idx];
                drawQuad(q);
            }
        } else if (cmd.kind == CmdKind::Glyphs) {
            for (u32 k = 0; k < cmd.count; ++k) {
                u32 idx = cmd.offset + k;
                GlyphInst g = list.glyphs[idx];
                g.color = rcore::scalePackedAlpha(g.color, ops.glyphOp[idx]);
                drawGlyph(g);
            }
        } else if (cmd.kind == CmdKind::Tris) {
            for (u32 k = 0; k + 2 < cmd.count; k += 3) {
                u32 idx = cmd.offset + k;
                TriVert a = list.tris[idx], b = list.tris[idx + 1], c = list.tris[idx + 2];
                a.color = rcore::scalePackedAlpha(a.color, ops.triOp[idx]);
                b.color = rcore::scalePackedAlpha(b.color, ops.triOp[idx + 1]);
                c.color = rcore::scalePackedAlpha(c.color, ops.triOp[idx + 2]);
                drawTri(a, b, c);
            }
        } else if (cmd.kind == CmdKind::Blur) { boxBlurBgra(fb, blurBuf, w, h); blurValid = true; }
        else if (cmd.kind == CmdKind::Shader && cmd.offset < list.shaderCallCount) {
            const ShaderCall& sc = list.shaderCalls[cmd.offset];
            if (sc.shader != kNoShader && sc.shader <= fxKinds.size()) {
                rasterFxShader(fb, w, h, list, sc, fxKinds[sc.shader - 1]);
            }
        }
    }
}

}

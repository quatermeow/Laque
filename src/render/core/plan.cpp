#include "render/core/plan.h"
#include <algorithm>
#include <cmath>

namespace laque::rcore {

f32 srgbToLin(f32 c) {
    c = clampf(c, 0.0f, 1.0f);
    return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
}

f32 linToSrgb(f32 c) {
    c = clampf(c, 0.0f, 1.0f);
    return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
}

void unpackRgba(u32 packed, f32& r, f32& g, f32& b, f32& a) {
    r = static_cast<f32>(packed & 255u) / 255.0f;
    g = static_cast<f32>((packed >> 8) & 255u) / 255.0f;
    b = static_cast<f32>((packed >> 16) & 255u) / 255.0f;
    a = static_cast<f32>((packed >> 24) & 255u) / 255.0f;
}

u32 scalePackedAlpha(u32 packed, f32 factor) {
    f32 a = static_cast<f32>((packed >> 24) & 255u) * clampf(factor, 0.0f, 1.0f);
    u32 ia = static_cast<u32>(clampf(a + 0.5f, 0.0f, 255.0f));
    return (packed & 0x00FFFFFFu) | (ia << 24);
}

f32 quadBoundsPad(const QuadInst& q) {
    if (q.kind == QuadShadow) return q.shdBlur * 1.4f + std::fabs(q.shdSpread) + 4.0f;
    return 1.5f;
}

BlurPlan computeBlurPlan(f32 radius) {
    BlurPlan p{};
    f32 r = clampf(radius, 1.0f, 128.0f);
    f32 lvl = clampf(std::log2(r) - 1.5f, 0.0f, static_cast<f32>(kBlurLevels - 1));
    p.lo = static_cast<u32>(std::floor(lvl));
    p.hi = p.lo + 1 < kBlurLevels ? p.lo + 1 : p.lo;
    p.mixFrac = lvl - std::floor(lvl);
    f32 spread = clampf(0.65f + r / 28.0f, 0.65f, 3.25f);
    for (u32 i = 0; i < kBlurLevels; ++i) {
        p.downOffsets[i] = spread;
        p.upOffsets[i] = spread * (1.0f + static_cast<f32>(i) * 0.14f);
    }
    return p;
}

void resolveLayerOpacities(const DrawList& list, LayerOpTable& out) {
    out.quadOp.assign(list.quadCount, 1.0f);
    out.glyphOp.assign(list.glyphCount, 1.0f);
    out.triOp.assign(list.triCount, 1.0f);
    f32 opStack[8] = { 1.0f };
    u32 depth = 1;
    for (u32 i = 0; i < list.cmdCount; ++i) {
        const DrawCmd& cmd = list.cmds[i];
        f32 lop = opStack[depth - 1];
        if (cmd.kind == CmdKind::PushLayer) {
            if (depth < 8) opStack[depth++] = lop * cmd.layerOpacity;
            continue;
        }
        if (cmd.kind == CmdKind::PopLayer) {
            if (depth > 1) --depth;
            continue;
        }
        if (cmd.kind == CmdKind::Quads) {
            for (u32 k = 0; k < cmd.count; ++k) out.quadOp[cmd.offset + k] = lop;
        } else if (cmd.kind == CmdKind::Glyphs) {
            for (u32 k = 0; k < cmd.count; ++k) out.glyphOp[cmd.offset + k] = lop;
        } else if (cmd.kind == CmdKind::Tris) {
            for (u32 k = 0; k < cmd.count; ++k) out.triOp[cmd.offset + k] = lop;
        }
    }
}

void gradeGlassCpu(f32& r, f32& g, f32& b, const QuadInst& q, f32 px, f32 py) {
    r = std::max(0.0f, (r - 0.5f) * q.blurContrast + 0.5f) * q.blurBright;
    g = std::max(0.0f, (g - 0.5f) * q.blurContrast + 0.5f) * q.blurBright;
    b = std::max(0.0f, (b - 0.5f) * q.blurContrast + 0.5f) * q.blurBright;

    f32 luma = r * 0.2126f + g * 0.7152f + b * 0.0722f;
    f32 maxC = std::max({ r, g, b });
    f32 minC = std::min({ r, g, b });
    f32 satBoost = q.blurSat + q.blurVibrancy * (1.0f - (maxC - minC));
    r = std::max(0.0f, lerpf(luma, r, satBoost));
    g = std::max(0.0f, lerpf(luma, g, satBoost));
    b = std::max(0.0f, lerpf(luma, b, satBoost));

    f32 tr, tg, tb, ta;
    unpackRgba(q.bg0, tr, tg, tb, ta);
    f32 mixAmt = clampf(ta * q.blurTintMix, 0.0f, 1.0f);
    r = lerpf(r, tr, mixAmt);
    g = lerpf(g, tg, mixAmt);
    b = lerpf(b, tb, mixAmt);

    if (q.blurGrain > 0.0005f) {
        f32 n = std::fmod(std::sin(px * 12.9898f + py * 78.233f) * 43758.5453f, 1.0f);
        if (n < 0.0f) n += 1.0f;
        f32 amt = (n - 0.5f) * q.blurGrain * 0.22f * std::sqrt(clampf(luma, 0.02f, 1.0f));
        r = clampf(r + amt, 0.0f, 1.0f);
        g = clampf(g + amt, 0.0f, 1.0f);
        b = clampf(b + amt, 0.0f, 1.0f);
    }
}

}

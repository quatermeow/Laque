#include <fx.h>

namespace laque {

namespace {

constexpr const char* kAuroraHlsl = R"(
float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv) {
    float sp = max(sP2.x, 0.05);
    float amt = sP2.y > 0.001 ? sP2.y : 1.0;
    float tt = t * sp * 0.42;
    float2 p = (uv - 0.5) * float2(size.x / max(size.y, 1.0), 1.0);
    float2 m = (mouseUv - 0.5) * float2(size.x / max(size.y, 1.0), 1.0);
    float n1 = lqFbm(p * 1.45 + float2(tt * 0.5, -tt * 0.35));
    float n2 = lqFbm(p * 2.1 + float2(-tt * 0.4, tt * 0.6) + n1 * 1.3);
    float2 c0 = float2(sin(tt * 0.8) * 0.45, cos(tt * 0.65) * 0.28);
    float2 c1 = float2(cos(tt * 0.7) * 0.52, sin(tt * 0.55) * 0.32);
    float g0 = exp(-dot(p - c0, p - c0) * 2.8);
    float g1 = exp(-dot(p - c1, p - c1) * 2.4);
    float gm = exp(-dot(p - m, p - m) * 5.0) * 0.55;
    float3 baseCol = lqSrgbToLin(float3(0.035, 0.042, 0.06));
    float3 colA = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(float3(0.24, 0.56, 1.0));
    float3 colB = sP1.a > 0.01 ? lqSrgbToLin(sP1.rgb) : lqSrgbToLin(float3(0.55, 0.28, 0.96));
    float3 col = baseCol;
    col += colA * (g0 * 0.85 + n2 * 0.28 + gm) * amt;
    col += colB * (g1 * 0.80 + n1 * 0.22) * amt;
    float vig = 1.0 - smoothstep(0.45, 1.35, length(p));
    col *= lerp(0.58, 1.0, vig);
    return float4(col, 1.0);
}
)";

constexpr const char* kHologramHlsl = R"(
float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv) {
    float sp = max(sP2.x, 0.05);
    float amt = sP2.y > 0.001 ? sP2.y : 1.0;
    float2 m = clamp(mouseUv, 0.0, 1.0);
    float2 d = uv - m;
    float dist = length(d);
    float angle = atan2(d.y, d.x);
    float diag = uv.x * 0.78 + uv.y * 0.62;
    float sheen = sin(diag * 10.0 - t * sp * 0.65 + dist * 3.5) * 0.5 + 0.5;
    float micro = lqNoise(localPx * 0.09 + float2(t * 0.15, -t * 0.1));
    float3 irid = lqPalette(sheen * 0.36 + angle * 0.045 + micro * 0.06,
        float3(0.54, 0.56, 0.64), float3(0.26, 0.24, 0.32),
        float3(1.0, 1.0, 1.0), float3(0.06, 0.28, 0.56));
    float3 base = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(float3(0.045, 0.052, 0.072));
    float spec = exp(-dist * dist * 6.5) * 0.65;
    float streak = exp(-pow((diag - 0.65 - sin(t * sp * 0.35) * 0.18) * 6.5, 2.0)) * 0.42;
    float3 tint = sP1.a > 0.01 ? lqSrgbToLin(sP1.rgb) : lqSrgbToLin(float3(0.38, 0.64, 1.0));
    float3 col = base + lqSrgbToLin(irid) * (0.20 + streak * 0.85) * amt + tint * spec * 0.55 * amt;
    float edge = 1.0 - smoothstep(0.0, 0.05, min(min(uv.x, 1.0 - uv.x), min(uv.y, 1.0 - uv.y)));
    col += lqSrgbToLin(float3(0.75, 0.82, 0.96)) * edge * 0.14;
    return float4(col, 1.0);
}
)";

constexpr const char* kDotGridHlsl = R"(
float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv) {
    float stepPx = sP2.x > 4.0 ? sP2.x : 22.0;
    float dotR = sP2.y > 0.3 ? sP2.y : 1.35;
    float2 cell = frac(localPx / stepPx) - 0.5;
    float d = length(cell * stepPx);
    float mask = 1.0 - smoothstep(dotR - 0.65, dotR + 0.55, d);
    float2 md = (uv - mouseUv) * size;
    float glow = exp(-dot(md, md) / (150.0 * 150.0));
    float3 bg = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(float3(0.045, 0.052, 0.07));
    float3 dc = sP1.a > 0.01 ? lqSrgbToLin(sP1.rgb) : lqSrgbToLin(float3(0.55, 0.62, 0.76));
    float3 col = bg + dc * mask * (0.24 + glow * 0.65) + dc * glow * 0.03;
    return float4(col, 1.0);
}
)";

constexpr const char* kCyberGridHlsl = R"(
float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv) {
    float sp = max(sP2.x, 0.05);
    float amt = sP2.y > 0.001 ? sP2.y : 1.0;
    float horizon = 0.38 + (clamp(mouseUv.y, 0.0, 1.0) - 0.5) * 0.08;
    float3 skyA = lqSrgbToLin(float3(0.025, 0.03, 0.055));
    float3 skyB = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(float3(0.18, 0.38, 0.85));
    float3 lineCol = sP1.a > 0.01 ? lqSrgbToLin(sP1.rgb) : lqSrgbToLin(float3(0.36, 0.72, 1.0));
    if (uv.y < horizon) {
        float h = saturate(uv.y / max(horizon, 0.01));
        float3 sc = lerp(skyA, skyB * 0.38, pow(h, 2.2));
        float sunD = length((uv - float2(0.5, horizon - 0.06)) * float2(size.x / max(size.y, 1.0), 1.0));
        float sun = smoothstep(0.19, 0.175, sunD);
        float scan = smoothstep(0.3, 0.7, frac(uv.y * 55.0));
        float3 sunCol = lerp(lineCol, skyB, saturate((horizon - uv.y) * 4.0));
        sc += sunCol * sun * lerp(0.85, 1.0, scan) * 0.9 * amt;
        sc += lineCol * exp(-sunD * 6.0) * 0.25 * amt;
        return float4(sc, 1.0);
    }
    float z = max(uv.y - horizon, 0.008);
    float2 g = float2((uv.x - 0.5) * (size.x / max(size.y, 1.0)) / z, 0.42 / z + t * sp * 1.4);
    float2 fw = max(fwidth(g), 0.01);
    float2 grid = abs(frac(g - 0.5) - 0.5) / fw;
    float lineM = 1.0 - min(min(grid.x, grid.y), 1.0);
    float fade = smoothstep(0.0, 0.18, z) * exp(-z * 0.4);
    float glow = exp(-z * 8.5);
    float3 col = skyA + lineCol * (lineM * fade * 0.88 + glow * 0.42) * amt;
    return float4(col, 1.0);
}
)";

constexpr const char* kPlasmaHlsl = R"(
float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv) {
    float sp = max(sP2.x, 0.05);
    float amt = sP2.y > 0.001 ? sP2.y : 1.0;
    float2 p = (uv - 0.5) * float2(size.x / max(size.y, 1.0), 1.0) * 2.6;
    float tt = t * sp * 0.38;
    float2 q = float2(lqFbm(p + float2(0.0, tt)), lqFbm(p + float2(5.2, 1.3 - tt)));
    float2 r = float2(lqFbm(p + 3.2 * q + float2(1.7, 9.2) + tt * 0.4), lqFbm(p + 3.2 * q + float2(8.3, 2.8) - tt * 0.3));
    float f = lqFbm(p + 2.4 * r);
    float3 cA = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(float3(0.10, 0.25, 0.58));
    float3 cB = sP1.a > 0.01 ? lqSrgbToLin(sP1.rgb) : lqSrgbToLin(float3(0.42, 0.82, 1.0));
    float3 col = lqSrgbToLin(float3(0.025, 0.03, 0.045));
    col = lerp(col, cA, saturate(f * 1.4));
    col += cB * pow(saturate(length(r) * 0.72), 2.5) * 0.85 * amt;
    return float4(col, 1.0);
}
)";

constexpr const char* kSpinnerHlsl = R"(
float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv) {
    float sp = max(sP2.x, 0.2);
    float2 p = (uv - 0.5) * 2.0;
    float r = length(p);
    float ringR = 0.74;
    float w = 0.14;
    float ring = 1.0 - smoothstep(w * 0.6, w, abs(r - ringR));
    float ang = atan2(p.y, p.x) + t * sp * 5.2;
    float arc = frac(ang / 6.2831853);
    float sweep = smoothstep(0.15, 0.96, arc);
    float tip = exp(-pow((1.0 - arc) * 10.0, 2.0));
    float3 baseCol = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(float3(0.37, 0.62, 1.0));
    float alpha = ring * max(sweep * 0.95, 0.12);
    float3 col = baseCol * (0.75 + tip * 1.15);
    return float4(col, saturate(alpha));
}
)";

constexpr const char* kLensGlassHlsl = R"(
float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv) {
    float2 asp = float2(size.x / max(size.y, 1.0), 1.0);
    float2 p = (uv - 0.5) * asp;
    float2 lensPos = (clamp(mouseUv, 0.1, 0.9) - 0.5) * asp;
    if (length(mouseUv - 0.5) > 0.8) lensPos = float2(sin(t * 0.6) * 0.28, cos(t * 0.45) * 0.08);
    float2 d = p - lensPos;
    float r = length(d);
    float lr = 0.32;
    float inside = 1.0 - smoothstep(lr - 0.01, lr + 0.008, r);
    float h = sqrt(max(0.0, 1.0 - (r * r) / (lr * lr)));
    float2 refractOff = d * (1.0 - h) * 0.48 * inside;
    float2 uvR = (p - refractOff * 1.18) / asp + 0.5;
    float2 uvG = (p - refractOff * 1.00) / asp + 0.5;
    float2 uvB = (p - refractOff * 0.82) / asp + 0.5;
    float3 tint = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(float3(0.37, 0.62, 1.0));
    float3 bg = lqSrgbToLin(float3(0.032, 0.038, 0.055));
    float gridR = smoothstep(0.92, 0.99, max(cos(uvR.x * 58.0), cos(uvR.y * 34.0)));
    float gridG = smoothstep(0.92, 0.99, max(cos(uvG.x * 58.0), cos(uvG.y * 34.0)));
    float gridB = smoothstep(0.92, 0.99, max(cos(uvB.x * 58.0), cos(uvB.y * 34.0)));
    float stripeR = smoothstep(0.75, 0.98, sin((uvR.x * 2.2 - uvR.y * 1.4) * 9.0 + t * 0.5));
    float stripeG = smoothstep(0.75, 0.98, sin((uvG.x * 2.2 - uvG.y * 1.4) * 9.0 + t * 0.5));
    float stripeB = smoothstep(0.75, 0.98, sin((uvB.x * 2.2 - uvB.y * 1.4) * 9.0 + t * 0.5));
    float3 col = bg + float3(gridR, gridG, gridB) * 0.14 + tint * float3(stripeR, stripeG, stripeB) * 0.28;
    float rim = exp(-pow((r - lr) * 32.0, 2.0));
    float spec = exp(-dot(d - float2(-0.12, -0.12), d - float2(-0.12, -0.12)) * 42.0);
    col += lqSrgbToLin(float3(0.84, 0.90, 1.0)) * (rim * 0.55 + spec * 0.95 + inside * 0.04);
    float shadow = (1.0 - inside) * exp(-pow(max(r - lr, 0.0) * 10.0, 2.0)) * 0.28;
    col *= (1.0 - shadow);
    return float4(max(col, 0.0), 1.0);
}
)";

}

namespace fx {

Str auroraSrc() { return kAuroraHlsl; }
Str hologramSrc() { return kHologramHlsl; }
Str dotGridSrc() { return kDotGridHlsl; }
Str cyberGridSrc() { return kCyberGridHlsl; }
Str plasmaSrc() { return kPlasmaHlsl; }
Str spinnerSrc() { return kSpinnerHlsl; }
Str lensGlassSrc() { return kLensGlassHlsl; }

ShaderParams makeTintParams(Color a, Color b, f32 speed, f32 intensity) {
    ShaderParams p{};
    p.p0 = { a.r, a.g, a.b, a.a };
    p.p1 = { b.r, b.g, b.b, b.a };
    p.p2 = { speed, intensity, 0.0f, 0.0f };
    return p;
}

}

void ShaderPack::init(Context& ui) {
    const Str hlsl[] = {
        fx::auroraSrc(), fx::hologramSrc(), fx::dotGridSrc(),
        fx::cyberGridSrc(), fx::plasmaSrc(), fx::spinnerSrc(), fx::lensGlassSrc()
    };
    for (u32 i = 0; i < static_cast<u32>(FxKind::Count); ++i) {
        ShaderId id = ui.createShaderBuiltin(i);
        if (id == kNoShader) id = ui.createShader(hlsl[i]);
        ids[i] = id;
    }
}

void ShaderPack::shutdown(Context& ui) {
    for (u32 i = 0; i < static_cast<u32>(FxKind::Count); ++i) {
        if (ids[i] != kNoShader) {
            ui.destroyShader(ids[i]);
            ids[i] = kNoShader;
        }
    }
}

ShaderId ShaderPack::get(FxKind kind) const {
    u32 idx = static_cast<u32>(kind);
    return idx < static_cast<u32>(FxKind::Count) ? ids[idx] : kNoShader;
}

bool ShaderPack::ready() const {
    for (u32 i = 0; i < static_cast<u32>(FxKind::Count); ++i) {
        if (ids[i] != kNoShader) return true;
    }
    return false;
}

Response ShaderPack::draw(Context& ui, Str key, FxKind kind, const Style& style, const ShaderParams& params, TextureId tex) const {
    ShaderId id = get(kind);
    if (id == kNoShader) {
        Style fb = style;
        if (!fb.bg.visible() && fb.grad.kind == GradKind::None) {
            fb.fillV(ui.theme().surfaceAlt, ui.theme().surface);
        }
        return ui.box(key, fb);
    }
    return ui.shaderSurface(key, id, style, params, tex);
}

}

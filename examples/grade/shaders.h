#pragma once

namespace grd {

inline const char* kViewerShaderSrc = R"(
float hash21(float2 p) {
    p = frac(p * float2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return frac(p.x * p.y);
}

float noise2(float2 p) {
    float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    return lerp(
        lerp(hash21(i), hash21(i + float2(1.0, 0.0)), f.x),
        lerp(hash21(i + float2(0.0, 1.0)), hash21(i + float2(1.0, 1.0)), f.x),
        f.y);
}

float fbm(float2 p) {
    float v = 0.0;
    float a = 0.5;
    float2x2 rot = float2x2(0.8, 0.6, -0.6, 0.8);
    for (int i = 0; i < 4; ++i) {
        v += a * noise2(p);
        p = mul(rot, p) * 2.04 + 7.3;
        a *= 0.5;
    }
    return v;
}

float3 sceneRaw(float2 uv, float2 size, int kind) {
    float2 p = uv;
    float y = 1.0 - p.y;
    float aspect = size.x / max(size.y, 1.0);
    float pyAa = max(1.0 / max(size.y, 1.0), fwidth(y));
    float3 col;

    if (kind == 0) {
        float horizon = 0.43;
        float skyT = saturate((y - horizon) / (1.0 - horizon));
        float3 skyLow = float3(0.72, 0.23, 0.07);
        float3 skyMid = float3(0.11, 0.14, 0.24);
        float3 skyTop = float3(0.015, 0.025, 0.055);
        col = lerp(skyLow, skyMid, smoothstep(0.0, 0.36, skyT));
        col = lerp(col, skyTop, smoothstep(0.28, 1.0, skyT));

        float2 sunPos = float2(0.64, 0.465);
        float sunD = length((float2(p.x, y) - sunPos) * float2(aspect, 1.0));
        col += float3(1.55, 0.62, 0.16) * exp(-sunD * 5.2) * 0.95;
        col += float3(2.8, 1.85, 0.95) * exp(-sunD * 22.0) * 1.15;

        float cloud = fbm(float2(p.x * 4.5 + 0.8, y * 18.0 + 0.3));
        float cloud2 = fbm(float2(p.x * 9.0 + 3.1, y * 28.0 - 0.6));
        float cm = smoothstep(0.46, 0.82, cloud * 0.72 + cloud2 * 0.28);
        float cBand = smoothstep(horizon + 0.02, horizon + 0.16, y) * smoothstep(0.92, 0.56, y);
        float3 cDark = float3(0.045, 0.048, 0.068);
        float3 cLit = float3(1.35, 0.52, 0.18) * exp(-sunD * 2.4);
        col = lerp(col, cDark + cLit * 0.85, cm * cBand * 0.78);

        float mtnFar = horizon + 0.018 + fbm(float2(p.x * 3.8 + 1.1, 0.4)) * 0.095;
        float mtnNear = horizon - 0.004 + fbm(float2(p.x * 6.2 + 4.7, 1.9)) * 0.055;
        float farMask = 1.0 - smoothstep(mtnFar - pyAa, mtnFar + pyAa, y);
        float nearMask = 1.0 - smoothstep(mtnNear - pyAa, mtnNear + pyAa, y);
        float h = saturate((mtnFar - y) / 0.095);
        float3 mCol = lerp(float3(0.11, 0.06, 0.075), float3(0.028, 0.026, 0.042), h);
        mCol += float3(0.52, 0.20, 0.08) * exp(-abs(p.x - sunPos.x) * 3.2) * (1.0 - h) * 0.35;
        col = lerp(col, mCol, farMask);
        col = lerp(col, float3(0.012, 0.014, 0.020), nearMask);

        float waterMask = 1.0 - smoothstep(horizon - pyAa, horizon + pyAa, y);
        if (waterMask > 0.001) {
            float d = max((horizon - y) / horizon, 0.0005);
            float wScale = lerp(52.0, 8.0, pow(d, 0.45));
            float rip1 = fbm(float2(p.x * 14.0, d * wScale));
            float rip2 = fbm(float2(p.x * 28.0 + 2.1, d * wScale * 1.8));
            float wave = (rip1 * 0.65 + rip2 * 0.35) - 0.5;
            float reflSun = exp(-abs(p.x - sunPos.x + wave * 0.08) * lerp(18.0, 4.5, d));
            float reflSpark = smoothstep(0.18, 0.48, wave + 0.25) * reflSun;
            float3 water = lerp(float3(0.055, 0.062, 0.088), float3(0.008, 0.012, 0.020), pow(d, 0.55));
            water += float3(0.45, 0.16, 0.06) * reflSun * (1.0 - d * 0.72) * 0.85;
            water += float3(1.95, 0.92, 0.32) * reflSpark * (1.0 - d * 0.45) * 1.15;
            float headDark = smoothstep(0.0, 0.38, abs(p.x - 0.12)) * 0.4 + 0.6;
            water *= lerp(0.55, 1.0, headDark);
            col = lerp(col, water, waterMask);
        }
    } else if (kind == 1) {
        float t = saturate(y);
        col = lerp(float3(0.68, 0.36, 0.18), float3(0.022, 0.045, 0.085), pow(t, 0.72));
        float sunD = length((float2(p.x, y) - float2(0.32, 0.56)) * float2(aspect, 1.0));
        col += float3(1.55, 0.82, 0.38) * exp(-sunD * 4.0) * 0.9;
        col += float3(2.4, 1.8, 1.1) * exp(-sunD * 18.0) * 0.75;

        float r1 = 0.50 + fbm(float2(p.x * 3.4 + 0.6, 0.5)) * 0.17;
        float r2 = 0.38 + fbm(float2(p.x * 4.8 + 2.7, 1.5)) * 0.14;
        float r3 = 0.25 + fbm(float2(p.x * 6.5 + 5.1, 2.5)) * 0.11;
        float r4 = 0.14 + fbm(float2(p.x * 9.0 + 7.4, 3.8)) * 0.08;
        float haze = fbm(float2(p.x * 3.0, y * 10.0));
        col = lerp(col, lerp(float3(0.24, 0.15, 0.16), float3(0.075, 0.075, 0.115), saturate((r1 - y) * 5.0)) + haze * float3(0.08, 0.045, 0.03), 1.0 - smoothstep(r1 - pyAa, r1 + pyAa, y));
        col = lerp(col, lerp(float3(0.14, 0.09, 0.10), float3(0.040, 0.046, 0.072), saturate((r2 - y) * 6.0)), 1.0 - smoothstep(r2 - pyAa, r2 + pyAa, y));
        col = lerp(col, lerp(float3(0.075, 0.048, 0.048), float3(0.018, 0.022, 0.034), saturate((r3 - y) * 7.0)), 1.0 - smoothstep(r3 - pyAa, r3 + pyAa, y));
        col = lerp(col, float3(0.008, 0.010, 0.015), 1.0 - smoothstep(r4 - pyAa, r4 + pyAa, y));
    } else if (kind == 2) {
        float t = saturate(y);
        col = lerp(float3(0.58, 0.38, 0.24), float3(0.06, 0.12, 0.22), pow(t, 0.68));
        float r1 = 0.54 + fbm(float2(p.x * 2.8 + 1.2, 0.5)) * 0.12;
        float r2 = 0.40 + fbm(float2(p.x * 4.2 + 3.4, 1.5)) * 0.11;
        float r3 = 0.24 + fbm(float2(p.x * 5.8 + 6.1, 2.5)) * 0.09;
        col = lerp(col, lerp(float3(0.32, 0.19, 0.12), float3(0.12, 0.075, 0.06), saturate((r1 - y) * 5.0)), 1.0 - smoothstep(r1 - pyAa, r1 + pyAa, y));
        col = lerp(col, lerp(float3(0.18, 0.10, 0.065), float3(0.065, 0.038, 0.032), saturate((r2 - y) * 6.0)), 1.0 - smoothstep(r2 - pyAa, r2 + pyAa, y));
        col = lerp(col, float3(0.032, 0.020, 0.018), 1.0 - smoothstep(r3 - pyAa, r3 + pyAa, y));
    } else {
        float wall = fbm(p * 6.5);
        col = lerp(float3(0.020, 0.022, 0.028), float3(0.078, 0.072, 0.068), wall);
        float beam = smoothstep(0.56, 0.02, abs((p.x - 0.16) - y * 0.60)) * smoothstep(0.0, 0.36, y);
        col += float3(0.52, 0.42, 0.32) * beam * 0.62;
        float2 bVec = (float2(p.x, y) - float2(0.50, 0.50)) * float2(aspect, 1.0);
        float bRad = 0.27;
        float dBall = length(bVec);
        float bAa = max(fwidth(dBall), 1.5 / max(size.y, 1.0));
        float bMask = 1.0 - smoothstep(bRad - bAa, bRad + bAa, dBall);
        if (bMask > 0.001) {
            float2 nxy = clamp(bVec / bRad, -1.0, 1.0);
            float nz = sqrt(max(0.0, 1.0 - dot(nxy, nxy)));
            float3 n = normalize(float3(nxy.x, nxy.y, nz));
            float3 l = normalize(float3(-0.52, 0.66, 0.54));
            float ndl = saturate(dot(n, l));
            float sp = pow(saturate(dot(normalize(l + float3(0, 0, 1)), n)), 44.0);
            float spBroad = pow(saturate(dot(normalize(l + float3(0, 0, 1)), n)), 10.0);
            float rim = pow(1.0 - nz, 3.2);
            float3 ballCol = float3(0.018, 0.022, 0.030)
                + float3(0.76, 0.62, 0.48) * ndl * 0.90
                + float3(1.0, 0.92, 0.82) * (sp * 1.45 + spBroad * 0.18)
                + float3(0.22, 0.36, 0.56) * rim * 0.72;
            col = lerp(col, ballCol, bMask);
        }
    }
    return max(col, 0.0);
}

float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv) {
    int kind = int(round(sP0.x));
    float exposure = sP0.y;
    float contrast = sP0.z;
    float temp = sP0.w;

    float tint = sP1.x;
    float sat = sP1.y;
    float grainAmt = sP1.z;
    float wipe = sP1.w;

    float3 liftRGB = sP2.xyz;
    float3 gammaRGB = sP3.xyz;

    float2 safeUv = clamp(uv, 0.0, 1.0);
    float3 raw = sceneRaw(safeUv, size, kind);
    float3 logCol = lerp(float3(0.11, 0.115, 0.12), pow(max(raw, 0.0005), 0.56) * 0.68, 0.82);

    float3 c = raw * pow(2.0, exposure);
    c.r *= 1.0 + temp * 0.28;
    c.b *= 1.0 - temp * 0.28;
    c.g *= 1.0 - tint * 0.18;
    c = max(c, 0.0);

    c = max(c + liftRGB * 0.12 * (1.0 - saturate(c)), 0.0);
    float3 gm = max(float3(1.0, 1.0, 1.0) - gammaRGB * 0.65, 0.42);
    c = pow(max(c, 0.0001), gm);

    float luma = dot(c, float3(0.2126, 0.7152, 0.0722));
    c = lerp(float3(luma, luma, luma), c, sat);

    float piv = 0.18;
    c = max((c - piv) * contrast + piv, 0.0);

    float vDist = length((safeUv - 0.5) * float2(1.12, 1.32));
    c *= lerp(1.0, 0.45, smoothstep(0.42, 1.08, vDist));

    float3 mapped = (c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14);
    float gr = (hash21(floor(localPx) + frac(t * 17.3)) - 0.5) * grainAmt * 0.055;
    mapped = saturate(mapped + gr);

    float3 outCol = mapped;
    if (wipe > 0.001) {
        float wAa = max(fwidth(safeUv.x), 1.0 / max(size.x, 1.0));
        float wMask = 1.0 - smoothstep(wipe - wAa, wipe + wAa, safeUv.x);
        outCol = lerp(mapped, saturate(logCol), wMask);
    }

    return float4(outCol, 1.0);
}
)";

}

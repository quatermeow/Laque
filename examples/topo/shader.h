#pragma once

namespace tp {

inline const char* kTopoShaderSrc = R"(
float tHash(float2 p) {
    p = frac(p * float2(127.1, 311.7));
    p += dot(p, p + 34.12);
    return frac(p.x * p.y);
}

float tNoise(float2 p) {
    float2 i = floor(p);
    float2 f = frac(p);
    float2 u = f * f * (3.0 - 2.0 * f);
    return lerp(
        lerp(tHash(i), tHash(i + float2(1.0, 0.0)), u.x),
        lerp(tHash(i + float2(0.0, 1.0)), tHash(i + float2(1.0, 1.0)), u.x),
        u.y);
}

float tFbm(float2 p, int octs) {
    float v = 0.0;
    float a = 0.52;
    float2x2 rot = float2x2(0.80, 0.60, -0.60, 0.80);
    for (int i = 0; i < 5; ++i) {
        if (i >= octs) break;
        v += a * tNoise(p);
        p = mul(rot, p) * 2.06 + float2(1.7, 9.2);
        a *= 0.49;
    }
    return v;
}

float smoothAbs(float x) {
    return sqrt(x * x + 0.008);
}

float terrainHeight(float2 w) {
    float2 warp = float2(tFbm(w * 0.85 + float2(1.2, 3.4), 3), tFbm(w * 0.85 + float2(6.8, 2.1), 3)) - 0.5;
    float base = tFbm(w * 0.92 + warp * 0.58, 5);
    float ridge1 = 1.0 - smoothAbs(tNoise(w * 1.45 + warp * 0.35 + 4.0) * 2.0 - 1.0);
    float ridge2 = 1.0 - smoothAbs(tNoise(w * 2.90 - warp * 0.25 + 1.5) * 2.0 - 1.0);
    float ridge = ridge1 * ridge1 * 0.58 + ridge2 * ridge2 * 0.26;
    float dist = length(w * float2(0.72, 0.95) - float2(0.10, -0.05));
    float island = smoothstep(1.95, 0.35, dist);
    float h = (base * 0.74 + ridge * 0.34) * (0.34 + 0.78 * island);
    float peak = exp(-dot(w - float2(-0.34, -0.18), w - float2(-0.34, -0.18)) * 2.4) * 0.28;
    float peak2 = exp(-dot(w - float2(0.56, 0.22), w - float2(0.56, 0.22)) * 3.1) * 0.22;
    return clamp(h + peak + peak2, 0.0, 1.0);
}

float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv) {
    float2 pan = sP0.xy;
    float zoom = max(sP0.z, 0.35);
    float sea = sP0.w;

    float azRad = sP1.x * 0.0174532925;
    float relief = sP1.y;
    float cDensity = sP1.z;
    float wRelief = sP2.x;
    float wContour = sP2.y;
    float wSlope = sP2.z;
    float wSum = max(wRelief + wContour + wSlope, 0.0001);
    wRelief /= wSum;
    wContour /= wSum;
    wSlope /= wSum;

    float aspect = size.x / max(size.y, 1.0);
    float2 w = (uv - 0.5) * float2(aspect, 1.0) * (2.6 / zoom) + pan;

    float h = terrainHeight(w);
    float eps = 0.0045 / zoom;
    float hx = terrainHeight(w + float2(eps, 0.0));
    float hy = terrainHeight(w + float2(0.0, eps));
    float2 grad = float2(hx - h, hy - h) / eps;
    float slope = length(grad);
    float3 n = normalize(float3(-grad.x * relief * 0.56, -grad.y * relief * 0.56, 1.0));
    float3 sunDir = normalize(float3(cos(azRad) * 0.78, sin(azRad) * 0.78, 0.58));
    float ndl = saturate(dot(n, sunDir));
    float3 shadowTint = float3(0.70, 0.75, 0.83);
    float3 lightTint = float3(1.04, 1.02, 0.97);
    float3 hillTint = lerp(shadowTint, lightTint, smoothstep(0.08, 0.92, ndl));

    float cFreq = 20.0 * cDensity;
    float hf = h * cFreq;
    float fw = max(fwidth(hf), 0.01);
    float minorDist = abs(frac(hf - 0.5) - 0.5) / fw;
    float majorDist = abs(frac(hf * 0.2 - 0.5) - 0.5) / (fw * 0.2);
    float cMinor = 1.0 - saturate(minorDist);
    float cMajor = 1.0 - saturate(majorDist);

    float shoreFw = max(fwidth(h - sea), 0.0012);
    float shore = 1.0 - saturate(abs(h - sea) / (shoreFw * 1.25));

    float3 col;
    if (h < sea) {
        float depth = saturate((sea - h) / max(sea, 0.01));
        float3 shallow = float3(0.69, 0.81, 0.87);
        float3 mid = float3(0.57, 0.72, 0.81);
        float3 deep = float3(0.47, 0.62, 0.73);
        col = lerp(shallow, mid, smoothstep(0.0, 0.45, depth));
        col = lerp(col, deep, smoothstep(0.38, 1.0, depth));
        float3 bLine = float3(0.28, 0.45, 0.58);
        col = lerp(col, bLine, cMinor * 0.22);
        col = lerp(col, bLine * 0.78, cMajor * 0.44);
    } else {
        float e = saturate((h - sea) / max(1.0 - sea, 0.01));
        float3 low = float3(0.75, 0.79, 0.71);
        float3 forest = float3(0.65, 0.72, 0.60);
        float3 rock = float3(0.78, 0.76, 0.72);
        float3 alpine = float3(0.86, 0.85, 0.82);
        float3 snow = float3(0.95, 0.96, 0.96);

        float3 rCol = float3(0.0, 0.0, 0.0);
        if (wRelief > 0.001) {
            rCol = lerp(low, forest, smoothstep(0.0, 0.24, e));
            rCol = lerp(rCol, rock, smoothstep(0.22, 0.56, e));
            rCol = lerp(rCol, alpine, smoothstep(0.53, 0.78, e));
            rCol = lerp(rCol, snow, smoothstep(0.76, 0.95, e));
            rCol *= hillTint;
        }
        float3 kCol = float3(0.0, 0.0, 0.0);
        if (wContour > 0.001) {
            kCol = lerp(float3(0.92, 0.91, 0.88), float3(0.84, 0.83, 0.79), e * 0.60);
            kCol *= lerp(0.95, 1.02, ndl);
        }
        float3 sCol = float3(0.0, 0.0, 0.0);
        if (wSlope > 0.001) {
            float st = saturate(slope * 0.48);
            sCol = lerp(float3(0.93, 0.93, 0.90), float3(0.80, 0.83, 0.84), smoothstep(0.08, 0.34, st));
            sCol = lerp(sCol, float3(0.86, 0.76, 0.54), smoothstep(0.32, 0.56, st));
            sCol = lerp(sCol, float3(0.80, 0.49, 0.34), smoothstep(0.54, 0.78, st));
            sCol = lerp(sCol, float3(0.64, 0.21, 0.19), smoothstep(0.76, 1.00, st));
            sCol *= lerp(0.93, 1.02, ndl);
        }
        col = rCol * wRelief + kCol * wContour + sCol * wSlope;

        float3 cCol = lerp(float3(0.36, 0.32, 0.27), float3(0.20, 0.21, 0.23), wSlope);
        float cMinA = lerp(0.22, 0.38, wContour);
        float cMajA = lerp(0.48, 0.68, wContour);
        col = lerp(col, cCol, cMinor * cMinA);
        col = lerp(col, cCol * 0.68, cMajor * cMajA);
    }

    col = lerp(col, float3(0.18, 0.34, 0.49), shore * 0.82);
    return float4(lqSrgbToLin(saturate(col)), 1.0);
}
)";

}

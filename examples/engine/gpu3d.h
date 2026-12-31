#pragma once

namespace eng {

inline constexpr int kGpuSceneTexW = 8;
inline constexpr int kGpuSceneTexH = 20;

inline const char* kGpuViewportShader = R"(
float4 loadScene(int x, int y) {
    return gImage.Load(int3(x, y, 0));
}

float3 mulRowMat(float3 r0, float3 r1, float3 r2, float3 v) {
    return float3(dot(r0, v), dot(r1, v), dot(r2, v));
}

float3 mulRowMatT(float3 r0, float3 r1, float3 r2, float3 v) {
    return r0 * v.x + r1 * v.y + r2 * v.z;
}

float safeInvScalar(float d) {
    if (abs(d) < 1e-6) return d >= 0.0 ? 1e6 : -1e6;
    return 1.0 / d;
}

float4 hitBoxLocal(float3 ro, float3 rd, float3 h) {
    float3 inv = float3(safeInvScalar(rd.x), safeInvScalar(rd.y), safeInvScalar(rd.z));
    float3 t0 = (-h - ro) * inv;
    float3 t1 = (h - ro) * inv;
    float3 tmin3 = min(t0, t1);
    float3 tmax3 = max(t0, t1);
    float tNear = max(max(tmin3.x, tmin3.y), tmin3.z);
    float tFar = min(min(tmax3.x, tmax3.y), tmax3.z);
    if (tNear > tFar || tFar < 0.001 || tNear < 0.001) return float4(-1.0, 0.0, 1.0, 0.0);
    float3 n = float3(0.0, 1.0, 0.0);
    if (tmin3.x >= tmin3.y && tmin3.x >= tmin3.z) n = float3(rd.x > 0.0 ? -1.0 : 1.0, 0.0, 0.0);
    else if (tmin3.y >= tmin3.z) n = float3(0.0, rd.y > 0.0 ? -1.0 : 1.0, 0.0);
    else n = float3(0.0, 0.0, rd.z > 0.0 ? -1.0 : 1.0);
    return float4(tNear, n);
}

float4 hitSphereLocal(float3 ro, float3 rd, float rad) {
    float b = dot(ro, rd);
    float c = dot(ro, ro) - rad * rad;
    float disc = b * b - c;
    if (disc < 0.0) return float4(-1.0, 0.0, 1.0, 0.0);
    float t = -b - sqrt(disc);
    if (t < 0.001) return float4(-1.0, 0.0, 1.0, 0.0);
    return float4(t, normalize(ro + rd * t));
}

float4 hitEntity(int idx, float3 ro, float3 rd) {
    int row = idx + 1;
    float4 pType = loadScene(0, row);
    float4 sShd = loadScene(1, row);
    float3 r0 = loadScene(2, row).xyz;
    float3 r1 = loadScene(3, row).xyz;
    float3 r2 = loadScene(4, row).xyz;

    float3 rel = ro - pType.xyz;
    float3 lro = mulRowMat(r0, r1, r2, rel);
    float3 lrd = mulRowMat(r0, r1, r2, rd);
    float4 res;
    if (pType.w > 3.5) {
        float rad = max(0.05, min(min(sShd.x, sShd.y), sShd.z) * 0.5);
        res = hitSphereLocal(lro, lrd, rad);
    } else {
        float3 halfExt = max(sShd.xyz * 0.5, 0.02);
        res = hitBoxLocal(lro, lrd, halfExt);
    }
    if (res.x > 0.0) res.yzw = normalize(mulRowMatT(r0, r1, r2, res.yzw));
    return res;
}

float traceShadow(float3 p, float3 lightDir, int count, int skipIdx) {
    float best = 1.0;
    for (int i = 0; i < 16; ++i) {
        if (i >= count) break;
        if (i == skipIdx) continue;
        float4 sShd = loadScene(1, i + 1);
        if (sShd.w < 0.5) continue;
        float4 h = hitEntity(i, p, lightDir);
        if (h.x > 0.0) {
            float soft = clamp(h.x * 0.055, 0.0, 0.28);
            best = min(best, soft);
            if (best <= 0.04) return 0.04;
        }
    }
    return best;
}

float computeAo(float3 p, int count, int skipIdx, float maxD, float strength) {
    float occ = 0.0;
    for (int i = 0; i < 16; ++i) {
        if (i >= count) break;
        if (i == skipIdx) continue;
        int row = i + 1;
        float4 pType = loadScene(0, row);
        float4 sShd = loadScene(1, row);
        float3 r0 = loadScene(2, row).xyz;
        float3 r1 = loadScene(3, row).xyz;
        float3 r2 = loadScene(4, row).xyz;
        float3 l = mulRowMat(r0, r1, r2, p - pType.xyz);
        float d;
        if (pType.w > 3.5) {
            float rad = max(0.05, min(min(sShd.x, sShd.y), sShd.z) * 0.5);
            d = max(0.0, length(l) - rad);
        } else {
            float3 q = max(abs(l) - sShd.xyz * 0.5, 0.0);
            d = length(q);
        }
        if (d < maxD) {
            float w = 1.0 - d / maxD;
            occ = max(occ, w * w * strength);
        }
    }
    return 1.0 - occ;
}

float3 ggxShade(float3 alb, float rough, float metal, float3 n, float3 v, float3 l, float3 lCol, float shadow, float ao) {
    float ndl = max(dot(n, l), 0.0);
    float ndv = max(dot(n, v), 0.001);
    float3 h = normalize(l + v);
    float ndh = max(dot(n, h), 0.0);
    float vdh = max(dot(v, h), 0.0);

    float3 f0 = lerp(float3(0.04, 0.04, 0.04), alb, metal);
    float fres = pow(1.0 - vdh, 5.0);
    float3 F = f0 + (1.0 - f0) * fres;

    float a = clamp(rough * rough, 0.025, 1.0);
    float a2 = a * a;
    float den = ndh * ndh * (a2 - 1.0) + 1.0;
    float D = a2 / max(3.14159265 * den * den, 0.0001);
    float k = ((rough + 1.0) * (rough + 1.0)) * 0.125;
    float g = (ndv / (ndv * (1.0 - k) + k)) * (ndl / (ndl * (1.0 - k) + k));
    float spec = (D * g) / max(4.0 * ndv * ndl, 0.001);

    float3 kd = (1.0 - F) * (1.0 - metal);
    float3 diff = kd * alb / 3.14159265;
    float3 direct = (diff + F * spec) * lCol * ndl * shadow;

    float3 rimDir = normalize(float3(-l.x * 0.8, 0.45, -l.z * 0.8));
    float rim = pow(1.0 - ndv, 3.0) * saturate(dot(n, rimDir) * 0.5 + 0.5);
    float hemi = n.y * 0.5 + 0.5;
    float3 envCol = lerp(float3(0.032, 0.033, 0.038), float3(0.155, 0.160, 0.175), hemi) * (1.0 - metal * 0.42);
    float3 refl = -v + n * (2.0 * dot(n, v));
    float band = exp(-pow((refl.y - 0.52) * 3.6, 2.0)) * (1.0 - rough * 0.80);
    float bandSide = exp(-pow((refl.x + 0.48) * 3.2, 2.0)) * exp(-pow((refl.y - 0.25) * 2.5, 2.0)) * (1.0 - rough * 0.72);
    float3 amb = alb * envCol * ao + f0 * (band * (0.34 + metal * 0.65) + bandSide * 0.24 * metal) * ao + rim * 0.055;
    return direct + amb;
}

float3 aces(float3 x) {
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

float4 shadeRay(float3 camPos, float3 rd, int count, int viewMode, bool showGrid, float3 keyDir, float3 keyCol, float3 bgCol, float2 floorFw, float fixedAo, bool computeAoFlag) {
    float floorDen = abs(rd.y) > 1e-4 ? rd.y : (rd.y >= 0.0 ? 1e-4 : -1e-4);
    float rawFt = -camPos.y / floorDen;
    float3 fpAll = camPos + rd * clamp(rawFt, 0.05, 56.0);

    if (viewMode == 1) {
        float3 col = bgCol;
        if (showGrid && abs(rd.y) > 1e-4 && rawFt > 0.05 && rawFt < 48.0) {
            float2 gMinor = abs(frac(fpAll.xz - 0.5) - 0.5) / floorFw;
            float lineMinor = 1.0 - min(min(gMinor.x, gMinor.y), 1.0);
            float2 gMajor = abs(frac(fpAll.xz * 0.2 - 0.5) - 0.5) / (floorFw * 0.2);
            float lineMajor = 1.0 - min(min(gMajor.x, gMajor.y), 1.0);
            float dXZ = length(fpAll.xz);
            float fade = saturate(1.0 - dXZ / 22.0);
            fade *= fade;
            col += (lineMinor * 0.022 + lineMajor * 0.045) * fade;
        }
        return float4(col, 1.0);
    }

    int hitIdx = -1;
    float4 best = float4(1e9, 0.0, 1.0, 0.0);
    for (int i = 0; i < 16; ++i) {
        if (i >= count) break;
        float4 h = hitEntity(i, camPos, rd);
        if (h.x > 0.0 && h.x < best.x) {
            best = h;
            hitIdx = i;
        }
    }

    float floorT = (abs(rd.y) > 1e-4 && rawFt > 0.05 && rawFt < 56.0) ? rawFt : 1e9;
    float outAo = fixedAo;
    float3 col = bgCol;
    if (hitIdx >= 0 && best.x < floorT) {
        int row = hitIdx + 1;
        float rough = loadScene(2, row).w;
        float metal = loadScene(3, row).w;
        float3 alb = loadScene(5, row).xyz;
        float3 wp = camPos + rd * best.x;
        if (viewMode == 2) {
            col = alb;
        } else {
            float sh = traceShadow(wp + best.yzw * 0.008, keyDir, count, hitIdx);
            if (computeAoFlag) outAo = computeAo(wp, count, hitIdx, 0.42, 0.46);
            col = ggxShade(alb, rough, metal, best.yzw, -rd, keyDir, keyCol, sh, outAo);
        }
        float fog = saturate((best.x - 12.0) / 34.0);
        col = lerp(col, bgCol, fog * fog);
    } else if (floorT < 52.0) {
        float3 fp = fpAll;
        float dXZ = length(fp.xz);
        float3 floorAlb = float3(0.025, 0.026, 0.030);
        if (viewMode == 2) {
            col = floorAlb;
        } else {
            float sh = traceShadow(fp + float3(0.0, 0.003, 0.0), keyDir, count, -1);
            if (computeAoFlag) outAo = computeAo(fp, count, -1, 0.90, 0.62);
            col = ggxShade(floorAlb, 0.88, 0.02, float3(0.0, 1.0, 0.0), -rd, keyDir, keyCol, sh, outAo);
        }
        if (showGrid) {
            float2 gMinor = abs(frac(fp.xz - 0.5) - 0.5) / floorFw;
            float lineMinor = 1.0 - min(min(gMinor.x, gMinor.y), 1.0);
            float2 gMajor = abs(frac(fp.xz * 0.2 - 0.5) - 0.5) / (floorFw * 0.2);
            float lineMajor = 1.0 - min(min(gMajor.x, gMajor.y), 1.0);
            float axisX = 1.0 - saturate(abs(fp.z) / max(floorFw.y * 1.45, 0.006));
            float axisZ = 1.0 - saturate(abs(fp.x) / max(floorFw.x * 1.45, 0.006));
            float gFade = saturate(1.0 - dXZ / 22.0);
            gFade *= gFade;
            col += (lineMinor * 0.020 + lineMajor * 0.048) * gFade;
            col = lerp(col, float3(0.38, 0.08, 0.08), axisX * gFade * 0.85);
            col = lerp(col, float3(0.09, 0.20, 0.42), axisZ * gFade * 0.85);
        }
        float fog = saturate(dXZ / 21.0);
        col = lerp(col, bgCol, fog * fog);
    }
    return float4(col, outAo);
}

float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv) {
    float4 c0 = loadScene(0, 0);
    float4 c1 = loadScene(1, 0);
    float4 c2 = loadScene(2, 0);
    float4 c3 = loadScene(3, 0);
    float4 c4 = loadScene(4, 0);
    float4 c5 = loadScene(5, 0);

    float3 camPos = c0.xyz;
    float focal = max(c0.w, 1.0);
    float3 camRight = c1.xyz;
    float3 camUp = c2.xyz;
    float3 camFwd = c3.xyz;
    int count = int(round(c3.w));
    int viewMode = int(round(c4.x));
    bool showGrid = c4.y > 0.5;
    float3 keyDir = normalize(c5.xyz);
    float3 keyCol = float3(2.65, 2.58, 2.48);

    float nx = (localPx.x - size.x * 0.5) / focal;
    float ny = -(localPx.y - size.y * 0.5) / focal;
    float3 rd0 = normalize(camFwd + camRight * nx + camUp * ny);

    float bgLum = lerp(0.034, 0.015, saturate(uv.y));
    float3 bgCol = viewMode == 1 ? lerp(float3(0.018, 0.019, 0.022), float3(0.010, 0.011, 0.013), saturate(uv.y))
                                 : float3(bgLum * 0.98, bgLum * 1.00, bgLum * 1.04);

    float floorDen = abs(rd0.y) > 1e-4 ? rd0.y : (rd0.y >= 0.0 ? 1e-4 : -1e-4);
    float rawFt = -camPos.y / floorDen;
    float3 fpAll = camPos + rd0 * clamp(rawFt, 0.05, 56.0);
    float2 floorFw = max(fwidth(fpAll.xz), 0.004);

    float invF = 1.0 / focal;
    float3 acc = float3(0.0, 0.0, 0.0);
    float cachedAo = 1.0;
    float edgeMag = 0.0;
    int used = 0;
    for (int s = 0; s < 4; ++s) {
        if (s > 0 && (viewMode == 1 || edgeMag <= 0.028)) break;
        float ox = s == 1 ? -0.375 : (s == 2 ? 0.125 : (s == 3 ? 0.375 : 0.0));
        float oy = s == 1 ? -0.125 : (s == 2 ? -0.375 : (s == 3 ? 0.125 : 0.0));
        float3 rds = s == 0 ? rd0 : normalize(camFwd + camRight * (nx + ox * invF) + camUp * (ny + oy * invF));
        float4 res = shadeRay(camPos, rds, count, viewMode, showGrid, keyDir, keyCol, bgCol, floorFw, cachedAo, s == 0);
        if (s == 0) {
            cachedAo = res.w;
            edgeMag = fwidth(dot(res.xyz, float3(0.299, 0.587, 0.114)));
        }
        acc += res.xyz;
        used += 1;
    }

    float3 col = acc / float(used);
    if (viewMode == 0) col = aces(col);
    return float4(col, 1.0);
}
)";

}

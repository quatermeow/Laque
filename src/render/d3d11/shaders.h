#pragma once

namespace laque {

inline constexpr const char* kQuadShaderSrc = R"(
struct QuadInst {
    float x, y, w, h;
    float clipX, clipY, clipW, clipH;
    float clipRadTL, clipRadTR, clipRadBR, clipRadBL;
    float radTL, radTR, radBR, radBL;
    float bdrT, bdrR, bdrB, bdrL;
    uint bg0, bg1, borderColor, shadowColor;
    float gradX, gradY, gradMode, opacity;
    float shdOx, shdOy, shdBlur, shdSpread;
    float u0, v0, u1, v1;
    uint kind, texId;
    float rotRad, scaleX, scaleY, emissive;
    float blurSat, blurGrain;
};

cbuffer FrameCB : register(b0) {
    float viewW;
    float viewH;
    float dpi;
    float time;
    float mouseX;
    float mouseY;
    float fpad0;
    float fpad1;
};

cbuffer DrawCB : register(b1) {
    uint baseInst;
    uint dpad0;
    uint dpad1;
    uint dpad2;
};

StructuredBuffer<QuadInst> gQuads : register(t0);
Texture2D gBackdropLo : register(t1);
Texture2D gBackdropHi : register(t2);
Texture2D gImage : register(t3);
SamplerState gLinear : register(s0);

struct VSOut {
    float4 pos : SV_Position;
    float2 localPos : TEXCOORD0;
    float2 boxPos : TEXCOORD1;
    nointerpolation uint idx : TEXCOORD2;
};

struct PSOut {
    float4 color : SV_Target0;
    float4 emissive : SV_Target1;
};

float3 srgbToLin(float3 c) {
    return pow(max(c, 0.0), 2.2);
}

float4 unpackColor(uint c) {
    float r = float(c & 255u) / 255.0;
    float g = float((c >> 8) & 255u) / 255.0;
    float b = float((c >> 16) & 255u) / 255.0;
    float a = float((c >> 24) & 255u) / 255.0;
    return float4(srgbToLin(float3(r, g, b)), a);
}

float sdRoundBox(float2 p, float2 b, float4 r) {
    r.xy = (p.x > 0.0) ? r.yz : r.xw;
    r.x = (p.y > 0.0) ? r.y : r.x;
    float2 q = abs(p) - b + r.x;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r.x;
}

float2 erfApprox(float2 x) {
    float2 s = sign(x);
    float2 a = abs(x);
    x = 1.0 + (0.278393 + (0.230389 + 0.078108 * (a * a)) * a) * a;
    x *= x;
    return s - s / (x * x);
}

float roundedBoxShadowX(float x, float y, float s, float corner, float2 halfSize) {
    float d = min(halfSize.y - corner - abs(y), 0.0);
    float c = halfSize.x - corner + sqrt(max(0.0, corner * corner - d * d));
    float2 integral = 0.5 + 0.5 * erfApprox((x + float2(-c, c)) * (sqrt(0.5) / max(s, 0.001)));
    return integral.y - integral.x;
}

float roundedBoxShadow(float2 lower, float2 upper, float2 pt, float sigma, float corner) {
    float2 center = (lower + upper) * 0.5;
    float2 halfSize = (upper - lower) * 0.5;
    pt -= center;
    float low = pt.y - halfSize.y;
    float high = pt.y + halfSize.y;
    float start = clamp(-3.0 * sigma, low, high);
    float end = clamp(3.0 * sigma, low, high);
    float step = (end - start) / 4.0;
    float y = start + step * 0.5;
    float value = 0.0;
    [unroll]
    for (int i = 0; i < 4; ++i) {
        value += roundedBoxShadowX(pt.x, pt.y - y, sigma, corner, halfSize) *
                 exp(-y * y / max(2.0 * sigma * sigma, 0.0001)) * step;
        y += step;
    }
    return value / max(sigma * 2.50662827, 0.0001);
}

float ignNoise(float2 p) {
    return frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715))));
}

float2 toLocal(QuadInst q, float2 pt) {
    float2 center = float2(q.x + q.w * 0.5, q.y + q.h * 0.5);
    float2 d = pt - center;
    float ca = cos(-q.rotRad);
    float sa = sin(-q.rotRad);
    float2 r = float2(d.x * ca - d.y * sa, d.x * sa + d.y * ca);
    float sx = abs(q.scaleX) > 0.001 ? q.scaleX : 1.0;
    float sy = abs(q.scaleY) > 0.001 ? q.scaleY : 1.0;
    return r / float2(sx, sy) + float2(q.w * 0.5, q.h * 0.5);
}

PSOut makeOut(float4 col, float emissive) {
    PSOut o;
    o.color = col;
    o.emissive = float4(col.rgb * emissive, col.a * (emissive > 0.001 ? 1.0 : 0.0));
    return o;
}

VSOut vsMain(uint vid : SV_VertexID, uint rawIid : SV_InstanceID) {
    uint iid = rawIid + baseInst;
    QuadInst q = gQuads[iid];
    float2 corners[6] = {
        float2(0, 0), float2(1, 0), float2(1, 1),
        float2(0, 0), float2(1, 1), float2(0, 1)
    };
    float2 uv = corners[vid];
    float pad = 2.0;
    float ox = 0.0;
    float oy = 0.0;
    if (q.kind == 1u) {
        pad = q.shdBlur * 2.8 + abs(q.shdSpread) + 4.0;
        ox = q.shdOx;
        oy = q.shdOy;
    }
    float2 halfBox = float2(q.w * 0.5 + pad, q.h * 0.5 + pad);
    float2 local = (uv * 2.0 - 1.0) * halfBox;
    local.x *= q.scaleX;
    local.y *= q.scaleY;
    float ca = cos(q.rotRad);
    float sa = sin(q.rotRad);
    float2 rot = float2(local.x * ca - local.y * sa, local.x * sa + local.y * ca);
    float2 center = float2(q.x + q.w * 0.5 + ox, q.y + q.h * 0.5 + oy);
    float2 pt = center + rot;

    VSOut o;
    o.pos = float4(pt.x / viewW * 2.0 - 1.0, 1.0 - pt.y / viewH * 2.0, 0.0, 1.0);
    o.localPos = pt;
    o.boxPos = toLocal(q, pt);
    o.idx = iid;
    return o;
}

PSOut psMain(VSOut inp) {
    QuadInst q = gQuads[inp.idx];
    float aa = 1.0 / max(dpi, 1.0);
    float scaleAvg = max((abs(q.scaleX) + abs(q.scaleY)) * 0.5, 0.001);
    float localAa = aa / scaleAvg;

    float2 clipHalf = float2(q.clipW, q.clipH) * 0.5;
    float2 clipP = inp.localPos - (float2(q.clipX, q.clipY) + clipHalf);
    float4 clipR = min(float4(q.clipRadTL, q.clipRadTR, q.clipRadBR, q.clipRadBL), min(clipHalf.x, clipHalf.y));
    float dClip = sdRoundBox(clipP, clipHalf, clipR);
    float clipMask = clamp(0.5 - dClip / max(aa, 0.001), 0.0, 1.0);
    if (clipMask <= 0.001) discard;

    float2 halfSize = float2(q.w, q.h) * 0.5;
    float2 p = inp.boxPos - halfSize;
    float maxR = min(halfSize.x, halfSize.y);
    float4 rad = min(float4(q.radTL, q.radTR, q.radBR, q.radBL), maxR);
    float avgR = (rad.x + rad.y + rad.z + rad.w) * 0.25;
    float dOuter = sdRoundBox(p, halfSize, rad);
    float outerMask = clamp(0.5 - dOuter / max(localAa, 0.001), 0.0, 1.0);

    float dither = (ignNoise(inp.pos.xy) - 0.5) * 0.0028;

    if (q.kind == 1u) {
        float sigma = max(q.shdBlur * 0.42, 0.75);
        float2 lower = float2(q.shdOx - q.shdSpread, q.shdOy - q.shdSpread);
        float2 upper = float2(q.w + q.shdOx + q.shdSpread, q.h + q.shdOy + q.shdSpread);
        float a = roundedBoxShadow(lower, upper, inp.boxPos, sigma, min(avgR + q.shdSpread, maxR + q.shdSpread));
        float4 sc = unpackColor(q.shadowColor);
        float fa = clamp(a * sc.a * q.opacity * clipMask, 0.0, 1.0);
        return makeOut(float4(sc.rgb * fa, fa), q.emissive);
    }

    if (q.kind == 2u) {
        if (outerMask <= 0.001) discard;
        float4 sc = unpackColor(q.shadowColor);
        float a = 0.0;
        if (q.shdBlur < 0.5) {
            float2 innerMin = float2(q.shdOx, q.shdOy);
            float2 innerMax = float2(q.w + q.shdOx, q.h + q.shdOy);
            float2 ih = (innerMax - innerMin) * 0.5;
            float2 ip = inp.boxPos - (innerMin + ih);
            float dIn = sdRoundBox(ip, ih, rad);
            float inMask = clamp(0.5 - dIn / max(localAa, 0.001), 0.0, 1.0);
            a = clamp(outerMask - inMask, 0.0, 1.0);
        } else {
            float sigma = max(q.shdBlur * 0.45, 0.5);
            float2 lower = float2(q.shdOx + q.shdSpread, q.shdOy + q.shdSpread);
            float2 upper = float2(q.w + q.shdOx - q.shdSpread, q.h + q.shdOy - q.shdSpread);
            float inside = roundedBoxShadow(lower, upper, inp.boxPos, sigma, avgR);
            a = outerMask * (1.0 - clamp(inside, 0.0, 1.0));
        }
        float fa = clamp(a * sc.a * q.opacity * clipMask, 0.0, 1.0);
        return makeOut(float4(sc.rgb * fa, fa), q.emissive);
    }

    if (outerMask <= 0.001) discard;

    if (q.kind == 4u) {
        float2 uv = float2(inp.localPos.x / viewW, inp.localPos.y / viewH);
        float3 lo = gBackdropLo.Sample(gLinear, uv).rgb;
        float3 hi = gBackdropHi.Sample(gLinear, uv).rgb;
        float3 blurred = lerp(lo, hi, clamp(q.shdSpread, 0.0, 1.0));
        float luma = dot(blurred, float3(0.2126, 0.7152, 0.0722));
        blurred = max(lerp(float3(luma, luma, luma), blurred, q.blurSat), 0.0);
        float4 tint = unpackColor(q.bg0);
        float grainAmt = q.blurGrain * 0.22 * sqrt(clamp(luma, 0.02, 1.0));
        float grain = (ignNoise(inp.pos.xy) - 0.5) * grainAmt;
        float3 col = lerp(blurred, tint.rgb, tint.a) + grain + dither * 0.35;
        float fa = outerMask * q.opacity * clipMask;
        return makeOut(float4(max(col, 0.0) * fa, fa), 0.0);
    }

    if (q.kind == 3u) {
        float2 boxUv = clamp(inp.boxPos / max(float2(q.w, q.h), 1.0), 0.0, 1.0);
        float2 imgUv = lerp(float2(q.u0, q.v0), float2(q.u1, q.v1), boxUv);
        float4 texCol = gImage.Sample(gLinear, imgUv);
        float4 tint = unpackColor(q.bg0);
        float4 fill = float4(texCol.rgb * tint.rgb, texCol.a * tint.a);
        float hasBdr = (q.bdrT + q.bdrR + q.bdrB + q.bdrL);
        if (hasBdr > 0.001) {
            float2 innerMin = float2(q.bdrL, q.bdrT);
            float2 innerMax = float2(q.w - q.bdrR, q.h - q.bdrB);
            float2 innerHalf = max((innerMax - innerMin) * 0.5, 0.0);
            float2 innerP = inp.boxPos - (innerMin + innerHalf);
            float4 innerRad = max(float4(
                q.radTL - max(q.bdrT, q.bdrL),
                q.radTR - max(q.bdrT, q.bdrR),
                q.radBR - max(q.bdrB, q.bdrR),
                q.radBL - max(q.bdrB, q.bdrL)), 0.0);
            innerRad = min(innerRad, min(innerHalf.x, innerHalf.y));
            float dInner = sdRoundBox(innerP, innerHalf, innerRad);
            float innerMask = clamp(0.5 - dInner / max(localAa, 0.001), 0.0, 1.0);
            float bdrMask = clamp(outerMask - innerMask, 0.0, 1.0);
            float4 bc = unpackColor(q.borderColor);
            float fillA = fill.a * innerMask * q.opacity * clipMask;
            float bdrA = bc.a * bdrMask * q.opacity * clipMask;
            return makeOut(float4(fill.rgb * fillA + bc.rgb * bdrA, clamp(fillA + bdrA, 0.0, 1.0)), q.emissive);
        }
        float fa = fill.a * outerMask * q.opacity * clipMask;
        return makeOut(float4(fill.rgb * fa, fa), q.emissive);
    }

    float4 fill = unpackColor(q.bg0);
    if (q.gradMode > 0.5) {
        float4 c1 = unpackColor(q.bg1);
        float t = 0.0;
        if (q.gradMode < 1.5) {
            float2 norm = (inp.boxPos / max(float2(q.w, q.h), 1.0)) - 0.5;
            t = clamp(dot(norm, float2(q.gradX, q.gradY)) + 0.5, 0.0, 1.0);
        } else {
            float2 norm = (inp.boxPos / max(float2(q.w, q.h), 1.0)) - 0.5;
            t = clamp(length(norm) * 2.0, 0.0, 1.0);
        }
        fill = lerp(fill, c1, t);
        fill.rgb = max(fill.rgb + dither, 0.0);
    }

    float hasBdr = (q.bdrT + q.bdrR + q.bdrB + q.bdrL);
    if (hasBdr > 0.001) {
        float2 innerMin = float2(q.bdrL, q.bdrT);
        float2 innerMax = float2(q.w - q.bdrR, q.h - q.bdrB);
        float2 innerHalf = max((innerMax - innerMin) * 0.5, 0.0);
        float2 innerP = inp.boxPos - (innerMin + innerHalf);
        float4 innerRad = max(float4(
            q.radTL - max(q.bdrT, q.bdrL),
            q.radTR - max(q.bdrT, q.bdrR),
            q.radBR - max(q.bdrB, q.bdrR),
            q.radBL - max(q.bdrB, q.bdrL)), 0.0);
        innerRad = min(innerRad, min(innerHalf.x, innerHalf.y));
        float dInner = sdRoundBox(innerP, innerHalf, innerRad);
        float innerMask = clamp(0.5 - dInner / max(localAa, 0.001), 0.0, 1.0);
        float bdrMask = clamp(outerMask - innerMask, 0.0, 1.0);

        float4 bc = unpackColor(q.borderColor);
        float fillA = fill.a * innerMask * q.opacity * clipMask;
        float bdrA = bc.a * bdrMask * q.opacity * clipMask;
        float3 outRgb = fill.rgb * fillA + bc.rgb * bdrA;
        float outA = fillA + bdrA;
        return makeOut(float4(outRgb, clamp(outA, 0.0, 1.0)), q.emissive);
    }

    float fa = fill.a * outerMask * q.opacity * clipMask;
    return makeOut(float4(fill.rgb * fa, fa), q.emissive);
}
)";

inline constexpr const char* kGlyphShaderSrc = R"(
struct GlyphInst {
    float x, y, w, h;
    float u0, v0, u1, v1;
    float clipX, clipY, clipW, clipH;
    float clipRad;
    uint color;
    float gammaBoost;
    float emissive;
};

cbuffer FrameCB : register(b0) {
    float viewW;
    float viewH;
    float dpi;
    float time;
    float mouseX;
    float mouseY;
    float fpad0;
    float fpad1;
};

cbuffer DrawCB : register(b1) {
    uint baseInst;
    uint dpad0;
    uint dpad1;
    uint dpad2;
};

StructuredBuffer<GlyphInst> gGlyphs : register(t0);
Texture2D<float> gAtlas : register(t1);
SamplerState gLinear : register(s0);

struct VSOut {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
    float2 localPos : TEXCOORD1;
    nointerpolation uint idx : TEXCOORD2;
};

struct PSOut {
    float4 color : SV_Target0;
    float4 emissive : SV_Target1;
};

float3 srgbToLin(float3 c) {
    return pow(max(c, 0.0), 2.2);
}

float4 unpackColor(uint c) {
    float r = float(c & 255u) / 255.0;
    float g = float((c >> 8) & 255u) / 255.0;
    float b = float((c >> 16) & 255u) / 255.0;
    float a = float((c >> 24) & 255u) / 255.0;
    return float4(srgbToLin(float3(r, g, b)), a);
}

float sdClip(float2 p, float2 b, float r) {
    float2 q = abs(p) - b + r;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;
}

VSOut vsMain(uint vid : SV_VertexID, uint rawIid : SV_InstanceID) {
    uint iid = rawIid + baseInst;
    GlyphInst g = gGlyphs[iid];
    float2 corners[6] = {
        float2(0, 0), float2(1, 0), float2(1, 1),
        float2(0, 0), float2(1, 1), float2(0, 1)
    };
    float2 uv01 = corners[vid];
    float2 pt = float2(g.x + uv01.x * g.w, g.y + uv01.y * g.h);
    VSOut o;
    o.pos = float4(pt.x / viewW * 2.0 - 1.0, 1.0 - pt.y / viewH * 2.0, 0.0, 1.0);
    o.uv = float2(lerp(g.u0, g.u1, uv01.x), lerp(g.v0, g.v1, uv01.y));
    o.localPos = pt;
    o.idx = iid;
    return o;
}

PSOut psMain(VSOut inp) {
    GlyphInst g = gGlyphs[inp.idx];
    float2 ch = float2(g.clipW, g.clipH) * 0.5;
    float2 cp = inp.localPos - (float2(g.clipX, g.clipY) + ch);
    float dc = sdClip(cp, ch, min(g.clipRad, min(ch.x, ch.y)));
    float clipMask = clamp(0.5 - dc / max(1.0 / max(dpi, 1.0), 0.001), 0.0, 1.0);
    if (clipMask <= 0.001) discard;

    float cov = gAtlas.Sample(gLinear, inp.uv);
    cov = pow(max(cov, 0.0), 1.0 / max(g.gammaBoost, 0.25));
    float4 col = unpackColor(g.color);
    float a = cov * col.a * clipMask;
    float4 outCol = float4(col.rgb * a, a);
    PSOut o;
    o.color = outCol;
    o.emissive = float4(outCol.rgb * g.emissive, outCol.a * (g.emissive > 0.001 ? 1.0 : 0.0));
    return o;
}
)";

inline constexpr const char* kTriShaderSrc = R"(
cbuffer FrameCB : register(b0) {
    float viewW;
    float viewH;
    float dpi;
    float time;
    float mouseX;
    float mouseY;
    float fpad0;
    float fpad1;
};

struct VSIn {
    float2 pos : POSITION;
    uint color : COLOR;
    float4 clip : TEXCOORD0;
    float4 clipRad : TEXCOORD1;
    float emissive : TEXCOORD2;
};

struct VSOut {
    float4 pos : SV_Position;
    float4 color : COLOR;
    float2 localPos : TEXCOORD0;
    float4 clip : TEXCOORD1;
    float4 clipRad : TEXCOORD2;
    float emissive : TEXCOORD3;
};

struct PSOut {
    float4 color : SV_Target0;
    float4 emissive : SV_Target1;
};

float3 srgbToLin(float3 c) {
    return pow(max(c, 0.0), 2.2);
}

float sdRoundBox(float2 p, float2 b, float4 r) {
    r.xy = (p.x > 0.0) ? r.yz : r.xw;
    r.x = (p.y > 0.0) ? r.y : r.x;
    float2 q = abs(p) - b + r.x;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r.x;
}

VSOut vsMain(VSIn v) {
    VSOut o;
    o.pos = float4(v.pos.x / viewW * 2.0 - 1.0, 1.0 - v.pos.y / viewH * 2.0, 0.0, 1.0);
    float r = float(v.color & 255u) / 255.0;
    float g = float((v.color >> 8) & 255u) / 255.0;
    float b = float((v.color >> 16) & 255u) / 255.0;
    float a = float((v.color >> 24) & 255u) / 255.0;
    o.color = float4(srgbToLin(float3(r, g, b)), a);
    o.localPos = v.pos;
    o.clip = v.clip;
    o.clipRad = v.clipRad;
    o.emissive = v.emissive;
    return o;
}

PSOut psMain(VSOut inp) {
    float2 ch = inp.clip.zw * 0.5;
    float2 cp = inp.localPos - (inp.clip.xy + ch);
    float4 cr = min(inp.clipRad, min(ch.x, ch.y));
    float dClip = sdRoundBox(cp, ch, cr);
    float aa = 1.0 / max(dpi, 1.0);
    float clipMask = clamp(0.5 - dClip / max(aa, 0.001), 0.0, 1.0);
    if (clipMask <= 0.001) discard;

    float a = inp.color.a * clipMask;
    float4 outCol = float4(inp.color.rgb * a, a);
    PSOut o;
    o.color = outCol;
    o.emissive = float4(outCol.rgb * inp.emissive, outCol.a * (inp.emissive > 0.001 ? 1.0 : 0.0));
    return o;
}
)";

}

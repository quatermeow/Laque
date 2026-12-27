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
    uint kind, texId, pad0, pad1;
};

cbuffer FrameCB : register(b0) {
    float viewW;
    float viewH;
    float dpi;
    float time;
};

cbuffer DrawCB : register(b1) {
    uint baseInst;
    uint dpad0;
    uint dpad1;
    uint dpad2;
};

StructuredBuffer<QuadInst> gQuads : register(t0);
Texture2D gBackdrop : register(t1);
SamplerState gLinear : register(s0);

struct VSOut {
    float4 pos : SV_Position;
    float2 localPos : TEXCOORD0;
    float2 boxPos : TEXCOORD1;
    nointerpolation uint idx : TEXCOORD2;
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
    float2 p0 = float2(q.x + ox - pad, q.y + oy - pad);
    float2 p1 = float2(q.x + q.w + ox + pad, q.y + q.h + oy + pad);
    float2 pt = lerp(p0, p1, uv);

    VSOut o;
    o.pos = float4(pt.x / viewW * 2.0 - 1.0, 1.0 - pt.y / viewH * 2.0, 0.0, 1.0);
    o.localPos = pt;
    o.boxPos = pt - float2(q.x, q.y);
    o.idx = iid;
    return o;
}

float4 psMain(VSOut inp) : SV_Target {
    QuadInst q = gQuads[inp.idx];
    float aa = 1.0 / max(dpi, 1.0);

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
    float outerMask = clamp(0.5 - dOuter / max(aa, 0.001), 0.0, 1.0);

    float hashNoise = (frac(sin(dot(inp.pos.xy, float2(12.9898, 78.233))) * 43758.5453) - 0.5) * 0.00018;

    if (q.kind == 1u) {
        float sigma = max(q.shdBlur * 0.42, 0.75);
        float2 lower = float2(q.shdOx - q.shdSpread, q.shdOy - q.shdSpread);
        float2 upper = float2(q.w + q.shdOx + q.shdSpread, q.h + q.shdOy + q.shdSpread);
        float a = roundedBoxShadow(lower, upper, inp.boxPos, sigma, min(avgR + q.shdSpread, maxR + q.shdSpread));
        float4 sc = unpackColor(q.shadowColor);
        float fa = clamp(a * sc.a * q.opacity * clipMask, 0.0, 1.0);
        return float4(sc.rgb * fa, fa);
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
            float inMask = clamp(0.5 - dIn / max(aa, 0.001), 0.0, 1.0);
            a = clamp(outerMask - inMask, 0.0, 1.0);
        } else {
            float sigma = max(q.shdBlur * 0.45, 0.5);
            float2 lower = float2(q.shdOx + q.shdSpread, q.shdOy + q.shdSpread);
            float2 upper = float2(q.w + q.shdOx - q.shdSpread, q.h + q.shdOy - q.shdSpread);
            float inside = roundedBoxShadow(lower, upper, inp.boxPos, sigma, avgR);
            a = outerMask * (1.0 - clamp(inside, 0.0, 1.0));
        }
        float fa = clamp(a * sc.a * q.opacity * clipMask, 0.0, 1.0);
        return float4(sc.rgb * fa, fa);
    }

    if (outerMask <= 0.001) discard;

    if (q.kind == 4u) {
        float2 uv = float2(inp.localPos.x / viewW, inp.localPos.y / viewH);
        float3 blurred = gBackdrop.Sample(gLinear, uv).rgb;
        float4 tint = unpackColor(q.bg0);
        float3 col = lerp(blurred, tint.rgb, tint.a) + hashNoise * 0.5;
        float fa = outerMask * q.opacity * clipMask;
        return float4(max(col, 0.0) * fa, fa);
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
        fill.rgb = max(fill.rgb + hashNoise, 0.0);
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
        float innerMask = clamp(0.5 - dInner / max(aa, 0.001), 0.0, 1.0);
        float bdrMask = clamp(outerMask - innerMask, 0.0, 1.0);

        float4 bc = unpackColor(q.borderColor);
        float fillA = fill.a * innerMask * q.opacity * clipMask;
        float bdrA = bc.a * bdrMask * q.opacity * clipMask;
        float3 outRgb = fill.rgb * fillA + bc.rgb * bdrA;
        float outA = fillA + bdrA;
        return float4(outRgb, clamp(outA, 0.0, 1.0));
    }

    float fa = fill.a * outerMask * q.opacity * clipMask;
    return float4(fill.rgb * fa, fa);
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
    uint pad0;
};

cbuffer FrameCB : register(b0) {
    float viewW;
    float viewH;
    float dpi;
    float time;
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

float4 psMain(VSOut inp) : SV_Target {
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
    return float4(col.rgb * a, a);
}
)";

inline constexpr const char* kTriShaderSrc = R"(
cbuffer FrameCB : register(b0) {
    float viewW;
    float viewH;
    float dpi;
    float time;
};

cbuffer DrawCB : register(b1) {
    uint baseInst;
    uint dpad0;
    uint dpad1;
    uint dpad2;
};

struct VSIn {
    float2 pos : POSITION;
    uint color : COLOR;
    float4 clip : TEXCOORD0;
};

struct VSOut {
    float4 pos : SV_Position;
    float4 color : COLOR;
    float2 localPos : TEXCOORD0;
    float4 clip : TEXCOORD1;
};

float3 srgbToLin(float3 c) {
    return pow(max(c, 0.0), 2.2);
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
    return o;
}

float4 psMain(VSOut inp) : SV_Target {
    if (inp.localPos.x < inp.clip.x || inp.localPos.y < inp.clip.y ||
        inp.localPos.x > inp.clip.x + inp.clip.z || inp.localPos.y > inp.clip.y + inp.clip.w) {
        discard;
    }
    return float4(inp.color.rgb * inp.color.a, inp.color.a);
}
)";

inline constexpr const char* kBlurShaderSrc = R"(
cbuffer BlurCB : register(b0) {
    float invW;
    float invH;
    float offset;
    float pad;
};

Texture2D gSrc : register(t0);
SamplerState gLinear : register(s0);

struct VSOut {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};

VSOut vsFull(uint vid : SV_VertexID) {
    float2 p = float2((vid << 1) & 2, vid & 2);
    VSOut o;
    o.uv = p;
    o.pos = float4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0);
    return o;
}

float4 psDown(VSOut inp) : SV_Target {
    float2 hp = float2(invW, invH) * offset;
    float4 sum = gSrc.Sample(gLinear, inp.uv) * 4.0;
    sum += gSrc.Sample(gLinear, inp.uv - hp);
    sum += gSrc.Sample(gLinear, inp.uv + hp);
    sum += gSrc.Sample(gLinear, inp.uv + float2(hp.x, -hp.y));
    sum += gSrc.Sample(gLinear, inp.uv + float2(-hp.x, hp.y));
    return sum * 0.125;
}

float4 psUp(VSOut inp) : SV_Target {
    float2 hp = float2(invW, invH) * offset;
    float4 sum = gSrc.Sample(gLinear, inp.uv + float2(-hp.x * 2.0, 0.0));
    sum += gSrc.Sample(gLinear, inp.uv + float2(-hp.x, hp.y)) * 2.0;
    sum += gSrc.Sample(gLinear, inp.uv + float2(0.0, hp.y * 2.0));
    sum += gSrc.Sample(gLinear, inp.uv + float2(hp.x, hp.y)) * 2.0;
    sum += gSrc.Sample(gLinear, inp.uv + float2(hp.x * 2.0, 0.0));
    sum += gSrc.Sample(gLinear, inp.uv + float2(hp.x, -hp.y)) * 2.0;
    sum += gSrc.Sample(gLinear, inp.uv + float2(0.0, -hp.y * 2.0));
    sum += gSrc.Sample(gLinear, inp.uv + float2(-hp.x, -hp.y)) * 2.0;
    return sum / 12.0;
}
)";

}

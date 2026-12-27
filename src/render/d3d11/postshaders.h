#pragma once

namespace laque {

inline constexpr const char* kBlurShaderSrc = R"(
cbuffer BlurCB : register(b0) {
    float invW;
    float invH;
    float offset;
    float mode;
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

float luma709(float3 c) {
    return dot(c, float3(0.2126, 0.7152, 0.0722));
}

float karisWeight(float3 c) {
    return 1.0 / (1.0 + luma709(max(c, 0.0)));
}

float4 psDown(VSOut inp) : SV_Target {
    float2 hp = float2(invW, invH) * offset;
    float4 c = gSrc.Sample(gLinear, inp.uv);
    float4 a = gSrc.Sample(gLinear, inp.uv - hp);
    float4 b = gSrc.Sample(gLinear, inp.uv + float2(hp.x, -hp.y));
    float4 d = gSrc.Sample(gLinear, inp.uv + float2(-hp.x, hp.y));
    float4 e = gSrc.Sample(gLinear, inp.uv + hp);
    if (mode > 0.5) {
        float wc = karisWeight(c.rgb) * 4.0;
        float wa = karisWeight(a.rgb);
        float wb = karisWeight(b.rgb);
        float wd = karisWeight(d.rgb);
        float we = karisWeight(e.rgb);
        float wsum = max(wc + wa + wb + wd + we, 1e-4);
        return (c * wc + a * wa + b * wb + d * wd + e * we) / wsum;
    }
    return (c * 4.0 + a + b + d + e) * 0.125;
}

float4 psUp(VSOut inp) : SV_Target {
    float2 hp = float2(invW, invH) * offset;
    float4 sum = gSrc.Sample(gLinear, inp.uv + float2(-hp.x, -hp.y));
    sum += gSrc.Sample(gLinear, inp.uv + float2(0.0, -hp.y)) * 2.0;
    sum += gSrc.Sample(gLinear, inp.uv + float2(hp.x, -hp.y));
    sum += gSrc.Sample(gLinear, inp.uv + float2(-hp.x, 0.0)) * 2.0;
    sum += gSrc.Sample(gLinear, inp.uv) * 4.0;
    sum += gSrc.Sample(gLinear, inp.uv + float2(hp.x, 0.0)) * 2.0;
    sum += gSrc.Sample(gLinear, inp.uv + float2(-hp.x, hp.y));
    sum += gSrc.Sample(gLinear, inp.uv + float2(0.0, hp.y)) * 2.0;
    sum += gSrc.Sample(gLinear, inp.uv + float2(hp.x, hp.y));
    return sum * (1.0 / 16.0);
}
)";

inline constexpr const char* kBloomShaderSrc = R"(
cbuffer BloomCB : register(b0) {
    float threshold;
    float knee;
    float intensity;
    float pad;
};

Texture2D gSrc : register(t0);
SamplerState gLinear : register(s0);

struct VSOut {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};

float4 psThreshold(VSOut inp) : SV_Target {
    float3 c = max(gSrc.Sample(gLinear, inp.uv).rgb, 0.0);
    float br = max(c.r, max(c.g, c.b));
    float k = max(knee, 0.001);
    float soft = br - threshold + k;
    soft = clamp(soft, 0.0, 2.0 * k);
    soft = (soft * soft) / (4.0 * k + 0.0001);
    float contrib = max(soft, br - threshold) / max(br, 0.0001);
    return float4(c * max(contrib, 0.0), 1.0);
}

float4 psComposite(VSOut inp) : SV_Target {
    float3 b = max(gSrc.Sample(gLinear, inp.uv).rgb, 0.0) * intensity;
    return float4(b, 0.0);
}
)";

inline constexpr const char* kLayerCompShaderSrc = R"(
cbuffer LayerCB : register(b0) {
    float opacity;
    float blendMode;
    float lp1;
    float lp2;
};

Texture2D gLayer : register(t0);
Texture2D gBase : register(t1);
SamplerState gLinear : register(s0);

struct VSOut {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};

float4 psLayerComp(VSOut inp) : SV_Target {
    float4 src = gLayer.Sample(gLinear, inp.uv) * opacity;
    if (blendMode > 3.5) {
        float4 dst = gBase.Sample(gLinear, inp.uv);
        float3 s = clamp(src.rgb / max(src.a, 1e-4), 0.0, 1.0);
        float3 d = clamp(dst.rgb, 0.0, 1.0);
        float3 ov = lerp(2.0 * d * s, 1.0 - 2.0 * (1.0 - d) * (1.0 - s), step(0.5, d));
        float3 rgb = lerp(d, ov, src.a);
        return float4(rgb, max(dst.a, src.a));
    }
    return src;
}
)";

inline constexpr const char* kShaderBoxVSSrc = R"(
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

cbuffer ShaderCB : register(b1) {
    float4 sRect;
    float4 sClip;
    float4 sClipRad;
    float4 sRad;
    float4 sMeta;
    float4 sP0;
    float4 sP1;
    float4 sP2;
    float4 sP3;
};

struct VSOut {
    float4 pos : SV_Position;
    float2 localPos : TEXCOORD0;
    float2 uv : TEXCOORD1;
};

VSOut vsShaderBox(uint vid : SV_VertexID) {
    float2 corners[6] = {
        float2(0, 0), float2(1, 0), float2(1, 1),
        float2(0, 0), float2(1, 1), float2(0, 1)
    };
    float2 uv = corners[vid];
    float2 pt = sRect.xy + uv * sRect.zw;
    VSOut o;
    o.pos = float4(pt.x / viewW * 2.0 - 1.0, 1.0 - pt.y / viewH * 2.0, 0.0, 1.0);
    o.localPos = pt;
    o.uv = uv;
    return o;
}
)";

inline constexpr const char* kCustomShaderPrelude = R"(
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

cbuffer ShaderCB : register(b1) {
    float4 sRect;
    float4 sClip;
    float4 sClipRad;
    float4 sRad;
    float4 sMeta;
    float4 sP0;
    float4 sP1;
    float4 sP2;
    float4 sP3;
};

Texture2D gScene : register(t0);
Texture2D gBlur : register(t1);
Texture2D gImage : register(t2);
SamplerState gLinear : register(s0);

struct PSIn {
    float4 pos : SV_Position;
    float2 localPos : TEXCOORD0;
    float2 uv : TEXCOORD1;
};

struct PSOut {
    float4 color : SV_Target0;
    float4 emissive : SV_Target1;
};

float lqHash21(float2 p) {
    p = frac(p * float2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return frac(p.x * p.y);
}

float lqNoise(float2 p) {
    float2 i = floor(p);
    float2 f = frac(p);
    float2 u = f * f * (3.0 - 2.0 * f);
    float a = lqHash21(i);
    float b = lqHash21(i + float2(1.0, 0.0));
    float c = lqHash21(i + float2(0.0, 1.0));
    float d = lqHash21(i + float2(1.0, 1.0));
    return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
}

float lqFbm(float2 p) {
    float v = 0.0;
    float a = 0.5;
    float2x2 rot = float2x2(0.8, 0.6, -0.6, 0.8);
    for (int i = 0; i < 4; ++i) {
        v += a * lqNoise(p);
        p = mul(rot, p) * 2.03 + 11.7;
        a *= 0.5;
    }
    return v;
}

float3 lqPalette(float t, float3 a, float3 b, float3 c, float3 d) {
    return a + b * cos(6.2831853 * (c * t + d));
}

float3 lqSrgbToLin(float3 c) {
    c = max(c, 0.0);
    return lerp(c / 12.92, pow(max((c + 0.055) / 1.055, 1e-6), 2.4), step(0.04045, c));
}

float3 lqLinToSrgb(float3 c) {
    c = max(c, 0.0);
    return lerp(c * 12.92, 1.055 * pow(max(c, 1e-6), 1.0 / 2.4) - 0.055, step(0.0031308, c));
}

float lqDither(float2 pos) {
    return frac(52.9829189 * frac(dot(pos, float2(0.06711056, 0.00583715)))) - 0.5;
}

float lqSdRoundBox(float2 p, float2 b, float4 r) {
    r.xy = (p.x > 0.0) ? r.yz : r.xw;
    r.x = (p.y > 0.0) ? r.y : r.x;
    float2 q = abs(p) - b + r.x;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r.x;
}

float lqSdCircle(float2 p, float r) {
    return length(p) - r;
}

float lqSdSegment(float2 p, float2 a, float2 b) {
    float2 pa = p - a;
    float2 ba = b - a;
    float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-5), 0.0, 1.0);
    return length(pa - ba * h);
}

float lqSmin(float a, float b, float k) {
    float h = clamp(0.5 + 0.5 * (b - a) / max(k, 1e-4), 0.0, 1.0);
    return lerp(b, a, h) - k * h * (1.0 - h);
}

float3 lqSampleScene(float2 screenUv) {
    return gScene.Sample(gLinear, clamp(screenUv, 0.0, 1.0)).rgb;
}

float3 lqSampleBlur(float2 screenUv) {
    return gBlur.Sample(gLinear, clamp(screenUv, 0.0, 1.0)).rgb;
}

float4 lqSampleImage(float2 uv) {
    return gImage.Sample(gLinear, uv);
}

float lqBoxMask(PSIn inp) {
    float aa = 1.0 / max(dpi, 1.0);
    float2 ch = sClip.zw * 0.5;
    float2 cp = inp.localPos - (sClip.xy + ch);
    float4 cr = min(sClipRad, min(ch.x, ch.y));
    float cm = clamp(0.5 - lqSdRoundBox(cp, ch, cr) / max(aa, 0.001), 0.0, 1.0);
    float2 bh = sRect.zw * 0.5;
    float2 bp = inp.localPos - (sRect.xy + bh);
    float4 br = min(sRad, min(bh.x, bh.y));
    float bm = clamp(0.5 - lqSdRoundBox(bp, bh, br) / max(aa, 0.001), 0.0, 1.0);
    return cm * bm * sMeta.x;
}

float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv);

PSOut psMain(PSIn inp) {
    float mask = lqBoxMask(inp);
    if (mask <= 0.001) discard;
    float2 localPx = inp.localPos - sRect.xy;
    float2 mouseUv = (float2(mouseX, mouseY) - sRect.xy) / max(sRect.zw, 1.0);
    float4 c = shade(inp.uv, sRect.zw, localPx, time, mouseUv);
    float a = clamp(c.a, 0.0, 1.0) * mask;
    float3 rgb = max(c.rgb + lqDither(inp.pos.xy) * 0.0022, 0.0) * a;
    float em = sMeta.y;
    PSOut o;
    o.color = float4(rgb, a);
    o.emissive = float4(rgb * em, a * (em > 0.001 ? 1.0 : 0.0));
    return o;
}
)";

}

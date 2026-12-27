#pragma once

namespace laque {

inline constexpr const char* kGlyphShaderSrc = R"(
struct GlyphInst {
    float x, y, w, h;
    float u0, v0, u1, v1;
    float clipX, clipY, clipW, clipH;
    float clipRadTL, clipRadTR, clipRadBR, clipRadBL;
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
    c = max(c, 0.0);
    return lerp(c / 12.92, pow(max((c + 0.055) / 1.055, 1e-6), 2.4), step(0.04045, c));
}

float4 unpackColor(uint c) {
    float r = float(c & 255u) / 255.0;
    float g = float((c >> 8) & 255u) / 255.0;
    float b = float((c >> 16) & 255u) / 255.0;
    float a = float((c >> 24) & 255u) / 255.0;
    return float4(srgbToLin(float3(r, g, b)), a);
}

float sdClip(float2 p, float2 b, float4 r) {
    r.xy = (p.x > 0.0) ? r.yz : r.xw;
    r.x = (p.y > 0.0) ? r.y : r.x;
    float2 q = abs(p) - b + r.x;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r.x;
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
    float4 cr = min(float4(g.clipRadTL, g.clipRadTR, g.clipRadBR, g.clipRadBL), min(ch.x, ch.y));
    float dc = sdClip(cp, ch, cr);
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
    c = max(c, 0.0);
    return lerp(c / 12.92, pow(max((c + 0.055) / 1.055, 1e-6), 2.4), step(0.04045, c));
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

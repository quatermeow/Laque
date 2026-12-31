#pragma once

namespace laque::d3d9api {

inline constexpr const char* kQuadVS = R"(
float4 gView : register(c0);
struct VSIn {
    float2 pos : POSITION;
    float4 col0 : COLOR0;
    float4 col1 : COLOR1;
    float4 bcol : TEXCOORD6;
    float4 rect : TEXCOORD0;
    float4 rad : TEXCOORD1;
    float4 bdr : TEXCOORD2;
    float4 clip : TEXCOORD3;
    float4 clipRad : TEXCOORD4;
    float4 meta : TEXCOORD5;
};
struct VSOut {
    float4 pos : POSITION;
    float2 lpos : TEXCOORD0;
    float4 col0 : COLOR0;
    float4 col1 : COLOR1;
    float4 bcol : TEXCOORD7;
    float4 rect : TEXCOORD1;
    float4 rad : TEXCOORD2;
    float4 bdr : TEXCOORD3;
    float4 clip : TEXCOORD4;
    float4 clipRad : TEXCOORD5;
    float4 meta : TEXCOORD6;
};
VSOut main(VSIn v) {
    VSOut o;
    float2 p = v.pos + 0.5;
    o.pos = float4(p.x / gView.x * 2.0 - 1.0, 1.0 - p.y / gView.y * 2.0, 0.0, 1.0);
    o.lpos = v.pos;
    o.col0 = v.col0;
    o.col1 = v.col1;
    o.bcol = v.bcol;
    o.rect = v.rect;
    o.rad = v.rad;
    o.bdr = v.bdr;
    o.clip = v.clip;
    o.clipRad = v.clipRad;
    o.meta = v.meta;
    return o;
}
)";

inline constexpr const char* kQuadPS = R"(
float4 gView : register(c0);
sampler2D gAtlas : register(s0);
struct PSIn {
    float2 lpos : TEXCOORD0;
    float4 col0 : COLOR0;
    float4 col1 : COLOR1;
    float4 bcol : TEXCOORD7;
    float4 rect : TEXCOORD1;
    float4 rad : TEXCOORD2;
    float4 bdr : TEXCOORD3;
    float4 clip : TEXCOORD4;
    float4 clipRad : TEXCOORD5;
    float4 meta : TEXCOORD6;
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
float4 main(PSIn i) : COLOR0 {
    float aa = 1.0 / max(gView.z, 1.0);
    float mode = i.meta.x;
    float op = i.meta.y;

    float2 ch = i.clip.zw * 0.5;
    float2 cp = i.lpos - (i.clip.xy + ch);
    float4 cr = min(i.clipRad, min(ch.x, ch.y));
    float cm = saturate(0.5 - sdRoundBox(cp, ch, cr) / max(aa, 0.001));
    clip(cm - 0.001);

    if (mode > 1.5 && mode < 2.5) {
        float cov = tex2D(gAtlas, i.rad.xy).r;
        float gb = max(i.meta.z, 0.25);
        cov = pow(max(cov, 0.0), 1.0 / gb);
        float a = cov * i.col0.a * cm;
        return float4(srgbToLin(i.col0.rgb) * a, a);
    }

    if (mode > 2.5 && mode < 3.5) {
        float a = i.col0.a * cm;
        return float4(srgbToLin(i.col0.rgb) * a, a);
    }

    float2 boxPos = i.lpos - i.rect.xy;
    float2 hs = i.rect.zw * 0.5;
    float4 rad = min(i.rad, min(hs.x, hs.y));
    float om = saturate(0.5 - sdRoundBox(boxPos - hs, hs, rad) / max(aa, 0.001));
    if (mode > 3.5) {
        clip(om - 0.001);
        float dIn = sdRoundBox(boxPos - float2(0.0, 1.0) - hs, hs, rad);
        float im = saturate(0.5 - dIn / max(aa, 0.001));
        float a = saturate(om - im) * i.col0.a * op * cm;
        return float4(srgbToLin(i.col0.rgb) * a, a);
    }
    if (mode > 0.5 && mode < 1.5) {
        float blur = max(i.meta.z, 1.0);
        float dShd = sdRoundBox(boxPos - hs, hs, rad);
        float a = (1.0 - smoothstep(-blur * 0.5, blur * 1.1, dShd)) * i.col0.a * op * cm;
        return float4(srgbToLin(i.col0.rgb) * a, a);
    }

    clip(om - 0.001);
    float4 fill = float4(srgbToLin(i.col0.rgb), i.col0.a);
    if (i.meta.w > 0.5) {
        float2 n = boxPos / max(i.rect.zw, 1.0) - 0.5;
        float t = i.meta.w < 1.5 ? saturate(n.y + 0.5) : saturate(length(n) * 2.0);
        fill = lerp(fill, float4(srgbToLin(i.col1.rgb), i.col1.a), t);
    }
    float hasBdr = i.bdr.x + i.bdr.y + i.bdr.z + i.bdr.w;
    if (hasBdr > 0.001) {
        float2 iMin = float2(i.bdr.w, i.bdr.x);
        float2 iMax = float2(i.rect.z - i.bdr.y, i.rect.w - i.bdr.z);
        float2 ih = max((iMax - iMin) * 0.5, 0.0);
        float4 ir = max(rad - max(i.bdr.x, i.bdr.w), 0.0);
        ir = min(ir, min(ih.x, ih.y));
        float im = saturate(0.5 - sdRoundBox(boxPos - (iMin + ih), ih, ir) / max(aa, 0.001));
        float bm = saturate(om - im);
        float3 bc = srgbToLin(i.bcol.rgb);
        float fa = fill.a * im * op * cm;
        float ba = i.bcol.a * bm * op * cm;
        return float4(fill.rgb * fa + bc * ba, saturate(fa + ba));
    }
    float fa = fill.a * om * op * cm;
    return float4(fill.rgb * fa, fa);
}
)";

}

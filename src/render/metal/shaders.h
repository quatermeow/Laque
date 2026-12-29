#pragma once

namespace laque::mtl {

inline constexpr const char* kMetalShaders = R"(
#include <metal_stdlib>
using namespace metal;

struct FrameUni {
    float2 view;
    float dpi;
    float pad;
};

static inline float3 srgbToLin(float3 c) {
    float3 lo = c / 12.92;
    float3 hi = pow(max((c + 0.055) / 1.055, float3(0.0)), float3(2.4));
    return select(hi, lo, c <= 0.04045);
}

static inline float sdRoundBox(float2 p, float2 b, float4 r, float s) {
    float rad = (p.x > 0.0) ? ((p.y > 0.0) ? r.z : r.y) : ((p.y > 0.0) ? r.w : r.x);
    rad = min(rad, min(b.x, b.y));
    float2 q = abs(p) - b + rad;
    float n = mix(2.0, 4.5, clamp(s, 0.0, 1.0));
    float2 qp = max(q, 0.0);
    float d = pow(pow(qp.x, n) + pow(qp.y, n), 1.0 / n);
    return min(max(q.x, q.y), 0.0) + d - rad;
}

static inline float clipMask(float2 pos, float4 cr, float4 crd) {
    if (cr.z <= 0.0 || cr.w <= 0.0) return 1.0;
    float2 c = cr.xy + cr.zw * 0.5;
    float d = sdRoundBox(pos - c, cr.zw * 0.5, crd, 0.0);
    return clamp(0.5 - d, 0.0, 1.0);
}

struct QuadIn {
    float2 pos [[attribute(0)]];
    float4 c0 [[attribute(1)]];
    float4 rect [[attribute(2)]];
    float4 rad [[attribute(3)]];
    float4 bdr [[attribute(4)]];
    float4 c1 [[attribute(5)]];
    float4 clip [[attribute(6)]];
    float4 clipRad [[attribute(7)]];
    float4 uv [[attribute(8)]];
    float4 params [[attribute(9)]];
    float4 shd [[attribute(10)]];
    float4 xform [[attribute(11)]];
    float4 bcol [[attribute(12)]];
};

struct QuadOut {
    float4 pos [[position]];
    float2 screenPos;
    float4 c0;
    float4 rect;
    float4 rad;
    float4 bdr;
    float4 c1;
    float4 clip;
    float4 clipRad;
    float2 uv;
    float4 params;
    float4 shd;
    float4 xform;
    float4 bcol;
};

vertex QuadOut quadVS(QuadIn in [[stage_in]], constant FrameUni& u [[buffer(1)]]) {
    QuadOut o;
    float2 ndc = float2((in.pos.x / u.view.x) * 2.0 - 1.0, 1.0 - (in.pos.y / u.view.y) * 2.0);
    o.pos = float4(ndc, 0.0, 1.0);
    o.screenPos = in.pos;
    o.c0 = in.c0; o.rect = in.rect; o.rad = in.rad; o.bdr = in.bdr;
    o.c1 = in.c1; o.clip = in.clip; o.clipRad = in.clipRad;
    float2 c = in.rect.xy + in.rect.zw * 0.5;
    float2 s = in.pos - c;
    float2 t = clamp((s / max(in.rect.zw, float2(1.0))) + 0.5, 0.0, 1.0);
    o.uv = mix(in.uv.xy, in.uv.zw, t);
    o.params = in.params; o.shd = in.shd; o.xform = in.xform; o.bcol = in.bcol;
    return o;
}

fragment float4 quadFS(QuadOut in [[stage_in]], texture2d<float> tex [[texture(0)]], sampler smp [[sampler(0)]]) {
    float cm = clipMask(in.screenPos, in.clip, in.clipRad);
    if (cm <= 0.001) discard_fragment();
    float2 c = in.rect.xy + in.rect.zw * 0.5;
    float2 lp = in.screenPos - c;
    float ca = cos(-in.xform.x), sa = sin(-in.xform.x);
    lp = float2(lp.x * ca - lp.y * sa, lp.x * sa + lp.y * ca) / max(in.xform.yz, float2(0.001));
    float2 hb = in.rect.zw * 0.5;
    float d = sdRoundBox(lp, hb, in.rad, in.params.w);
    float kind = in.params.x;

    if (kind > 0.5 && kind < 1.5) {
        float2 sp = lp - in.shd.xy;
        float sd = sdRoundBox(sp, hb + in.shd.w, in.rad, in.params.w);
        float a = (1.0 - smoothstep(-in.shd.z, in.shd.z, sd)) * in.c0.a * in.params.y * cm;
        return float4(srgbToLin(in.c0.rgb) * a, a);
    }
    if (kind > 2.5 && kind < 3.5) {
        float4 tcol = tex.sample(smp, in.uv);
        float mask = clamp(0.5 - d, 0.0, 1.0) * cm * in.params.y;
        float a = tcol.a * in.c0.a * mask;
        return float4(srgbToLin(tcol.rgb * in.c0.rgb) * a, a);
    }

    float4 fill = in.c0;
    if (in.params.z > 0.5 && in.params.z < 1.5) {
        float ang = in.xform.w - 1.0;
        float2 gdir = float2(cos(ang), sin(ang));
        float g = clamp(dot(lp / max(hb, float2(1.0)), gdir) * 0.5 + 0.5, 0.0, 1.0);
        fill = mix(in.c0, in.c1, g);
    } else if (in.params.z >= 1.5) {
        float g = clamp(length(lp / max(hb, float2(1.0))), 0.0, 1.0);
        fill = mix(in.c0, in.c1, g);
    }
    float cov = clamp(0.5 - d, 0.0, 1.0);
    float bw = max(max(in.bdr.x, in.bdr.y), max(in.bdr.z, in.bdr.w));
    float3 rgb = srgbToLin(fill.rgb);
    float a = fill.a * cov;
    if (bw > 0.0) {
        float inner = clamp(0.5 - (d + bw), 0.0, 1.0);
        float ba = clamp(cov - inner, 0.0, 1.0) * in.bcol.a;
        float3 bLin = srgbToLin(in.bcol.rgb);
        rgb = mix(rgb, bLin, ba);
        a = max(a, ba);
    }
    a *= in.params.y * cm;
    return float4(rgb * a, a);
}

struct GlyphIn {
    float2 pos [[attribute(0)]];
    float2 uv [[attribute(1)]];
    float4 col [[attribute(2)]];
    float4 clip [[attribute(3)]];
    float4 clipRad [[attribute(4)]];
};

struct GlyphOut {
    float4 pos [[position]];
    float2 screenPos;
    float2 uv;
    float4 col;
    float4 clip;
    float4 clipRad;
};

vertex GlyphOut glyphVS(GlyphIn in [[stage_in]], constant FrameUni& u [[buffer(1)]]) {
    GlyphOut o;
    o.pos = float4((in.pos.x / u.view.x) * 2.0 - 1.0, 1.0 - (in.pos.y / u.view.y) * 2.0, 0.0, 1.0);
    o.screenPos = in.pos; o.uv = in.uv; o.col = in.col; o.clip = in.clip; o.clipRad = in.clipRad;
    return o;
}

fragment float4 glyphFS(GlyphOut in [[stage_in]], texture2d<float> atlas [[texture(0)]], sampler smp [[sampler(0)]]) {
    float cm = clipMask(in.screenPos, in.clip, in.clipRad);
    float cov = atlas.sample(smp, in.uv).r;
    float a = cov * in.col.a * cm;
    if (a <= 0.001) discard_fragment();
    return float4(srgbToLin(in.col.rgb) * a, a);
}

struct TriIn {
    float2 pos [[attribute(0)]];
    float4 col [[attribute(1)]];
    float4 clip [[attribute(2)]];
    float4 clipRad [[attribute(3)]];
};

struct TriOut {
    float4 pos [[position]];
    float2 screenPos;
    float4 col;
    float4 clip;
    float4 clipRad;
};

vertex TriOut triVS(TriIn in [[stage_in]], constant FrameUni& u [[buffer(1)]]) {
    TriOut o;
    o.pos = float4((in.pos.x / u.view.x) * 2.0 - 1.0, 1.0 - (in.pos.y / u.view.y) * 2.0, 0.0, 1.0);
    o.screenPos = in.pos; o.col = in.col; o.clip = in.clip; o.clipRad = in.clipRad;
    return o;
}

fragment float4 triFS(TriOut in [[stage_in]]) {
    float cm = clipMask(in.screenPos, in.clip, in.clipRad);
    float a = in.col.a * cm;
    if (a <= 0.001) discard_fragment();
    return float4(srgbToLin(in.col.rgb) * a, a);
}
)";

}

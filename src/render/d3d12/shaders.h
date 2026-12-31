#pragma once

#include "render/core/plan.h"
#include <draw.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace laque::d3d12api {

struct D12Vert {
    f32 x, y;
    f32 r0, g0, b0, a0;
    f32 r1, g1, b1, a1;
    f32 br, bg, bb, ba;
    f32 rx, ry, rw, rh;
    f32 radTL, radTR, radBR, radBL;
    f32 bdrT, bdrR, bdrB, bdrL;
    f32 cx, cy, cw, ch;
    f32 crTL, crTR, crBR, crBL;
    f32 mode, op, blur, pad;
};

inline void buildVerts(const DrawList& list, std::vector<D12Vert>& out) {
    out.clear();
    rcore::LayerOpTable ops;
    rcore::resolveLayerOpacities(list, ops);
    for (u32 i = 0; i < list.cmdCount; ++i) {
        const DrawCmd& cmd = list.cmds[i];
        if (cmd.kind == CmdKind::Quads) {
            for (u32 k = 0; k < cmd.count; ++k) {
                u32 idx = cmd.offset + k;
                const QuadInst& q = list.quads[idx];
                f32 lop = ops.quadOp[idx];
                f32 pad = rcore::quadBoundsPad(q);
                f32 x0 = q.x - pad, y0 = q.y - pad, x1 = q.x + q.w + pad, y1 = q.y + q.h + pad;
                f32 r0, g0, b0, a0, r1, g1, b1, a1, br, bg, bb, ba;
                rcore::unpackRgba(q.kind == QuadShadow || q.kind == QuadInsetShadow ? q.shadowColor : q.bg0, r0, g0, b0, a0);
                rcore::unpackRgba(q.bg1, r1, g1, b1, a1);
                rcore::unpackRgba(q.borderColor, br, bg, bb, ba);
                f32 mode = 0.0f;
                if (q.kind == QuadShadow) mode = 1.0f;
                else if (q.kind == QuadInsetShadow) mode = 4.0f;
                if (q.kind == QuadBackdrop && a0 < 0.55f) a0 = 0.72f;
                f32 gPack = q.gradMode > 0.5f ? q.gradMode : 0.0f;
                f32 pts[6][2] = { {x0,y0},{x1,y0},{x1,y1},{x0,y0},{x1,y1},{x0,y1} };
                for (int t = 0; t < 6; ++t) {
                    out.push_back({ pts[t][0], pts[t][1], r0, g0, b0, a0, r1, g1, b1, a1, br, bg, bb, ba,
                        q.x, q.y, q.w, q.h, q.radTL, q.radTR, q.radBR, q.radBL,
                        q.bdrT, q.bdrR, q.bdrB, q.bdrL, q.clipX, q.clipY, q.clipW, q.clipH,
                        q.clipRadTL, q.clipRadTR, q.clipRadBR, q.clipRadBL, mode, q.opacity * lop, q.shdBlur, gPack });
                }
            }
        } else if (cmd.kind == CmdKind::Glyphs) {
            for (u32 k = 0; k < cmd.count; ++k) {
                u32 idx = cmd.offset + k;
                const GlyphInst& g = list.glyphs[idx];
                f32 r, gg, b, a;
                rcore::unpackRgba(g.color, r, gg, b, a);
                a *= ops.glyphOp[idx];
                f32 uvs[6][2] = { {0,0},{1,0},{1,1},{0,0},{1,1},{0,1} };
                for (int t = 0; t < 6; ++t) {
                    out.push_back({ g.x + uvs[t][0] * g.w, g.y + uvs[t][1] * g.h, r, gg, b, a, 0,0,0,0, 0,0,0,0,
                        0,0,0,0, lerpf(g.u0, g.u1, uvs[t][0]), lerpf(g.v0, g.v1, uvs[t][1]), 0,0,
                        0,0,0,0, g.clipX, g.clipY, g.clipW, g.clipH, g.clipRadTL, g.clipRadTR, g.clipRadBR, g.clipRadBL, 2.0f, 1.0f, g.gammaBoost, 0.0f });
                }
            }
        } else if (cmd.kind == CmdKind::Tris) {
            for (u32 k = 0; k < cmd.count; ++k) {
                u32 idx = cmd.offset + k;
                const TriVert& tv = list.tris[idx];
                f32 r, g, b, a;
                rcore::unpackRgba(tv.color, r, g, b, a);
                a *= ops.triOp[idx];
                out.push_back({ tv.x, tv.y, r, g, b, a, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0,
                    tv.clipX, tv.clipY, tv.clipW, tv.clipH, tv.clipRadTL, tv.clipRadTR, tv.clipRadBR, tv.clipRadBL, 3.0f, 1.0f, 0.0f, 0.0f });
            }
        }
    }
}

inline constexpr const char* kShaderSrc = R"(
cbuffer FrameCB : register(b0) {
    float viewW;
    float viewH;
    float dpi;
    float pad;
};

Texture2D<float> gAtlas : register(t0);
SamplerState gLinear : register(s0);

struct VSIn {
    float2 pos : POSITION;
    float4 col0 : COLOR0;
    float4 col1 : COLOR1;
    float4 bcol : COLOR2;
    float4 rect : TEXCOORD0;
    float4 rad : TEXCOORD1;
    float4 bdr : TEXCOORD2;
    float4 clip : TEXCOORD3;
    float4 clipRad : TEXCOORD4;
    float4 meta : TEXCOORD5;
};

struct PSIn {
    float4 pos : SV_Position;
    float2 lpos : TEXCOORD0;
    float4 col0 : COLOR0;
    float4 col1 : COLOR1;
    float4 bcol : COLOR2;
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

PSIn vsMain(VSIn v) {
    PSIn o;
    o.pos = float4(v.pos.x / viewW * 2.0 - 1.0, 1.0 - v.pos.y / viewH * 2.0, 0.0, 1.0);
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

float4 psMain(PSIn i) : SV_Target {
    float aa = 1.0 / max(dpi, 1.0);
    float mode = i.meta.x;
    float op = i.meta.y;

    float2 ch = i.clip.zw * 0.5;
    float2 cp = i.lpos - (i.clip.xy + ch);
    float4 cr = min(i.clipRad, min(ch.x, ch.y));
    float cm = saturate(0.5 - sdRoundBox(cp, ch, cr) / max(aa, 0.001));
    if (cm <= 0.001) discard;

    if (mode > 1.5 && mode < 2.5) {
        float cov = gAtlas.Sample(gLinear, i.rad.xy);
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
        if (om <= 0.001) discard;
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

    if (om <= 0.001) discard;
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
        float4 bc = float4(srgbToLin(i.bcol.rgb), i.bcol.a);
        float fa = fill.a * im * op * cm;
        float ba = bc.a * bm * op * cm;
        return float4(fill.rgb * fa + bc.rgb * ba, saturate(fa + ba));
    }
    float fa = fill.a * om * op * cm;
    return float4(fill.rgb * fa, fa);
}
)";

}

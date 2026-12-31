#include "render/core/shaderx.h"

namespace laque::rcore {

namespace {

constexpr const char* kGlslCommon = R"(
float lqSaturate(float x) { return clamp(x, 0.0, 1.0); }
vec2 lqSaturate(vec2 x) { return clamp(x, 0.0, 1.0); }
vec3 lqSaturate(vec3 x) { return clamp(x, 0.0, 1.0); }
vec4 lqSaturate(vec4 x) { return clamp(x, 0.0, 1.0); }
float lqRound(float x) { return floor(x + 0.5); }
vec2 lqRound(vec2 x) { return floor(x + 0.5); }
vec3 lqRound(vec3 x) { return floor(x + 0.5); }
vec4 lqRound(vec4 x) { return floor(x + 0.5); }
float lqPow(float a, float b) { return pow(max(a, 0.0), b); }
vec2 lqPow(vec2 a, float b) { return pow(max(a, vec2(0.0)), vec2(b)); }
vec3 lqPow(vec3 a, float b) { return pow(max(a, vec3(0.0)), vec3(b)); }
vec4 lqPow(vec4 a, float b) { return pow(max(a, vec4(0.0)), vec4(b)); }
vec2 lqPow(vec2 a, vec2 b) { return pow(max(a, vec2(0.0)), b); }
vec3 lqPow(vec3 a, vec3 b) { return pow(max(a, vec3(0.0)), b); }
vec4 lqPow(vec4 a, vec4 b) { return pow(max(a, vec4(0.0)), b); }

float lqHash21(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float lqNoise(vec2 p) {
    vec2 i = floor(p), f = fract(p), u = f * f * (3.0 - 2.0 * f);
    return mix(mix(lqHash21(i), lqHash21(i + vec2(1.0, 0.0)), u.x), mix(lqHash21(i + vec2(0.0, 1.0)), lqHash21(i + vec2(1.0, 1.0)), u.x), u.y);
}
float lqFbm(vec2 p) {
    float v = 0.0, a = 0.5;
    mat2 rot = mat2(0.8, 0.6, -0.6, 0.8);
    for (int i = 0; i < 4; ++i) { v += a * lqNoise(p); p = rot * p * 2.03 + 11.7; a *= 0.5; }
    return v;
}
vec3 lqPalette(float t, vec3 a, vec3 b, vec3 c, vec3 d) {
    return a + b * cos(6.2831853 * (c * t + d));
}
vec3 lqSrgbToLin(vec3 c) {
    c = max(c, vec3(0.0));
    return mix(c / 12.92, pow(max((c + 0.055) / 1.055, vec3(1e-6)), vec3(2.4)), step(vec3(0.04045), c));
}
vec3 lqLinToSrgb(vec3 c) {
    c = max(c, vec3(0.0));
    return mix(c * 12.92, 1.055 * pow(max(c, vec3(1e-6)), vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c));
}
float lqDither(vec2 pos) {
    return fract(52.9829189 * fract(dot(pos, vec2(0.06711056, 0.00583715)))) - 0.5;
}
float lqSdRoundBox(vec2 p, vec2 b, vec4 r) {
    vec2 rx = (p.x > 0.0) ? r.yz : r.xw;
    float rr = (p.y > 0.0) ? rx.y : rx.x;
    vec2 q = abs(p) - b + rr;
    return min(max(q.x, q.y), 0.0) + length(max(q, vec2(0.0))) - rr;
}
float lqSdCircle(vec2 p, float r) { return length(p) - r; }
float lqSdSegment(vec2 p, vec2 a, vec2 b) {
    vec2 pa = p - a;
    vec2 ba = b - a;
    float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-5), 0.0, 1.0);
    return length(pa - ba * h);
}
float lqSmin(float a, float b, float k) {
    float h = clamp(0.5 + 0.5 * (b - a) / max(k, 1e-4), 0.0, 1.0);
    return mix(b, a, h) - k * h * (1.0 - h);
}
vec3 lqSampleScene(vec2 screenUv) { return texture(gScene, clamp(screenUv, 0.0, 1.0)).rgb; }
vec3 lqSampleBlur(vec2 screenUv) { return texture(gBlur, clamp(screenUv, 0.0, 1.0)).rgb; }
vec4 lqSampleImage(vec2 uv) { return texture(gImage, uv); }
vec4 shade(vec2 uv, vec2 size, vec2 localPx, float t, vec2 mouseUv);
)";

constexpr const char* kGlslHeader330 = R"(#version 330 core
in vec2 vLocalPos;
in vec2 vUv;
uniform vec2 uView;
uniform float uDpi;
uniform float uTime;
uniform vec2 uMouse;
uniform vec4 uRect;
uniform vec4 uClip;
uniform vec4 uClipRad;
uniform vec4 uRad;
uniform vec4 uMeta;
uniform vec4 sP0;
uniform vec4 sP1;
uniform vec4 sP2;
uniform vec4 sP3;
uniform sampler2D gScene;
uniform sampler2D gBlur;
uniform sampler2D gImage;
out vec4 oColor;
)";

constexpr const char* kGlslHeaderEs300 = R"(#version 300 es
precision highp float;
precision highp int;
precision highp sampler2D;
in vec2 vLocalPos;
in vec2 vUv;
uniform vec2 uView;
uniform float uDpi;
uniform float uTime;
uniform vec2 uMouse;
uniform vec4 uRect;
uniform vec4 uClip;
uniform vec4 uClipRad;
uniform vec4 uRad;
uniform vec4 uMeta;
uniform vec4 sP0;
uniform vec4 sP1;
uniform vec4 sP2;
uniform vec4 sP3;
uniform sampler2D gScene;
uniform sampler2D gBlur;
uniform sampler2D gImage;
out vec4 oColor;
)";

constexpr const char* kGlslMainLin = R"(
void main() {
    float aa = 1.0 / max(uDpi, 1.0);
    vec2 ch = uClip.zw * 0.5;
    vec2 cp = vLocalPos - (uClip.xy + ch);
    float cm = clamp(0.5 - lqSdRoundBox(cp, ch, min(uClipRad, min(ch.x, ch.y))) / max(aa, 0.001), 0.0, 1.0);
    vec2 bh = uRect.zw * 0.5;
    vec2 bp = vLocalPos - (uRect.xy + bh);
    float bm = clamp(0.5 - lqSdRoundBox(bp, bh, min(uRad, min(bh.x, bh.y))) / max(aa, 0.001), 0.0, 1.0);
    float mask = cm * bm * uMeta.x;
    if (mask <= 0.001) discard;
    vec2 localPx = vLocalPos - uRect.xy;
    vec2 mouseUv = (uMouse - uRect.xy) / max(uRect.zw, vec2(1.0));
    vec4 c = shade(vUv, uRect.zw, localPx, uTime, mouseUv);
    float a = clamp(c.a, 0.0, 1.0) * mask;
    vec3 rgb = max(c.rgb + lqDither(gl_FragCoord.xy) * 0.0022, vec3(0.0)) * a;
    oColor = vec4(rgb, a);
}
)";

constexpr const char* kGlslMainSrgb = R"(
void main() {
    float aa = 1.0 / max(uDpi, 1.0);
    vec2 ch = uClip.zw * 0.5;
    vec2 cp = vLocalPos - (uClip.xy + ch);
    float cm = clamp(0.5 - lqSdRoundBox(cp, ch, min(uClipRad, min(ch.x, ch.y))) / max(aa, 0.001), 0.0, 1.0);
    vec2 bh = uRect.zw * 0.5;
    vec2 bp = vLocalPos - (uRect.xy + bh);
    float bm = clamp(0.5 - lqSdRoundBox(bp, bh, min(uRad, min(bh.x, bh.y))) / max(aa, 0.001), 0.0, 1.0);
    float mask = cm * bm * uMeta.x;
    if (mask <= 0.001) discard;
    vec2 localPx = vLocalPos - uRect.xy;
    vec2 mouseUv = (uMouse - uRect.xy) / max(uRect.zw, vec2(1.0));
    vec4 c = shade(vUv, uRect.zw, localPx, uTime, mouseUv);
    float a = clamp(c.a, 0.0, 1.0) * mask;
    vec3 rgb = clamp(lqLinToSrgb(max(c.rgb, vec3(0.0))) + lqDither(gl_FragCoord.xy) * 0.0022, 0.0, 1.0) * a;
    oColor = vec4(rgb, a);
}
)";

constexpr const char* kHlsl5Prelude = R"(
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
float lqSaturate(float x) { return saturate(x); }
float2 lqSaturate(float2 x) { return saturate(x); }
float3 lqSaturate(float3 x) { return saturate(x); }
float4 lqSaturate(float4 x) { return saturate(x); }
float lqRound(float x) { return round(x); }
float lqPow(float a, float b) { return pow(max(a, 0.0), b); }
float2 lqPow(float2 a, float b) { return pow(max(a, 0.0), b); }
float3 lqPow(float3 a, float b) { return pow(max(a, 0.0), b); }
float4 lqPow(float4 a, float b) { return pow(max(a, 0.0), b); }
float lqHash21(float2 p) { p = frac(p * float2(123.34, 456.21)); p += dot(p, p + 45.32); return frac(p.x * p.y); }
float lqNoise(float2 p) {
    float2 i = floor(p), f = frac(p), u = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(lqHash21(i), lqHash21(i + float2(1.0, 0.0)), u.x), lerp(lqHash21(i + float2(0.0, 1.0)), lqHash21(i + float2(1.0, 1.0)), u.x), u.y);
}
float lqFbm(float2 p) {
    float v = 0.0, a = 0.5;
    float2x2 rot = float2x2(0.8, 0.6, -0.6, 0.8);
    for (int i = 0; i < 4; ++i) { v += a * lqNoise(p); p = mul(rot, p) * 2.03 + 11.7; a *= 0.5; }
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
float lqSdCircle(float2 p, float r) { return length(p) - r; }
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
float3 lqSampleScene(float2 screenUv) { return gScene.Sample(gLinear, clamp(screenUv, 0.0, 1.0)).rgb; }
float3 lqSampleBlur(float2 screenUv) { return gBlur.Sample(gLinear, clamp(screenUv, 0.0, 1.0)).rgb; }
float4 lqSampleImage(float2 uv) { return gImage.Sample(gLinear, uv); }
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

constexpr const char* kHlsl3Prelude = R"(
float4 gFrame : register(c0);
float4 gMouse : register(c1);
float4 sRect : register(c2);
float4 sClip : register(c3);
float4 sClipRad : register(c4);
float4 sRad : register(c5);
float4 sMeta : register(c6);
float4 sP0 : register(c7);
float4 sP1 : register(c8);
float4 sP2 : register(c9);
float4 sP3 : register(c10);
sampler2D gScene : register(s0);
sampler2D gBlur : register(s1);
sampler2D gImage : register(s2);
float lqSaturate(float x) { return saturate(x); }
float2 lqSaturate(float2 x) { return saturate(x); }
float3 lqSaturate(float3 x) { return saturate(x); }
float4 lqSaturate(float4 x) { return saturate(x); }
float lqRound(float x) { return floor(x + 0.5); }
float lqPow(float a, float b) { return pow(max(a, 0.0), b); }
float2 lqPow(float2 a, float b) { return pow(max(a, 0.0), b); }
float3 lqPow(float3 a, float b) { return pow(max(a, 0.0), b); }
float4 lqPow(float4 a, float b) { return pow(max(a, 0.0), b); }
float lqHash21(float2 p) {
    p = frac(p * float2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return frac(p.x * p.y);
}
float lqNoise(float2 p) {
    float2 i = floor(p);
    float2 f = frac(p);
    float2 u = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(lqHash21(i), lqHash21(i + float2(1, 0)), u.x),
                lerp(lqHash21(i + float2(0, 1)), lqHash21(i + float2(1, 1)), u.x), u.y);
}
float lqFbm(float2 p) {
    float v = 0.0; float a = 0.5;
    for (int i = 0; i < 3; ++i) { v += a * lqNoise(p); p = p * 2.04 + 7.3; a *= 0.5; }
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
float lqSdRoundBox(float2 p, float2 b, float4 r) {
    r.xy = (p.x > 0.0) ? r.yz : r.xw;
    r.x = (p.y > 0.0) ? r.y : r.x;
    float2 q = abs(p) - b + r.x;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r.x;
}
float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv);
float4 main(float2 localPos : TEXCOORD0, float2 uv : TEXCOORD1) : COLOR0 {
    float aa = 1.0 / max(gFrame.z, 1.0);
    float2 ch = sClip.zw * 0.5;
    float2 cp = localPos - (sClip.xy + ch);
    float cm = saturate(0.5 - lqSdRoundBox(cp, ch, min(sClipRad, min(ch.x, ch.y))) / max(aa, 0.001));
    float2 bh = sRect.zw * 0.5;
    float2 bp = localPos - (sRect.xy + bh);
    float bm = saturate(0.5 - lqSdRoundBox(bp, bh, min(sRad, min(bh.x, bh.y))) / max(aa, 0.001));
    float mask = cm * bm * sMeta.x;
    clip(mask - 0.001);
    float2 localPx = localPos - sRect.xy;
    float2 mouseUv = (gMouse.xy - sRect.xy) / max(sRect.zw, 1.0);
    float4 c = shade(uv, sRect.zw, localPx, gFrame.w, mouseUv);
    float a = saturate(c.a) * mask;
    return float4(max(c.rgb, 0.0) * a, a);
}
)";

constexpr const char* kMslProgram = R"(#include <metal_stdlib>
using namespace metal;
struct FxUniforms {
    float4 viewDpiTime;
    float4 mousePad;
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
struct FxOut {
    float4 pos [[position]];
    float2 localPos;
    float2 uv;
};
vertex FxOut fxVS(uint vid [[vertex_id]], constant FxUniforms& u [[buffer(0)]]) {
    const float2 crn[6] = { float2(0,0), float2(1,0), float2(1,1), float2(0,0), float2(1,1), float2(0,1) };
    float2 uv = crn[vid];
    float2 pt = u.sRect.xy + uv * u.sRect.zw;
    FxOut o;
    o.pos = float4(pt.x / u.viewDpiTime.x * 2.0 - 1.0, 1.0 - pt.y / u.viewDpiTime.y * 2.0, 0.0, 1.0);
    o.localPos = pt;
    o.uv = uv;
    return o;
}
struct FxEnv {
    float4 sRect, sClip, sClipRad, sRad, sMeta, sP0, sP1, sP2, sP3;
    texture2d<float> gScene, gBlur, gImage;
    sampler gLinear;
    static inline float lqSaturate(float x) { return clamp(x, 0.0, 1.0); }
    static inline float2 lqSaturate(float2 x) { return clamp(x, 0.0, 1.0); }
    static inline float3 lqSaturate(float3 x) { return clamp(x, 0.0, 1.0); }
    static inline float4 lqSaturate(float4 x) { return clamp(x, 0.0, 1.0); }
    static inline float lqRound(float x) { return floor(x + 0.5); }
    static inline float lqPow(float a, float b) { return pow(max(a, 0.0), b); }
    static inline float2 lqPow(float2 a, float b) { return pow(max(a, 0.0), float2(b)); }
    static inline float3 lqPow(float3 a, float b) { return pow(max(a, 0.0), float3(b)); }
    static inline float4 lqPow(float4 a, float b) { return pow(max(a, 0.0), float4(b)); }
    static inline float lqFwidth(float x) { return fwidth(x); }
    static inline float2 lqFwidth(float2 x) { return fwidth(x); }
    static inline float lqHash21(float2 p) {
        p = fract(p * float2(123.34, 456.21));
        p += dot(p, p + 45.32);
        return fract(p.x * p.y);
    }
    static inline float lqNoise(float2 p) {
        float2 i = floor(p), f = fract(p);
        float2 u = f * f * (3.0 - 2.0 * f);
        return mix(mix(lqHash21(i), lqHash21(i + float2(1.0, 0.0)), u.x),
                   mix(lqHash21(i + float2(0.0, 1.0)), lqHash21(i + float2(1.0, 1.0)), u.x), u.y);
    }
    static inline float lqFbm(float2 p) {
        float v = 0.0, a = 0.5;
        float2x2 rot = float2x2(float2(0.8, 0.6), float2(-0.6, 0.8));
        for (int i = 0; i < 4; ++i) { v += a * lqNoise(p); p = rot * p * 2.03 + 11.7; a *= 0.5; }
        return v;
    }
    static inline float3 lqPalette(float t, float3 a, float3 b, float3 c, float3 d) {
        return a + b * cos(6.2831853 * (c * t + d));
    }
    static inline float3 lqSrgbToLin(float3 c) {
        c = max(c, 0.0);
        return mix(c / 12.92, pow(max((c + 0.055) / 1.055, float3(1e-6)), float3(2.4)), step(float3(0.04045), c));
    }
    static inline float3 lqLinToSrgb(float3 c) {
        c = max(c, 0.0);
        return mix(c * 12.92, 1.055 * pow(max(c, float3(1e-6)), float3(1.0 / 2.4)) - 0.055, step(float3(0.0031308), c));
    }
    static inline float lqDither(float2 pos) {
        return fract(52.9829189 * fract(dot(pos, float2(0.06711056, 0.00583715)))) - 0.5;
    }
    static inline float lqSdRoundBox(float2 p, float2 b, float4 r) {
        float2 rx = (p.x > 0.0) ? r.yz : r.xw;
        float rr = (p.y > 0.0) ? rx.y : rx.x;
        float2 q = abs(p) - b + rr;
        return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - rr;
    }
    inline float3 lqSampleScene(float2 screenUv) { return gScene.sample(gLinear, clamp(screenUv, 0.0, 1.0)).rgb; }
    inline float3 lqSampleBlur(float2 screenUv) { return gBlur.sample(gLinear, clamp(screenUv, 0.0, 1.0)).rgb; }
    inline float4 lqSampleImage(float2 uv) { return gImage.sample(gLinear, uv); }
    //LQ_BODY
};
fragment float4 fxFS(FxOut in [[stage_in]], constant FxUniforms& u [[buffer(0)]],
    texture2d<float> gScene [[texture(0)]], texture2d<float> gBlur [[texture(1)]],
    texture2d<float> gImage [[texture(2)]], sampler gLinear [[sampler(0)]]) {
    FxEnv env{ u.sRect, u.sClip, u.sClipRad, u.sRad, u.sMeta, u.sP0, u.sP1, u.sP2, u.sP3, gScene, gBlur, gImage, gLinear };
    float aa = 1.0 / max(u.viewDpiTime.z, 1.0);
    float2 ch = u.sClip.zw * 0.5;
    float2 cp = in.localPos - (u.sClip.xy + ch);
    float cm = clamp(0.5 - FxEnv::lqSdRoundBox(cp, ch, min(u.sClipRad, min(ch.x, ch.y))) / max(aa, 0.001), 0.0, 1.0);
    float2 bh = u.sRect.zw * 0.5;
    float2 bp = in.localPos - (u.sRect.xy + bh);
    float bm = clamp(0.5 - FxEnv::lqSdRoundBox(bp, bh, min(u.sRad, min(bh.x, bh.y))) / max(aa, 0.001), 0.0, 1.0);
    float mask = cm * bm * u.sMeta.x;
    if (mask <= 0.001) discard_fragment();
    float2 localPx = in.localPos - u.sRect.xy;
    float2 mouseUv = (u.mousePad.xy - u.sRect.xy) / max(u.sRect.zw, float2(1.0));
    float4 c = env.shade(in.uv, u.sRect.zw, localPx, u.viewDpiTime.w, mouseUv);
    float a = clamp(c.a, 0.0, 1.0) * mask;
    float3 rgb = max(c.rgb + FxEnv::lqDither(in.pos.xy) * 0.0022, 0.0) * a;
    return float4(rgb, a);
}
)";

}

std::string buildFxPrelude(FxTarget target) {
    switch (target) {
    case FxTarget::Hlsl5: return kHlsl5Prelude;
    case FxTarget::Hlsl3: return kHlsl3Prelude;
    case FxTarget::Glsl330: return std::string(kGlslHeader330) + kGlslCommon + kGlslMainLin;
    case FxTarget::GlslEs300: return std::string(kGlslHeaderEs300) + kGlslCommon + kGlslMainSrgb;
    case FxTarget::Msl: return kMslProgram;
    }
    return {};
}

}

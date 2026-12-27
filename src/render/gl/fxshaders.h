#pragma once

namespace laque::glapi {

inline constexpr const char* kFxVS = R"(
#version 330 core
uniform vec2 uView;
uniform vec4 uRect;
out vec2 vLocalPos;
out vec2 vUv;
void main() {
    vec2 crn[6] = vec2[](vec2(0,0), vec2(1,0), vec2(1,1), vec2(0,0), vec2(1,1), vec2(0,1));
    vec2 uv = crn[gl_VertexID];
    vec2 pt = uRect.xy + uv * uRect.zw;
    gl_Position = vec4(pt.x / uView.x * 2.0 - 1.0, 1.0 - pt.y / uView.y * 2.0, 0.0, 1.0);
    vLocalPos = pt;
    vUv = uv;
}
)";

inline constexpr const char* kBlurFS = R"(
#version 330 core
in vec2 vUv;
uniform sampler2D uSrc;
uniform vec2 uInvSize;
out vec4 oColor;
void main() {
    vec2 o = uInvSize * 2.5;
    vec4 s = texture(uSrc, vUv) * 4.0;
    s += texture(uSrc, vUv + vec2(-o.x, -o.y));
    s += texture(uSrc, vUv + vec2(o.x, -o.y));
    s += texture(uSrc, vUv + vec2(-o.x, o.y));
    s += texture(uSrc, vUv + vec2(o.x, o.y));
    s += texture(uSrc, vUv + vec2(-o.x * 2.0, 0.0));
    s += texture(uSrc, vUv + vec2(o.x * 2.0, 0.0));
    s += texture(uSrc, vUv + vec2(0.0, -o.y * 2.0));
    s += texture(uSrc, vUv + vec2(0.0, o.y * 2.0));
    oColor = s * (1.0 / 12.0);
}
)";

inline constexpr const char* kFxPrelude = R"(
#version 330 core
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

float lqHash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}
float lqNoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(lqHash21(i), lqHash21(i + vec2(1, 0)), u.x),
               mix(lqHash21(i + vec2(0, 1)), lqHash21(i + vec2(1, 1)), u.x), u.y);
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
    c = max(c, 0.0);
    return mix(c / 12.92, pow(max((c + 0.055) / 1.055, vec3(1e-6)), vec3(2.4)), step(vec3(0.04045), c));
}
float lqSdRoundBox(vec2 p, vec2 b, vec4 r) {
    r.xy = (p.x > 0.0) ? r.yz : r.xw;
    r.x = (p.y > 0.0) ? r.y : r.x;
    vec2 q = abs(p) - b + r.x;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r.x;
}
vec4 shade(vec2 uv, vec2 size, vec2 localPx, float t, vec2 mouseUv);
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
    oColor = vec4(max(c.rgb, 0.0) * a, a);
}
)";

inline constexpr const char* kFxBodiesGL[7] = {
    R"(vec4 shade(vec2 uv, vec2 size, vec2 localPx, float t, vec2 mouseUv) {
        float sp = max(sP2.x, 0.05), amt = sP2.y > 0.001 ? sP2.y : 1.0, tt = t * sp * 0.42;
        vec2 p = (uv - 0.5) * vec2(size.x / max(size.y, 1.0), 1.0);
        float n1 = lqFbm(p * 1.45 + vec2(tt * 0.5, -tt * 0.35));
        float n2 = lqFbm(p * 2.1 + vec2(-tt * 0.4, tt * 0.6) + n1 * 1.3);
        vec2 c0 = vec2(sin(tt * 0.8) * 0.45, cos(tt * 0.65) * 0.28);
        vec2 c1 = vec2(cos(tt * 0.7) * 0.52, sin(tt * 0.55) * 0.32);
        vec3 colA = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(vec3(0.24, 0.56, 1.0));
        vec3 colB = sP1.a > 0.01 ? lqSrgbToLin(sP1.rgb) : lqSrgbToLin(vec3(0.55, 0.28, 0.96));
        vec3 col = lqSrgbToLin(vec3(0.035, 0.042, 0.06))
            + colA * (exp(-dot(p - c0, p - c0) * 2.8) * 0.85 + n2 * 0.28) * amt
            + colB * (exp(-dot(p - c1, p - c1) * 2.4) * 0.80 + n1 * 0.22) * amt;
        return vec4(col, 1.0);
    })",
    R"(vec4 shade(vec2 uv, vec2 size, vec2 localPx, float t, vec2 mouseUv) {
        float sp = max(sP2.x, 0.05), amt = sP2.y > 0.001 ? sP2.y : 1.0;
        float diag = uv.x * 0.78 + uv.y * 0.62;
        float sheen = sin(diag * 10.0 - t * sp * 0.65) * 0.5 + 0.5;
        vec3 irid = lqPalette(sheen * 0.36, vec3(0.54, 0.56, 0.64), vec3(0.26, 0.24, 0.32), vec3(1.0), vec3(0.06, 0.28, 0.56));
        float streak = exp(-pow((diag - 0.65 - sin(t * sp * 0.35) * 0.18) * 6.5, 2.0)) * 0.42;
        vec3 base = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(vec3(0.045, 0.052, 0.072));
        return vec4(base + lqSrgbToLin(irid) * (0.20 + streak * 0.85) * amt, 1.0);
    })",
    R"(vec4 shade(vec2 uv, vec2 size, vec2 localPx, float t, vec2 mouseUv) {
        float stepPx = sP2.x > 4.0 ? sP2.x : 22.0, dotR = sP2.y > 0.3 ? sP2.y : 1.35;
        float d = length((fract(localPx / stepPx) - 0.5) * stepPx);
        float m = 1.0 - smoothstep(dotR - 0.65, dotR + 0.55, d);
        vec3 bg = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(vec3(0.045, 0.052, 0.07));
        vec3 dc = sP1.a > 0.01 ? lqSrgbToLin(sP1.rgb) : lqSrgbToLin(vec3(0.55, 0.62, 0.76));
        return vec4(bg + dc * m * 0.32, 1.0);
    })",
    R"(vec4 shade(vec2 uv, vec2 size, vec2 localPx, float t, vec2 mouseUv) {
        float horizon = 0.38;
        vec3 skyA = lqSrgbToLin(vec3(0.025, 0.03, 0.055));
        vec3 lineCol = sP1.a > 0.01 ? lqSrgbToLin(sP1.rgb) : lqSrgbToLin(vec3(0.36, 0.72, 1.0));
        if (uv.y < horizon) {
            float h = clamp(uv.y / horizon, 0.0, 1.0);
            return vec4(skyA + lineCol * pow(h, 2.4) * 0.28, 1.0);
        }
        float z = max(uv.y - horizon, 0.008);
        vec2 g = vec2((uv.x - 0.5) * (size.x / max(size.y, 1.0)) / z, 0.42 / z + t * max(sP2.x, 0.05) * 1.4);
        vec2 fw = max(fwidth(g), vec2(0.01));
        vec2 gr = abs(fract(g - 0.5) - 0.5) / fw;
        float lm = 1.0 - min(min(gr.x, gr.y), 1.0);
        return vec4(skyA + lineCol * (lm * smoothstep(0.0, 0.18, z) * 0.88 + exp(-z * 8.5) * 0.42), 1.0);
    })",
    R"(vec4 shade(vec2 uv, vec2 size, vec2 localPx, float t, vec2 mouseUv) {
        vec2 p = (uv - 0.5) * vec2(size.x / max(size.y, 1.0), 1.0) * 2.6;
        float tt = t * max(sP2.x, 0.05) * 0.38;
        vec2 q = vec2(lqFbm(p + vec2(0.0, tt)), lqFbm(p + vec2(5.2, 1.3 - tt)));
        vec2 r = vec2(lqFbm(p + 3.2 * q + vec2(1.7, 9.2) + tt * 0.4), lqFbm(p + 3.2 * q + vec2(8.3, 2.8) - tt * 0.3));
        float f = lqFbm(p + 2.4 * r);
        vec3 cA = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(vec3(0.10, 0.25, 0.58));
        vec3 cB = sP1.a > 0.01 ? lqSrgbToLin(sP1.rgb) : lqSrgbToLin(vec3(0.42, 0.82, 1.0));
        return vec4(mix(lqSrgbToLin(vec3(0.025, 0.03, 0.045)), cA, clamp(f * 1.4, 0.0, 1.0)) + cB * pow(clamp(length(r) * 0.72, 0.0, 1.0), 2.5) * 0.85, 1.0);
    })",
    R"(vec4 shade(vec2 uv, vec2 size, vec2 localPx, float t, vec2 mouseUv) {
        vec2 p = (uv - 0.5) * 2.0; float r = length(p);
        float ring = 1.0 - smoothstep(0.08, 0.14, abs(r - 0.74));
        float arc = fract((atan(p.y, p.x) + t * 5.2) / 6.2831853);
        vec3 c = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(vec3(0.37, 0.62, 1.0));
        return vec4(c * 1.2, ring * max(smoothstep(0.15, 0.96, arc), 0.12));
    })",
    R"(vec4 shade(vec2 uv, vec2 size, vec2 localPx, float t, vec2 mouseUv) {
        vec2 asp = vec2(size.x / max(size.y, 1.0), 1.0);
        vec2 p = (uv - 0.5) * asp; float r = length(p); float lr = 0.32;
        float inside = 1.0 - smoothstep(lr - 0.01, lr + 0.008, r);
        float h = sqrt(max(0.0, 1.0 - (r * r) / (lr * lr)));
        vec2 off = p * (1.0 - h) * 0.48 * inside;
        vec2 uR = (p - off * 1.18) / asp + 0.5, uG = (p - off) / asp + 0.5, uB = (p - off * 0.82) / asp + 0.5;
        vec3 tint = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(vec3(0.37, 0.62, 1.0));
        vec3 g = vec3(smoothstep(0.92, 0.99, max(cos(uR.x*58.0), cos(uR.y*34.0))),
                      smoothstep(0.92, 0.99, max(cos(uG.x*58.0), cos(uG.y*34.0))),
                      smoothstep(0.92, 0.99, max(cos(uB.x*58.0), cos(uB.y*34.0))));
        vec3 st = vec3(smoothstep(0.75, 0.98, sin((uR.x*2.2-uR.y*1.4)*9.0+t*0.5)),
                       smoothstep(0.75, 0.98, sin((uG.x*2.2-uG.y*1.4)*9.0+t*0.5)),
                       smoothstep(0.75, 0.98, sin((uB.x*2.2-uB.y*1.4)*9.0+t*0.5)));
        vec3 col = lqSrgbToLin(vec3(0.032, 0.038, 0.055)) + g * 0.14 + tint * st * 0.28;
        col += lqSrgbToLin(vec3(0.84, 0.90, 1.0)) * (exp(-pow((r - lr) * 32.0, 2.0)) * 0.55 + exp(-dot(p - vec2(-0.12), p - vec2(-0.12)) * 42.0) * 0.95);
        return vec4(col, 1.0);
    })"
};

}

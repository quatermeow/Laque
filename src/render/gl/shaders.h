#pragma once

namespace laque::glapi {

inline constexpr const char* kQuadVS = R"(
#version 330 core
layout(location=0) in vec2 aPos;
layout(location=1) in vec4 aColor;
layout(location=2) in vec4 aRect;
layout(location=3) in vec4 aRad;
layout(location=4) in vec4 aBdr;
layout(location=5) in vec4 aColor2;
layout(location=6) in vec4 aClip;
layout(location=7) in vec4 aClipRad;
layout(location=8) in vec4 aUv;
layout(location=9) in vec4 aMeta;
layout(location=10) in vec4 aShadow;
layout(location=11) in vec4 aXform;
layout(location=12) in vec4 aBdrColor;
uniform vec2 uView;
out vec2 vPos;
out vec2 vBoxPos;
out vec4 vColor;
out vec4 vRect;
out vec4 vRad;
out vec4 vBdr;
out vec4 vColor2;
out vec4 vBdrColor;
out vec4 vClip;
out vec4 vClipRad;
out vec4 vUv;
out vec4 vMeta;
out vec4 vShadow;
out vec4 vXform;
void main() {
    gl_Position = vec4(aPos.x / uView.x * 2.0 - 1.0, 1.0 - aPos.y / uView.y * 2.0, 0.0, 1.0);
    vPos = aPos;
    vec2 center = aRect.xy + aRect.zw * 0.5;
    vec2 d = aPos - center;
    float ca = cos(-aXform.x);
    float sa = sin(-aXform.x);
    vec2 r = vec2(d.x * ca - d.y * sa, d.x * sa + d.y * ca);
    vec2 sc = max(abs(aXform.yz), vec2(0.001));
    vBoxPos = (r / sc) + aRect.zw * 0.5;
    vColor = aColor;
    vRect = aRect;
    vRad = aRad;
    vBdr = aBdr;
    vColor2 = aColor2;
    vBdrColor = aBdrColor;
    vClip = aClip;
    vClipRad = aClipRad;
    vUv = aUv;
    vMeta = aMeta;
    vShadow = aShadow;
    vXform = aXform;
}
)";

inline constexpr const char* kQuadFS = R"(
#version 330 core
in vec2 vPos;
in vec2 vBoxPos;
in vec4 vColor;
in vec4 vRect;
in vec4 vRad;
in vec4 vBdr;
in vec4 vColor2;
in vec4 vBdrColor;
in vec4 vClip;
in vec4 vClipRad;
in vec4 vUv;
in vec4 vMeta;
in vec4 vShadow;
in vec4 vXform;
uniform sampler2D uTex;
uniform float uDpi;
out vec4 oColor;

float sdRoundBox(vec2 p, vec2 b, vec4 r, float smoothK) {
    r.xy = (p.x > 0.0) ? r.yz : r.xw;
    r.x = (p.y > 0.0) ? r.y : r.x;
    vec2 q = abs(p) - b + r.x;
    vec2 mx = max(q, 0.0);
    float d;
    if (smoothK > 0.01 && r.x > 0.5) {
        float n = 2.0 + smoothK * 2.2;
        vec2 m = max(mx, vec2(1e-6));
        d = pow(pow(m.x, n) + pow(m.y, n), 1.0 / n);
    } else {
        d = length(mx);
    }
    return min(max(q.x, q.y), 0.0) + d - r.x;
}

vec3 srgbToLin(vec3 c) {
    c = max(c, 0.0);
    return mix(c / 12.92, pow(max((c + 0.055) / 1.055, vec3(1e-6)), vec3(2.4)), step(vec3(0.04045), c));
}

void main() {
    float aa = 1.0 / max(uDpi, 1.0);
    float sAvg = max((abs(vXform.y) + abs(vXform.z)) * 0.5, 0.001);
    float localAa = aa / sAvg;
    vec2 ch = vClip.zw * 0.5;
    vec2 cp = vPos - (vClip.xy + ch);
    vec4 cr = min(vClipRad, min(ch.x, ch.y));
    float clipMask = clamp(0.5 - sdRoundBox(cp, ch, cr, 0.0) / max(aa, 0.001), 0.0, 1.0);
    if (clipMask <= 0.001) discard;

    vec2 boxPos = vBoxPos;
    vec2 hs = vRect.zw * 0.5;
    vec2 lp = boxPos - hs;
    float maxR = min(hs.x, hs.y);
    vec4 rad = min(vRad, maxR);
    float dOuter = sdRoundBox(lp, hs, rad, vMeta.w);
    float outerMask = clamp(0.5 - dOuter / max(localAa, 0.001), 0.0, 1.0);
    float kind = vMeta.x;
    float opacity = vMeta.y;

    if (kind > 0.5 && kind < 1.5) {
        float blur = max(vShadow.z, 1.0);
        float dShd = sdRoundBox(boxPos - (vShadow.xy + hs), hs + vShadow.w, rad, vMeta.w);
        float a = (1.0 - smoothstep(-blur * 0.5, blur * 1.15, dShd)) * vColor.a * opacity * clipMask;
        vec3 sc = srgbToLin(vColor.rgb);
        oColor = vec4(sc * a, a);
        return;
    }

    if (kind > 1.5 && kind < 2.5) {
        if (outerMask <= 0.001) discard;
        vec2 iMin = vShadow.xy;
        vec2 iMax = vRect.zw + vShadow.xy;
        vec2 ih = (iMax - iMin) * 0.5;
        float dIn = sdRoundBox(boxPos - (iMin + ih), ih, rad, vMeta.w);
        float inMask = clamp(0.5 - dIn / max(localAa, 0.001), 0.0, 1.0);
        float a = clamp(outerMask - inMask, 0.0, 1.0) * vColor.a * opacity * clipMask;
        vec3 sc = srgbToLin(vColor.rgb);
        oColor = vec4(sc * a, a);
        return;
    }

    if (kind > 2.5 && kind < 3.5) {
        if (outerMask <= 0.001) discard;
        vec2 uv = mix(vUv.xy, vUv.zw, clamp(boxPos / max(vRect.zw, vec2(1.0)), 0.0, 1.0));
        vec4 tc = texture(uTex, uv);
        vec4 tint = vec4(srgbToLin(vColor.rgb), vColor.a);
        float a = tc.a * tint.a * outerMask * opacity * clipMask;
        oColor = vec4(tc.rgb * tint.rgb * a, a);
        return;
    }

    if (outerMask <= 0.001) discard;
    vec4 fill = vec4(srgbToLin(vColor.rgb), vColor.a);
    if (kind > 3.5 && kind < 4.5) {
        fill = vec4(srgbToLin(vColor.rgb), max(vColor.a, 0.65));
    }
    if (vMeta.z > 0.5) {
        vec4 c2 = vec4(srgbToLin(vColor2.rgb), vColor2.a);
        vec2 norm = (boxPos / max(vRect.zw, vec2(1.0))) - 0.5;
        vec2 gdir = vXform.w > 0.5 ? vec2(cos(vXform.w - 1.0), sin(vXform.w - 1.0)) : vec2(0.0, 1.0);
        float t = vMeta.z < 1.5 ? clamp(dot(norm, gdir) + 0.5, 0.0, 1.0) : clamp(length(norm) * 2.0, 0.0, 1.0);
        fill = mix(fill, c2, t);
    }

    float hasBdr = vBdr.x + vBdr.y + vBdr.z + vBdr.w;
    if (hasBdr > 0.001) {
        vec2 iMin = vec2(vBdr.w, vBdr.x);
        vec2 iMax = vec2(vRect.z - vBdr.y, vRect.w - vBdr.z);
        vec2 ih = max((iMax - iMin) * 0.5, vec2(0.0));
        vec2 ip = boxPos - (iMin + ih);
        vec4 ir = max(vec4(rad.x - max(vBdr.x, vBdr.w), rad.y - max(vBdr.x, vBdr.y), rad.z - max(vBdr.z, vBdr.y), rad.w - max(vBdr.z, vBdr.w)), vec4(0.0));
        ir = min(ir, min(ih.x, ih.y));
        float innerMask = clamp(0.5 - sdRoundBox(ip, ih, ir, vMeta.w) / max(localAa, 0.001), 0.0, 1.0);
        float bdrMask = clamp(outerMask - innerMask, 0.0, 1.0);
        vec4 bc = vec4(srgbToLin(vBdrColor.rgb), vBdrColor.a);
        float fa = fill.a * innerMask * opacity * clipMask;
        float ba = bc.a * bdrMask * opacity * clipMask;
        oColor = vec4(fill.rgb * fa + bc.rgb * ba, clamp(fa + ba, 0.0, 1.0));
        return;
    }

    float fa = fill.a * outerMask * opacity * clipMask;
    oColor = vec4(fill.rgb * fa, fa);
}
)";

inline constexpr const char* kGlyphVS = R"(
#version 330 core
layout(location=0) in vec2 aPos;
layout(location=1) in vec2 aUv;
layout(location=2) in vec4 aColor;
layout(location=3) in vec4 aClip;
layout(location=4) in vec4 aClipRad;
uniform vec2 uView;
out vec2 vPos;
out vec2 vUv;
out vec4 vColor;
out vec4 vClip;
out vec4 vClipRad;
void main() {
    gl_Position = vec4(aPos.x / uView.x * 2.0 - 1.0, 1.0 - aPos.y / uView.y * 2.0, 0.0, 1.0);
    vPos = aPos;
    vUv = aUv;
    vColor = aColor;
    vClip = aClip;
    vClipRad = aClipRad;
}
)";

inline constexpr const char* kGlyphFS = R"(
#version 330 core
in vec2 vPos;
in vec2 vUv;
in vec4 vColor;
in vec4 vClip;
in vec4 vClipRad;
uniform sampler2D uAtlas;
uniform float uDpi;
out vec4 oColor;
float sdClip(vec2 p, vec2 b, vec4 r) {
    r.xy = (p.x > 0.0) ? r.yz : r.xw;
    r.x = (p.y > 0.0) ? r.y : r.x;
    vec2 q = abs(p) - b + r.x;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r.x;
}
void main() {
    vec2 ch = vClip.zw * 0.5;
    vec2 cp = vPos - (vClip.xy + ch);
    vec4 cr = min(vClipRad, min(ch.x, ch.y));
    float cm = clamp(0.5 - sdClip(cp, ch, cr) / max(1.0 / max(uDpi, 1.0), 0.001), 0.0, 1.0);
    if (cm <= 0.001) discard;
    float cov = texture(uAtlas, vUv).r;
    vec3 c = max(vColor.rgb, 0.0);
    vec3 rgb = mix(c / 12.92, pow(max((c + 0.055) / 1.055, vec3(1e-6)), vec3(2.4)), step(vec3(0.04045), c));
    float a = cov * vColor.a * cm;
    oColor = vec4(rgb * a, a);
}
)";

inline constexpr const char* kTriVS = R"(
#version 330 core
layout(location=0) in vec2 aPos;
layout(location=1) in vec4 aColor;
layout(location=2) in vec4 aClip;
layout(location=3) in vec4 aClipRad;
uniform vec2 uView;
out vec2 vPos;
out vec4 vColor;
out vec4 vClip;
out vec4 vClipRad;
void main() {
    gl_Position = vec4(aPos.x / uView.x * 2.0 - 1.0, 1.0 - aPos.y / uView.y * 2.0, 0.0, 1.0);
    vPos = aPos;
    vColor = aColor;
    vClip = aClip;
    vClipRad = aClipRad;
}
)";

inline constexpr const char* kTriFS = R"(
#version 330 core
in vec2 vPos;
in vec4 vColor;
in vec4 vClip;
in vec4 vClipRad;
uniform float uDpi;
out vec4 oColor;
float sdRoundBox(vec2 p, vec2 b, vec4 r, float smoothK) {
    r.xy = (p.x > 0.0) ? r.yz : r.xw;
    r.x = (p.y > 0.0) ? r.y : r.x;
    vec2 q = abs(p) - b + r.x;
    vec2 mx = max(q, 0.0);
    float d;
    if (smoothK > 0.01 && r.x > 0.5) {
        float n = 2.0 + smoothK * 2.2;
        vec2 m = max(mx, vec2(1e-6));
        d = pow(pow(m.x, n) + pow(m.y, n), 1.0 / n);
    } else {
        d = length(mx);
    }
    return min(max(q.x, q.y), 0.0) + d - r.x;
}
void main() {
    vec2 ch = vClip.zw * 0.5;
    vec2 cp = vPos - (vClip.xy + ch);
    vec4 cr = min(vClipRad, min(ch.x, ch.y));
    float cm = clamp(0.5 - sdRoundBox(cp, ch, cr, 0.0) / max(1.0 / max(uDpi, 1.0), 0.001), 0.0, 1.0);
    if (cm <= 0.001) discard;
    vec3 c = max(vColor.rgb, 0.0);
    vec3 rgb = mix(c / 12.92, pow(max((c + 0.055) / 1.055, vec3(1e-6)), vec3(2.4)), step(vec3(0.04045), c));
    float a = vColor.a * cm;
    oColor = vec4(rgb * a, a);
}
)";

}

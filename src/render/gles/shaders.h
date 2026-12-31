#pragma once

namespace laque::glesapi {

inline constexpr const char* kQuadVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec4 aRect;
layout(location=1) in vec4 aColor;
layout(location=2) in vec4 aRad;
layout(location=3) in vec4 aBdr;
layout(location=4) in vec4 aColor2;
layout(location=5) in vec4 aClip;
layout(location=6) in vec4 aClipRad;
layout(location=7) in vec4 aUv;
layout(location=8) in vec4 aMeta;
layout(location=9) in vec4 aShadow;
layout(location=10) in vec4 aXform;
layout(location=11) in vec4 aBdrColor;
uniform vec2 uView;
flat out vec4 vColor;
flat out vec4 vRect;
flat out vec4 vRad;
flat out vec4 vBdr;
flat out vec4 vColor2;
flat out vec4 vBdrColor;
flat out vec4 vClip;
flat out vec4 vClipRad;
flat out vec4 vUv;
flat out vec4 vMeta;
flat out vec4 vShadow;
flat out vec4 vXform;
out vec2 vPos;
out vec2 vBoxPos;
void main() {
    vec2 c = vec2(float((gl_VertexID == 1 || gl_VertexID == 2 || gl_VertexID == 4) ? 1 : 0),
                  float((gl_VertexID == 2 || gl_VertexID == 4 || gl_VertexID == 5) ? 1 : 0));
    float pad = (aMeta.x > 0.5 && aMeta.x < 1.5) ? (max(aShadow.z, 1.0) * 1.5 + max(aShadow.w, 0.0) + 2.0) : 2.0;
    vec2 ox = (aMeta.x > 0.5 && aMeta.x < 1.5) ? aShadow.xy : vec2(0.0);
    vec2 hs = aRect.zw * 0.5 + pad;
    vec2 local = (c * 2.0 - 1.0) * hs * aXform.yz;
    float ca = cos(aXform.x);
    float sa = sin(aXform.x);
    vec2 rot = vec2(local.x * ca - local.y * sa, local.x * sa + local.y * ca);
    vec2 wp = aRect.xy + aRect.zw * 0.5 + ox + rot;
    gl_Position = vec4(wp.x / uView.x * 2.0 - 1.0, 1.0 - wp.y / uView.y * 2.0, 0.0, 1.0);
    vPos = wp;
    vec2 d = wp - (aRect.xy + aRect.zw * 0.5);
    vec2 inv = vec2(d.x * ca + d.y * sa, -d.x * sa + d.y * ca);
    vec2 sc = max(abs(aXform.yz), vec2(0.001));
    vBoxPos = (inv / sc) + aRect.zw * 0.5;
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

inline constexpr const char* kQuadFS = R"(#version 300 es
precision highp float;
flat in vec4 vColor;
flat in vec4 vRect;
flat in vec4 vRad;
flat in vec4 vBdr;
flat in vec4 vColor2;
flat in vec4 vBdrColor;
flat in vec4 vClip;
flat in vec4 vClipRad;
flat in vec4 vUv;
flat in vec4 vMeta;
flat in vec4 vShadow;
flat in vec4 vXform;
in vec2 vPos;
in vec2 vBoxPos;
uniform sampler2D uTex;
uniform float uDpi;
out vec4 oColor;

float sdRoundBox(vec2 p, vec2 b, vec4 r, float smoothK) {
    vec2 rx = (p.x > 0.0) ? r.yz : r.xw;
    float rr = (p.y > 0.0) ? rx.y : rx.x;
    vec2 q = abs(p) - b + rr;
    vec2 mx = max(q, vec2(0.0));
    float d;
    if (smoothK > 0.01 && rr > 0.5) {
        float n = 2.0 + smoothK * 2.2;
        vec2 m = max(mx, vec2(1e-6));
        d = pow(pow(m.x, n) + pow(m.y, n), 1.0 / n);
    } else {
        d = length(mx);
    }
    return min(max(q.x, q.y), 0.0) + d - rr;
}

void main() {
    float aa = 1.0 / max(uDpi, 0.5);
    float clipMask = 1.0;
    if (vPos.x < vClip.x || vPos.y < vClip.y || vPos.x > vClip.x + vClip.z || vPos.y > vClip.y + vClip.w) discard;
    if (vClipRad.x + vClipRad.y + vClipRad.z + vClipRad.w > 0.5) {
        vec2 ch = vClip.zw * 0.5;
        vec2 cp = vPos - (vClip.xy + ch);
        vec4 cr = min(vClipRad, min(ch.x, ch.y));
        clipMask = clamp(0.5 - sdRoundBox(cp, ch, cr, 0.0) / max(aa, 0.001), 0.0, 1.0);
        if (clipMask <= 0.001) discard;
    }

    float kind = vMeta.x;
    float opacity = vMeta.y;
    vec2 boxPos = vBoxPos;
    float hasBdr = vBdr.x + vBdr.y + vBdr.z + vBdr.w;
    float hasRad = vRad.x + vRad.y + vRad.z + vRad.w;

    if (kind < 0.5 && hasRad < 0.5 && hasBdr < 0.001 && vMeta.z < 0.5) {
        if (boxPos.x < 0.0 || boxPos.y < 0.0 || boxPos.x > vRect.z || boxPos.y > vRect.w) discard;
        float fa = vColor.a * opacity * clipMask;
        oColor = vec4(vColor.rgb * fa, fa);
        return;
    }

    float sAvg = max((abs(vXform.y) + abs(vXform.z)) * 0.5, 0.001);
    float localAa = aa / sAvg;
    vec2 hs = vRect.zw * 0.5;
    vec2 lp = boxPos - hs;
    float maxR = min(hs.x, hs.y);
    vec4 rad = min(vRad, maxR);
    float dOuter = sdRoundBox(lp, hs, rad, vMeta.w);
    float outerMask = clamp(0.5 - dOuter / max(localAa, 0.001), 0.0, 1.0);

    if (kind > 0.5 && kind < 1.5) {
        float blur = max(vShadow.z, 1.0);
        float dShd = sdRoundBox(boxPos - (vShadow.xy + hs), hs + vShadow.w, rad, vMeta.w);
        float a = (1.0 - smoothstep(-blur * 0.5, blur * 1.15, dShd)) * vColor.a * opacity * clipMask;
        oColor = vec4(vColor.rgb * a, a);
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
        oColor = vec4(vColor.rgb * a, a);
        return;
    }

    if (kind > 2.5 && kind < 3.5) {
        if (outerMask <= 0.001) discard;
        vec2 uv = mix(vUv.xy, vUv.zw, clamp(boxPos / max(vRect.zw, vec2(1.0)), 0.0, 1.0));
        vec4 tc = texture(uTex, uv);
        float a = tc.a * vColor.a * outerMask * opacity * clipMask;
        oColor = vec4(tc.rgb * vColor.rgb * a, a);
        return;
    }

    if (outerMask <= 0.001) discard;
    vec4 fill = vColor;
    if (kind > 3.5 && kind < 4.5) fill.a = max(fill.a, 0.65);
    if (vMeta.z > 0.5) {
        vec2 norm = (boxPos / max(vRect.zw, vec2(1.0))) - 0.5;
        vec2 gdir = vXform.w > 0.5 ? vec2(cos(vXform.w - 1.0), sin(vXform.w - 1.0)) : vec2(0.0, 1.0);
        float t = vMeta.z < 1.5 ? clamp(dot(norm, gdir) + 0.5, 0.0, 1.0) : clamp(length(norm) * 2.0, 0.0, 1.0);
        fill = mix(fill, vColor2, t);
    }

    if (hasBdr > 0.001) {
        vec2 iMin = vec2(vBdr.w, vBdr.x);
        vec2 iMax = vec2(vRect.z - vBdr.y, vRect.w - vBdr.z);
        vec2 ih = max((iMax - iMin) * 0.5, vec2(0.0));
        vec2 ip = boxPos - (iMin + ih);
        vec4 ir = max(vec4(rad.x - max(vBdr.x, vBdr.w), rad.y - max(vBdr.x, vBdr.y), rad.z - max(vBdr.z, vBdr.y), rad.w - max(vBdr.z, vBdr.w)), vec4(0.0));
        ir = min(ir, min(ih.x, ih.y));
        float innerMask = clamp(0.5 - sdRoundBox(ip, ih, ir, vMeta.w) / max(localAa, 0.001), 0.0, 1.0);
        float bdrMask = clamp(outerMask - innerMask, 0.0, 1.0);
        float fa = fill.a * innerMask * opacity * clipMask;
        float ba = vBdrColor.a * bdrMask * opacity * clipMask;
        oColor = vec4(fill.rgb * fa + vBdrColor.rgb * ba, clamp(fa + ba, 0.0, 1.0));
        return;
    }

    float fa = fill.a * outerMask * opacity * clipMask;
    oColor = vec4(fill.rgb * fa, fa);
}
)";

inline constexpr const char* kGlyphVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec4 aRect;
layout(location=1) in vec4 aUv;
layout(location=2) in vec4 aColor;
layout(location=3) in vec4 aClip;
layout(location=4) in vec4 aClipRad;
uniform vec2 uView;
out vec2 vPos;
out vec2 vUv;
flat out vec4 vColor;
flat out vec4 vClip;
flat out vec4 vClipRad;
void main() {
    vec2 c = vec2(float((gl_VertexID == 1 || gl_VertexID == 2 || gl_VertexID == 4) ? 1 : 0),
                  float((gl_VertexID == 2 || gl_VertexID == 4 || gl_VertexID == 5) ? 1 : 0));
    vec2 wp = aRect.xy + c * aRect.zw;
    gl_Position = vec4(wp.x / uView.x * 2.0 - 1.0, 1.0 - wp.y / uView.y * 2.0, 0.0, 1.0);
    vPos = wp;
    vUv = mix(aUv.xy, aUv.zw, c);
    vColor = aColor;
    vClip = aClip;
    vClipRad = aClipRad;
}
)";

inline constexpr const char* kGlyphFS = R"(#version 300 es
precision highp float;
in vec2 vPos;
in vec2 vUv;
flat in vec4 vColor;
flat in vec4 vClip;
flat in vec4 vClipRad;
uniform sampler2D uAtlas;
uniform float uDpi;
out vec4 oColor;
float sdClip(vec2 p, vec2 b, vec4 r) {
    vec2 rx = (p.x > 0.0) ? r.yz : r.xw;
    float rr = (p.y > 0.0) ? rx.y : rx.x;
    vec2 q = abs(p) - b + rr;
    return min(max(q.x, q.y), 0.0) + length(max(q, vec2(0.0))) - rr;
}
void main() {
    if (vPos.x < vClip.x || vPos.y < vClip.y || vPos.x > vClip.x + vClip.z || vPos.y > vClip.y + vClip.w) discard;
    float cm = 1.0;
    if (vClipRad.x + vClipRad.y + vClipRad.z + vClipRad.w > 0.5) {
        vec2 ch = vClip.zw * 0.5;
        vec2 cp = vPos - (vClip.xy + ch);
        vec4 cr = min(vClipRad, min(ch.x, ch.y));
        cm = clamp(0.5 - sdClip(cp, ch, cr) / max(1.0 / max(uDpi, 0.5), 0.001), 0.0, 1.0);
        if (cm <= 0.001) discard;
    }
    float cov = texture(uAtlas, vUv).r;
    float a = cov * vColor.a * cm;
    oColor = vec4(vColor.rgb * a, a);
}
)";

inline constexpr const char* kTriVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec2 aPos;
layout(location=1) in vec4 aColor;
layout(location=2) in vec4 aClip;
layout(location=3) in vec4 aClipRad;
uniform vec2 uView;
out vec2 vPos;
out vec4 vColor;
flat out vec4 vClip;
flat out vec4 vClipRad;
void main() {
    gl_Position = vec4(aPos.x / uView.x * 2.0 - 1.0, 1.0 - aPos.y / uView.y * 2.0, 0.0, 1.0);
    vPos = aPos;
    vColor = aColor;
    vClip = aClip;
    vClipRad = aClipRad;
}
)";

inline constexpr const char* kTriFS = R"(#version 300 es
precision highp float;
in vec2 vPos;
in vec4 vColor;
flat in vec4 vClip;
flat in vec4 vClipRad;
uniform float uDpi;
out vec4 oColor;
float sdRoundBox(vec2 p, vec2 b, vec4 r) {
    vec2 rx = (p.x > 0.0) ? r.yz : r.xw;
    float rr = (p.y > 0.0) ? rx.y : rx.x;
    vec2 q = abs(p) - b + rr;
    return min(max(q.x, q.y), 0.0) + length(max(q, vec2(0.0))) - rr;
}
void main() {
    if (vPos.x < vClip.x || vPos.y < vClip.y || vPos.x > vClip.x + vClip.z || vPos.y > vClip.y + vClip.w) discard;
    float cm = 1.0;
    if (vClipRad.x + vClipRad.y + vClipRad.z + vClipRad.w > 0.5) {
        vec2 ch = vClip.zw * 0.5;
        vec2 cp = vPos - (vClip.xy + ch);
        vec4 cr = min(vClipRad, min(ch.x, ch.y));
        cm = clamp(0.5 - sdRoundBox(cp, ch, cr) / max(1.0 / max(uDpi, 0.5), 0.001), 0.0, 1.0);
        if (cm <= 0.001) discard;
    }
    float a = vColor.a * cm;
    oColor = vec4(vColor.rgb * a, a);
}
)";

}

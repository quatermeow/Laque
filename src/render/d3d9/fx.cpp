#include "render/core/shaderx.h"
#include "render/d3d9/internal.h"
#include <d3dcompiler.h>
#include <algorithm>
#include <cstring>

namespace laque::d3d9api {

namespace {

constexpr const char* kFxVS9 = R"(
float4 gFrame : register(c0);
struct VSIn {
    float2 pos : POSITION;
    float2 uv : TEXCOORD0;
};
struct VSOut {
    float4 pos : POSITION;
    float2 localPos : TEXCOORD0;
    float2 uv : TEXCOORD1;
};
VSOut main(VSIn v) {
    VSOut o;
    float2 p = v.pos + 0.5;
    o.pos = float4(p.x / gFrame.x * 2.0 - 1.0, 1.0 - p.y / gFrame.y * 2.0, 0.0, 1.0);
    o.localPos = v.pos;
    o.uv = v.uv;
    return o;
}
)";

constexpr const char* kBlurPS9 = R"(
sampler2D gSrc : register(s0);
float4 gBlur : register(c0);
float4 main(float2 lpos : TEXCOORD0, float2 uv : TEXCOORD1) : COLOR0 {
    float2 o = gBlur.xy * gBlur.z;
    float4 s = tex2D(gSrc, uv) * 4.0;
    s += tex2D(gSrc, uv + float2(-o.x, -o.y));
    s += tex2D(gSrc, uv + float2(o.x, -o.y));
    s += tex2D(gSrc, uv + float2(-o.x, o.y));
    s += tex2D(gSrc, uv + float2(o.x, o.y));
    s += tex2D(gSrc, uv + float2(-o.x * 2.0, 0.0));
    s += tex2D(gSrc, uv + float2(o.x * 2.0, 0.0));
    s += tex2D(gSrc, uv + float2(0.0, -o.y * 2.0));
    s += tex2D(gSrc, uv + float2(0.0, o.y * 2.0));
    return s * (1.0 / 12.0);
}
)";

constexpr const char* kPrelude9 = R"(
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

constexpr const char* kFxBodies9[7] = {
    R"(float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv) {
        float sp = max(sP2.x, 0.05); float amt = sP2.y > 0.001 ? sP2.y : 1.0;
        float2 p = (uv - 0.5) * float2(size.x / max(size.y, 1.0), 1.0);
        float n = lqFbm(p * 1.6 + float2(t * sp * 0.25, -t * sp * 0.18));
        float g0 = exp(-dot(p - float2(sin(t*0.35)*0.4, cos(t*0.28)*0.25), p - float2(sin(t*0.35)*0.4, cos(t*0.28)*0.25)) * 2.8);
        float g1 = exp(-dot(p - float2(cos(t*0.3)*0.45, sin(t*0.24)*0.28), p - float2(cos(t*0.3)*0.45, sin(t*0.24)*0.28)) * 2.4);
        float3 cA = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(float3(0.24, 0.56, 1.0));
        float3 cB = sP1.a > 0.01 ? lqSrgbToLin(sP1.rgb) : lqSrgbToLin(float3(0.55, 0.28, 0.96));
        return float4(lqSrgbToLin(float3(0.035, 0.042, 0.06)) + (cA * (g0 * 0.85 + n * 0.25) + cB * (g1 * 0.8 + n * 0.2)) * amt, 1.0);
    })",
    R"(float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv) {
        float diag = uv.x * 0.78 + uv.y * 0.62;
        float sheen = sin(diag * 10.0 - t * 0.65) * 0.5 + 0.5;
        float3 irid = lqPalette(sheen * 0.36, float3(0.54, 0.56, 0.64), float3(0.26, 0.24, 0.32), float3(1,1,1), float3(0.06, 0.28, 0.56));
        float streak = exp(-pow((diag - 0.65 - sin(t * 0.35) * 0.18) * 6.5, 2.0)) * 0.42;
        float3 base = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(float3(0.045, 0.052, 0.072));
        return float4(base + lqSrgbToLin(irid) * (0.20 + streak * 0.85), 1.0);
    })",
    R"(float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv) {
        float stepPx = sP2.x > 4.0 ? sP2.x : 22.0;
        float d = length((frac(localPx / stepPx) - 0.5) * stepPx);
        float m = 1.0 - smoothstep(0.9, 2.1, d);
        float3 bg = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(float3(0.045, 0.052, 0.07));
        float3 dc = sP1.a > 0.01 ? lqSrgbToLin(sP1.rgb) : lqSrgbToLin(float3(0.55, 0.62, 0.76));
        return float4(bg + dc * m * 0.35, 1.0);
    })",
    R"(float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv) {
        float h = 0.38;
        float3 sky = lqSrgbToLin(float3(0.025, 0.03, 0.055));
        float3 lc = sP1.a > 0.01 ? lqSrgbToLin(sP1.rgb) : lqSrgbToLin(float3(0.36, 0.72, 1.0));
        if (uv.y < h) { float f = saturate(uv.y / h); return float4(sky + lc * pow(f, 2.6) * 0.28, 1.0); }
        float z = max(uv.y - h, 0.01);
        float2 g = float2((uv.x - 0.5) * (size.x / max(size.y, 1.0)) / z, 0.42 / z + t * 1.1);
        float2 gr = abs(frac(g - 0.5) - 0.5);
        float lm = 1.0 - smoothstep(0.02, 0.07, min(gr.x, gr.y));
        return float4(sky + lc * (lm * smoothstep(0.0, 0.16, z) * 0.8 + exp(-z * 8.0) * 0.35), 1.0);
    })",
    R"(float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv) {
        float2 p = (uv - 0.5) * float2(size.x / max(size.y, 1.0), 1.0) * 2.4;
        float q = lqFbm(p + float2(0.0, t * 0.3));
        float f = lqFbm(p + q * 2.2 - float2(t * 0.2, 0.0));
        float3 cA = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(float3(0.10, 0.25, 0.58));
        float3 cB = sP1.a > 0.01 ? lqSrgbToLin(sP1.rgb) : lqSrgbToLin(float3(0.42, 0.82, 1.0));
        return float4(lerp(lqSrgbToLin(float3(0.025, 0.03, 0.045)), cA, saturate(f * 1.4)) + cB * pow(saturate(f), 2.5) * 0.8, 1.0);
    })",
    R"(float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv) {
        float2 p = (uv - 0.5) * 2.0; float r = length(p);
        float ring = 1.0 - smoothstep(0.08, 0.14, abs(r - 0.74));
        float arc = frac((atan2(p.y, p.x) + t * 5.0) / 6.2831853);
        float3 c = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(float3(0.37, 0.62, 1.0));
        return float4(c * 1.2, ring * max(smoothstep(0.15, 0.96, arc), 0.12));
    })",
    R"(float4 shade(float2 uv, float2 size, float2 localPx, float t, float2 mouseUv) {
        float2 asp = float2(size.x / max(size.y, 1.0), 1.0);
        float2 p = (uv - 0.5) * asp; float r = length(p); float lr = 0.32;
        float inside = 1.0 - smoothstep(lr - 0.01, lr + 0.008, r);
        float h = sqrt(max(0.0, 1.0 - (r * r) / (lr * lr)));
        float2 u = (p - p * (1.0 - h) * 0.45 * inside) / asp + 0.5;
        float g = smoothstep(0.92, 0.99, max(cos(u.x * 58.0), cos(u.y * 34.0)));
        float st = smoothstep(0.75, 0.98, sin((u.x * 2.2 - u.y * 1.4) * 9.0 + t * 0.5));
        float3 tint = sP0.a > 0.01 ? lqSrgbToLin(sP0.rgb) : lqSrgbToLin(float3(0.37, 0.62, 1.0));
        float3 col = lqSrgbToLin(float3(0.032, 0.038, 0.055)) + g * 0.14 + tint * st * 0.28;
        col += lqSrgbToLin(float3(0.84, 0.9, 1.0)) * (exp(-pow((r - lr) * 30.0, 2.0)) * 0.55);
        return float4(col, 1.0);
    })"
};

}

bool initD9Fx(D9State& st) {
    if (!st.dev) return false;
    ID3DBlob* vsb = nullptr; ID3DBlob* psb = nullptr; ID3DBlob* err = nullptr;
    if (SUCCEEDED(D3DCompile(kFxVS9, std::strlen(kFxVS9), nullptr, nullptr, nullptr, "main", "vs_3_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &vsb, &err)) && vsb) {
        st.dev->CreateVertexShader(static_cast<const DWORD*>(vsb->GetBufferPointer()), &st.fxVS);
        vsb->Release();
    }
    if (err) { err->Release(); err = nullptr; }
    if (SUCCEEDED(D3DCompile(kBlurPS9, std::strlen(kBlurPS9), nullptr, nullptr, nullptr, "main", "ps_3_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &psb, &err)) && psb) {
        st.dev->CreatePixelShader(static_cast<const DWORD*>(psb->GetBufferPointer()), &st.blurPS);
        psb->Release();
    }
    if (err) err->Release();
    D3DVERTEXELEMENT9 els[] = {
        { 0, 0, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
        { 0, 8, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
        D3DDECL_END()
    };
    st.dev->CreateVertexDeclaration(els, &st.fxDecl);
    st.dev->CreateVertexBuffer(6 * sizeof(D9FxVert), D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &st.fxVb, nullptr);
    return st.fxVS && st.fxDecl && st.fxVb;
}

void releaseD9Fx(D9State& st) {
    for (auto& s : st.shaders) if (s.ps) s.ps->Release();
    st.shaders.clear();
    for (auto& t : st.textures) if (t.tex) t.tex->Release();
    st.textures.clear();
    auto rel = [](auto*& p) { if (p) { p->Release(); p = nullptr; } };
    rel(st.blurSurf); rel(st.blurTex); rel(st.sceneSurf); rel(st.sceneTex);
    rel(st.blurPS); rel(st.fxVb); rel(st.fxDecl); rel(st.fxVS);
}

ShaderId createD9Shader(D9State& st, Str hlslPixelSrc, Str entry) {
    st.lastShaderError.clear();
    if (!st.dev || hlslPixelSrc.empty()) return kNoShader;
    std::string full = rcore::buildFxProgram(hlslPixelSrc, rcore::FxTarget::Hlsl3);
    std::string ep = entry.empty() || entry == "psMain" ? std::string("main") : std::string(entry);
    ID3DBlob* code = nullptr; ID3DBlob* err = nullptr;
    HRESULT hr = D3DCompile(full.data(), full.size(), nullptr, nullptr, nullptr, ep.c_str(), "ps_3_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &err);
    if (err) {
        st.lastShaderError.assign(static_cast<const char*>(err->GetBufferPointer()), err->GetBufferSize());
        err->Release();
    }
    if (FAILED(hr) || !code) { if (code) code->Release(); return kNoShader; }
    IDirect3DPixelShader9* ps = nullptr;
    hr = st.dev->CreatePixelShader(static_cast<const DWORD*>(code->GetBufferPointer()), &ps);
    code->Release();
    if (FAILED(hr) || !ps) return kNoShader;
    st.shaders.push_back({ ps });
    return static_cast<ShaderId>(st.shaders.size());
}

ShaderId createD9BuiltinShader(D9State& st, u32 kind) {
    if (kind >= 7u) return kNoShader;
    return createD9Shader(st, kFxBodies9[kind], "main");
}

void destroyD9Shader(D9State& st, ShaderId shader) {
    if (shader == kNoShader || shader > st.shaders.size()) return;
    if (st.shaders[shader - 1].ps) { st.shaders[shader - 1].ps->Release(); st.shaders[shader - 1].ps = nullptr; }
}

void runD9BackdropBlur(D9State& st) {
    if (!st.dev || !st.blurPS || !st.fxVS || !st.fxVb) return;
    u32 bw = std::max(1u, st.w / 2u), bh = std::max(1u, st.h / 2u);
    if (!st.sceneTex || !st.blurTex || st.blurW != bw || st.blurH != bh) {
        if (st.sceneSurf) { st.sceneSurf->Release(); st.sceneSurf = nullptr; }
        if (st.sceneTex) { st.sceneTex->Release(); st.sceneTex = nullptr; }
        if (st.blurSurf) { st.blurSurf->Release(); st.blurSurf = nullptr; }
        if (st.blurTex) { st.blurTex->Release(); st.blurTex = nullptr; }
        st.blurW = bw; st.blurH = bh;
        st.dev->CreateTexture(st.w, st.h, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &st.sceneTex, nullptr);
        if (st.sceneTex) st.sceneTex->GetSurfaceLevel(0, &st.sceneSurf);
        st.dev->CreateTexture(bw, bh, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &st.blurTex, nullptr);
        if (st.blurTex) st.blurTex->GetSurfaceLevel(0, &st.blurSurf);
    }
    if (!st.sceneSurf || !st.blurSurf) return;
    IDirect3DSurface9* bb = nullptr;
    if (FAILED(st.dev->GetRenderTarget(0, &bb)) || !bb) return;
    st.dev->StretchRect(bb, nullptr, st.sceneSurf, nullptr, D3DTEXF_LINEAR);
    st.dev->SetRenderTarget(0, st.blurSurf);
    st.dev->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    st.dev->SetVertexDeclaration(st.fxDecl);
    st.dev->SetVertexShader(st.fxVS);
    st.dev->SetPixelShader(st.blurPS);
    f32 fc[4] = { static_cast<f32>(bw), static_cast<f32>(bh), 1.0f, 0.0f };
    f32 bc[4] = { 1.0f / static_cast<f32>(st.w), 1.0f / static_cast<f32>(st.h), 2.5f, 0.0f };
    st.dev->SetVertexShaderConstantF(0, fc, 1);
    st.dev->SetPixelShaderConstantF(0, bc, 1);
    st.dev->SetTexture(0, st.sceneTex);
    D9FxVert verts[6] = { {0,0,0,0},{static_cast<f32>(bw),0,1,0},{static_cast<f32>(bw),static_cast<f32>(bh),1,1},{0,0,0,0},{static_cast<f32>(bw),static_cast<f32>(bh),1,1},{0,static_cast<f32>(bh),0,1} };
    void* ptr = nullptr;
    if (SUCCEEDED(st.fxVb->Lock(0, sizeof(verts), &ptr, D3DLOCK_DISCARD)) && ptr) {
        std::memcpy(ptr, verts, sizeof(verts));
        st.fxVb->Unlock();
        st.dev->SetStreamSource(0, st.fxVb, 0, sizeof(D9FxVert));
        st.dev->DrawPrimitive(D3DPT_TRIANGLELIST, 0, 2);
    }
    st.dev->SetRenderTarget(0, bb);
    bb->Release();
    st.dev->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    st.blurValid = true;
}

void drawD9Shader(D9State& st, const DrawList& list, const ShaderCall& call) {
    if (!st.dev || !st.fxVS || !st.fxVb || call.shader == kNoShader || call.shader > st.shaders.size()) return;
    IDirect3DPixelShader9* ps = st.shaders[call.shader - 1].ps;
    if (!ps) return;
    st.dev->SetVertexDeclaration(st.fxDecl);
    st.dev->SetVertexShader(st.fxVS);
    st.dev->SetPixelShader(ps);
    f32 c0[4] = { list.width, list.height, list.dpiScale, list.time };
    f32 c1[4] = { list.mouse.x, list.mouse.y, 0.0f, 0.0f };
    f32 c2[4] = { call.rect.x, call.rect.y, call.rect.w, call.rect.h };
    f32 c3[4] = { call.clip.x, call.clip.y, call.clip.w, call.clip.h };
    f32 c4[4] = { call.clipRad.x, call.clipRad.y, call.clipRad.z, call.clipRad.w };
    f32 c5[4] = { call.radius.x, call.radius.y, call.radius.z, call.radius.w };
    f32 c6[4] = { call.opacity, call.emissive, 0.0f, 0.0f };
    st.dev->SetVertexShaderConstantF(0, c0, 1);
    st.dev->SetPixelShaderConstantF(0, c0, 1);
    st.dev->SetPixelShaderConstantF(1, c1, 1);
    st.dev->SetPixelShaderConstantF(2, c2, 1);
    st.dev->SetPixelShaderConstantF(3, c3, 1);
    st.dev->SetPixelShaderConstantF(4, c4, 1);
    st.dev->SetPixelShaderConstantF(5, c5, 1);
    st.dev->SetPixelShaderConstantF(6, c6, 1);
    st.dev->SetPixelShaderConstantF(7, &call.params.p0.x, 1);
    st.dev->SetPixelShaderConstantF(8, &call.params.p1.x, 1);
    st.dev->SetPixelShaderConstantF(9, &call.params.p2.x, 1);
    st.dev->SetPixelShaderConstantF(10, &call.params.p3.x, 1);
    if (st.blurValid && st.sceneTex) st.dev->SetTexture(0, st.sceneTex);
    if (st.blurValid && st.blurTex) st.dev->SetTexture(1, st.blurTex);
    if (call.texId != kNoTexture && call.texId <= st.textures.size() && st.textures[call.texId - 1].tex) st.dev->SetTexture(2, st.textures[call.texId - 1].tex);

    f32 x0 = call.rect.x, y0 = call.rect.y, x1 = call.rect.right(), y1 = call.rect.bottom();
    D9FxVert verts[6] = { {x0,y0,0,0},{x1,y0,1,0},{x1,y1,1,1},{x0,y0,0,0},{x1,y1,1,1},{x0,y1,0,1} };
    void* ptr = nullptr;
    if (SUCCEEDED(st.fxVb->Lock(0, sizeof(verts), &ptr, D3DLOCK_DISCARD)) && ptr) {
        std::memcpy(ptr, verts, sizeof(verts));
        st.fxVb->Unlock();
        st.dev->SetStreamSource(0, st.fxVb, 0, sizeof(D9FxVert));
        st.dev->DrawPrimitive(D3DPT_TRIANGLELIST, 0, 2);
    }
}

TextureId createD9TextureRgba(D9State& st, u32 width, u32 height, const u8* rgba) {
    if (!st.dev || !rgba || width == 0 || height == 0) return kNoTexture;
    IDirect3DTexture9* tex = nullptr;
    if (FAILED(st.dev->CreateTexture(width, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &tex, nullptr)) || !tex) return kNoTexture;
    D3DLOCKED_RECT lr{};
    if (SUCCEEDED(tex->LockRect(0, &lr, nullptr, 0))) {
        for (u32 y = 0; y < height; ++y) {
            const u8* src = rgba + static_cast<size_t>(y) * width * 4u;
            u8* dst = static_cast<u8*>(lr.pBits) + static_cast<size_t>(y) * lr.Pitch;
            for (u32 x = 0; x < width; ++x) {
                dst[x * 4u + 0u] = src[x * 4u + 2u];
                dst[x * 4u + 1u] = src[x * 4u + 1u];
                dst[x * 4u + 2u] = src[x * 4u + 0u];
                dst[x * 4u + 3u] = src[x * 4u + 3u];
            }
        }
        tex->UnlockRect(0);
    }
    st.textures.push_back({ tex, width, height });
    return static_cast<TextureId>(st.textures.size());
}

void destroyD9Texture(D9State& st, TextureId tex) {
    if (tex == kNoTexture || tex > st.textures.size()) return;
    if (st.textures[tex - 1].tex) { st.textures[tex - 1].tex->Release(); st.textures[tex - 1].tex = nullptr; }
    st.textures[tex - 1].w = st.textures[tex - 1].h = 0;
}

}

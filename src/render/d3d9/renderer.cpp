#include "render/core/plan.h"
#include "render/d3d9/internal.h"
#include "render/d3d9/shaders.h"
#include "render/png.h"
#include "render/registry.h"
#include <d3dcompiler.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace laque {

namespace {

using d3d9api::D9State;

struct D3D9Vert {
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

void unpackColor(u32 p, f32& r, f32& g, f32& b, f32& a) {
    r = static_cast<f32>(p & 255u) / 255.0f;
    g = static_cast<f32>((p >> 8) & 255u) / 255.0f;
    b = static_cast<f32>((p >> 16) & 255u) / 255.0f;
    a = static_cast<f32>((p >> 24) & 255u) / 255.0f;
}

class D3D9Renderer final : public Renderer {
public:
    bool init(void* nativeWindow, u32 width, u32 height, bool transparent) override {
        (void)transparent;
        m_st.hwnd = static_cast<HWND>(nativeWindow);
        m_st.w = width > 1 ? width : 1;
        m_st.h = height > 1 ? height : 1;

        m_st.d3d = Direct3DCreate9(D3D_SDK_VERSION);
        if (!m_st.d3d) return false;

        D3DPRESENT_PARAMETERS pp{};
        pp.Windowed = TRUE;
        pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
        pp.BackBufferFormat = D3DFMT_A8R8G8B8;
        pp.BackBufferWidth = m_st.w;
        pp.BackBufferHeight = m_st.h;
        pp.hDeviceWindow = m_st.hwnd;
        pp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
        m_st.pp = pp;

        HRESULT hr = m_st.d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, m_st.hwnd,
            D3DCREATE_HARDWARE_VERTEXPROCESSING, &m_st.pp, &m_st.dev);
        if (FAILED(hr)) {
            hr = m_st.d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, m_st.hwnd,
                D3DCREATE_SOFTWARE_VERTEXPROCESSING, &m_st.pp, &m_st.dev);
        }
        if (FAILED(hr) || !m_st.dev) return false;
        return createPipelines() && d3d9api::initD9Fx(m_st);
    }

    void shutdown() override {
        d3d9api::releaseD9Fx(m_st);
        if (m_vb) { m_vb->Release(); m_vb = nullptr; }
        if (m_atlas) { m_atlas->Release(); m_atlas = nullptr; }
        if (m_decl) { m_decl->Release(); m_decl = nullptr; }
        if (m_ps) { m_ps->Release(); m_ps = nullptr; }
        if (m_vs) { m_vs->Release(); m_vs = nullptr; }
        if (m_st.dev) { m_st.dev->Release(); m_st.dev = nullptr; }
        if (m_st.d3d) { m_st.d3d->Release(); m_st.d3d = nullptr; }
    }

    void resize(u32 width, u32 height) override {
        if (!m_st.dev || width == 0 || height == 0 || (width == m_st.w && height == m_st.h)) return;
        m_st.w = width; m_st.h = height;
        m_st.pp.BackBufferWidth = m_st.w; m_st.pp.BackBufferHeight = m_st.h;
        if (m_st.sceneSurf) { m_st.sceneSurf->Release(); m_st.sceneSurf = nullptr; }
        if (m_st.sceneTex) { m_st.sceneTex->Release(); m_st.sceneTex = nullptr; }
        if (m_st.blurSurf) { m_st.blurSurf->Release(); m_st.blurSurf = nullptr; }
        if (m_st.blurTex) { m_st.blurTex->Release(); m_st.blurTex = nullptr; }
        if (m_vb) { m_vb->Release(); m_vb = nullptr; m_vbCap = 0; }
        if (m_st.fxVb) { m_st.fxVb->Release(); m_st.fxVb = nullptr; }
        m_st.dev->Reset(&m_st.pp);
        m_st.dev->CreateVertexBuffer(6 * sizeof(d3d9api::D9FxVert), D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &m_st.fxVb, nullptr);
    }

    void render(const DrawList& list) override {
        if (!m_st.dev) return;
        uploadAtlas(list);
        m_st.blurValid = false;

        D3DCOLOR clear = D3DCOLOR_ARGB(255,
            static_cast<u8>(clampf(list.clearColor.r, 0.0f, 1.0f) * 255.0f),
            static_cast<u8>(clampf(list.clearColor.g, 0.0f, 1.0f) * 255.0f),
            static_cast<u8>(clampf(list.clearColor.b, 0.0f, 1.0f) * 255.0f));
        m_st.dev->Clear(0, nullptr, D3DCLEAR_TARGET, clear, 1.0f, 0);
        if (FAILED(m_st.dev->BeginScene())) return;

        auto bindMain = [&]() {
            m_st.dev->SetRenderState(D3DRS_ZENABLE, FALSE);
            m_st.dev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
            m_st.dev->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            m_st.dev->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
            m_st.dev->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            m_st.dev->SetRenderState(D3DRS_SRGBWRITEENABLE, TRUE);
            m_st.dev->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            m_st.dev->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            m_st.dev->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            m_st.dev->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            m_st.dev->SetVertexDeclaration(m_decl);
            m_st.dev->SetVertexShader(m_vs);
            m_st.dev->SetPixelShader(m_ps);
            f32 view[4] = { list.width, list.height, list.dpiScale, 0.0f };
            m_st.dev->SetVertexShaderConstantF(0, view, 1);
            m_st.dev->SetPixelShaderConstantF(0, view, 1);
            if (m_atlas) m_st.dev->SetTexture(0, m_atlas);
        };

        m_verts.clear();
        struct Range { CmdKind kind; u32 start; u32 count; u32 offset; };
        std::vector<Range> ranges;
        rcore::LayerOpTable ops;
        rcore::resolveLayerOpacities(list, ops);
        for (u32 i = 0; i < list.cmdCount; ++i) {
            const DrawCmd& cmd = list.cmds[i];
            u32 s = static_cast<u32>(m_verts.size());
            if (cmd.kind == CmdKind::Quads) {
                for (u32 k = 0; k < cmd.count; ++k) {
                    u32 idx = cmd.offset + k;
                    QuadInst q = list.quads[idx];
                    q.opacity *= ops.quadOp[idx];
                    pushQuad(q);
                }
                ranges.push_back({ CmdKind::Quads, s, static_cast<u32>(m_verts.size()) - s, cmd.offset });
            } else if (cmd.kind == CmdKind::Glyphs) {
                for (u32 k = 0; k < cmd.count; ++k) {
                    u32 idx = cmd.offset + k;
                    GlyphInst g = list.glyphs[idx];
                    g.color = rcore::scalePackedAlpha(g.color, ops.glyphOp[idx]);
                    pushGlyph(g);
                }
                ranges.push_back({ CmdKind::Glyphs, s, static_cast<u32>(m_verts.size()) - s, cmd.offset });
            } else if (cmd.kind == CmdKind::Tris) {
                for (u32 k = 0; k < cmd.count; ++k) {
                    u32 idx = cmd.offset + k;
                    TriVert tv = list.tris[idx];
                    tv.color = rcore::scalePackedAlpha(tv.color, ops.triOp[idx]);
                    pushTri(tv);
                }
                ranges.push_back({ CmdKind::Tris, s, static_cast<u32>(m_verts.size()) - s, cmd.offset });
            } else if (cmd.kind == CmdKind::Blur) {
                ranges.push_back({ CmdKind::Blur, 0, 0, 0 });
            } else if (cmd.kind == CmdKind::Shader) {
                ranges.push_back({ CmdKind::Shader, 0, 0, cmd.offset });
            }
        }

        if (!m_verts.empty()) {
            u32 need = static_cast<u32>(m_verts.size());
            if (need > m_vbCap || !m_vb) {
                if (m_vb) m_vb->Release();
                m_vbCap = std::max(need * 2u, 4096u);
                m_st.dev->CreateVertexBuffer(m_vbCap * sizeof(D3D9Vert), D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &m_vb, nullptr);
            }
            if (m_vb) {
                void* ptr = nullptr;
                if (SUCCEEDED(m_vb->Lock(0, need * sizeof(D3D9Vert), &ptr, D3DLOCK_DISCARD))) {
                    std::memcpy(ptr, m_verts.data(), need * sizeof(D3D9Vert));
                    m_vb->Unlock();
                }
            }
        }

        bindMain();
        for (const auto& rg : ranges) {
            if (rg.kind == CmdKind::Blur) {
                d3d9api::runD9BackdropBlur(m_st);
                bindMain();
            } else if (rg.kind == CmdKind::Shader && rg.offset < list.shaderCallCount) {
                d3d9api::drawD9Shader(m_st, list, list.shaderCalls[rg.offset]);
                bindMain();
            } else if (rg.count >= 3 && m_vb) {
                m_st.dev->SetStreamSource(0, m_vb, 0, sizeof(D3D9Vert));
                m_st.dev->DrawPrimitive(D3DPT_TRIANGLELIST, rg.start, rg.count / 3u);
            }
        }
        m_st.dev->EndScene();
    }

    void present(bool) override {
        if (m_st.dev) m_st.dev->Present(nullptr, nullptr, nullptr, nullptr);
    }

    bool saveSnapshot(Str path) override {
        if (!m_st.dev) return false;
        IDirect3DSurface9* bb = nullptr; IDirect3DSurface9* sys = nullptr;
        if (FAILED(m_st.dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) || !bb) return false;
        if (FAILED(m_st.dev->CreateOffscreenPlainSurface(m_st.w, m_st.h, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &sys, nullptr)) || !sys) {
            bb->Release(); return false;
        }
        bool ok = false;
        if (SUCCEEDED(m_st.dev->GetRenderTargetData(bb, sys))) {
            D3DLOCKED_RECT lr{};
            if (SUCCEEDED(sys->LockRect(&lr, nullptr, D3DLOCK_READONLY))) {
                ok = writePngBgra(path, m_st.w, m_st.h, static_cast<const u8*>(lr.pBits), static_cast<u32>(lr.Pitch));
                sys->UnlockRect();
            }
        }
        sys->Release(); bb->Release();
        return ok;
    }

    TextureId createTextureRgba(u32 width, u32 height, const u8* rgba) override { return d3d9api::createD9TextureRgba(m_st, width, height, rgba); }
    TextureId loadTexture(Str path) override {
        u32 w = 0, h = 0; std::vector<u8> rgba;
        return loadImageRgba(path, w, h, rgba) ? createTextureRgba(w, h, rgba.data()) : kNoTexture;
    }
    TextureId loadTextureFromMemory(Span<const u8> data) override {
        u32 w = 0, h = 0; std::vector<u8> rgba;
        return loadImageRgbaFromMemory(data, w, h, rgba) ? createTextureRgba(w, h, rgba.data()) : kNoTexture;
    }
    Vec2 textureSize(TextureId tex) const override {
        if (tex == kNoTexture || tex > m_st.textures.size()) return {};
        return { static_cast<f32>(m_st.textures[tex - 1].w), static_cast<f32>(m_st.textures[tex - 1].h) };
    }
    void destroyTexture(TextureId tex) override { d3d9api::destroyD9Texture(m_st, tex); }
    ShaderId createShader(Str hlslPixelSrc, Str entry) override { return d3d9api::createD9Shader(m_st, hlslPixelSrc, entry); }
    ShaderId createShaderGlsl(Str glslFragSrc) override { return d3d9api::createD9Shader(m_st, glslFragSrc, "main"); }
    ShaderId createShaderBuiltin(u32 builtinId) override { return d3d9api::createD9BuiltinShader(m_st, builtinId); }
    void destroyShader(ShaderId shader) override { d3d9api::destroyD9Shader(m_st, shader); }
    Str lastShaderError() const override { return m_st.lastShaderError; }

private:
    bool createPipelines() {
        ID3DBlob* vsb = nullptr; ID3DBlob* psb = nullptr; ID3DBlob* err = nullptr;
        HRESULT h1 = D3DCompile(d3d9api::kQuadVS, std::strlen(d3d9api::kQuadVS), nullptr, nullptr, nullptr, "main", "vs_3_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &vsb, &err);
        if (err) { err->Release(); err = nullptr; }
        HRESULT h2 = D3DCompile(d3d9api::kQuadPS, std::strlen(d3d9api::kQuadPS), nullptr, nullptr, nullptr, "main", "ps_3_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &psb, &err);
        if (err) err->Release();
        if (FAILED(h1) || FAILED(h2) || !vsb || !psb) { if (vsb) vsb->Release(); if (psb) psb->Release(); return false; }
        m_st.dev->CreateVertexShader(static_cast<const DWORD*>(vsb->GetBufferPointer()), &m_vs);
        m_st.dev->CreatePixelShader(static_cast<const DWORD*>(psb->GetBufferPointer()), &m_ps);
        vsb->Release(); psb->Release();
        D3DVERTEXELEMENT9 els[] = {
            { 0, offsetof(D3D9Vert, x), D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
            { 0, offsetof(D3D9Vert, r0), D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
            { 0, offsetof(D3D9Vert, r1), D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 1 },
            { 0, offsetof(D3D9Vert, br), D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 6 },
            { 0, offsetof(D3D9Vert, rx), D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
            { 0, offsetof(D3D9Vert, radTL), D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1 },
            { 0, offsetof(D3D9Vert, bdrT), D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 2 },
            { 0, offsetof(D3D9Vert, cx), D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 3 },
            { 0, offsetof(D3D9Vert, crTL), D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 4 },
            { 0, offsetof(D3D9Vert, mode), D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 5 },
            D3DDECL_END()
        };
        m_st.dev->CreateVertexDeclaration(els, &m_decl);
        return m_vs && m_ps && m_decl;
    }

    void uploadAtlas(const DrawList& list) {
        if (!list.atlasData || list.atlasW == 0 || list.atlasH == 0) return;
        if (!m_atlas || m_atlasW != list.atlasW || m_atlasH != list.atlasH) {
            if (m_atlas) { m_atlas->Release(); m_atlas = nullptr; }
            m_atlasW = list.atlasW; m_atlasH = list.atlasH;
            m_st.dev->CreateTexture(m_atlasW, m_atlasH, 1, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &m_atlas, nullptr);
        }
        if (m_atlas && (list.atlasDirty || list.atlasReset || m_atlasFirst)) {
            D3DLOCKED_RECT lr{};
            if (SUCCEEDED(m_atlas->LockRect(0, &lr, nullptr, D3DLOCK_DISCARD))) {
                for (u32 y = 0; y < m_atlasH; ++y) {
                    const u8* src = list.atlasData + static_cast<size_t>(y) * m_atlasW;
                    u8* dst = static_cast<u8*>(lr.pBits) + static_cast<size_t>(y) * lr.Pitch;
                    for (u32 x = 0; x < m_atlasW; ++x) {
                        u8 a = src[x];
                        dst[x * 4u + 0u] = a; dst[x * 4u + 1u] = a; dst[x * 4u + 2u] = a; dst[x * 4u + 3u] = a;
                    }
                }
                m_atlas->UnlockRect(0);
                m_atlasFirst = false;
            }
        }
    }

    void pushQuad(const QuadInst& q) {
        f32 pad = q.kind == QuadShadow ? (q.shdBlur * 1.4f + std::fabs(q.shdSpread) + 4.0f) : 1.5f;
        f32 x0 = q.x - pad, y0 = q.y - pad, x1 = q.x + q.w + pad, y1 = q.y + q.h + pad;
        f32 r0, g0, b0, a0, r1, g1, b1, a1, br, bg, bb, ba;
        unpackColor(q.kind == QuadShadow || q.kind == QuadInsetShadow ? q.shadowColor : q.bg0, r0, g0, b0, a0);
        unpackColor(q.bg1, r1, g1, b1, a1);
        unpackColor(q.borderColor, br, bg, bb, ba);
        f32 mode = q.kind == QuadShadow ? 1.0f : (q.kind == QuadInsetShadow ? 4.0f : 0.0f);
        if (q.kind == QuadBackdrop && a0 < 0.55f) a0 = 0.72f;
        f32 pts[6][2] = { {x0,y0},{x1,y0},{x1,y1},{x0,y0},{x1,y1},{x0,y1} };
        for (int i = 0; i < 6; ++i) {
            m_verts.push_back({ pts[i][0], pts[i][1], r0, g0, b0, a0, r1, g1, b1, a1, br, bg, bb, ba,
                q.x, q.y, q.w, q.h, q.radTL, q.radTR, q.radBR, q.radBL,
                q.bdrT, q.bdrR, q.bdrB, q.bdrL, q.clipX, q.clipY, q.clipW, q.clipH,
                q.clipRadTL, q.clipRadTR, q.clipRadBR, q.clipRadBL, mode, q.opacity, q.shdBlur, q.gradMode });
        }
    }

    void pushGlyph(const GlyphInst& g) {
        f32 r, gg, b, a; unpackColor(g.color, r, gg, b, a);
        f32 uvs[6][2] = { {0,0},{1,0},{1,1},{0,0},{1,1},{0,1} };
        for (int i = 0; i < 6; ++i) {
            m_verts.push_back({ g.x + uvs[i][0] * g.w, g.y + uvs[i][1] * g.h, r, gg, b, a, 0,0,0,0, 0,0,0,0,
                0,0,0,0, lerpf(g.u0, g.u1, uvs[i][0]), lerpf(g.v0, g.v1, uvs[i][1]), 0,0,
                0,0,0,0, g.clipX, g.clipY, g.clipW, g.clipH, g.clipRadTL, g.clipRadTR, g.clipRadBR, g.clipRadBL, 2.0f, 1.0f, g.gammaBoost, 0.0f });
        }
    }

    void pushTri(const TriVert& t) {
        f32 r, g, b, a; unpackColor(t.color, r, g, b, a);
        m_verts.push_back({ t.x, t.y, r, g, b, a, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0,
            t.clipX, t.clipY, t.clipW, t.clipH, t.clipRadTL, t.clipRadTR, t.clipRadBR, t.clipRadBL, 3.0f, 1.0f, 0.0f, 0.0f });
    }

    D9State m_st{};
    IDirect3DVertexShader9* m_vs = nullptr;
    IDirect3DPixelShader9* m_ps = nullptr;
    IDirect3DVertexDeclaration9* m_decl = nullptr;
    IDirect3DVertexBuffer9* m_vb = nullptr;
    u32 m_vbCap = 0;
    IDirect3DTexture9* m_atlas = nullptr;
    u32 m_atlasW = 0, m_atlasH = 0;
    bool m_atlasFirst = true;
    std::vector<D3D9Vert> m_verts;
};

}

Renderer* createD3D9Renderer() { return new D3D9Renderer(); }

}

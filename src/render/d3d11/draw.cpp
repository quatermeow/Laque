#include "render/core/plan.h"
#include "render/d3d11/internal.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace laque {

namespace {

void ensureStructured(D3D11State& st, ID3D11Buffer*& buf, ID3D11ShaderResourceView*& srv, u32& cap, u32 need, u32 stride) {
    if (need <= cap && buf && srv) return;
    if (srv) { srv->Release(); srv = nullptr; }
    if (buf) { buf->Release(); buf = nullptr; }
    cap = std::max(need * 2u, 256u);

    D3D11_BUFFER_DESC bd{};
    bd.ByteWidth = cap * stride;
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    bd.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    bd.StructureByteStride = stride;
    if (FAILED(st.device->CreateBuffer(&bd, nullptr, &buf))) return;

    D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
    sd.Format = DXGI_FORMAT_UNKNOWN;
    sd.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
    sd.Buffer.NumElements = cap;
    st.device->CreateShaderResourceView(buf, &sd, &srv);
}

void ensureVertices(D3D11State& st, ID3D11Buffer*& buf, u32& cap, u32 need, u32 stride) {
    if (need <= cap && buf) return;
    if (buf) { buf->Release(); buf = nullptr; }
    cap = std::max(need * 2u, 1024u);

    D3D11_BUFFER_DESC bd{};
    bd.ByteWidth = cap * stride;
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    st.device->CreateBuffer(&bd, nullptr, &buf);
}

void uploadAtlas(D3D11State& st, const DrawList& list) {
    if (!list.atlasData || list.atlasW == 0 || list.atlasH == 0) return;
    if (!st.atlasTex || st.atlasW != list.atlasW || st.atlasH != list.atlasH) {
        if (st.atlasSrv) { st.atlasSrv->Release(); st.atlasSrv = nullptr; }
        if (st.atlasTex) { st.atlasTex->Release(); st.atlasTex = nullptr; }
        st.atlasW = list.atlasW;
        st.atlasH = list.atlasH;
        D3D11_TEXTURE2D_DESC td{};
        td.Width = st.atlasW;
        td.Height = st.atlasH;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        st.device->CreateTexture2D(&td, nullptr, &st.atlasTex);
        D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.Format = DXGI_FORMAT_R8_UNORM;
        sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        sd.Texture2D.MipLevels = 1;
        st.device->CreateShaderResourceView(st.atlasTex, &sd, &st.atlasSrv);
        st.ctx->UpdateSubresource(st.atlasTex, 0, nullptr, list.atlasData, st.atlasW, 0);
        return;
    }
    if (list.atlasDirty) {
        st.ctx->UpdateSubresource(st.atlasTex, 0, nullptr, list.atlasData, st.atlasW, 0);
    }
}

f32 srgbToLinScalar(f32 c) {
    c = clampf(c, 0.0f, 1.0f);
    return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
}

void blurLevelsForRadius(f32 radius, u32& lo, u32& hi) {
    rcore::BlurPlan p = rcore::computeBlurPlan(radius);
    lo = p.lo;
    hi = p.hi;
}

}

void bindD3D11MainTargets(D3D11State& st) {
    D3D11_VIEWPORT vp{ 0.0f, 0.0f, static_cast<f32>(st.width), static_cast<f32>(st.height), 0.0f, 1.0f };
    st.ctx->RSSetViewports(1, &vp);
    if (st.bloomActive && st.emissiveRtv) {
        ID3D11RenderTargetView* rtvs[2] = { st.rtv, st.emissiveRtv };
        st.ctx->OMSetRenderTargets(2, rtvs, nullptr);
    } else {
        st.ctx->OMSetRenderTargets(1, &st.rtv, nullptr);
    }
    f32 bf[4] = { 0, 0, 0, 0 };
    st.ctx->OMSetBlendState(st.blendPremul, bf, 0xFFFFFFFFu);
}

void renderD3D11Frame(D3D11State& st, const DrawList& list) {
    if (!st.ctx || !st.rtv) return;

    uploadAtlas(st, list);

    st.bloomActive = list.bloom.enabled && list.bloom.intensity > 0.001f && ensureD3D11BloomTargets(st);
    st.blurValid = false;
    st.layerDepth = 0;

    if (list.quadCount > 0) {
        ensureStructured(st, st.quadBuf, st.quadSrv, st.quadCap, list.quadCount, sizeof(QuadInst));
        D3D11_MAPPED_SUBRESOURCE m{};
        if (st.quadBuf && SUCCEEDED(st.ctx->Map(st.quadBuf, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            std::memcpy(m.pData, list.quads, sizeof(QuadInst) * list.quadCount);
            st.ctx->Unmap(st.quadBuf, 0);
        }
    }
    if (list.glyphCount > 0) {
        ensureStructured(st, st.glyphBuf, st.glyphSrv, st.glyphCap, list.glyphCount, sizeof(GlyphInst));
        D3D11_MAPPED_SUBRESOURCE m{};
        if (st.glyphBuf && SUCCEEDED(st.ctx->Map(st.glyphBuf, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            std::memcpy(m.pData, list.glyphs, sizeof(GlyphInst) * list.glyphCount);
            st.ctx->Unmap(st.glyphBuf, 0);
        }
    }
    if (list.triCount > 0) {
        ensureVertices(st, st.triBuf, st.triCap, list.triCount, sizeof(TriVert));
        D3D11_MAPPED_SUBRESOURCE m{};
        if (st.triBuf && SUCCEEDED(st.ctx->Map(st.triBuf, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            std::memcpy(m.pData, list.tris, sizeof(TriVert) * list.triCount);
            st.ctx->Unmap(st.triBuf, 0);
        }
    }

    D3D11_MAPPED_SUBRESOURCE cm{};
    if (SUCCEEDED(st.ctx->Map(st.frameCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &cm))) {
        FrameConstants fc{ list.width, list.height, list.dpiScale, list.time, list.mouse.x, list.mouse.y, 0.0f, 0.0f };
        *static_cast<FrameConstants*>(cm.pData) = fc;
        st.ctx->Unmap(st.frameCB, 0);
    }

    f32 clearCol[4] = {
        st.transparent ? 0.0f : srgbToLinScalar(list.clearColor.r),
        st.transparent ? 0.0f : srgbToLinScalar(list.clearColor.g),
        st.transparent ? 0.0f : srgbToLinScalar(list.clearColor.b),
        st.transparent ? 0.0f : 1.0f,
    };
    if (!st.externalMode) {
        st.ctx->ClearRenderTargetView(st.rtv, clearCol);
    }
    if (st.bloomActive) clearD3D11Emissive(st);

    st.ctx->RSSetState(st.raster);
    st.ctx->OMSetDepthStencilState(st.depthOff, 0);
    bindD3D11MainTargets(st);

    auto bindCommon = [&]() {
        st.ctx->VSSetConstantBuffers(0, 1, &st.frameCB);
        st.ctx->PSSetConstantBuffers(0, 1, &st.frameCB);
        st.ctx->VSSetConstantBuffers(1, 1, &st.drawCB);
        st.ctx->PSSetSamplers(0, 1, &st.linearClamp);
    };
    bindCommon();

    auto setBaseInst = [&](u32 base) {
        D3D11_MAPPED_SUBRESOURCE dm{};
        if (st.drawCB && SUCCEEDED(st.ctx->Map(st.drawCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &dm))) {
            DrawConstants dc{ base, 0, 0, 0 };
            *static_cast<DrawConstants*>(dm.pData) = dc;
            st.ctx->Unmap(st.drawCB, 0);
        }
    };

    ID3D11ShaderResourceView* nullSrvs[3] = { nullptr, nullptr, nullptr };

    for (u32 i = 0; i < list.cmdCount; ++i) {
        const DrawCmd& cmd = list.cmds[i];
        if (cmd.kind == CmdKind::PushLayer) {
            pushD3D11Layer(st, cmd.layerOpacity, cmd.blendMode);
            bindCommon();
            continue;
        }
        if (cmd.kind == CmdKind::PopLayer) {
            popD3D11Layer(st);
            bindCommon();
            continue;
        }
        if (cmd.kind == CmdKind::Blur) {
            runD3D11BackdropBlur(st, cmd.blurRadius);
            bindCommon();
            continue;
        }
        if (cmd.kind == CmdKind::Shader) {
            if (cmd.offset < list.shaderCallCount) {
                drawD3D11CustomShader(st, list.shaderCalls[cmd.offset]);
                bindCommon();
            }
            continue;
        }
        if (cmd.kind == CmdKind::Quads && st.quadSrv) {
            st.ctx->IASetInputLayout(nullptr);
            st.ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            st.ctx->VSSetShader(st.quadVS, nullptr, 0);
            st.ctx->PSSetShader(st.quadPS, nullptr, 0);
            st.ctx->VSSetShaderResources(0, 1, &st.quadSrv);
            st.ctx->PSSetShaderResources(0, 1, &st.quadSrv);

            u32 cur = cmd.offset;
            u32 end = cmd.offset + cmd.count;
            while (cur < end) {
                const QuadInst& q0 = list.quads[cur];
                u32 lo = 0, hi = 0;
                TextureId tex = kNoTexture;
                if (q0.kind == QuadBackdrop) blurLevelsForRadius(q0.shdBlur, lo, hi);
                else if (q0.kind == QuadImage) tex = q0.texId;

                u32 runEnd = cur + 1;
                while (runEnd < end) {
                    const QuadInst& qn = list.quads[runEnd];
                    if (q0.kind == QuadBackdrop) {
                        u32 nlo = 0, nhi = 0;
                        if (qn.kind != QuadBackdrop) break;
                        blurLevelsForRadius(qn.shdBlur, nlo, nhi);
                        if (nlo != lo || nhi != hi) break;
                    } else if (q0.kind == QuadImage) {
                        if (qn.kind != QuadImage || qn.texId != tex) break;
                    } else {
                        if (qn.kind == QuadBackdrop || qn.kind == QuadImage) break;
                    }
                    ++runEnd;
                }

                ID3D11ShaderResourceView* srvs[3] = {
                    st.blurValid ? st.blurOutSrv[lo] : nullptr,
                    st.blurValid ? st.blurOutSrv[hi] : nullptr,
                    tex != kNoTexture ? getD3D11TextureSrv(st, tex) : nullptr,
                };
                setBaseInst(cur);
                st.ctx->PSSetShaderResources(1, 3, srvs);
                st.ctx->DrawInstanced(6, runEnd - cur, 0, 0);
                cur = runEnd;
            }
            st.ctx->PSSetShaderResources(1, 3, nullSrvs);
        } else if (cmd.kind == CmdKind::Glyphs && st.glyphSrv && st.atlasSrv) {
            setBaseInst(cmd.offset);
            st.ctx->IASetInputLayout(nullptr);
            st.ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            st.ctx->VSSetShader(st.glyphVS, nullptr, 0);
            st.ctx->PSSetShader(st.glyphPS, nullptr, 0);
            st.ctx->VSSetShaderResources(0, 1, &st.glyphSrv);
            st.ctx->PSSetShaderResources(0, 1, &st.glyphSrv);
            st.ctx->PSSetShaderResources(1, 1, &st.atlasSrv);
            st.ctx->DrawInstanced(6, cmd.count, 0, 0);
            st.ctx->PSSetShaderResources(1, 1, nullSrvs);
        } else if (cmd.kind == CmdKind::Tris && st.triBuf) {
            UINT stride = sizeof(TriVert);
            UINT offset = 0;
            st.ctx->IASetInputLayout(st.triLayout);
            st.ctx->IASetVertexBuffers(0, 1, &st.triBuf, &stride, &offset);
            st.ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            st.ctx->VSSetShader(st.triVS, nullptr, 0);
            st.ctx->PSSetShader(st.triPS, nullptr, 0);
            st.ctx->Draw(cmd.count, cmd.offset);
        }
    }

    while (st.layerDepth > 0) popD3D11Layer(st);
    if (st.bloomActive) {
        runD3D11Bloom(st, list.bloom);
    }
}

}

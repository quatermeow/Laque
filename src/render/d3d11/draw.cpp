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

void uploadAtlas(D3D11State& res, const DrawList& list) {
    if (!list.atlasData || list.atlasW == 0 || list.atlasH == 0) return;
    if (!res.atlasTex || res.atlasW != list.atlasW || res.atlasH != list.atlasH) {
        if (res.atlasSrv) { res.atlasSrv->Release(); res.atlasSrv = nullptr; }
        if (res.atlasTex) { res.atlasTex->Release(); res.atlasTex = nullptr; }
        res.atlasW = list.atlasW;
        res.atlasH = list.atlasH;
        D3D11_TEXTURE2D_DESC td{};
        td.Width = res.atlasW;
        td.Height = res.atlasH;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        res.device->CreateTexture2D(&td, nullptr, &res.atlasTex);
        D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.Format = DXGI_FORMAT_R8_UNORM;
        sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        sd.Texture2D.MipLevels = 1;
        res.device->CreateShaderResourceView(res.atlasTex, &sd, &res.atlasSrv);
        res.ctx->UpdateSubresource(res.atlasTex, 0, nullptr, list.atlasData, res.atlasW, 0);
        return;
    }
    if (!list.atlasDirty && !list.atlasReset) return;
    u32 x0 = list.atlasDirtyX0;
    u32 y0 = list.atlasDirtyY0;
    u32 x1 = list.atlasDirtyX1;
    u32 y1 = list.atlasDirtyY1;
    if (!list.atlasReset && x1 > x0 && y1 > y0 && x1 <= res.atlasW && y1 <= res.atlasH) {
        D3D11_BOX box{ x0, y0, 0, x1, y1, 1 };
        const u8* src = list.atlasData + static_cast<size_t>(y0) * res.atlasW + x0;
        res.ctx->UpdateSubresource(res.atlasTex, 0, &box, src, res.atlasW, 0);
    } else {
        res.ctx->UpdateSubresource(res.atlasTex, 0, nullptr, list.atlasData, res.atlasW, 0);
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

ID3D11PixelShader* pickQuadPS(const D3D11State& st, u32 kind) {
    switch (kind) {
    case QuadShadow: return st.quadShadowPS;
    case QuadInsetShadow: return st.quadInsetPS;
    case QuadImage: return st.quadImagePS;
    case QuadBackdrop: return st.quadBackdropPS;
    default: return st.bloomActive ? st.quadSolidPS : st.quadSolidNBPS;
    }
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
    D3D11State& res = (st.isChild && st.sharedOwner) ? *st.sharedOwner : st;

    uploadAtlas(res, list);

    st.bloomActive = list.bloom.enabled && list.bloom.intensity > 0.001f && ensureD3D11BloomTargets(st);
    st.blurValid = false;
    st.layerDepth = 0;

    if (list.quadCount > 0) {
        ensureStructured(res, res.quadBuf, res.quadSrv, res.quadCap, list.quadCount, sizeof(QuadInst));
        D3D11_MAPPED_SUBRESOURCE m{};
        if (res.quadBuf && SUCCEEDED(st.ctx->Map(res.quadBuf, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            std::memcpy(m.pData, list.quads, sizeof(QuadInst) * list.quadCount);
            st.ctx->Unmap(res.quadBuf, 0);
        }
    }
    if (list.glyphCount > 0) {
        ensureStructured(res, res.glyphBuf, res.glyphSrv, res.glyphCap, list.glyphCount, sizeof(GlyphInst));
        D3D11_MAPPED_SUBRESOURCE m{};
        if (res.glyphBuf && SUCCEEDED(st.ctx->Map(res.glyphBuf, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            std::memcpy(m.pData, list.glyphs, sizeof(GlyphInst) * list.glyphCount);
            st.ctx->Unmap(res.glyphBuf, 0);
        }
    }
    if (list.triCount > 0) {
        ensureVertices(res, res.triBuf, res.triCap, list.triCount, sizeof(TriVert));
        D3D11_MAPPED_SUBRESOURCE m{};
        if (res.triBuf && SUCCEEDED(st.ctx->Map(res.triBuf, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            std::memcpy(m.pData, list.tris, sizeof(TriVert) * list.triCount);
            st.ctx->Unmap(res.triBuf, 0);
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

    u32 lastBase = 0xFFFFFFFFu;
    bool usingRing = false;
    u32 ringCount = 0;
    u32 ringReadyCount = 0;
    u32 ringSlots[1024];
    u32 ringBases[1024];
    if (st.ctx1 && res.drawRingCB && res.drawRingCap > 0) {
        u32 cap = std::min<u32>(res.drawRingCap, 1024u);
        u32 estSlots = std::min<u32>(list.cmdCount * 2u + 4u, cap);
        D3D11_MAP mapMode = D3D11_MAP_WRITE_NO_OVERWRITE;
        if (res.drawRingCursor + estSlots > cap || res.drawRingCursor == 0) {
            res.drawRingCursor = 0;
            mapMode = D3D11_MAP_WRITE_DISCARD;
        }
        u32 ringStart = res.drawRingCursor;
        D3D11_MAPPED_SUBRESOURCE dm{};
        if (SUCCEEDED(st.ctx->Map(res.drawRingCB, 0, mapMode, 0, &dm))) {
            u8* dstBase = static_cast<u8*>(dm.pData);
            auto recordBase = [&](u32 base) {
                if (ringStart + ringCount >= cap || ringCount >= 1024u) return;
                if (ringCount > 0 && ringBases[ringCount - 1] == base) return;
                u32 slot = ringStart + ringCount;
                auto* dst = reinterpret_cast<DrawConstants*>(dstBase + slot * 256u);
                *dst = DrawConstants{ base, 0, 0, 0 };
                ringSlots[ringCount] = slot;
                ringBases[ringCount] = base;
                ++ringCount;
            };
            for (u32 i = 0; i < list.cmdCount; ++i) {
                const DrawCmd& cmd = list.cmds[i];
                if (cmd.kind == CmdKind::Quads && cmd.count > 0) {
                    u32 cur = cmd.offset;
                    u32 end = cmd.offset + cmd.count;
                    while (cur < end) {
                        const QuadInst& q0 = list.quads[cur];
                        u32 k0 = q0.kind;
                        u32 lo = 0, hi = 0;
                        TextureId tex = kNoTexture;
                        if (k0 == QuadBackdrop) blurLevelsForRadius(q0.shdBlur, lo, hi);
                        else if (k0 == QuadImage) tex = q0.texId;
                        u32 runEnd = cur + 1;
                        while (runEnd < end) {
                            const QuadInst& qn = list.quads[runEnd];
                            if (qn.kind != k0) break;
                            if (k0 == QuadBackdrop) {
                                u32 nlo = 0, nhi = 0;
                                blurLevelsForRadius(qn.shdBlur, nlo, nhi);
                                if (nlo != lo || nhi != hi) break;
                            } else if (k0 == QuadImage) {
                                if (qn.texId != tex) break;
                            }
                            ++runEnd;
                        }
                        recordBase(cur);
                        cur = runEnd;
                    }
                } else if (cmd.kind == CmdKind::Glyphs && cmd.count > 0) {
                    recordBase(cmd.offset);
                }
            }
            st.ctx->Unmap(res.drawRingCB, 0);
            ringReadyCount = ringCount;
            res.drawRingCursor = ringStart + ringCount;
        }
    }
    u32 ringReadIdx = 0;

    auto bindCommon = [&]() {
        st.ctx->VSSetConstantBuffers(0, 1, &st.frameCB);
        st.ctx->PSSetConstantBuffers(0, 1, &st.frameCB);
        st.ctx->VSSetConstantBuffers(1, 1, &st.drawCB);
        st.ctx->PSSetSamplers(0, 1, &st.linearClamp);
        lastBase = 0xFFFFFFFFu;
        usingRing = false;
    };
    bindCommon();

    auto setBaseInst = [&](u32 base) {
        if (base == lastBase) return;
        lastBase = base;
        if (st.ctx1 && res.drawRingCB && ringReadIdx < ringReadyCount && ringBases[ringReadIdx] == base) {
            UINT firstConst = ringSlots[ringReadIdx++] * 16u;
            UINT numConst = 16u;
            st.ctx1->VSSetConstantBuffers1(1, 1, &res.drawRingCB, &firstConst, &numConst);
            usingRing = true;
            return;
        }
        D3D11_MAPPED_SUBRESOURCE dm{};
        if (st.drawCB && SUCCEEDED(st.ctx->Map(st.drawCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &dm))) {
            *static_cast<DrawConstants*>(dm.pData) = DrawConstants{ base, 0, 0, 0 };
            st.ctx->Unmap(st.drawCB, 0);
            if (usingRing) {
                st.ctx->VSSetConstantBuffers(1, 1, &st.drawCB);
                usingRing = false;
            }
        }
    };

    ID3D11ShaderResourceView* nullSrvs[3] = { nullptr, nullptr, nullptr };
    ID3D11VertexShader* boundVS = nullptr;
    ID3D11PixelShader* boundPS = nullptr;
    ID3D11InputLayout* boundLayout = reinterpret_cast<ID3D11InputLayout*>(1);
    D3D11_PRIMITIVE_TOPOLOGY boundTopo = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    bool quadSrvBound = false;
    bool glyphSrvBound = false;
    auto resetStateCache = [&]() {
        boundVS = nullptr;
        boundPS = nullptr;
        boundLayout = reinterpret_cast<ID3D11InputLayout*>(1);
        boundTopo = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
        quadSrvBound = false;
        glyphSrvBound = false;
    };

    for (u32 i = 0; i < list.cmdCount; ++i) {
        const DrawCmd& cmd = list.cmds[i];
        if (cmd.kind == CmdKind::PushLayer) {
            pushD3D11Layer(st, cmd.layerOpacity, cmd.blendMode);
            bindCommon();
            resetStateCache();
            continue;
        }
        if (cmd.kind == CmdKind::PopLayer) {
            popD3D11Layer(st);
            bindCommon();
            resetStateCache();
            continue;
        }
        if (cmd.kind == CmdKind::Blur) {
            runD3D11BackdropBlur(st, cmd.blurRadius);
            bindCommon();
            resetStateCache();
            continue;
        }
        if (cmd.kind == CmdKind::Shader) {
            if (cmd.offset < list.shaderCallCount) {
                drawD3D11CustomShader(st, list.shaderCalls[cmd.offset]);
                bindCommon();
                resetStateCache();
            }
            continue;
        }
        if (cmd.kind == CmdKind::Quads && res.quadSrv) {
            if (boundLayout != nullptr) { st.ctx->IASetInputLayout(nullptr); boundLayout = nullptr; }
            if (boundTopo != D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST) { st.ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); boundTopo = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST; }
            if (boundVS != st.quadVS) { st.ctx->VSSetShader(st.quadVS, nullptr, 0); boundVS = st.quadVS; }
            if (!quadSrvBound) {
                st.ctx->VSSetShaderResources(0, 1, &res.quadSrv);
                st.ctx->PSSetShaderResources(0, 1, &res.quadSrv);
                quadSrvBound = true;
                glyphSrvBound = false;
            }

            u32 cur = cmd.offset;
            u32 end = cmd.offset + cmd.count;
            while (cur < end) {
                const QuadInst& q0 = list.quads[cur];
                u32 lo = 0, hi = 0;
                TextureId tex = kNoTexture;
                u32 k0 = q0.kind;
                if (k0 == QuadBackdrop) blurLevelsForRadius(q0.shdBlur, lo, hi);
                else if (k0 == QuadImage) tex = q0.texId;

                u32 runEnd = cur + 1;
                while (runEnd < end) {
                    const QuadInst& qn = list.quads[runEnd];
                    if (qn.kind != k0) break;
                    if (k0 == QuadBackdrop) {
                        u32 nlo = 0, nhi = 0;
                        blurLevelsForRadius(qn.shdBlur, nlo, nhi);
                        if (nlo != lo || nhi != hi) break;
                    } else if (k0 == QuadImage) {
                        if (qn.texId != tex) break;
                    }
                    ++runEnd;
                }

                ID3D11PixelShader* ps = pickQuadPS(st, k0);
                if (ps != boundPS) {
                    st.ctx->PSSetShader(ps, nullptr, 0);
                    boundPS = ps;
                }
                if (k0 == QuadBackdrop) {
                    u32 maxLvl = st.blurBuiltLevels > 0 ? st.blurBuiltLevels - 1 : 0;
                    u32 slo = std::min(lo, maxLvl);
                    u32 shi = std::min(hi, maxLvl);
                    ID3D11ShaderResourceView* srvs[3] = {
                        st.blurValid ? st.blurOutSrv[slo] : nullptr,
                        st.blurValid ? st.blurOutSrv[shi] : nullptr,
                        nullptr,
                    };
                    st.ctx->PSSetShaderResources(1, 3, srvs);
                } else if (k0 == QuadImage) {
                    ID3D11ShaderResourceView* imgSrv = tex != kNoTexture ? getD3D11TextureSrv(res, tex) : nullptr;
                    st.ctx->PSSetShaderResources(3, 1, &imgSrv);
                }
                setBaseInst(cur);
                st.ctx->DrawInstanced(6, runEnd - cur, 0, 0);
                cur = runEnd;
            }
            st.ctx->PSSetShaderResources(1, 3, nullSrvs);
        } else if (cmd.kind == CmdKind::Glyphs && res.glyphSrv && res.atlasSrv) {
            setBaseInst(cmd.offset);
            if (boundLayout != nullptr) { st.ctx->IASetInputLayout(nullptr); boundLayout = nullptr; }
            if (boundTopo != D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST) { st.ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); boundTopo = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST; }
            if (boundVS != st.glyphVS) { st.ctx->VSSetShader(st.glyphVS, nullptr, 0); boundVS = st.glyphVS; }
            if (boundPS != st.glyphPS) { st.ctx->PSSetShader(st.glyphPS, nullptr, 0); boundPS = st.glyphPS; }
            if (!glyphSrvBound) {
                st.ctx->VSSetShaderResources(0, 1, &res.glyphSrv);
                st.ctx->PSSetShaderResources(0, 1, &res.glyphSrv);
                glyphSrvBound = true;
                quadSrvBound = false;
            }
            st.ctx->PSSetShaderResources(1, 1, &res.atlasSrv);
            st.ctx->DrawInstanced(6, cmd.count, 0, 0);
            st.ctx->PSSetShaderResources(1, 1, nullSrvs);
        } else if (cmd.kind == CmdKind::Tris && res.triBuf) {
            UINT stride = sizeof(TriVert);
            UINT offset = 0;
            if (boundLayout != st.triLayout) { st.ctx->IASetInputLayout(st.triLayout); boundLayout = st.triLayout; }
            st.ctx->IASetVertexBuffers(0, 1, &res.triBuf, &stride, &offset);
            if (boundTopo != D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST) { st.ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); boundTopo = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST; }
            if (boundVS != st.triVS) { st.ctx->VSSetShader(st.triVS, nullptr, 0); boundVS = st.triVS; }
            if (boundPS != st.triPS) { st.ctx->PSSetShader(st.triPS, nullptr, 0); boundPS = st.triPS; }
            st.ctx->Draw(cmd.count, cmd.offset);
        }
    }

    while (st.layerDepth > 0) popD3D11Layer(st);
    if (st.bloomActive) {
        runD3D11Bloom(st, list.bloom);
    }
}

}

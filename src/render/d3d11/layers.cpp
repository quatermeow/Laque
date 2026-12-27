#include "render/d3d11/internal.h"

namespace laque {

namespace {

bool ensureLayerTarget(D3D11State& st, u32 idx) {
    if (idx >= kMaxLayerDepth || !st.device) return false;
    if (st.layerTex[idx] && st.layerRtv[idx] && st.layerSrv[idx]) return true;

    D3D11_TEXTURE2D_DESC td{};
    td.Width = st.width > 1 ? st.width : 1;
    td.Height = st.height > 1 ? st.height : 1;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    if (FAILED(st.device->CreateTexture2D(&td, nullptr, &st.layerTex[idx])) || !st.layerTex[idx]) return false;
    if (FAILED(st.device->CreateRenderTargetView(st.layerTex[idx], nullptr, &st.layerRtv[idx])) || !st.layerRtv[idx]) {
        st.layerTex[idx]->Release(); st.layerTex[idx] = nullptr;
        return false;
    }
    if (FAILED(st.device->CreateShaderResourceView(st.layerTex[idx], nullptr, &st.layerSrv[idx])) || !st.layerSrv[idx]) {
        st.layerRtv[idx]->Release(); st.layerRtv[idx] = nullptr;
        st.layerTex[idx]->Release(); st.layerTex[idx] = nullptr;
        return false;
    }
    return true;
}

}

void releaseD3D11Layers(D3D11State& st) {
    for (u32 i = 0; i < kMaxLayerDepth; ++i) {
        if (st.layerSrv[i]) { st.layerSrv[i]->Release(); st.layerSrv[i] = nullptr; }
        if (st.layerRtv[i]) { st.layerRtv[i]->Release(); st.layerRtv[i] = nullptr; }
        if (st.layerTex[i]) { st.layerTex[i]->Release(); st.layerTex[i] = nullptr; }
        st.layerOpacity[i] = 1.0f;
        st.layerBlend[i] = 0;
    }
    st.layerDepth = 0;
}

void pushD3D11Layer(D3D11State& st, f32 opacity, u8 blendMode) {
    if (st.layerDepth >= kMaxLayerDepth || !st.ctx) return;
    if (!ensureLayerTarget(st, st.layerDepth)) return;
    u32 idx = st.layerDepth++;
    st.layerOpacity[idx] = clampf(opacity, 0.0f, 1.0f);
    st.layerBlend[idx] = blendMode;
    f32 zero[4] = { 0, 0, 0, 0 };
    st.ctx->ClearRenderTargetView(st.layerRtv[idx], zero);
    st.ctx->OMSetRenderTargets(1, &st.layerRtv[idx], nullptr);
    D3D11_VIEWPORT vp{ 0.0f, 0.0f, static_cast<f32>(st.width), static_cast<f32>(st.height), 0.0f, 1.0f };
    st.ctx->RSSetViewports(1, &vp);
    f32 bf[4] = { 0, 0, 0, 0 };
    st.ctx->OMSetBlendState(st.blendPremul, bf, 0xFFFFFFFFu);
}

void popD3D11Layer(D3D11State& st) {
    if (st.layerDepth == 0 || !st.ctx) return;
    u32 idx = --st.layerDepth;
    u8 mode = st.layerBlend[idx];
    ID3D11ShaderResourceView* baseSrv = nullptr;
    if (mode == static_cast<u8>(BlendMode::Overlay) && ensureD3D11BlurTargets(st) && st.sceneCopy) {
        ID3D11Resource* srcRes = nullptr;
        if (st.layerDepth > 0 && st.layerTex[st.layerDepth - 1]) {
            srcRes = st.layerTex[st.layerDepth - 1];
            srcRes->AddRef();
        } else if (st.rtv) {
            st.rtv->GetResource(&srcRes);
        }
        if (srcRes) {
            if (st.layerDepth == 0) st.ctx->CopyResource(st.sceneCopy, srcRes);
            srcRes->Release();
            if (st.layerDepth == 0) baseSrv = st.sceneSrv;
        }
    }

    if (st.layerDepth > 0) {
        ID3D11RenderTargetView* parentRtv = st.layerRtv[st.layerDepth - 1];
        st.ctx->OMSetRenderTargets(1, &parentRtv, nullptr);
    } else {
        bindD3D11MainTargets(st);
    }
    if (!st.layerCompPS || !st.fullVS || !st.layerCB || !st.layerSrv[idx]) return;
    D3D11_MAPPED_SUBRESOURCE m{};
    if (SUCCEEDED(st.ctx->Map(st.layerCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        *static_cast<Vec4*>(m.pData) = { st.layerOpacity[idx], baseSrv ? static_cast<f32>(mode) : 0.0f, 0.0f, 0.0f };
        st.ctx->Unmap(st.layerCB, 0);
    }
    ID3D11BlendState* bs = st.blendPremul;
    if (baseSrv) bs = st.blendReplace ? st.blendReplace : st.blendPremul;
    else if (mode == static_cast<u8>(BlendMode::Additive) && st.blendAdditive) bs = st.blendAdditive;
    else if (mode == static_cast<u8>(BlendMode::Screen) && st.blendScreen) bs = st.blendScreen;
    else if (mode == static_cast<u8>(BlendMode::Multiply) && st.blendMultiply) bs = st.blendMultiply;
    f32 bf[4] = { 0, 0, 0, 0 };
    st.ctx->OMSetBlendState(bs, bf, 0xFFFFFFFFu);
    st.ctx->IASetInputLayout(nullptr);
    st.ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    st.ctx->VSSetShader(st.fullVS, nullptr, 0);
    st.ctx->PSSetShader(st.layerCompPS, nullptr, 0);
    st.ctx->PSSetConstantBuffers(0, 1, &st.layerCB);
    st.ctx->PSSetSamplers(0, 1, &st.linearClamp);
    ID3D11ShaderResourceView* srvs[2] = { st.layerSrv[idx], baseSrv };
    st.ctx->PSSetShaderResources(0, 2, srvs);
    st.ctx->Draw(3, 0);
    ID3D11ShaderResourceView* nullSrvs[2] = { nullptr, nullptr };
    st.ctx->PSSetShaderResources(0, 2, nullSrvs);
    st.ctx->OMSetBlendState(st.blendPremul, bf, 0xFFFFFFFFu);
}

}

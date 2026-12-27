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
    }
    st.layerDepth = 0;
}

void pushD3D11Layer(D3D11State& st, f32 opacity) {
    if (st.layerDepth >= kMaxLayerDepth || !st.ctx) return;
    if (!ensureLayerTarget(st, st.layerDepth)) return;
    u32 idx = st.layerDepth++;
    st.layerOpacity[idx] = clampf(opacity, 0.0f, 1.0f);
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
    if (st.layerDepth > 0) {
        ID3D11RenderTargetView* parentRtv = st.layerRtv[st.layerDepth - 1];
        st.ctx->OMSetRenderTargets(1, &parentRtv, nullptr);
    } else {
        bindD3D11MainTargets(st);
    }
    if (!st.layerCompPS || !st.fullVS || !st.layerCB || !st.layerSrv[idx]) return;
    D3D11_MAPPED_SUBRESOURCE m{};
    if (SUCCEEDED(st.ctx->Map(st.layerCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        f32 vals[4] = { st.layerOpacity[idx], 0.0f, 0.0f, 0.0f };
        *static_cast<Vec4*>(m.pData) = { vals[0], vals[1], vals[2], vals[3] };
        st.ctx->Unmap(st.layerCB, 0);
    }
    f32 bf[4] = { 0, 0, 0, 0 };
    st.ctx->OMSetBlendState(st.blendPremul, bf, 0xFFFFFFFFu);
    st.ctx->IASetInputLayout(nullptr);
    st.ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    st.ctx->VSSetShader(st.fullVS, nullptr, 0);
    st.ctx->PSSetShader(st.layerCompPS, nullptr, 0);
    st.ctx->PSSetConstantBuffers(0, 1, &st.layerCB);
    st.ctx->PSSetSamplers(0, 1, &st.linearClamp);
    st.ctx->PSSetShaderResources(0, 1, &st.layerSrv[idx]);
    st.ctx->Draw(3, 0);
    ID3D11ShaderResourceView* nullSrv = nullptr;
    st.ctx->PSSetShaderResources(0, 1, &nullSrv);
}

}

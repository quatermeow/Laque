#include "render/d3d11/internal.h"
#include <algorithm>

namespace laque {

void releaseD3D11BloomTargets(D3D11State& st) {
    auto rel = [](auto*& p) { if (p) { p->Release(); p = nullptr; } };
    rel(st.emissiveSrv);
    rel(st.emissiveRtv);
    rel(st.emissiveTex);
    for (u32 i = 0; i < kBlurLevels; ++i) {
        rel(st.bloomSrv[i]);
        rel(st.bloomRtv[i]);
        rel(st.bloomTex[i]);
        st.bloomW[i] = 0;
        st.bloomH[i] = 0;
    }
}

bool ensureD3D11BloomTargets(D3D11State& st) {
    if (st.emissiveTex && st.bloomW[0] == std::max(1u, st.width / 2) && st.bloomH[0] == std::max(1u, st.height / 2)) {
        return true;
    }
    releaseD3D11BloomTargets(st);

    D3D11_TEXTURE2D_DESC td{};
    td.Width = st.width;
    td.Height = st.height;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    D3D11_RENDER_TARGET_VIEW_DESC rtvd{};
    rtvd.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    rtvd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;

    D3D11_SHADER_RESOURCE_VIEW_DESC srvd{};
    srvd.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    srvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvd.Texture2D.MipLevels = 1;

    if (FAILED(st.device->CreateTexture2D(&td, nullptr, &st.emissiveTex))) return false;
    if (FAILED(st.device->CreateRenderTargetView(st.emissiveTex, &rtvd, &st.emissiveRtv))) return false;
    if (FAILED(st.device->CreateShaderResourceView(st.emissiveTex, &srvd, &st.emissiveSrv))) return false;

    u32 w = st.width;
    u32 h = st.height;
    for (u32 i = 0; i < kBlurLevels; ++i) {
        w = std::max(1u, w / 2);
        h = std::max(1u, h / 2);
        st.bloomW[i] = w;
        st.bloomH[i] = h;
        td.Width = w;
        td.Height = h;
        if (FAILED(st.device->CreateTexture2D(&td, nullptr, &st.bloomTex[i]))) return false;
        if (FAILED(st.device->CreateRenderTargetView(st.bloomTex[i], &rtvd, &st.bloomRtv[i]))) return false;
        if (FAILED(st.device->CreateShaderResourceView(st.bloomTex[i], &srvd, &st.bloomSrv[i]))) return false;
    }
    return true;
}

void clearD3D11Emissive(D3D11State& st) {
    if (!st.emissiveRtv) return;
    f32 z[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    st.ctx->ClearRenderTargetView(st.emissiveRtv, z);
}

void runD3D11Bloom(D3D11State& st, const BloomConfig& cfg) {
    if (!cfg.enabled || cfg.intensity <= 0.001f || !st.emissiveSrv || !st.bloomRtv[0]) return;
    st.ctx->OMSetRenderTargets(0, nullptr, nullptr);
    st.ctx->IASetInputLayout(nullptr);
    st.ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    st.ctx->VSSetShader(st.fullVS, nullptr, 0);
    st.ctx->PSSetSamplers(0, 1, &st.linearClamp);
    st.ctx->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFFu);

    D3D11_MAPPED_SUBRESOURCE bm{};
    if (SUCCEEDED(st.ctx->Map(st.bloomCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &bm))) {
        BloomConstants bc{ cfg.threshold, cfg.knee, cfg.intensity, 0.0f };
        *static_cast<BloomConstants*>(bm.pData) = bc;
        st.ctx->Unmap(st.bloomCB, 0);
    }

    ID3D11ShaderResourceView* nullSrv = nullptr;
    {
        D3D11_VIEWPORT vp{ 0.0f, 0.0f, static_cast<f32>(st.bloomW[0]), static_cast<f32>(st.bloomH[0]), 0.0f, 1.0f };
        st.ctx->RSSetViewports(1, &vp);
        st.ctx->OMSetRenderTargets(1, &st.bloomRtv[0], nullptr);
        st.ctx->PSSetShader(st.bloomThreshPS, nullptr, 0);
        st.ctx->PSSetConstantBuffers(0, 1, &st.bloomCB);
        st.ctx->PSSetShaderResources(0, 1, &st.emissiveSrv);
        st.ctx->Draw(3, 0);
        st.ctx->PSSetShaderResources(0, 1, &nullSrv);
    }

    f32 spread = clampf(cfg.radius / 16.0f, 0.65f, 1.85f);
    st.ctx->PSSetConstantBuffers(0, 1, &st.blurCB);
    auto pass = [&](ID3D11PixelShader* ps, ID3D11ShaderResourceView* src, u32 sw, u32 sh, ID3D11RenderTargetView* dst, u32 dw, u32 dh, f32 off, f32 mode) {
        D3D11_MAPPED_SUBRESOURCE m{};
        if (SUCCEEDED(st.ctx->Map(st.blurCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            BlurConstants bc{ 1.0f / static_cast<f32>(sw), 1.0f / static_cast<f32>(sh), off, mode };
            *static_cast<BlurConstants*>(m.pData) = bc;
            st.ctx->Unmap(st.blurCB, 0);
        }
        D3D11_VIEWPORT vp{ 0.0f, 0.0f, static_cast<f32>(dw), static_cast<f32>(dh), 0.0f, 1.0f };
        st.ctx->RSSetViewports(1, &vp);
        st.ctx->OMSetRenderTargets(1, &dst, nullptr);
        st.ctx->PSSetShader(ps, nullptr, 0);
        st.ctx->PSSetShaderResources(0, 1, &src);
        st.ctx->Draw(3, 0);
        st.ctx->PSSetShaderResources(0, 1, &nullSrv);
    };

    for (u32 i = 1; i < kBlurLevels; ++i) {
        pass(st.blurDownPS, st.bloomSrv[i - 1], st.bloomW[i - 1], st.bloomH[i - 1], st.bloomRtv[i], st.bloomW[i], st.bloomH[i], spread, i == 1 ? 1.0f : 0.0f);
    }

    f32 bf[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    st.ctx->OMSetBlendState(st.blendAdditive, bf, 0xFFFFFFFFu);
    for (i32 i = static_cast<i32>(kBlurLevels) - 2; i >= 0; --i) {
        pass(st.blurUpPS, st.bloomSrv[i + 1], st.bloomW[i + 1], st.bloomH[i + 1], st.bloomRtv[i], st.bloomW[i], st.bloomH[i], spread, 0.0f);
    }

    D3D11_VIEWPORT vp{ 0.0f, 0.0f, static_cast<f32>(st.width), static_cast<f32>(st.height), 0.0f, 1.0f };
    st.ctx->RSSetViewports(1, &vp);
    st.ctx->OMSetRenderTargets(1, &st.rtv, nullptr);
    st.ctx->PSSetShader(st.bloomCompPS, nullptr, 0);
    st.ctx->PSSetConstantBuffers(0, 1, &st.bloomCB);
    st.ctx->PSSetShaderResources(0, 1, &st.bloomSrv[0]);
    st.ctx->Draw(3, 0);
    st.ctx->PSSetShaderResources(0, 1, &nullSrv);
    st.ctx->OMSetBlendState(st.blendPremul, bf, 0xFFFFFFFFu);
}

}

#include "render/d3d11/internal.h"
#include <algorithm>

namespace laque {

void releaseD3D11BlurTargets(D3D11State& st) {
    auto rel = [](auto*& p) { if (p) { p->Release(); p = nullptr; } };
    rel(st.sceneSrv);
    rel(st.sceneCopy);
    for (int i = 0; i < 3; ++i) {
        rel(st.blurSrv[i]);
        rel(st.blurRtv[i]);
        rel(st.blurTex[i]);
        st.blurW[i] = 0;
        st.blurH[i] = 0;
    }
}

bool ensureD3D11BlurTargets(D3D11State& st) {
    if (st.sceneCopy && st.blurW[0] == std::max(1u, st.width / 2) && st.blurH[0] == std::max(1u, st.height / 2)) {
        return true;
    }
    releaseD3D11BlurTargets(st);

    D3D11_TEXTURE2D_DESC td{};
    td.Width = st.width;
    td.Height = st.height;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(st.device->CreateTexture2D(&td, nullptr, &st.sceneCopy))) return false;

    D3D11_SHADER_RESOURCE_VIEW_DESC srvd{};
    srvd.Format = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
    srvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvd.Texture2D.MipLevels = 1;
    if (FAILED(st.device->CreateShaderResourceView(st.sceneCopy, &srvd, &st.sceneSrv))) return false;

    u32 w = st.width;
    u32 h = st.height;
    for (int i = 0; i < 3; ++i) {
        w = std::max(1u, w / 2);
        h = std::max(1u, h / 2);
        st.blurW[i] = w;
        st.blurH[i] = h;
        td.Width = w;
        td.Height = h;
        td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(st.device->CreateTexture2D(&td, nullptr, &st.blurTex[i]))) return false;
        D3D11_RENDER_TARGET_VIEW_DESC rtvd{};
        rtvd.Format = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
        rtvd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
        if (FAILED(st.device->CreateRenderTargetView(st.blurTex[i], &rtvd, &st.blurRtv[i]))) return false;
        if (FAILED(st.device->CreateShaderResourceView(st.blurTex[i], &srvd, &st.blurSrv[i]))) return false;
    }
    return true;
}

void runD3D11BackdropBlur(D3D11State& st, f32 radius) {
    if (!ensureD3D11BlurTargets(st)) return;
    st.ctx->OMSetRenderTargets(0, nullptr, nullptr);
    st.ctx->CopyResource(st.sceneCopy, st.backBuf);

    st.ctx->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFFu);
    st.ctx->IASetInputLayout(nullptr);
    st.ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    st.ctx->VSSetShader(st.fullVS, nullptr, 0);
    st.ctx->PSSetSamplers(0, 1, &st.linearClamp);
    st.ctx->PSSetConstantBuffers(0, 1, &st.blurCB);

    f32 scale = clampf(radius / 16.0f, 0.6f, 2.2f);
    auto pass = [&](ID3D11PixelShader* ps, ID3D11ShaderResourceView* src, u32 sw, u32 sh, ID3D11RenderTargetView* dst, u32 dw, u32 dh, f32 off) {
        D3D11_MAPPED_SUBRESOURCE m{};
        if (SUCCEEDED(st.ctx->Map(st.blurCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            BlurConstants bc{ 1.0f / static_cast<f32>(sw), 1.0f / static_cast<f32>(sh), off, 0.0f };
            *static_cast<BlurConstants*>(m.pData) = bc;
            st.ctx->Unmap(st.blurCB, 0);
        }
        D3D11_VIEWPORT vp{ 0.0f, 0.0f, static_cast<f32>(dw), static_cast<f32>(dh), 0.0f, 1.0f };
        st.ctx->RSSetViewports(1, &vp);
        st.ctx->OMSetRenderTargets(1, &dst, nullptr);
        st.ctx->PSSetShader(ps, nullptr, 0);
        st.ctx->PSSetShaderResources(0, 1, &src);
        st.ctx->Draw(3, 0);
        ID3D11ShaderResourceView* nullSrv = nullptr;
        st.ctx->PSSetShaderResources(0, 1, &nullSrv);
    };

    pass(st.blurDownPS, st.sceneSrv, st.width, st.height, st.blurRtv[0], st.blurW[0], st.blurH[0], scale);
    pass(st.blurDownPS, st.blurSrv[0], st.blurW[0], st.blurH[0], st.blurRtv[1], st.blurW[1], st.blurH[1], scale);
    pass(st.blurDownPS, st.blurSrv[1], st.blurW[1], st.blurH[1], st.blurRtv[2], st.blurW[2], st.blurH[2], scale * 1.15f);
    pass(st.blurUpPS, st.blurSrv[2], st.blurW[2], st.blurH[2], st.blurRtv[1], st.blurW[1], st.blurH[1], scale);
    pass(st.blurUpPS, st.blurSrv[1], st.blurW[1], st.blurH[1], st.blurRtv[0], st.blurW[0], st.blurH[0], scale);

    D3D11_VIEWPORT vp{ 0.0f, 0.0f, static_cast<f32>(st.width), static_cast<f32>(st.height), 0.0f, 1.0f };
    st.ctx->RSSetViewports(1, &vp);
    st.ctx->OMSetRenderTargets(1, &st.rtv, nullptr);
    f32 bf[4] = { 0, 0, 0, 0 };
    st.ctx->OMSetBlendState(st.blendPremul, bf, 0xFFFFFFFFu);
}

}

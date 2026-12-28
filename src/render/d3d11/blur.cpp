#include "render/core/plan.h"
#include "render/d3d11/internal.h"
#include <algorithm>

namespace laque {

void releaseD3D11BlurTargets(D3D11State& st) {
    auto rel = [](auto*& p) { if (p) { p->Release(); p = nullptr; } };
    rel(st.sceneSrv);
    rel(st.sceneCopy);
    for (u32 i = 0; i < kBlurLevels; ++i) {
        rel(st.blurSrv[i]);
        rel(st.blurRtv[i]);
        rel(st.blurTex[i]);
        rel(st.blurOutSrv[i]);
        rel(st.blurOutRtv[i]);
        rel(st.blurOutTex[i]);
        st.blurW[i] = 0;
        st.blurH[i] = 0;
    }
    st.blurValid = false;
}

bool ensureD3D11BlurTargets(D3D11State& st) {
    u32 w0 = std::max(1u, st.width / 2);
    u32 h0 = std::max(1u, st.height / 2);
    if (st.sceneCopy && st.blurW[0] == w0 && st.blurH[0] == h0 && st.blurOutSrv[kBlurLevels - 1]) {
        return true;
    }
    releaseD3D11BlurTargets(st);

    D3D11_TEXTURE2D_DESC td{};
    td.Width = st.width;
    td.Height = st.height;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_TYPELESS;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(st.device->CreateTexture2D(&td, nullptr, &st.sceneCopy))) return false;

    D3D11_SHADER_RESOURCE_VIEW_DESC sceneSrvd{};
    sceneSrvd.Format = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
    sceneSrvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    sceneSrvd.Texture2D.MipLevels = 1;
    if (FAILED(st.device->CreateShaderResourceView(st.sceneCopy, &sceneSrvd, &st.sceneSrv))) return false;

    D3D11_TEXTURE2D_DESC hdr{};
    hdr.MipLevels = 1;
    hdr.ArraySize = 1;
    hdr.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    hdr.SampleDesc.Count = 1;
    hdr.Usage = D3D11_USAGE_DEFAULT;
    hdr.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    D3D11_RENDER_TARGET_VIEW_DESC rtvd{};
    rtvd.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    rtvd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;

    D3D11_SHADER_RESOURCE_VIEW_DESC srvd{};
    srvd.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    srvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvd.Texture2D.MipLevels = 1;

    u32 w = st.width;
    u32 h = st.height;
    for (u32 i = 0; i < kBlurLevels; ++i) {
        w = std::max(1u, w / 2);
        h = std::max(1u, h / 2);
        st.blurW[i] = w;
        st.blurH[i] = h;
        hdr.Width = w;
        hdr.Height = h;
        if (FAILED(st.device->CreateTexture2D(&hdr, nullptr, &st.blurTex[i]))) return false;
        if (FAILED(st.device->CreateRenderTargetView(st.blurTex[i], &rtvd, &st.blurRtv[i]))) return false;
        if (FAILED(st.device->CreateShaderResourceView(st.blurTex[i], &srvd, &st.blurSrv[i]))) return false;

        if (FAILED(st.device->CreateTexture2D(&hdr, nullptr, &st.blurOutTex[i]))) return false;
        if (FAILED(st.device->CreateRenderTargetView(st.blurOutTex[i], &rtvd, &st.blurOutRtv[i]))) return false;
        if (FAILED(st.device->CreateShaderResourceView(st.blurOutTex[i], &srvd, &st.blurOutSrv[i]))) return false;
    }
    return true;
}

void runD3D11BackdropBlur(D3D11State& st, f32 radius) {
    if (!ensureD3D11BlurTargets(st)) return;
    ID3D11Resource* srcRes = nullptr;
    if (st.backBuf) {
        srcRes = st.backBuf;
        srcRes->AddRef();
    } else if (st.rtv) {
        st.rtv->GetResource(&srcRes);
    }
    if (!srcRes) return;
    st.ctx->OMSetRenderTargets(0, nullptr, nullptr);
    st.ctx->CopyResource(st.sceneCopy, srcRes);
    srcRes->Release();

    rcore::BlurPlan plan = rcore::computeBlurPlan(radius > 0.5f ? radius : 18.0f);
    u32 maxLevels = std::min(kBlurLevels, plan.hi + 1u);
    if (maxLevels < 1u) maxLevels = 1u;

    st.ctx->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFFu);
    st.ctx->IASetInputLayout(nullptr);
    st.ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    st.ctx->VSSetShader(st.fullVS, nullptr, 0);
    st.ctx->PSSetSamplers(0, 1, &st.linearClamp);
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
        ID3D11ShaderResourceView* nullSrv = nullptr;
        st.ctx->PSSetShaderResources(0, 1, &nullSrv);
    };

    pass(st.blurDownPS, st.sceneSrv, st.width, st.height, st.blurRtv[0], st.blurW[0], st.blurH[0], plan.downOffsets[0], 1.0f);
    for (u32 i = 1; i < maxLevels; ++i) {
        pass(st.blurDownPS, st.blurSrv[i - 1], st.blurW[i - 1], st.blurH[i - 1], st.blurRtv[i], st.blurW[i], st.blurH[i], plan.downOffsets[i], 0.0f);
    }

    pass(st.blurUpPS, st.blurSrv[maxLevels - 1], st.blurW[maxLevels - 1], st.blurH[maxLevels - 1],
         st.blurOutRtv[maxLevels - 1], st.blurW[maxLevels - 1], st.blurH[maxLevels - 1], plan.upOffsets[maxLevels - 1], 0.0f);
    for (i32 i = static_cast<i32>(maxLevels) - 2; i >= 0; --i) {
        pass(st.blurUpPS, st.blurOutSrv[i + 1], st.blurW[i + 1], st.blurH[i + 1],
             st.blurOutRtv[i], st.blurW[i], st.blurH[i], plan.upOffsets[i], 0.0f);
    }

    st.blurValid = true;
    st.blurBuiltLevels = maxLevels;
    bindD3D11MainTargets(st);
}

}

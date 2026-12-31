#include "render/d3d11/bcbackdrop.h"
#include "render/d3d11/bcimage.h"
#include "render/d3d11/bcinset.h"
#include "render/d3d11/bcpost.h"
#include "render/d3d11/bcquadvs.h"
#include "render/d3d11/bcshadow.h"
#include "render/d3d11/bcsolid.h"
#include "render/d3d11/bcsolidnb.h"
#include "render/d3d11/bctext.h"
#include "render/d3d11/internal.h"

namespace laque {

bool initD3D11Pipelines(D3D11State& st) {
    using namespace d3d11bc;
    st.device->CreateVertexShader(kQuadVS, sizeof(kQuadVS), nullptr, &st.quadVS);
    st.device->CreatePixelShader(kQuadSolidPS, sizeof(kQuadSolidPS), nullptr, &st.quadSolidPS);
    st.device->CreatePixelShader(kQuadSolidNBPS, sizeof(kQuadSolidNBPS), nullptr, &st.quadSolidNBPS);
    st.device->CreatePixelShader(kQuadShadowPS, sizeof(kQuadShadowPS), nullptr, &st.quadShadowPS);
    st.device->CreatePixelShader(kQuadInsetPS, sizeof(kQuadInsetPS), nullptr, &st.quadInsetPS);
    st.device->CreatePixelShader(kQuadImagePS, sizeof(kQuadImagePS), nullptr, &st.quadImagePS);
    st.device->CreatePixelShader(kQuadBackdropPS, sizeof(kQuadBackdropPS), nullptr, &st.quadBackdropPS);
    st.device->CreateVertexShader(kGlyphVS, sizeof(kGlyphVS), nullptr, &st.glyphVS);
    st.device->CreatePixelShader(kGlyphPS, sizeof(kGlyphPS), nullptr, &st.glyphPS);
    st.device->CreateVertexShader(kTriVS, sizeof(kTriVS), nullptr, &st.triVS);
    st.device->CreatePixelShader(kTriPS, sizeof(kTriPS), nullptr, &st.triPS);
    st.device->CreateVertexShader(kFullVS, sizeof(kFullVS), nullptr, &st.fullVS);
    st.device->CreatePixelShader(kBlurDownPS, sizeof(kBlurDownPS), nullptr, &st.blurDownPS);
    st.device->CreatePixelShader(kBlurUpPS, sizeof(kBlurUpPS), nullptr, &st.blurUpPS);
    st.device->CreateVertexShader(kShaderBoxVS, sizeof(kShaderBoxVS), nullptr, &st.shaderBoxVS);
    st.device->CreatePixelShader(kBloomThreshPS, sizeof(kBloomThreshPS), nullptr, &st.bloomThreshPS);
    st.device->CreatePixelShader(kBloomCompPS, sizeof(kBloomCompPS), nullptr, &st.bloomCompPS);
    st.device->CreatePixelShader(kLayerCompPS, sizeof(kLayerCompPS), nullptr, &st.layerCompPS);

    D3D11_INPUT_ELEMENT_DESC layout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR", 0, DXGI_FORMAT_R32_UINT, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 2, DXGI_FORMAT_R32_FLOAT, 0, 44, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    st.device->CreateInputLayout(layout, 5, kTriVS, sizeof(kTriVS), &st.triLayout);

    D3D11_BLEND_DESC bd{};
    bd.RenderTarget[0].BlendEnable = TRUE;
    bd.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
    bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    st.device->CreateBlendState(&bd, &st.blendPremul);

    D3D11_BLEND_DESC ad{};
    ad.RenderTarget[0].BlendEnable = TRUE;
    ad.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
    ad.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
    ad.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    ad.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    ad.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
    ad.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    ad.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    st.device->CreateBlendState(&ad, &st.blendAdditive);

    D3D11_BLEND_DESC sc{};
    sc.RenderTarget[0].BlendEnable = TRUE;
    sc.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
    sc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_COLOR;
    sc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    sc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    sc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    sc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    sc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    st.device->CreateBlendState(&sc, &st.blendScreen);

    D3D11_BLEND_DESC mb{};
    mb.RenderTarget[0].BlendEnable = TRUE;
    mb.RenderTarget[0].SrcBlend = D3D11_BLEND_DEST_COLOR;
    mb.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    mb.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    mb.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    mb.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    mb.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    mb.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    st.device->CreateBlendState(&mb, &st.blendMultiply);

    D3D11_BLEND_DESC rp{};
    rp.RenderTarget[0].BlendEnable = FALSE;
    rp.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    st.device->CreateBlendState(&rp, &st.blendReplace);

    D3D11_RASTERIZER_DESC rd{};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    st.device->CreateRasterizerState(&rd, &st.raster);

    D3D11_DEPTH_STENCIL_DESC dd{};
    dd.DepthEnable = FALSE;
    st.device->CreateDepthStencilState(&dd, &st.depthOff);

    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    st.device->CreateSamplerState(&sd, &st.linearClamp);

    D3D11_BUFFER_DESC cbd{};
    cbd.ByteWidth = sizeof(FrameConstants);
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    st.device->CreateBuffer(&cbd, nullptr, &st.frameCB);

    cbd.ByteWidth = sizeof(BlurConstants);
    st.device->CreateBuffer(&cbd, nullptr, &st.blurCB);

    cbd.ByteWidth = sizeof(BloomConstants);
    st.device->CreateBuffer(&cbd, nullptr, &st.bloomCB);

    cbd.ByteWidth = sizeof(DrawConstants);
    st.device->CreateBuffer(&cbd, nullptr, &st.drawCB);

    st.drawRingCap = 1024;
    cbd.ByteWidth = st.drawRingCap * 256u;
    st.device->CreateBuffer(&cbd, nullptr, &st.drawRingCB);

    cbd.ByteWidth = (sizeof(ShaderCallConstants) + 15u) & ~15u;
    st.device->CreateBuffer(&cbd, nullptr, &st.shaderCB);

    cbd.ByteWidth = 16;
    st.device->CreateBuffer(&cbd, nullptr, &st.layerCB);

    return st.quadVS && st.quadSolidPS && st.quadSolidNBPS && st.quadShadowPS &&
           st.quadInsetPS && st.quadImagePS && st.quadBackdropPS &&
           st.glyphVS && st.glyphPS && st.triVS && st.triPS && st.triLayout &&
           st.fullVS && st.shaderBoxVS && st.layerCompPS;
}

void releaseD3D11Pipelines(D3D11State& st) {
    auto rel = [](auto*& p) { if (p) { p->Release(); p = nullptr; } };
    rel(st.quadBuf); rel(st.quadSrv); st.quadCap = 0;
    rel(st.glyphBuf); rel(st.glyphSrv); st.glyphCap = 0;
    rel(st.triBuf); st.triCap = 0;
    rel(st.frameCB); rel(st.blurCB); rel(st.bloomCB); rel(st.drawCB);
    rel(st.drawRingCB); st.drawRingCap = 0; st.drawRingCursor = 0;
    rel(st.shaderCB); rel(st.layerCB);
    rel(st.linearClamp); rel(st.depthOff); rel(st.raster);
    rel(st.blendPremul); rel(st.blendAdditive); rel(st.blendScreen); rel(st.blendMultiply); rel(st.blendReplace);
    rel(st.triLayout);
    rel(st.quadVS); rel(st.quadSolidPS); rel(st.quadSolidNBPS);
    rel(st.quadShadowPS); rel(st.quadInsetPS); rel(st.quadImagePS); rel(st.quadBackdropPS);
    rel(st.glyphVS); rel(st.glyphPS);
    rel(st.triVS); rel(st.triPS);
    rel(st.fullVS); rel(st.shaderBoxVS);
    rel(st.blurDownPS); rel(st.blurUpPS);
    rel(st.bloomThreshPS); rel(st.bloomCompPS); rel(st.layerCompPS);
}

}

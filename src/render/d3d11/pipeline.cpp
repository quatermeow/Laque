#include "render/d3d11/internal.h"
#include "render/d3d11/postshaders.h"
#include "render/d3d11/shaders.h"
#include "render/d3d11/textshaders.h"
#include <d3dcompiler.h>
#include <cstring>

namespace laque {

namespace {

ID3DBlob* compileHlsl(const char* src, const char* entry, const char* target) {
    ID3DBlob* code = nullptr;
    ID3DBlob* err = nullptr;
    HRESULT hr = D3DCompile(
        src, std::strlen(src), nullptr, nullptr, nullptr,
        entry, target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &err);
    if (err) err->Release();
    if (FAILED(hr)) {
        if (code) code->Release();
        return nullptr;
    }
    return code;
}

}

bool initD3D11Pipelines(D3D11State& st) {
    ID3DBlob* qvs = compileHlsl(kQuadShaderSrc, "vsMain", "vs_5_0");
    ID3DBlob* qps = compileHlsl(kQuadShaderSrc, "psMain", "ps_5_0");
    ID3DBlob* gvs = compileHlsl(kGlyphShaderSrc, "vsMain", "vs_5_0");
    ID3DBlob* gps = compileHlsl(kGlyphShaderSrc, "psMain", "ps_5_0");
    ID3DBlob* tvs = compileHlsl(kTriShaderSrc, "vsMain", "vs_5_0");
    ID3DBlob* tps = compileHlsl(kTriShaderSrc, "psMain", "ps_5_0");
    ID3DBlob* fvs = compileHlsl(kBlurShaderSrc, "vsFull", "vs_5_0");
    ID3DBlob* bpsD = compileHlsl(kBlurShaderSrc, "psDown", "ps_5_0");
    ID3DBlob* bpsU = compileHlsl(kBlurShaderSrc, "psUp", "ps_5_0");
    ID3DBlob* svs = compileHlsl(kShaderBoxVSSrc, "vsShaderBox", "vs_5_0");
    ID3DBlob* blT = compileHlsl(kBloomShaderSrc, "psThreshold", "ps_5_0");
    ID3DBlob* blC = compileHlsl(kBloomShaderSrc, "psComposite", "ps_5_0");
    ID3DBlob* lcP = compileHlsl(kLayerCompShaderSrc, "psLayerComp", "ps_5_0");

    if (!qvs || !qps || !gvs || !gps || !tvs || !tps || !fvs || !bpsD || !bpsU || !svs || !blT || !blC || !lcP) {
        auto relB = [](ID3DBlob* b) { if (b) b->Release(); };
        relB(qvs); relB(qps); relB(gvs); relB(gps);
        relB(tvs); relB(tps); relB(fvs); relB(bpsD); relB(bpsU);
        relB(svs); relB(blT); relB(blC); relB(lcP);
        return false;
    }

    st.device->CreateVertexShader(qvs->GetBufferPointer(), qvs->GetBufferSize(), nullptr, &st.quadVS);
    st.device->CreatePixelShader(qps->GetBufferPointer(), qps->GetBufferSize(), nullptr, &st.quadPS);
    st.device->CreateVertexShader(gvs->GetBufferPointer(), gvs->GetBufferSize(), nullptr, &st.glyphVS);
    st.device->CreatePixelShader(gps->GetBufferPointer(), gps->GetBufferSize(), nullptr, &st.glyphPS);
    st.device->CreateVertexShader(tvs->GetBufferPointer(), tvs->GetBufferSize(), nullptr, &st.triVS);
    st.device->CreatePixelShader(tps->GetBufferPointer(), tps->GetBufferSize(), nullptr, &st.triPS);
    st.device->CreateVertexShader(fvs->GetBufferPointer(), fvs->GetBufferSize(), nullptr, &st.fullVS);
    st.device->CreatePixelShader(bpsD->GetBufferPointer(), bpsD->GetBufferSize(), nullptr, &st.blurDownPS);
    st.device->CreatePixelShader(bpsU->GetBufferPointer(), bpsU->GetBufferSize(), nullptr, &st.blurUpPS);
    st.device->CreateVertexShader(svs->GetBufferPointer(), svs->GetBufferSize(), nullptr, &st.shaderBoxVS);
    st.device->CreatePixelShader(blT->GetBufferPointer(), blT->GetBufferSize(), nullptr, &st.bloomThreshPS);
    st.device->CreatePixelShader(blC->GetBufferPointer(), blC->GetBufferSize(), nullptr, &st.bloomCompPS);
    st.device->CreatePixelShader(lcP->GetBufferPointer(), lcP->GetBufferSize(), nullptr, &st.layerCompPS);

    D3D11_INPUT_ELEMENT_DESC layout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR", 0, DXGI_FORMAT_R32_UINT, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 2, DXGI_FORMAT_R32_FLOAT, 0, 44, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    st.device->CreateInputLayout(layout, 5, tvs->GetBufferPointer(), tvs->GetBufferSize(), &st.triLayout);

    qvs->Release(); qps->Release();
    gvs->Release(); gps->Release();
    tvs->Release(); tps->Release();
    fvs->Release(); bpsD->Release(); bpsU->Release();
    svs->Release(); blT->Release(); blC->Release(); lcP->Release();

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

    cbd.ByteWidth = (sizeof(ShaderCallConstants) + 15u) & ~15u;
    st.device->CreateBuffer(&cbd, nullptr, &st.shaderCB);

    cbd.ByteWidth = 16;
    st.device->CreateBuffer(&cbd, nullptr, &st.layerCB);

    return st.quadVS && st.quadPS && st.glyphVS && st.glyphPS && st.triVS && st.triPS && st.triLayout && st.shaderBoxVS && st.layerCompPS;
}

void releaseD3D11Pipelines(D3D11State& st) {
    auto rel = [](auto*& p) { if (p) { p->Release(); p = nullptr; } };
    rel(st.quadBuf); rel(st.quadSrv); st.quadCap = 0;
    rel(st.glyphBuf); rel(st.glyphSrv); st.glyphCap = 0;
    rel(st.triBuf); st.triCap = 0;
    rel(st.frameCB); rel(st.blurCB); rel(st.bloomCB); rel(st.drawCB); rel(st.shaderCB); rel(st.layerCB);
    rel(st.linearClamp); rel(st.depthOff); rel(st.raster);
    rel(st.blendPremul); rel(st.blendAdditive); rel(st.blendScreen); rel(st.blendMultiply); rel(st.blendReplace);
    rel(st.triLayout);
    rel(st.quadVS); rel(st.quadPS);
    rel(st.glyphVS); rel(st.glyphPS);
    rel(st.triVS); rel(st.triPS);
    rel(st.fullVS); rel(st.shaderBoxVS);
    rel(st.blurDownPS); rel(st.blurUpPS);
    rel(st.bloomThreshPS); rel(st.bloomCompPS); rel(st.layerCompPS);
}

}

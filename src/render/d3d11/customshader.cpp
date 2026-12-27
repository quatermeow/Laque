#include "render/d3d11/internal.h"
#include "render/d3d11/postshaders.h"
#include <d3dcompiler.h>
#include <cstring>

namespace laque {

ShaderId createD3D11Shader(D3D11State& st, Str hlslPixelSrc, Str entry) {
    st.lastShaderError.clear();
    if (!st.device || hlslPixelSrc.empty()) return kNoShader;

    std::string full;
    bool hasMain = hlslPixelSrc.find("psMain(") != Str::npos;
    if (!hasMain) {
        full.reserve(std::strlen(kCustomShaderPrelude) + hlslPixelSrc.size() + 4);
        full.append(kCustomShaderPrelude);
        full.append("\n");
        full.append(hlslPixelSrc);
    } else {
        full.assign(hlslPixelSrc);
    }

    std::string ep = entry.empty() ? std::string("psMain") : std::string(entry);
    ID3DBlob* code = nullptr;
    ID3DBlob* err = nullptr;
    HRESULT hr = D3DCompile(
        full.data(), full.size(), nullptr, nullptr, nullptr,
        ep.c_str(), "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &err);
    if (err) {
        st.lastShaderError.assign(static_cast<const char*>(err->GetBufferPointer()), err->GetBufferSize());
        err->Release();
    }
    if (FAILED(hr) || !code) {
        if (code) code->Release();
        return kNoShader;
    }

    ID3D11PixelShader* ps = nullptr;
    hr = st.device->CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &ps);
    code->Release();
    if (FAILED(hr) || !ps) return kNoShader;

    for (size_t i = 0; i < st.shaders.size(); ++i) {
        if (!st.shaders[i].ps) {
            st.shaders[i].ps = ps;
            return static_cast<ShaderId>(i + 1);
        }
    }
    st.shaders.push_back({ ps });
    return static_cast<ShaderId>(st.shaders.size());
}

void destroyD3D11Shader(D3D11State& st, ShaderId shader) {
    if (shader == kNoShader || shader > st.shaders.size()) return;
    if (st.shaders[shader - 1].ps) {
        st.shaders[shader - 1].ps->Release();
        st.shaders[shader - 1].ps = nullptr;
    }
}

void drawD3D11CustomShader(D3D11State& st, const ShaderCall& call) {
    if (!st.ctx || !st.shaderBoxVS || call.shader == kNoShader || call.shader > st.shaders.size()) return;
    ID3D11PixelShader* ps = st.shaders[call.shader - 1].ps;
    if (!ps) return;

    D3D11_MAPPED_SUBRESOURCE m{};
    if (SUCCEEDED(st.ctx->Map(st.shaderCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        ShaderCallConstants sc{};
        sc.rectX = call.rect.x;
        sc.rectY = call.rect.y;
        sc.rectW = call.rect.w;
        sc.rectH = call.rect.h;
        sc.clipX = call.clip.x;
        sc.clipY = call.clip.y;
        sc.clipW = call.clip.w;
        sc.clipH = call.clip.h;
        sc.clipRadTL = call.clipRad.x;
        sc.clipRadTR = call.clipRad.y;
        sc.clipRadBR = call.clipRad.z;
        sc.clipRadBL = call.clipRad.w;
        sc.radTL = call.radius.x;
        sc.radTR = call.radius.y;
        sc.radBR = call.radius.z;
        sc.radBL = call.radius.w;
        sc.opacity = call.opacity;
        sc.emissive = call.emissive;
        sc.p0 = call.params.p0;
        sc.p1 = call.params.p1;
        sc.p2 = call.params.p2;
        sc.p3 = call.params.p3;
        *static_cast<ShaderCallConstants*>(m.pData) = sc;
        st.ctx->Unmap(st.shaderCB, 0);
    }

    st.ctx->IASetInputLayout(nullptr);
    st.ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    st.ctx->VSSetShader(st.shaderBoxVS, nullptr, 0);
    st.ctx->PSSetShader(ps, nullptr, 0);
    st.ctx->VSSetConstantBuffers(0, 1, &st.frameCB);
    st.ctx->VSSetConstantBuffers(1, 1, &st.shaderCB);
    st.ctx->PSSetConstantBuffers(0, 1, &st.frameCB);
    st.ctx->PSSetConstantBuffers(1, 1, &st.shaderCB);
    ID3D11ShaderResourceView* srvs[3] = {
        st.blurValid ? st.sceneSrv : nullptr,
        st.blurValid ? st.blurOutSrv[2] : nullptr,
        call.texId != kNoTexture ? getD3D11TextureSrv(st, call.texId) : nullptr,
    };
    st.ctx->PSSetShaderResources(0, 3, srvs);
    st.ctx->Draw(6, 0);
    ID3D11ShaderResourceView* nullSrvs[3] = { nullptr, nullptr, nullptr };
    st.ctx->PSSetShaderResources(0, 3, nullSrvs);
}

void releaseAllD3D11Shaders(D3D11State& st) {
    for (auto& s : st.shaders) {
        if (s.ps) s.ps->Release();
    }
    st.shaders.clear();
}

}

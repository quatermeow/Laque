#include "render/d3d11/internal.h"
#include "render/png.h"
#include <vector>

namespace laque {

namespace {

TextureId storeTexture(D3D11State& st, TextureSlot slot) {
    for (size_t i = 0; i < st.textures.size(); ++i) {
        if (!st.textures[i].tex) {
            st.textures[i] = slot;
            return static_cast<TextureId>(i + 1);
        }
    }
    st.textures.push_back(slot);
    return static_cast<TextureId>(st.textures.size());
}

}

TextureId createD3D11TextureRgba(D3D11State& st, u32 width, u32 height, const u8* rgba) {
    if (!st.device || !st.ctx || width == 0 || height == 0 || !rgba) return kNoTexture;

    D3D11_TEXTURE2D_DESC td{};
    td.Width = width;
    td.Height = height;
    td.MipLevels = 0;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    td.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;

    ID3D11Texture2D* tex = nullptr;
    if (FAILED(st.device->CreateTexture2D(&td, nullptr, &tex)) || !tex) return kNoTexture;
    st.ctx->UpdateSubresource(tex, 0, nullptr, rgba, width * 4u, 0);

    D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
    sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    sd.Texture2D.MostDetailedMip = 0;
    sd.Texture2D.MipLevels = static_cast<UINT>(-1);
    ID3D11ShaderResourceView* srv = nullptr;
    if (FAILED(st.device->CreateShaderResourceView(tex, &sd, &srv)) || !srv) {
        tex->Release();
        return kNoTexture;
    }
    st.ctx->GenerateMips(srv);
    return storeTexture(st, { tex, srv, width, height, false, false });
}

bool updateD3D11TextureRgba(D3D11State& st, TextureId tex, u32 width, u32 height, const u8* rgba) {
    if (!st.device || !st.ctx || tex == kNoTexture || tex > st.textures.size() || !rgba || width == 0 || height == 0) {
        return false;
    }
    TextureSlot& s = st.textures[tex - 1];
    if (!s.tex || !s.srv || s.width != width || s.height != height || !s.dynamicSingleMip || s.isFloat) {
        D3D11_TEXTURE2D_DESC td{};
        td.Width = width;
        td.Height = height;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;

        ID3D11Texture2D* nTex = nullptr;
        if (FAILED(st.device->CreateTexture2D(&td, nullptr, &nTex)) || !nTex) return false;
        D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        sd.Texture2D.MostDetailedMip = 0;
        sd.Texture2D.MipLevels = 1;
        ID3D11ShaderResourceView* nSrv = nullptr;
        if (FAILED(st.device->CreateShaderResourceView(nTex, &sd, &nSrv)) || !nSrv) {
            nTex->Release();
            return false;
        }
        if (s.srv) s.srv->Release();
        if (s.tex) s.tex->Release();
        s = { nTex, nSrv, width, height, true, false };
    }
    st.ctx->UpdateSubresource(s.tex, 0, nullptr, rgba, width * 4u, 0);
    return true;
}

TextureId createD3D11TextureFloat(D3D11State& st, u32 width, u32 height, const f32* rgba) {
    if (!st.device || !st.ctx || width == 0 || height == 0 || !rgba) return kNoTexture;
    D3D11_TEXTURE2D_DESC td{};
    td.Width = width;
    td.Height = height;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA init{};
    init.pSysMem = rgba;
    init.SysMemPitch = width * 16u;
    ID3D11Texture2D* tex = nullptr;
    if (FAILED(st.device->CreateTexture2D(&td, &init, &tex)) || !tex) return kNoTexture;

    D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
    sd.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    sd.Texture2D.MostDetailedMip = 0;
    sd.Texture2D.MipLevels = 1;
    ID3D11ShaderResourceView* srv = nullptr;
    if (FAILED(st.device->CreateShaderResourceView(tex, &sd, &srv)) || !srv) {
        tex->Release();
        return kNoTexture;
    }
    return storeTexture(st, { tex, srv, width, height, true, true });
}

bool updateD3D11TextureFloat(D3D11State& st, TextureId tex, u32 width, u32 height, const f32* rgba) {
    if (!st.device || !st.ctx || tex == kNoTexture || tex > st.textures.size() || !rgba || width == 0 || height == 0) {
        return false;
    }
    TextureSlot& s = st.textures[tex - 1];
    if (!s.tex || !s.srv || s.width != width || s.height != height || !s.isFloat) {
        D3D11_TEXTURE2D_DESC td{};
        td.Width = width;
        td.Height = height;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;

        ID3D11Texture2D* nTex = nullptr;
        if (FAILED(st.device->CreateTexture2D(&td, nullptr, &nTex)) || !nTex) return false;
        D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
        sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        sd.Texture2D.MostDetailedMip = 0;
        sd.Texture2D.MipLevels = 1;
        ID3D11ShaderResourceView* nSrv = nullptr;
        if (FAILED(st.device->CreateShaderResourceView(nTex, &sd, &nSrv)) || !nSrv) {
            nTex->Release();
            return false;
        }
        if (s.srv) s.srv->Release();
        if (s.tex) s.tex->Release();
        s = { nTex, nSrv, width, height, true, true };
    }
    st.ctx->UpdateSubresource(s.tex, 0, nullptr, rgba, width * 16u, 0);
    return true;
}

TextureId loadD3D11Texture(D3D11State& st, Str path) {
    if (!st.device || path.empty()) return kNoTexture;
    u32 w = 0, h = 0;
    std::vector<u8> pixels;
    if (!loadImageRgba(path, w, h, pixels)) return kNoTexture;
    return createD3D11TextureRgba(st, w, h, pixels.data());
}

TextureId loadD3D11TextureFromMemory(D3D11State& st, Span<const u8> data) {
    if (!st.device || !data.ptr || data.count == 0) return kNoTexture;
    u32 w = 0, h = 0;
    std::vector<u8> pixels;
    if (!loadImageRgbaFromMemory(data, w, h, pixels)) return kNoTexture;
    return createD3D11TextureRgba(st, w, h, pixels.data());
}

Vec2 getD3D11TextureSize(const D3D11State& st, TextureId tex) {
    if (tex == kNoTexture || tex > st.textures.size()) return {};
    const TextureSlot& s = st.textures[tex - 1];
    return { static_cast<f32>(s.width), static_cast<f32>(s.height) };
}

ID3D11ShaderResourceView* getD3D11TextureSrv(const D3D11State& st, TextureId tex) {
    if (tex == kNoTexture || tex > st.textures.size()) return nullptr;
    return st.textures[tex - 1].srv;
}

void destroyD3D11Texture(D3D11State& st, TextureId tex) {
    if (tex == kNoTexture || tex > st.textures.size()) return;
    TextureSlot& s = st.textures[tex - 1];
    if (s.srv) { s.srv->Release(); s.srv = nullptr; }
    if (s.tex) { s.tex->Release(); s.tex = nullptr; }
    s.width = 0;
    s.height = 0;
}

void releaseAllD3D11Textures(D3D11State& st) {
    for (auto& s : st.textures) {
        if (s.srv) s.srv->Release();
        if (s.tex) s.tex->Release();
    }
    st.textures.clear();
}

}

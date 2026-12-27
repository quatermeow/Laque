#include "render/d3d11/internal.h"
#include <wincodec.h>
#include <vector>

namespace laque {

namespace {

std::wstring toWidePath(Str s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), len);
    return out;
}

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
    return storeTexture(st, { tex, srv, width, height });
}

TextureId loadD3D11Texture(D3D11State& st, Str path) {
    if (!st.device || path.empty()) return kNoTexture;
    std::wstring wpath = toWidePath(path);
    if (wpath.empty()) return kNoTexture;

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IWICImagingFactory* wic = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic));
    if (FAILED(hr) || !wic) return kNoTexture;

    IWICBitmapDecoder* decoder = nullptr;
    hr = wic->CreateDecoderFromFilename(wpath.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder);
    if (FAILED(hr) || !decoder) {
        wic->Release();
        return kNoTexture;
    }

    IWICBitmapFrameDecode* frame = nullptr;
    hr = decoder->GetFrame(0, &frame);
    if (FAILED(hr) || !frame) {
        decoder->Release();
        wic->Release();
        return kNoTexture;
    }

    IWICFormatConverter* conv = nullptr;
    hr = wic->CreateFormatConverter(&conv);
    if (FAILED(hr) || !conv) {
        frame->Release();
        decoder->Release();
        wic->Release();
        return kNoTexture;
    }

    hr = conv->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
    UINT w = 0;
    UINT h = 0;
    if (SUCCEEDED(hr)) hr = conv->GetSize(&w, &h);
    std::vector<u8> pixels;
    if (SUCCEEDED(hr) && w > 0 && h > 0) {
        pixels.resize(static_cast<size_t>(w) * h * 4u);
        hr = conv->CopyPixels(nullptr, w * 4u, static_cast<UINT>(pixels.size()), pixels.data());
    }

    conv->Release();
    frame->Release();
    decoder->Release();
    wic->Release();
    if (FAILED(hr) || pixels.empty()) return kNoTexture;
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

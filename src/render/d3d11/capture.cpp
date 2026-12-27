#include "render/d3d11/internal.h"
#include "core/str.h"

#include <wincodec.h>
#include <vector>

namespace laque {

bool saveD3D11Snapshot(D3D11State& st, Str path) {
    if (!st.device || !st.ctx || !st.backBuf) return false;

    D3D11_TEXTURE2D_DESC td{};
    st.backBuf->GetDesc(&td);
    td.Usage = D3D11_USAGE_STAGING;
    td.BindFlags = 0;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    td.MiscFlags = 0;

    ID3D11Texture2D* staging = nullptr;
    if (FAILED(st.device->CreateTexture2D(&td, nullptr, &staging)) || !staging) return false;

    st.ctx->CopyResource(staging, st.backBuf);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(st.ctx->Map(staging, 0, D3D11_MAP_READ, 0, &mapped))) {
        staging->Release();
        return false;
    }

    std::vector<u8> pixels(static_cast<size_t>(td.Width) * td.Height * 4u);
    for (u32 y = 0; y < td.Height; ++y) {
        const u8* src = static_cast<const u8*>(mapped.pData) + static_cast<size_t>(y) * mapped.RowPitch;
        u8* dst = pixels.data() + static_cast<size_t>(y) * td.Width * 4u;
        for (u32 x = 0; x < td.Width; ++x) {
            dst[x * 4u + 0u] = src[x * 4u + 0u];
            dst[x * 4u + 1u] = src[x * 4u + 1u];
            dst[x * 4u + 2u] = src[x * 4u + 2u];
            dst[x * 4u + 3u] = 255u;
        }
    }
    st.ctx->Unmap(staging, 0);
    staging->Release();

    HRESULT comHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IWICImagingFactory* wic = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic));
    if (FAILED(hr) || !wic) {
        if (SUCCEEDED(comHr)) CoUninitialize();
        return false;
    }

    bool ok = false;
    IWICStream* stream = nullptr;
    if (SUCCEEDED(wic->CreateStream(&stream)) && stream) {
        std::wstring wp = utf8ToWide(path);
        if (SUCCEEDED(stream->InitializeFromFilename(wp.c_str(), GENERIC_WRITE))) {
            IWICBitmapEncoder* enc = nullptr;
            if (SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) && enc) {
                if (SUCCEEDED(enc->Initialize(stream, WICBitmapEncoderNoCache))) {
                    IWICBitmapFrameEncode* frame = nullptr;
                    if (SUCCEEDED(enc->CreateNewFrame(&frame, nullptr)) && frame) {
                        if (SUCCEEDED(frame->Initialize(nullptr))) {
                            frame->SetSize(td.Width, td.Height);
                            WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
                            frame->SetPixelFormat(&fmt);
                            if (SUCCEEDED(frame->WritePixels(td.Height, td.Width * 4u, static_cast<UINT>(pixels.size()), pixels.data()))) {
                                ok = SUCCEEDED(frame->Commit()) && SUCCEEDED(enc->Commit());
                            }
                        }
                        frame->Release();
                    }
                }
                enc->Release();
            }
        }
        stream->Release();
    }
    wic->Release();
    if (SUCCEEDED(comHr)) CoUninitialize();
    return ok;
}

}

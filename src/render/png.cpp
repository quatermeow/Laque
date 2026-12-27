#include "render/png.h"
#include "core/str.h"

#include <vector>
#include <wincodec.h>
#include <windows.h>

namespace laque {

bool writePngBgra(Str path, u32 width, u32 height, const u8* bgra, u32 rowPitch) {
    if (path.empty() || width == 0 || height == 0 || !bgra || rowPitch < width * 4u) return false;

    HRESULT comHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IWICImagingFactory* wic = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic));
    if (FAILED(hr) || !wic) {
        if (SUCCEEDED(comHr)) CoUninitialize();
        return false;
    }

    std::vector<u8> packed(static_cast<size_t>(width) * height * 4u);
    for (u32 y = 0; y < height; ++y) {
        const u8* src = bgra + static_cast<size_t>(y) * rowPitch;
        u8* dst = packed.data() + static_cast<size_t>(y) * width * 4u;
        for (u32 x = 0; x < width; ++x) {
            dst[x * 4u + 0u] = src[x * 4u + 0u];
            dst[x * 4u + 1u] = src[x * 4u + 1u];
            dst[x * 4u + 2u] = src[x * 4u + 2u];
            dst[x * 4u + 3u] = 255u;
        }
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
                            frame->SetSize(width, height);
                            WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
                            frame->SetPixelFormat(&fmt);
                            if (SUCCEEDED(frame->WritePixels(height, width * 4u, static_cast<UINT>(packed.size()), packed.data()))) {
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

bool writePngRgba(Str path, u32 width, u32 height, const u8* rgba, u32 rowPitch, bool flipY) {
    if (!rgba || width == 0 || height == 0 || rowPitch < width * 4u) return false;
    std::vector<u8> bgra(static_cast<size_t>(width) * height * 4u);
    for (u32 y = 0; y < height; ++y) {
        u32 sy = flipY ? (height - 1u - y) : y;
        const u8* src = rgba + static_cast<size_t>(sy) * rowPitch;
        u8* dst = bgra.data() + static_cast<size_t>(y) * width * 4u;
        for (u32 x = 0; x < width; ++x) {
            dst[x * 4u + 0u] = src[x * 4u + 2u];
            dst[x * 4u + 1u] = src[x * 4u + 1u];
            dst[x * 4u + 2u] = src[x * 4u + 0u];
            dst[x * 4u + 3u] = 255u;
        }
    }
    return writePngBgra(path, width, height, bgra.data(), width * 4u);
}

bool loadImageRgba(Str path, u32& outW, u32& outH, std::vector<u8>& outRgba) {
    outW = 0;
    outH = 0;
    outRgba.clear();
    if (path.empty()) return false;
    std::wstring wpath = utf8ToWide(path);
    if (wpath.empty()) return false;

    HRESULT comHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IWICImagingFactory* wic = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic));
    if (FAILED(hr) || !wic) {
        if (SUCCEEDED(comHr)) CoUninitialize();
        return false;
    }

    IWICBitmapDecoder* dec = nullptr;
    hr = wic->CreateDecoderFromFilename(wpath.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &dec);
    IWICBitmapFrameDecode* frame = nullptr;
    if (SUCCEEDED(hr) && dec) hr = dec->GetFrame(0, &frame);
    IWICFormatConverter* conv = nullptr;
    if (SUCCEEDED(hr) && frame) hr = wic->CreateFormatConverter(&conv);
    if (SUCCEEDED(hr) && conv) {
        hr = conv->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
    }
    UINT w = 0, h = 0;
    if (SUCCEEDED(hr) && conv) hr = conv->GetSize(&w, &h);
    if (SUCCEEDED(hr) && w > 0 && h > 0) {
        outRgba.resize(static_cast<size_t>(w) * h * 4u);
        hr = conv->CopyPixels(nullptr, w * 4u, static_cast<UINT>(outRgba.size()), outRgba.data());
        if (SUCCEEDED(hr)) {
            outW = w;
            outH = h;
        } else {
            outRgba.clear();
        }
    }
    if (conv) conv->Release();
    if (frame) frame->Release();
    if (dec) dec->Release();
    wic->Release();
    if (SUCCEEDED(comHr)) CoUninitialize();
    return outW > 0 && outH > 0 && !outRgba.empty();
}

bool loadImageRgbaFromMemory(Span<const u8> data, u32& outW, u32& outH, std::vector<u8>& outRgba) {
    outW = 0;
    outH = 0;
    outRgba.clear();
    if (!data.ptr || data.count == 0) return false;

    HRESULT comHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IWICImagingFactory* wic = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic));
    if (FAILED(hr) || !wic) {
        if (SUCCEEDED(comHr)) CoUninitialize();
        return false;
    }

    IWICStream* stream = nullptr;
    hr = wic->CreateStream(&stream);
    if (SUCCEEDED(hr) && stream) {
        hr = stream->InitializeFromMemory(const_cast<BYTE*>(data.ptr), static_cast<DWORD>(data.count));
    }
    IWICBitmapDecoder* dec = nullptr;
    if (SUCCEEDED(hr) && stream) {
        hr = wic->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, &dec);
    }
    IWICBitmapFrameDecode* frame = nullptr;
    if (SUCCEEDED(hr) && dec) hr = dec->GetFrame(0, &frame);
    IWICFormatConverter* conv = nullptr;
    if (SUCCEEDED(hr) && frame) hr = wic->CreateFormatConverter(&conv);
    if (SUCCEEDED(hr) && conv) {
        hr = conv->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
    }
    UINT w = 0, h = 0;
    if (SUCCEEDED(hr) && conv) hr = conv->GetSize(&w, &h);
    if (SUCCEEDED(hr) && w > 0 && h > 0) {
        outRgba.resize(static_cast<size_t>(w) * h * 4u);
        hr = conv->CopyPixels(nullptr, w * 4u, static_cast<UINT>(outRgba.size()), outRgba.data());
        if (SUCCEEDED(hr)) {
            outW = w;
            outH = h;
        } else {
            outRgba.clear();
        }
    }
    if (conv) conv->Release();
    if (frame) frame->Release();
    if (dec) dec->Release();
    if (stream) stream->Release();
    wic->Release();
    if (SUCCEEDED(comHr)) CoUninitialize();
    return outW > 0 && outH > 0 && !outRgba.empty();
}

}

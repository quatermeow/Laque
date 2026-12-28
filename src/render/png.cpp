#include "render/png.h"
#include "core/str.h"

#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#if defined(_WIN32)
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
    if (path.empty() || width == 0 || height == 0 || !rgba || rowPitch < width * 4u) return false;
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

namespace {

bool decodeWicRgba(IWICBitmapDecoder* dec, u32& outW, u32& outH, std::vector<u8>& outRgba) {
    IWICBitmapFrameDecode* frame = nullptr;
    if (FAILED(dec->GetFrame(0, &frame)) || !frame) return false;
    UINT w = 0, h = 0;
    frame->GetSize(&w, &h);
    if (w == 0 || h == 0) { frame->Release(); return false; }
    IWICImagingFactory* wic = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) || !wic) {
        frame->Release();
        return false;
    }
    IWICFormatConverter* conv = nullptr;
    bool ok = false;
    if (SUCCEEDED(wic->CreateFormatConverter(&conv)) && conv) {
        if (SUCCEEDED(conv->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
            outW = static_cast<u32>(w);
            outH = static_cast<u32>(h);
            outRgba.resize(static_cast<size_t>(outW) * outH * 4u);
            ok = SUCCEEDED(conv->CopyPixels(nullptr, outW * 4u, static_cast<UINT>(outRgba.size()), outRgba.data()));
        }
        conv->Release();
    }
    wic->Release();
    frame->Release();
    return ok;
}

}

bool loadImageRgba(Str path, u32& outW, u32& outH, std::vector<u8>& outRgba) {
    if (path.empty()) return false;
    HRESULT comHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IWICImagingFactory* wic = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) || !wic) {
        if (SUCCEEDED(comHr)) CoUninitialize();
        return false;
    }
    std::wstring wp = utf8ToWide(path);
    IWICBitmapDecoder* dec = nullptr;
    bool ok = false;
    if (SUCCEEDED(wic->CreateDecoderFromFilename(wp.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) && dec) {
        ok = decodeWicRgba(dec, outW, outH, outRgba);
        dec->Release();
    }
    wic->Release();
    if (SUCCEEDED(comHr)) CoUninitialize();
    return ok;
}

bool loadImageRgbaFromMemory(Span<const u8> data, u32& outW, u32& outH, std::vector<u8>& outRgba) {
    if (!data.ptr || data.count == 0) return false;
    HRESULT comHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IWICImagingFactory* wic = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) || !wic) {
        if (SUCCEEDED(comHr)) CoUninitialize();
        return false;
    }
    IWICStream* stream = nullptr;
    bool ok = false;
    if (SUCCEEDED(wic->CreateStream(&stream)) && stream) {
        if (SUCCEEDED(stream->InitializeFromMemory(const_cast<BYTE*>(data.ptr), static_cast<DWORD>(data.count)))) {
            IWICBitmapDecoder* dec = nullptr;
            if (SUCCEEDED(wic->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnDemand, &dec)) && dec) {
                ok = decodeWicRgba(dec, outW, outH, outRgba);
                dec->Release();
            }
        }
        stream->Release();
    }
    wic->Release();
    if (SUCCEEDED(comHr)) CoUninitialize();
    return ok;
}

}

#else

#include "render/pngcodec.h"

namespace laque {

bool writePngRgba(Str path, u32 width, u32 height, const u8* rgba, u32 rowPitch, bool flipY) {
    if (path.empty()) return false;
    std::vector<u8> png;
    if (!png::encodeRgba(width, height, rgba, rowPitch, flipY, png)) return false;
    std::string p(path);
    std::ofstream ofs(p, std::ios::binary);
    if (!ofs) return false;
    ofs.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    return static_cast<bool>(ofs);
}

bool writePngBgra(Str path, u32 width, u32 height, const u8* bgra, u32 rowPitch) {
    if (path.empty()) return false;
    std::vector<u8> png;
    if (!png::encodeBgra(width, height, bgra, rowPitch, png)) return false;
    std::string p(path);
    std::ofstream ofs(p, std::ios::binary);
    if (!ofs) return false;
    ofs.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    return static_cast<bool>(ofs);
}

bool loadImageRgba(Str path, u32& outW, u32& outH, std::vector<u8>& outRgba) {
    if (path.empty()) return false;
    std::string p(path);
    std::ifstream ifs(p, std::ios::binary | std::ios::ate);
    if (!ifs) return false;
    auto sz = ifs.tellg();
    if (sz <= 0 || sz > 64 * 1024 * 1024) return false;
    std::vector<u8> bytes(static_cast<size_t>(sz));
    ifs.seekg(0, std::ios::beg);
    if (!ifs.read(reinterpret_cast<char*>(bytes.data()), sz)) return false;
    return png::decodeRgba({ bytes.data(), static_cast<u32>(bytes.size()) }, outW, outH, outRgba);
}

bool loadImageRgbaFromMemory(Span<const u8> data, u32& outW, u32& outH, std::vector<u8>& outRgba) {
    return png::decodeRgba(data, outW, outH, outRgba);
}

}

#endif

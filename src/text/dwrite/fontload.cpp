#include "text/dwrite/internal.h"
#include <dwrite_1.h>
#include <dwrite_3.h>
#include <string>

namespace laque {

namespace {

std::wstring utf8ToWide(Str s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), len);
    return out;
}

DWRITE_FONT_WEIGHT toWeight(Weight w) {
    switch (w) {
    case Weight::Regular: return DWRITE_FONT_WEIGHT_REGULAR;
    case Weight::Medium: return DWRITE_FONT_WEIGHT_MEDIUM;
    case Weight::SemiBold: return DWRITE_FONT_WEIGHT_SEMI_BOLD;
    case Weight::Bold: return DWRITE_FONT_WEIGHT_BOLD;
    }
    return DWRITE_FONT_WEIGHT_REGULAR;
}

void fillSlotMetrics(IDWriteFontFace* face, FaceSlot& out) {
    DWRITE_FONT_METRICS fm{};
    face->GetMetrics(&fm);
    out.face = face;
    out.face1 = nullptr;
    face->QueryInterface(__uuidof(IDWriteFontFace1), reinterpret_cast<void**>(&out.face1));
    out.hasKerning = out.face1 && (out.face1->HasKerningPairs() != FALSE);
    out.unitsPerEm = fm.designUnitsPerEm > 0 ? static_cast<f32>(fm.designUnitsPerEm) : 2048.0f;
    out.ascentRatio = static_cast<f32>(fm.ascent) / out.unitsPerEm;
    out.descentRatio = static_cast<f32>(fm.descent) / out.unitsPerEm;
    out.capHeightRatio = fm.capHeight > 0 ? static_cast<f32>(fm.capHeight) / out.unitsPerEm : out.ascentRatio * 0.76f;
    out.lineGapRatio = static_cast<f32>(fm.lineGap) / out.unitsPerEm;
    out.attempted = true;
    out.custom = true;
}

}

bool loadDWriteFontFile(DWriteState& st, Str path, TextFamily slot) {
    if (!st.factory || path.empty()) return false;
    std::wstring wpath = utf8ToWide(path);
    if (wpath.empty()) return false;

    IDWriteFactory3* f3 = nullptr;
    if (FAILED(st.factory->QueryInterface(__uuidof(IDWriteFactory3), reinterpret_cast<void**>(&f3))) || !f3) {
        return false;
    }

    IDWriteFontFile* file = nullptr;
    HRESULT hr = f3->CreateFontFileReference(wpath.c_str(), nullptr, &file);
    if (FAILED(hr) || !file) {
        f3->Release();
        return false;
    }

    IDWriteFontSetBuilder* builder = nullptr;
    hr = f3->CreateFontSetBuilder(&builder);
    if (FAILED(hr) || !builder) {
        file->Release();
        f3->Release();
        return false;
    }

    BOOL isSupported = FALSE;
    DWRITE_FONT_FILE_TYPE fileType = DWRITE_FONT_FILE_TYPE_UNKNOWN;
    DWRITE_FONT_FACE_TYPE faceType = DWRITE_FONT_FACE_TYPE_UNKNOWN;
    UINT32 numFaces = 0;
    hr = file->Analyze(&isSupported, &fileType, &faceType, &numFaces);
    if (FAILED(hr) || !isSupported || numFaces == 0) {
        builder->Release();
        file->Release();
        f3->Release();
        return false;
    }

    IDWriteFontFaceReference* refs[16] = {};
    UINT32 added = 0;
    UINT32 limit = numFaces < 16 ? numFaces : 16;
    for (UINT32 i = 0; i < limit; ++i) {
        if (SUCCEEDED(f3->CreateFontFaceReference(file, i, DWRITE_FONT_SIMULATIONS_NONE, &refs[added])) && refs[added]) {
            builder->AddFontFaceReference(refs[added]);
            ++added;
        }
    }

    IDWriteFontSet* fontSet = nullptr;
    if (added > 0) hr = builder->CreateFontSet(&fontSet);
    IDWriteFontCollection1* col = nullptr;
    if (SUCCEEDED(hr) && fontSet) hr = f3->CreateFontCollectionFromFontSet(fontSet, &col);

    bool ok = false;
    if (SUCCEEDED(hr) && col && col->GetFontFamilyCount() > 0) {
        IDWriteFontFamily* fam = nullptr;
        if (SUCCEEDED(col->GetFontFamily(0, &fam)) && fam) {
            u32 famIdx = static_cast<u32>(slot) & 1u;
            for (u32 w = 0; w < 4; ++w) {
                IDWriteFont* font = nullptr;
                if (SUCCEEDED(fam->GetFirstMatchingFont(toWeight(static_cast<Weight>(w)), DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &font)) && font) {
                    IDWriteFontFace* face = nullptr;
                    if (SUCCEEDED(font->CreateFontFace(&face)) && face) {
                        if (st.faces[famIdx][w].face1) st.faces[famIdx][w].face1->Release();
                        if (st.faces[famIdx][w].face) st.faces[famIdx][w].face->Release();
                        fillSlotMetrics(face, st.faces[famIdx][w]);
                        if (st.italicFaces[famIdx][w].face1) st.italicFaces[famIdx][w].face1->Release();
                        if (st.italicFaces[famIdx][w].face) st.italicFaces[famIdx][w].face->Release();
                        st.italicFaces[famIdx][w] = st.faces[famIdx][w];
                        st.italicFaces[famIdx][w].face->AddRef();
                        if (st.italicFaces[famIdx][w].face1) st.italicFaces[famIdx][w].face1->AddRef();
                        ok = true;
                    }
                    font->Release();
                }
            }
            fam->Release();
        }
    }

    if (col) col->Release();
    if (fontSet) fontSet->Release();
    for (UINT32 i = 0; i < added; ++i) refs[i]->Release();
    builder->Release();
    file->Release();
    f3->Release();

    if (ok) {
        st.cache.clear();
        st.atlas.reset();
    }
    return ok;
}

bool loadDWriteFontMemory(DWriteState& st, Span<const u8> data, TextFamily slot) {
    if (!st.factory || !data.ptr || data.count == 0) return false;
    IDWriteFactory5* f5 = nullptr;
    if (FAILED(st.factory->QueryInterface(__uuidof(IDWriteFactory5), reinterpret_cast<void**>(&f5))) || !f5) {
        return false;
    }
    IDWriteInMemoryFontFileLoader* loader = nullptr;
    HRESULT hr = f5->CreateInMemoryFontFileLoader(&loader);
    if (FAILED(hr) || !loader) {
        f5->Release();
        return false;
    }
    hr = f5->RegisterFontFileLoader(loader);
    if (FAILED(hr)) {
        loader->Release();
        f5->Release();
        return false;
    }
    IDWriteFontFile* file = nullptr;
    hr = loader->CreateInMemoryFontFileReference(
        f5,
        data.ptr,
        static_cast<UINT32>(data.count),
        nullptr,
        &file);
    IDWriteFontSetBuilder1* builder = nullptr;
    if (SUCCEEDED(hr) && file) hr = f5->CreateFontSetBuilder(&builder);
    if (SUCCEEDED(hr) && builder) hr = builder->AddFontFile(file);
    IDWriteFontSet* fontSet = nullptr;
    if (SUCCEEDED(hr) && builder) hr = builder->CreateFontSet(&fontSet);
    IDWriteFontCollection1* col = nullptr;
    if (SUCCEEDED(hr) && fontSet) hr = f5->CreateFontCollectionFromFontSet(fontSet, &col);

    bool ok = false;
    if (SUCCEEDED(hr) && col && col->GetFontFamilyCount() > 0) {
        IDWriteFontFamily* fam = nullptr;
        if (SUCCEEDED(col->GetFontFamily(0, &fam)) && fam) {
            u32 famIdx = static_cast<u32>(slot) & 1u;
            for (u32 w = 0; w < 4; ++w) {
                IDWriteFont* font = nullptr;
                if (SUCCEEDED(fam->GetFirstMatchingFont(toWeight(static_cast<Weight>(w)), DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &font)) && font) {
                    IDWriteFontFace* face = nullptr;
                    if (SUCCEEDED(font->CreateFontFace(&face)) && face) {
                        if (st.faces[famIdx][w].face1) st.faces[famIdx][w].face1->Release();
                        if (st.faces[famIdx][w].face) st.faces[famIdx][w].face->Release();
                        fillSlotMetrics(face, st.faces[famIdx][w]);
                        if (st.italicFaces[famIdx][w].face1) st.italicFaces[famIdx][w].face1->Release();
                        if (st.italicFaces[famIdx][w].face) st.italicFaces[famIdx][w].face->Release();
                        st.italicFaces[famIdx][w] = st.faces[famIdx][w];
                        st.italicFaces[famIdx][w].face->AddRef();
                        if (st.italicFaces[famIdx][w].face1) st.italicFaces[famIdx][w].face1->AddRef();
                        ok = true;
                    }
                    font->Release();
                }
            }
            fam->Release();
        }
    }

    if (col) col->Release();
    if (fontSet) fontSet->Release();
    if (builder) builder->Release();
    if (file) file->Release();
    if (ok) {
        st.memLoaders.push_back(loader);
        st.cache.clear();
        st.atlas.reset();
    } else {
        f5->UnregisterFontFileLoader(loader);
        loader->Release();
    }
    f5->Release();
    return ok;
}

}

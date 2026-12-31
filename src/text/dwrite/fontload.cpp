#include "text/dwrite/internal.h"
#include "core/str.h"
#include <dwrite_3.h>
#include <memory>
#include <string>

namespace laque {

namespace {

DWRITE_FONT_WEIGHT toWeight(Weight w) {
    switch (w) {
    case Weight::Regular: return DWRITE_FONT_WEIGHT_REGULAR;
    case Weight::Medium: return DWRITE_FONT_WEIGHT_MEDIUM;
    case Weight::SemiBold: return DWRITE_FONT_WEIGHT_SEMI_BOLD;
    case Weight::Bold: return DWRITE_FONT_WEIGHT_BOLD;
    }
    return DWRITE_FONT_WEIGHT_REGULAR;
}

DWRITE_FONT_SIMULATIONS simFor(bool bold, bool italic) {
    DWRITE_FONT_SIMULATIONS sim = DWRITE_FONT_SIMULATIONS_NONE;
    if (bold) sim |= DWRITE_FONT_SIMULATIONS_BOLD;
    if (italic) sim |= DWRITE_FONT_SIMULATIONS_OBLIQUE;
    return sim;
}

void assignSlot(FaceSlot& dst, IDWriteFontFace* face, bool custom) {
    releaseFaceSlot(dst);
    fillDWriteSlotMetrics(face, dst, custom);
}

bool createFaceWithSim(DWriteState& st, IDWriteFontFace* base, DWRITE_FONT_SIMULATIONS sim, IDWriteFontFace*& out) {
    out = nullptr;
    if (!base || !st.factory) return false;
    UINT32 numFiles = 0;
    base->GetFiles(&numFiles, nullptr);
    if (numFiles == 0 || numFiles > 8) return false;
    IDWriteFontFile* files[8] = {};
    if (FAILED(base->GetFiles(&numFiles, files))) return false;
    DWRITE_FONT_FACE_TYPE type = base->GetType();
    UINT32 faceIdx = base->GetIndex();
    DWRITE_FONT_SIMULATIONS curSim = base->GetSimulations();
    HRESULT hr = st.factory->CreateFontFace(type, numFiles, files, faceIdx, curSim | sim, &out);
    for (UINT32 i = 0; i < numFiles; ++i) {
        if (files[i]) files[i]->Release();
    }
    return SUCCEEDED(hr) && out != nullptr;
}

bool applyFamilyToSlot(DWriteState& st, IDWriteFontFamily* fam, TextFamily slot, bool custom) {
    if (!fam) return false;
    u32 fi = static_cast<u32>(slot) & 1u;
    bool ok = false;
    for (u32 w = 0; w < 4; ++w) {
        Weight wt = static_cast<Weight>(w);
        IDWriteFont* nf = nullptr;
        if (SUCCEEDED(fam->GetFirstMatchingFont(toWeight(wt), DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &nf)) && nf) {
            IDWriteFontFace* nface = nullptr;
            if (SUCCEEDED(nf->CreateFontFace(&nface)) && nface) {
                if (w >= 2 && nf->GetWeight() < DWRITE_FONT_WEIGHT_SEMI_BOLD) {
                    IDWriteFontFace* bface = nullptr;
                    if (createFaceWithSim(st, nface, DWRITE_FONT_SIMULATIONS_BOLD, bface)) {
                        nface->Release();
                        nface = bface;
                    }
                }
                assignSlot(st.faces[fi][w], nface, custom);
                ok = true;
            }
            nf->Release();
        }
        IDWriteFont* itf = nullptr;
        if (SUCCEEDED(fam->GetFirstMatchingFont(toWeight(wt), DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_ITALIC, &itf)) && itf) {
            IDWriteFontFace* iface = nullptr;
            if (SUCCEEDED(itf->CreateFontFace(&iface)) && iface) {
                DWRITE_FONT_STYLE gotStyle = itf->GetStyle();
                DWRITE_FONT_SIMULATIONS extra = DWRITE_FONT_SIMULATIONS_NONE;
                if (gotStyle == DWRITE_FONT_STYLE_NORMAL) extra |= DWRITE_FONT_SIMULATIONS_OBLIQUE;
                if (w >= 2 && itf->GetWeight() < DWRITE_FONT_WEIGHT_SEMI_BOLD) extra |= DWRITE_FONT_SIMULATIONS_BOLD;
                if (extra != DWRITE_FONT_SIMULATIONS_NONE) {
                    IDWriteFontFace* sface = nullptr;
                    if (createFaceWithSim(st, iface, extra, sface)) {
                        iface->Release();
                        iface = sface;
                    }
                }
                assignSlot(st.italicFaces[fi][w], iface, custom);
                ok = true;
            }
            itf->Release();
        }
    }
    if (ok) {
        st.customSlot[fi] = custom;
        resetDWriteCaches(st, false);
    }
    return ok;
}

bool createFaceFromFileLegacy(DWriteState& st, const wchar_t* wpath, DWRITE_FONT_SIMULATIONS sim, IDWriteFontFace*& out) {
    out = nullptr;
    if (!st.factory || !wpath) return false;
    IDWriteFontFile* file = nullptr;
    HRESULT hr = st.factory->CreateFontFileReference(wpath, nullptr, &file);
    if (FAILED(hr) || !file) return false;
    BOOL supported = FALSE;
    DWRITE_FONT_FILE_TYPE ft = DWRITE_FONT_FILE_TYPE_UNKNOWN;
    DWRITE_FONT_FACE_TYPE fct = DWRITE_FONT_FACE_TYPE_UNKNOWN;
    UINT32 numFaces = 0;
    hr = file->Analyze(&supported, &ft, &fct, &numFaces);
    if (SUCCEEDED(hr) && supported && numFaces > 0) {
        IDWriteFontFile* arr[1] = { file };
        hr = st.factory->CreateFontFace(fct, 1, arr, 0, sim, &out);
    }
    file->Release();
    return SUCCEEDED(hr) && out != nullptr;
}

void fillMissingStylesFromBase(DWriteState& st, u32 fi, IDWriteFontFace* base) {
    for (u32 w = 0; w < 4; ++w) {
        bool boldSim = (w >= 2);
        IDWriteFontFace* nf = nullptr;
        if (createFaceWithSim(st, base, simFor(boldSim, false), nf)) {
            assignSlot(st.faces[fi][w], nf, true);
        } else {
            base->AddRef();
            assignSlot(st.faces[fi][w], base, true);
        }
        IDWriteFontFace* itf = nullptr;
        if (createFaceWithSim(st, base, simFor(boldSim, true), itf)) {
            assignSlot(st.italicFaces[fi][w], itf, true);
        } else {
            base->AddRef();
            assignSlot(st.italicFaces[fi][w], base, true);
        }
    }
    st.customSlot[fi] = true;
}

bool createCollectionFromMemory(DWriteState& st, Span<const u8> data, IDWriteFontCollection1*& outCol, void*& outLoader, IDWriteFontFace*& outFirstFace) {
    outCol = nullptr;
    outLoader = nullptr;
    outFirstFace = nullptr;
    if (!st.factory || !data.ptr || data.count == 0) return false;
    IDWriteFactory5* f5 = nullptr;
    if (FAILED(st.factory->QueryInterface(__uuidof(IDWriteFactory5), reinterpret_cast<void**>(&f5))) || !f5) {
        return false;
    }
    auto owned = std::make_unique<std::vector<u8>>(data.ptr, data.ptr + data.count);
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
        f5, owned->data(), static_cast<UINT32>(owned->size()), nullptr, &file);
    if (FAILED(hr) || !file) {
        f5->UnregisterFontFileLoader(loader);
        loader->Release();
        f5->Release();
        return false;
    }

    BOOL supported = FALSE;
    DWRITE_FONT_FILE_TYPE ft = DWRITE_FONT_FILE_TYPE_UNKNOWN;
    DWRITE_FONT_FACE_TYPE fct = DWRITE_FONT_FACE_TYPE_UNKNOWN;
    UINT32 numFaces = 0;
    hr = file->Analyze(&supported, &ft, &fct, &numFaces);
    if (FAILED(hr) || !supported || numFaces == 0) {
        file->Release();
        f5->UnregisterFontFileLoader(loader);
        loader->Release();
        f5->Release();
        return false;
    }

    IDWriteFontSetBuilder1* builder = nullptr;
    hr = f5->CreateFontSetBuilder(&builder);
    if (SUCCEEDED(hr) && builder) {
        hr = builder->AddFontFile(file);
        IDWriteFontSet* fontSet = nullptr;
        if (SUCCEEDED(hr)) hr = builder->CreateFontSet(&fontSet);
        if (SUCCEEDED(hr) && fontSet) {
            f5->CreateFontCollectionFromFontSet(fontSet, &outCol);
            fontSet->Release();
        }
        builder->Release();
    }

    if (!outCol || outCol->GetFontFamilyCount() == 0) {
        IDWriteFontFile* arr[1] = { file };
        f5->CreateFontFace(fct, 1, arr, 0, DWRITE_FONT_SIMULATIONS_NONE, &outFirstFace);
    }

    file->Release();
    f5->Release();

    if ((outCol && outCol->GetFontFamilyCount() > 0) || outFirstFace) {
        st.memBuffers.push_back(std::move(owned));
        st.memLoaders.push_back(loader);
        outLoader = loader;
        return true;
    }
    if (outCol) { outCol->Release(); outCol = nullptr; }
    IDWriteFactory* fac = st.factory;
    fac->UnregisterFontFileLoader(loader);
    loader->Release();
    return false;
}

}

void releaseFaceSlot(FaceSlot& s) {
    if (s.face1) { s.face1->Release(); s.face1 = nullptr; }
    if (s.face) { s.face->Release(); s.face = nullptr; }
    s.attempted = false;
    s.custom = false;
    s.hasKerning = false;
}

void fillDWriteSlotMetrics(IDWriteFontFace* face, FaceSlot& out, bool custom) {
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
    out.xHeightRatio = fm.xHeight > 0 ? static_cast<f32>(fm.xHeight) / out.unitsPerEm : out.capHeightRatio * 0.72f;
    out.lineGapRatio = static_cast<f32>(fm.lineGap) / out.unitsPerEm;
    out.underlinePosRatio = static_cast<f32>(fm.underlinePosition) / out.unitsPerEm;
    out.underlineThickRatio = fm.underlineThickness > 0 ? static_cast<f32>(fm.underlineThickness) / out.unitsPerEm : 0.06f;
    out.strikePosRatio = fm.strikethroughPosition > 0 ? static_cast<f32>(fm.strikethroughPosition) / out.unitsPerEm : out.xHeightRatio * 0.56f;
    out.strikeThickRatio = fm.strikethroughThickness > 0 ? static_cast<f32>(fm.strikethroughThickness) / out.unitsPerEm : 0.06f;
    out.attempted = true;
    out.custom = custom;
}

void clearDWriteFallbackCache(DWriteState& st) {
    auto* entries = st.fallbackCache.entries();
    u32 cap = st.fallbackCache.capacity();
    for (u32 i = 0; i < cap; ++i) {
        if (entries[i].used && entries[i].value.face) {
            entries[i].value.face->Release();
            entries[i].value.face = nullptr;
        }
    }
    st.fallbackCache.clear();
}

void resetDWriteCaches(DWriteState& st, bool clearFallback) {
    st.cache.clear();
    st.faceGlyphCache.clear();
    st.advanceCache.clear();
    st.kernCache.clear();
    st.shapeCache.clear();
    st.measureCache.clear();
    std::memset(st.asciiAdvValid, 0, sizeof(st.asciiAdvValid));
    if (clearFallback) clearDWriteFallbackCache(st);
    st.atlas.reset();
}

bool loadDWriteFontFile(DWriteState& st, Str path, TextFamily slot) {
    if (!st.factory || path.empty()) return false;
    std::wstring wpath = utf8ToWide(path);
    if (wpath.empty()) return false;
    u32 fi = static_cast<u32>(slot) & 1u;

    IDWriteFactory3* f3 = nullptr;
    if (SUCCEEDED(st.factory->QueryInterface(__uuidof(IDWriteFactory3), reinterpret_cast<void**>(&f3))) && f3) {
        IDWriteFontFile* file = nullptr;
        HRESULT hr = f3->CreateFontFileReference(wpath.c_str(), nullptr, &file);
        if (SUCCEEDED(hr) && file) {
            BOOL supported = FALSE;
            DWRITE_FONT_FILE_TYPE ft = DWRITE_FONT_FILE_TYPE_UNKNOWN;
            DWRITE_FONT_FACE_TYPE fct = DWRITE_FONT_FACE_TYPE_UNKNOWN;
            UINT32 numFaces = 0;
            hr = file->Analyze(&supported, &ft, &fct, &numFaces);
            if (SUCCEEDED(hr) && supported && numFaces > 0) {
                IDWriteFontSetBuilder* builder = nullptr;
                hr = f3->CreateFontSetBuilder(&builder);
                if (SUCCEEDED(hr) && builder) {
                    UINT32 limit = numFaces < 64u ? numFaces : 64u;
                    UINT32 added = 0;
                    for (UINT32 i = 0; i < limit; ++i) {
                        IDWriteFontFaceReference* ref = nullptr;
                        if (SUCCEEDED(f3->CreateFontFaceReference(file, i, DWRITE_FONT_SIMULATIONS_NONE, &ref)) && ref) {
                            builder->AddFontFaceReference(ref);
                            ref->Release();
                            ++added;
                        }
                    }
                    IDWriteFontSet* set = nullptr;
                    if (added > 0 && SUCCEEDED(builder->CreateFontSet(&set)) && set) {
                        IDWriteFontCollection1* col = nullptr;
                        if (SUCCEEDED(f3->CreateFontCollectionFromFontSet(set, &col)) && col) {
                            bool ok = false;
                            if (col->GetFontFamilyCount() > 0) {
                                IDWriteFontFamily* fam = nullptr;
                                if (SUCCEEDED(col->GetFontFamily(0, &fam)) && fam) {
                                    ok = applyFamilyToSlot(st, fam, slot, true);
                                    fam->Release();
                                }
                            }
                            col->Release();
                            set->Release();
                            builder->Release();
                            file->Release();
                            f3->Release();
                            if (ok) return true;
                            IDWriteFontFace* fallbackFace = nullptr;
                            if (createFaceFromFileLegacy(st, wpath.c_str(), DWRITE_FONT_SIMULATIONS_NONE, fallbackFace)) {
                                fillMissingStylesFromBase(st, fi, fallbackFace);
                                fallbackFace->Release();
                                resetDWriteCaches(st, false);
                                return true;
                            }
                            return false;
                        }
                        set->Release();
                    }
                    builder->Release();
                }
            }
            file->Release();
        }
        f3->Release();
    }

    IDWriteFontFace* face = nullptr;
    if (!createFaceFromFileLegacy(st, wpath.c_str(), DWRITE_FONT_SIMULATIONS_NONE, face)) return false;
    fillMissingStylesFromBase(st, fi, face);
    face->Release();
    resetDWriteCaches(st, false);
    return true;
}

bool loadDWriteFontStyled(DWriteState& st, Str path, TextFamily slot, Weight weight, bool italic) {
    if (!st.factory || path.empty()) return false;
    std::wstring wpath = utf8ToWide(path);
    if (wpath.empty()) return false;
    IDWriteFontFace* face = nullptr;
    if (!createFaceFromFileLegacy(st, wpath.c_str(), DWRITE_FONT_SIMULATIONS_NONE, face)) return false;
    u32 fi = static_cast<u32>(slot) & 1u;
    u32 wi = static_cast<u32>(weight) & 3u;
    FaceSlot& dst = italic ? st.italicFaces[fi][wi] : st.faces[fi][wi];
    assignSlot(dst, face, true);
    st.customSlot[fi] = true;
    resetDWriteCaches(st, false);
    return true;
}

bool loadDWriteFontMemory(DWriteState& st, Span<const u8> data, TextFamily slot) {
    IDWriteFontCollection1* col = nullptr;
    void* loader = nullptr;
    IDWriteFontFace* firstFace = nullptr;
    if (!createCollectionFromMemory(st, data, col, loader, firstFace)) return false;
    bool ok = false;
    if (col && col->GetFontFamilyCount() > 0) {
        IDWriteFontFamily* fam = nullptr;
        if (SUCCEEDED(col->GetFontFamily(0, &fam)) && fam) {
            ok = applyFamilyToSlot(st, fam, slot, true);
            fam->Release();
        }
    }
    if (!ok && firstFace) {
        u32 fi = static_cast<u32>(slot) & 1u;
        fillMissingStylesFromBase(st, fi, firstFace);
        resetDWriteCaches(st, false);
        ok = true;
    }
    if (firstFace) firstFace->Release();
    if (col) col->Release();
    return ok;
}

bool loadDWriteFontStyledMemory(DWriteState& st, Span<const u8> data, TextFamily slot, Weight weight, bool italic) {
    IDWriteFontCollection1* col = nullptr;
    void* loader = nullptr;
    IDWriteFontFace* firstFace = nullptr;
    if (!createCollectionFromMemory(st, data, col, loader, firstFace)) return false;
    IDWriteFontFace* useFace = nullptr;
    if (col && col->GetFontFamilyCount() > 0) {
        IDWriteFontFamily* fam = nullptr;
        if (SUCCEEDED(col->GetFontFamily(0, &fam)) && fam) {
            IDWriteFont* fnt = nullptr;
            DWRITE_FONT_STYLE fs = italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL;
            if (SUCCEEDED(fam->GetFirstMatchingFont(toWeight(weight), DWRITE_FONT_STRETCH_NORMAL, fs, &fnt)) && fnt) {
                fnt->CreateFontFace(&useFace);
                fnt->Release();
            }
            fam->Release();
        }
    }
    if (!useFace && firstFace) {
        useFace = firstFace;
        useFace->AddRef();
    }
    if (firstFace) firstFace->Release();
    if (col) col->Release();
    if (!useFace) return false;
    u32 fi = static_cast<u32>(slot) & 1u;
    u32 wi = static_cast<u32>(weight) & 3u;
    assignSlot(italic ? st.italicFaces[fi][wi] : st.faces[fi][wi], useFace, true);
    st.customSlot[fi] = true;
    resetDWriteCaches(st, false);
    return true;
}

bool loadDWriteFontFamily(DWriteState& st, Str familyName, TextFamily slot) {
    if (!st.sysFonts || familyName.empty()) return false;
    std::wstring wname = utf8ToWide(familyName);
    if (wname.empty()) return false;
    UINT32 idx = 0;
    BOOL exists = FALSE;
    if (FAILED(st.sysFonts->FindFamilyName(wname.c_str(), &idx, &exists)) || !exists) return false;
    IDWriteFontFamily* fam = nullptr;
    if (FAILED(st.sysFonts->GetFontFamily(idx, &fam)) || !fam) return false;
    bool ok = applyFamilyToSlot(st, fam, slot, true);
    fam->Release();
    return ok;
}

bool addDWriteFallbackFile(DWriteState& st, Str path) {
    if (!st.factory || path.empty()) return false;
    std::wstring wpath = utf8ToWide(path);
    if (wpath.empty()) return false;
    IDWriteFontFace* face = nullptr;
    if (!createFaceFromFileLegacy(st, wpath.c_str(), DWRITE_FONT_SIMULATIONS_NONE, face)) return false;
    FaceSlot fs{};
    fillDWriteSlotMetrics(face, fs, true);
    st.customFallbacks.push_back(fs);
    resetDWriteCaches(st, true);
    return true;
}

bool addDWriteFallbackMemory(DWriteState& st, Span<const u8> data) {
    IDWriteFontCollection1* col = nullptr;
    void* loader = nullptr;
    IDWriteFontFace* firstFace = nullptr;
    if (!createCollectionFromMemory(st, data, col, loader, firstFace)) return false;
    IDWriteFontFace* useFace = nullptr;
    if (col && col->GetFontFamilyCount() > 0) {
        IDWriteFontFamily* fam = nullptr;
        if (SUCCEEDED(col->GetFontFamily(0, &fam)) && fam) {
            IDWriteFont* fnt = nullptr;
            if (SUCCEEDED(fam->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_REGULAR, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &fnt)) && fnt) {
                fnt->CreateFontFace(&useFace);
                fnt->Release();
            }
            fam->Release();
        }
    }
    if (!useFace && firstFace) {
        useFace = firstFace;
        useFace->AddRef();
    }
    if (firstFace) firstFace->Release();
    if (col) col->Release();
    if (!useFace) return false;
    FaceSlot fs{};
    fillDWriteSlotMetrics(useFace, fs, true);
    st.customFallbacks.push_back(fs);
    resetDWriteCaches(st, true);
    return true;
}

void clearDWriteCustomFonts(DWriteState& st, TextFamily slot) {
    u32 fi = static_cast<u32>(slot) & 1u;
    for (u32 w = 0; w < 4; ++w) {
        releaseFaceSlot(st.faces[fi][w]);
        releaseFaceSlot(st.italicFaces[fi][w]);
    }
    st.customSlot[fi] = false;
    if (fi == 0) initDWriteFaces(st);
    resetDWriteCaches(st, true);
}

}

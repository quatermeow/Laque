#include "text/dwrite/internal.h"
#include "text/unicode.h"
#include <cmath>
#include <string>

namespace laque {

namespace {

DWRITE_FONT_WEIGHT toDWriteWeight(Weight w) {
    switch (w) {
    case Weight::Regular: return DWRITE_FONT_WEIGHT_REGULAR;
    case Weight::Medium: return DWRITE_FONT_WEIGHT_MEDIUM;
    case Weight::SemiBold: return DWRITE_FONT_WEIGHT_SEMI_BOLD;
    case Weight::Bold: return DWRITE_FONT_WEIGHT_BOLD;
    }
    return DWRITE_FONT_WEIGHT_REGULAR;
}

bool loadFaceByNames(DWriteState& st, const wchar_t* const* names, u32 count, Weight weight, DWRITE_FONT_STYLE style, FaceSlot& out) {
    if (!st.sysFonts) return false;
    for (u32 i = 0; i < count; ++i) {
        UINT32 idx = 0;
        BOOL exists = FALSE;
        if (FAILED(st.sysFonts->FindFamilyName(names[i], &idx, &exists)) || !exists) continue;
        IDWriteFontFamily* fam = nullptr;
        if (FAILED(st.sysFonts->GetFontFamily(idx, &fam)) || !fam) continue;
        IDWriteFont* font = nullptr;
        HRESULT hr = fam->GetFirstMatchingFont(toDWriteWeight(weight), DWRITE_FONT_STRETCH_NORMAL, style, &font);
        fam->Release();
        if (FAILED(hr) || !font) continue;
        IDWriteFontFace* face = nullptr;
        hr = font->CreateFontFace(&face);
        font->Release();
        if (FAILED(hr) || !face) continue;
        fillDWriteSlotMetrics(face, out, false);
        return true;
    }
    return false;
}

class SingleCpTextSource final : public IDWriteTextAnalysisSource {
public:
    SingleCpTextSource(const wchar_t* text, UINT32 len, const wchar_t* locale)
        : m_text(text), m_len(len), m_locale(locale ? locale : L"en-US") {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override {
        if (!out) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IDWriteTextAnalysisSource)) {
            *out = this;
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE GetTextAtPosition(UINT32 pos, const WCHAR** text, UINT32* len) override {
        if (pos >= m_len) { *text = nullptr; *len = 0; return S_OK; }
        *text = m_text + pos;
        *len = m_len - pos;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetTextBeforePosition(UINT32 pos, const WCHAR** text, UINT32* len) override {
        if (pos == 0 || pos > m_len) { *text = nullptr; *len = 0; return S_OK; }
        *text = m_text;
        *len = pos;
        return S_OK;
    }
    DWRITE_READING_DIRECTION STDMETHODCALLTYPE GetParagraphReadingDirection() override {
        return DWRITE_READING_DIRECTION_LEFT_TO_RIGHT;
    }
    HRESULT STDMETHODCALLTYPE GetLocaleName(UINT32, UINT32* len, const WCHAR** locale) override {
        *locale = m_locale;
        *len = m_len;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetNumberSubstitution(UINT32, UINT32* len, IDWriteNumberSubstitution** sub) override {
        *sub = nullptr;
        *len = m_len;
        return S_OK;
    }
private:
    const wchar_t* m_text;
    UINT32 m_len;
    const wchar_t* m_locale;
};

DWRITE_RENDERING_MODE pickRenderingMode(const DWriteState& st, f32 pxEm) {
    if (st.renderMode == FontRenderMode::Smooth) return DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC;
    if (st.renderMode == FontRenderMode::Crisp) return DWRITE_RENDERING_MODE_NATURAL;
    return (pxEm <= 18.0f && st.dpi < 1.5f)
        ? DWRITE_RENDERING_MODE_NATURAL
        : DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC;
}

u64 faceGlyphKey(IDWriteFontFace* face, u16 gid, u32 pxQ, u32 subBin) {
    u64 fp = reinterpret_cast<u64>(face);
    u64 k = hashInt(0xF1A93Bu, fp);
    u64 p = static_cast<u64>(gid)
        | (static_cast<u64>(pxQ & 0xFFFFu) << 16)
        | (static_cast<u64>(subBin & 3u) << 32);
    return hashCombine(k, hashInt(0x7C2E11u, p));
}

}

IDWriteFontFace* resolveDWriteFallback(DWriteState& st, u32 cp, Weight weight, bool italic, f32& outUpem, u16& outGid) {
    outUpem = 2048.0f;
    outGid = 0;
    if (cp == 0 || isZeroWidthCodepoint(cp)) return nullptr;

    u64 ck = hashInt(0x55E137u, static_cast<u64>(cp)
        | (static_cast<u64>(static_cast<u8>(weight) & 7u) << 21)
        | (italic ? (1ull << 24) : 0ull));
    if (const FallbackCacheEntry* hit = st.fallbackCache.find(ck)) {
        outUpem = hit->unitsPerEm;
        outGid = hit->glyphIdx;
        return hit->face;
    }

    UINT32 ucp = cp;
    for (const FaceSlot& cf : st.customFallbacks) {
        if (!cf.face) continue;
        UINT16 gid = 0;
        if (SUCCEEDED(cf.face->GetGlyphIndices(&ucp, 1, &gid)) && gid != 0) {
            cf.face->AddRef();
            FallbackCacheEntry e{ cf.face, cf.unitsPerEm, gid };
            st.fallbackCache.getOrInsert(ck) = e;
            outUpem = cf.unitsPerEm;
            outGid = gid;
            return cf.face;
        }
    }

    if (!st.fallback || !st.sysFonts) {
        FallbackCacheEntry e{ nullptr, 2048.0f, 0 };
        st.fallbackCache.getOrInsert(ck) = e;
        return nullptr;
    }

    wchar_t utf16[2] = {};
    UINT32 ulen = 0;
    if (cp <= 0xFFFFu) {
        utf16[0] = static_cast<wchar_t>(cp);
        ulen = 1;
    } else if (cp <= 0x10FFFFu) {
        u32 v = cp - 0x10000u;
        utf16[0] = static_cast<wchar_t>(0xD800u + (v >> 10));
        utf16[1] = static_cast<wchar_t>(0xDC00u + (v & 0x3FFu));
        ulen = 2;
    } else {
        return nullptr;
    }

    SingleCpTextSource src(utf16, ulen, st.locale);
    UINT32 mappedLen = 0;
    IDWriteFont* mapped = nullptr;
    FLOAT scale = 1.0f;
    HRESULT hr = st.fallback->MapCharacters(
        &src, 0, ulen, st.sysFonts, nullptr,
        toDWriteWeight(weight),
        italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,
        &mappedLen, &mapped, &scale);

    IDWriteFontFace* face = nullptr;
    f32 upem = 2048.0f;
    u16 gid = 0;
    if (SUCCEEDED(hr) && mapped) {
        if (SUCCEEDED(mapped->CreateFontFace(&face)) && face) {
            DWRITE_FONT_METRICS fm{};
            face->GetMetrics(&fm);
            upem = fm.designUnitsPerEm > 0 ? static_cast<f32>(fm.designUnitsPerEm) : 2048.0f;
            if (FAILED(face->GetGlyphIndices(&ucp, 1, &gid)) || gid == 0) {
                face->Release();
                face = nullptr;
                gid = 0;
            }
        }
        mapped->Release();
    }

    FallbackCacheEntry e{ face, upem, gid };
    st.fallbackCache.getOrInsert(ck) = e;
    outUpem = upem;
    outGid = gid;
    return face;
}

const FaceSlot& ensureDWriteFace(DWriteState& st, TextFamily family, Weight weight, bool italic) {
    u32 fi = static_cast<u32>(family) & 1u;
    u32 wi = static_cast<u32>(weight) & 3u;
    FaceSlot& slot = italic ? st.italicFaces[fi][wi] : st.faces[fi][wi];
    if (slot.face) return slot;
    if (st.customSlot[fi]) {
        if (italic && st.faces[fi][wi].face) return st.faces[fi][wi];
        if (st.faces[fi][0].face) return st.faces[fi][0];
    }
    if (slot.attempted) {
        return st.faces[0][0];
    }
    slot.attempted = true;
    const wchar_t* sansNames[] = { L"Segoe UI Variable Text", L"Segoe UI", L"Arial" };
    const wchar_t* monoNames[] = { L"Cascadia Mono", L"Cascadia Code", L"Consolas", L"Courier New" };
    const wchar_t* const* names = (fi == 0) ? sansNames : monoNames;
    u32 count = (fi == 0) ? 3u : 4u;
    DWRITE_FONT_STYLE style = italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL;
    if (loadFaceByNames(st, names, count, weight, style, slot)) return slot;
    if (italic) {
        const FaceSlot& base = ensureDWriteFace(st, family, weight, false);
        if (base.face) {
            base.face->AddRef();
            fillDWriteSlotMetrics(base.face, slot, false);
            return slot;
        }
    }
    if (fi == 1) {
        const FaceSlot& sans = ensureDWriteFace(st, TextFamily::Sans, weight, italic);
        if (sans.face) {
            sans.face->AddRef();
            fillDWriteSlotMetrics(sans.face, slot, false);
            return slot;
        }
    }
    return st.faces[0][0];
}

bool initDWriteFaces(DWriteState& st) {
    const wchar_t* sansNames[] = { L"Segoe UI Variable Text", L"Segoe UI", L"Arial" };
    return loadFaceByNames(st, sansNames, 3, Weight::Regular, DWRITE_FONT_STYLE_NORMAL, st.faces[0][0]);
}

void releaseDWriteFaces(DWriteState& st) {
    clearDWriteFallbackCache(st);
    for (FaceSlot& cf : st.customFallbacks) releaseFaceSlot(cf);
    st.customFallbacks.clear();
    for (u32 f = 0; f < 2; ++f) {
        for (u32 w = 0; w < 4; ++w) {
            releaseFaceSlot(st.faces[f][w]);
            releaseFaceSlot(st.italicFaces[f][w]);
        }
        st.customSlot[f] = false;
    }
    if (st.factory && !st.memLoaders.empty()) {
        for (void* p : st.memLoaders) {
            auto* loader = static_cast<IDWriteFontFileLoader*>(p);
            st.factory->UnregisterFontFileLoader(loader);
            loader->Release();
        }
        st.memLoaders.clear();
    }
    st.memBuffers.clear();
}

f32 measureDWriteAdvance(DWriteState& st, u32 cp, TextFamily family, f32 size, Weight weight) {
    if (isZeroWidthCodepoint(cp)) return 0.0f;
    u32 fi = static_cast<u32>(family) & 1u;
    u32 wi = static_cast<u32>(weight) & 3u;
    if (cp < 128u && st.asciiAdvValid[fi][wi][cp]) {
        return st.asciiAdv[fi][wi][cp] * size;
    }
    const FaceSlot& fs = ensureDWriteFace(st, family, weight, false);
    if (!fs.face) return 0.0f;
    u64 key = static_cast<u64>(cp)
        | (static_cast<u64>(fi) << 21)
        | (static_cast<u64>(wi) << 23);
    u64 hk = hashInt(0xA7D41Eu, key);
    if (const f32* norm = st.advanceCache.find(hk)) {
        if (cp < 128u) {
            st.asciiAdv[fi][wi][cp] = *norm;
            st.asciiAdvValid[fi][wi][cp] = 1;
        }
        return (*norm) * size;
    }
    UINT32 ucp = cp;
    UINT16 glyphIdx = 0;
    IDWriteFontFace* useFace = fs.face;
    f32 useUpem = fs.unitsPerEm;
    if (FAILED(useFace->GetGlyphIndices(&ucp, 1, &glyphIdx)) || (glyphIdx == 0 && cp > 32)) {
        f32 fbUpem = 2048.0f;
        u16 fbIdx = 0;
        if (IDWriteFontFace* fbFace = resolveDWriteFallback(st, cp, weight, false, fbUpem, fbIdx)) {
            useFace = fbFace;
            useUpem = fbUpem;
            glyphIdx = fbIdx;
        }
    }
    DWRITE_GLYPH_METRICS gm{};
    f32 normAdv = 0.0f;
    if (SUCCEEDED(useFace->GetDesignGlyphMetrics(&glyphIdx, 1, &gm, FALSE))) {
        normAdv = static_cast<f32>(gm.advanceWidth) / useUpem;
    }
    st.advanceCache.getOrInsert(hk) = normAdv;
    if (cp < 128u) {
        st.asciiAdv[fi][wi][cp] = normAdv;
        st.asciiAdvValid[fi][wi][cp] = 1;
    }
    return normAdv * size;
}

f32 measureDWriteKerning(DWriteState& st, u32 leftCp, u32 rightCp, TextFamily family, f32 size, Weight weight) {
    if (family == TextFamily::Mono || leftCp < 32 || rightCp < 32) return 0.0f;
    const FaceSlot& fs = ensureDWriteFace(st, family, weight, false);
    if (!fs.face1 || !fs.hasKerning) return 0.0f;
    u64 key = (static_cast<u64>(leftCp & 0x1FFFFFu))
        | (static_cast<u64>(rightCp & 0x1FFFFFu) << 21)
        | (static_cast<u64>(static_cast<u8>(family) & 3u) << 42)
        | (static_cast<u64>(static_cast<u8>(weight) & 7u) << 44);
    u64 hk = hashInt(0xC9E321u, key);
    if (const f32* cached = st.kernCache.find(hk)) {
        return (*cached) * size;
    }
    UINT32 cps[2] = { leftCp, rightCp };
    UINT16 idxs[2] = {};
    f32 normKern = 0.0f;
    if (SUCCEEDED(fs.face1->GetGlyphIndices(cps, 2, idxs)) && idxs[0] != 0 && idxs[1] != 0) {
        INT32 adj[2] = {};
        if (SUCCEEDED(fs.face1->GetKerningPairAdjustments(2, idxs, adj))) {
            normKern = static_cast<f32>(adj[0]) / fs.unitsPerEm;
        }
    }
    st.kernCache.getOrInsert(hk) = normKern;
    return normKern * size;
}

GlyphInfo rasterizeDWriteFaceGlyph(DWriteState& st, IDWriteFontFace* useFace, f32 useUpem, u16 glyphIdx, u32 cp, f32 size, f32 subX) {
    GlyphInfo info{};
    if (!useFace || !st.factory) return info;

    u32 pxQ = static_cast<u32>(std::floor(size * st.dpi * 2.0f + 0.5f));
    if (pxQ < 2u) pxQ = 2u;
    f32 pxEm = static_cast<f32>(pxQ) * 0.5f;
    u32 subBin = (st.dpi < 1.75f) ? quantizeSubpixelBin(subX) : 0u;
    f32 subOff = subpixelBinOffset(subBin);

    u64 fk = faceGlyphKey(useFace, glyphIdx, pxQ, subBin);
    if (const GlyphInfo* hit = st.faceGlyphCache.find(fk)) {
        return *hit;
    }

    DWRITE_GLYPH_METRICS gm{};
    if (FAILED(useFace->GetDesignGlyphMetrics(&glyphIdx, 1, &gm, FALSE))) {
        return info;
    }

    f32 logicalSize = pxEm / st.dpi;
    info.advance = static_cast<f32>(gm.advanceWidth) * (logicalSize / useUpem);
    if (glyphIdx == 0 && (cp == ' ' || isZeroWidthCodepoint(cp))) {
        st.faceGlyphCache.getOrInsert(fk) = info;
        return info;
    }

    if (cp != 0 && tryRasterizeDWriteColorEmoji(st, cp, useFace, glyphIdx, info.advance, pxEm, info)) {
        st.faceGlyphCache.getOrInsert(fk) = info;
        return info;
    }

    FLOAT advPx = static_cast<FLOAT>(gm.advanceWidth) * (pxEm / useUpem);
    DWRITE_GLYPH_OFFSET off{ 0.0f, 0.0f };
    DWRITE_GLYPH_RUN run{};
    run.fontFace = useFace;
    run.fontEmSize = pxEm;
    run.glyphCount = 1;
    run.glyphIndices = &glyphIdx;
    run.glyphAdvances = &advPx;
    run.glyphOffsets = &off;
    run.isSideways = FALSE;
    run.bidiLevel = 0;

    DWRITE_RENDERING_MODE mode = pickRenderingMode(st, pxEm);
    IDWriteGlyphRunAnalysis* analysis = nullptr;
    HRESULT hr = st.factory->CreateGlyphRunAnalysis(
        &run, 1.0f, nullptr, mode,
        DWRITE_MEASURING_MODE_NATURAL, subOff, 0.0f, &analysis);
    if (FAILED(hr) || !analysis) return info;

    RECT bounds{};
    hr = analysis->GetAlphaTextureBounds(DWRITE_TEXTURE_CLEARTYPE_3x1, &bounds);
    if (FAILED(hr) || bounds.right <= bounds.left || bounds.bottom <= bounds.top) {
        analysis->Release();
        st.faceGlyphCache.getOrInsert(fk) = info;
        return info;
    }

    u32 bw = static_cast<u32>(bounds.right - bounds.left);
    u32 bh = static_cast<u32>(bounds.bottom - bounds.top);
    size_t pxCount = static_cast<size_t>(bw) * bh;
    st.rgbScratch.resize(pxCount * 3u);
    hr = analysis->CreateAlphaTexture(DWRITE_TEXTURE_CLEARTYPE_3x1, &bounds, st.rgbScratch.data(), static_cast<UINT32>(st.rgbScratch.size()));
    analysis->Release();
    if (FAILED(hr)) return info;

    st.alphaScratch.resize(pxCount);
    const u8* rgb = st.rgbScratch.data();
    u8* alpha = st.alphaScratch.data();
    for (size_t i = 0; i < pxCount; ++i) {
        u32 s = static_cast<u32>(rgb[i * 3u]) + static_cast<u32>(rgb[i * 3u + 1u]) * 2u + static_cast<u32>(rgb[i * 3u + 2u]) + 2u;
        alpha[i] = static_cast<u8>(s >> 2);
    }

    AtlasRect ar = st.atlas.alloc(bw, bh);
    if (!ar.ok) {
        if (st.atlas.grow()) {
            ar = st.atlas.alloc(bw, bh);
        }
    }
    if (!ar.ok) {
        st.atlas.markPendingReset();
        return info;
    }
    st.atlas.write(ar.x, ar.y, bw, bh, alpha, bw);

    f32 aw = static_cast<f32>(st.atlas.width());
    f32 ah = static_cast<f32>(st.atlas.height());
    info.x = static_cast<f32>(ar.x);
    info.y = static_cast<f32>(ar.y);
    info.w = static_cast<f32>(bw) / st.dpi;
    info.h = static_cast<f32>(bh) / st.dpi;
    info.bearingX = (static_cast<f32>(bounds.left) - subOff) / st.dpi;
    info.bearingY = static_cast<f32>(-bounds.top) / st.dpi;
    info.u0 = static_cast<f32>(ar.x) / aw;
    info.v0 = static_cast<f32>(ar.y) / ah;
    info.u1 = static_cast<f32>(ar.x + bw) / aw;
    info.v1 = static_cast<f32>(ar.y + bh) / ah;
    info.valid = true;
    st.faceGlyphCache.getOrInsert(fk) = info;
    return info;
}

GlyphInfo rasterizeDWriteGlyph(DWriteState& st, u32 cp, TextFamily family, f32 size, Weight weight, bool italic, f32 subX) {
    GlyphInfo info{};
    if (isZeroWidthCodepoint(cp)) return info;
    const FaceSlot& fs = ensureDWriteFace(st, family, weight, italic);
    if (!fs.face || !st.factory) return info;

    UINT32 ucp = cp;
    UINT16 glyphIdx = 0;
    IDWriteFontFace* useFace = fs.face;
    f32 useUpem = fs.unitsPerEm;
    if (FAILED(useFace->GetGlyphIndices(&ucp, 1, &glyphIdx))) return info;
    if (glyphIdx == 0 && cp > 32) {
        f32 fbUpem = 2048.0f;
        u16 fbIdx = 0;
        if (IDWriteFontFace* fbFace = resolveDWriteFallback(st, cp, weight, italic, fbUpem, fbIdx)) {
            useFace = fbFace;
            useUpem = fbUpem;
            glyphIdx = fbIdx;
        }
    }
    return rasterizeDWriteFaceGlyph(st, useFace, useUpem, glyphIdx, cp, size, subX);
}

}

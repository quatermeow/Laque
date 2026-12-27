#include "text/dwrite/internal.h"
#include <vector>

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
    for (u32 i = 0; i < count; ++i) {
        UINT32 idx = 0;
        BOOL exists = FALSE;
        if (FAILED(st.sysFonts->FindFamilyName(names[i], &idx, &exists)) || !exists) continue;
        IDWriteFontFamily* fam = nullptr;
        if (FAILED(st.sysFonts->GetFontFamily(idx, &fam)) || !fam) continue;
        IDWriteFont* font = nullptr;
        HRESULT hr = fam->GetFirstMatchingFont(
            toDWriteWeight(weight),
            DWRITE_FONT_STRETCH_NORMAL,
            style,
            &font);
        fam->Release();
        if (FAILED(hr) || !font) continue;
        IDWriteFontFace* face = nullptr;
        hr = font->CreateFontFace(&face);
        font->Release();
        if (FAILED(hr) || !face) continue;

        DWRITE_FONT_METRICS fm{};
        face->GetMetrics(&fm);
        out.face = face;
        out.unitsPerEm = fm.designUnitsPerEm > 0 ? static_cast<f32>(fm.designUnitsPerEm) : 2048.0f;
        out.ascentRatio = static_cast<f32>(fm.ascent) / out.unitsPerEm;
        out.descentRatio = static_cast<f32>(fm.descent) / out.unitsPerEm;
        out.capHeightRatio = fm.capHeight > 0 ? static_cast<f32>(fm.capHeight) / out.unitsPerEm : out.ascentRatio * 0.76f;
        out.lineGapRatio = static_cast<f32>(fm.lineGap) / out.unitsPerEm;
        return true;
    }
    return false;
}

}

bool initDWriteFaces(DWriteState& st) {
    const wchar_t* sansNames[] = { L"Segoe UI Variable Text", L"Segoe UI", L"Arial" };
    const wchar_t* monoNames[] = { L"Cascadia Mono", L"Cascadia Code", L"Consolas", L"Courier New" };
    for (u32 w = 0; w < 4; ++w) {
        Weight wt = static_cast<Weight>(w);
        if (!loadFaceByNames(st, sansNames, 3, wt, DWRITE_FONT_STYLE_NORMAL, st.faces[0][w])) return false;
        if (!loadFaceByNames(st, monoNames, 4, wt, DWRITE_FONT_STYLE_NORMAL, st.faces[1][w])) {
            st.faces[1][w] = st.faces[0][w];
            st.faces[1][w].face->AddRef();
        }
        if (!loadFaceByNames(st, sansNames, 3, wt, DWRITE_FONT_STYLE_ITALIC, st.italicFaces[0][w])) {
            st.italicFaces[0][w] = st.faces[0][w];
            st.italicFaces[0][w].face->AddRef();
        }
        if (!loadFaceByNames(st, monoNames, 4, wt, DWRITE_FONT_STYLE_ITALIC, st.italicFaces[1][w])) {
            st.italicFaces[1][w] = st.faces[1][w];
            st.italicFaces[1][w].face->AddRef();
        }
    }
    return true;
}

void releaseDWriteFaces(DWriteState& st) {
    for (u32 f = 0; f < 2; ++f) {
        for (u32 w = 0; w < 4; ++w) {
            if (st.faces[f][w].face) {
                st.faces[f][w].face->Release();
                st.faces[f][w].face = nullptr;
            }
            if (st.italicFaces[f][w].face) {
                st.italicFaces[f][w].face->Release();
                st.italicFaces[f][w].face = nullptr;
            }
        }
    }
    if (st.factory && !st.memLoaders.empty()) {
        for (void* p : st.memLoaders) {
            auto* loader = static_cast<IDWriteFontFileLoader*>(p);
            st.factory->UnregisterFontFileLoader(loader);
            loader->Release();
        }
        st.memLoaders.clear();
    }
}

GlyphInfo rasterizeDWriteGlyph(DWriteState& st, u32 cp, TextFamily family, f32 size, Weight weight, bool italic) {
    GlyphInfo info{};
    u32 fi = static_cast<u32>(family) & 1u;
    u32 wi = static_cast<u32>(weight) & 3u;
    const FaceSlot& fs = (italic && st.italicFaces[fi][wi].face) ? st.italicFaces[fi][wi] : st.faces[fi][wi];
    if (!fs.face || !st.factory) return info;

    UINT32 ucp = cp;
    UINT16 glyphIdx = 0;
    if (FAILED(fs.face->GetGlyphIndices(&ucp, 1, &glyphIdx))) return info;

    DWRITE_GLYPH_METRICS gm{};
    if (FAILED(fs.face->GetDesignGlyphMetrics(&glyphIdx, 1, &gm, FALSE))) return info;

    f32 scaleLogical = size / fs.unitsPerEm;
    f32 pxEm = size * st.dpi;
    info.advance = static_cast<f32>(gm.advanceWidth) * scaleLogical;
    if (glyphIdx == 0 && cp == ' ') return info;

    FLOAT advPx = static_cast<FLOAT>(gm.advanceWidth) * (pxEm / fs.unitsPerEm);
    DWRITE_GLYPH_OFFSET off{ 0.0f, 0.0f };
    DWRITE_GLYPH_RUN run{};
    run.fontFace = fs.face;
    run.fontEmSize = pxEm;
    run.glyphCount = 1;
    run.glyphIndices = &glyphIdx;
    run.glyphAdvances = &advPx;
    run.glyphOffsets = &off;
    run.isSideways = FALSE;
    run.bidiLevel = 0;

    IDWriteGlyphRunAnalysis* analysis = nullptr;
    HRESULT hr = st.factory->CreateGlyphRunAnalysis(
        &run,
        1.0f,
        nullptr,
        DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,
        DWRITE_MEASURING_MODE_NATURAL,
        0.0f,
        0.0f,
        &analysis);
    if (FAILED(hr) || !analysis) return info;

    RECT bounds{};
    hr = analysis->GetAlphaTextureBounds(DWRITE_TEXTURE_CLEARTYPE_3x1, &bounds);
    if (FAILED(hr) || bounds.right <= bounds.left || bounds.bottom <= bounds.top) {
        analysis->Release();
        return info;
    }

    u32 bw = static_cast<u32>(bounds.right - bounds.left);
    u32 bh = static_cast<u32>(bounds.bottom - bounds.top);
    std::vector<u8> rgb(static_cast<size_t>(bw) * bh * 3u);
    hr = analysis->CreateAlphaTexture(DWRITE_TEXTURE_CLEARTYPE_3x1, &bounds, rgb.data(), static_cast<UINT32>(rgb.size()));
    analysis->Release();
    if (FAILED(hr)) return info;

    std::vector<u8> alpha(static_cast<size_t>(bw) * bh);
    for (size_t i = 0; i < alpha.size(); ++i) {
        u32 r = rgb[i * 3u];
        u32 g = rgb[i * 3u + 1u];
        u32 b = rgb[i * 3u + 2u];
        alpha[i] = static_cast<u8>((r + g + b + 1u) / 3u);
    }

    AtlasRect ar = st.atlas.alloc(bw, bh);
    if (!ar.ok) {
        st.atlas.reset();
        st.cache.clear();
        ar = st.atlas.alloc(bw, bh);
        if (!ar.ok) return info;
    }
    st.atlas.write(ar.x, ar.y, bw, bh, alpha.data(), bw);

    f32 aw = static_cast<f32>(st.atlas.width());
    f32 ah = static_cast<f32>(st.atlas.height());
    info.x = static_cast<f32>(ar.x);
    info.y = static_cast<f32>(ar.y);
    info.w = static_cast<f32>(bw) / st.dpi;
    info.h = static_cast<f32>(bh) / st.dpi;
    info.bearingX = static_cast<f32>(bounds.left) / st.dpi;
    info.bearingY = static_cast<f32>(-bounds.top) / st.dpi;
    info.u0 = static_cast<f32>(ar.x) / aw;
    info.v0 = static_cast<f32>(ar.y) / ah;
    info.u1 = static_cast<f32>(ar.x + bw) / aw;
    info.v1 = static_cast<f32>(ar.y + bh) / ah;
    info.valid = true;
    return info;
}

}

#include "text/dwrite/internal.h"
#include "text/unicode.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace laque {

namespace {

struct EmojiLayer {
    IDWriteGlyphRunAnalysis* analysis = nullptr;
    RECT bounds{};
    f32 r = 1.0f;
    f32 g = 1.0f;
    f32 b = 1.0f;
    f32 a = 1.0f;
};

}

IDWriteFontFace* ensureDWriteEmojiFace(DWriteState& st) {
    if (st.emojiAttempted) return st.emojiFace;
    st.emojiAttempted = true;
    if (!st.sysFonts) return nullptr;
    UINT32 idx = 0;
    BOOL exists = FALSE;
    if (FAILED(st.sysFonts->FindFamilyName(L"Segoe UI Emoji", &idx, &exists)) || !exists) return nullptr;
    IDWriteFontFamily* fam = nullptr;
    if (FAILED(st.sysFonts->GetFontFamily(idx, &fam)) || !fam) return nullptr;
    IDWriteFont* font = nullptr;
    HRESULT hr = fam->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_REGULAR, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &font);
    fam->Release();
    if (FAILED(hr) || !font) return nullptr;
    hr = font->CreateFontFace(&st.emojiFace);
    font->Release();
    if (FAILED(hr) || !st.emojiFace) { st.emojiFace = nullptr; return nullptr; }
    DWRITE_FONT_METRICS fm{};
    st.emojiFace->GetMetrics(&fm);
    st.emojiUpem = fm.designUnitsPerEm > 0 ? static_cast<f32>(fm.designUnitsPerEm) : 2048.0f;
    return st.emojiFace;
}

bool tryRasterizeDWriteColorEmoji(DWriteState& st, u32 cp, IDWriteFontFace* face, u16 glyphIdx, f32 advLogical, f32 pxEm, GlyphInfo& out) {
    if (!st.factory || !st.factory2) return false;
    bool isEmoji = isEmojiCandidate(cp);
    if (!isEmoji && (!face || glyphIdx == 0)) return false;

    auto tryTranslate = [&](IDWriteFontFace* useFace, u16 useGid, f32 useAdv, IDWriteColorGlyphRunEnumerator*& outEnum) -> bool {
        outEnum = nullptr;
        if (!useFace || useGid == 0) return false;
        FLOAT advPx = static_cast<FLOAT>(useAdv * st.dpi);
        DWRITE_GLYPH_OFFSET off{ 0.0f, 0.0f };
        DWRITE_GLYPH_RUN run{};
        run.fontFace = useFace;
        run.fontEmSize = pxEm;
        run.glyphCount = 1;
        run.glyphIndices = &useGid;
        run.glyphAdvances = &advPx;
        run.glyphOffsets = &off;
        run.isSideways = FALSE;
        run.bidiLevel = 0;
        HRESULT hr = st.factory2->TranslateColorGlyphRun(
            0.0f, 0.0f, &run, nullptr,
            DWRITE_MEASURING_MODE_NATURAL, nullptr, 0, &outEnum);
        return SUCCEEDED(hr) && outEnum != nullptr;
    };

    IDWriteColorGlyphRunEnumerator* enumerator = nullptr;
    if (!tryTranslate(face, glyphIdx, advLogical, enumerator) && isEmoji && cp != 0) {
        if (IDWriteFontFace* ef = ensureDWriteEmojiFace(st)) {
            UINT32 ucp = cp;
            UINT16 eg = 0;
            if (SUCCEEDED(ef->GetGlyphIndices(&ucp, 1, &eg)) && eg != 0) {
                DWRITE_GLYPH_METRICS gm{};
                f32 eAdv = advLogical;
                if (SUCCEEDED(ef->GetDesignGlyphMetrics(&eg, 1, &gm, FALSE))) {
                    eAdv = static_cast<f32>(gm.advanceWidth) * (pxEm / (st.dpi * st.emojiUpem));
                }
                if (tryTranslate(ef, eg, eAdv, enumerator)) {
                    advLogical = eAdv;
                }
            }
        }
    }
    if (!enumerator) return false;

    std::vector<EmojiLayer> layers;
    RECT total{ 0, 0, 0, 0 };
    bool hasAny = false;
    BOOL hasRun = FALSE;
    while (SUCCEEDED(enumerator->MoveNext(&hasRun)) && hasRun) {
        const DWRITE_COLOR_GLYPH_RUN* crun = nullptr;
        if (FAILED(enumerator->GetCurrentRun(&crun)) || !crun) continue;
        IDWriteGlyphRunAnalysis* analysis = nullptr;
        HRESULT hr = st.factory->CreateGlyphRunAnalysis(
            &crun->glyphRun, 1.0f, nullptr,
            DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,
            DWRITE_MEASURING_MODE_NATURAL,
            crun->baselineOriginX, crun->baselineOriginY, &analysis);
        if (FAILED(hr) || !analysis) continue;
        RECT b{};
        hr = analysis->GetAlphaTextureBounds(DWRITE_TEXTURE_CLEARTYPE_3x1, &b);
        if (FAILED(hr) || b.right <= b.left || b.bottom <= b.top) {
            analysis->Release();
            continue;
        }
        if (!hasAny) { total = b; hasAny = true; }
        else {
            total.left = std::min(total.left, b.left);
            total.top = std::min(total.top, b.top);
            total.right = std::max(total.right, b.right);
            total.bottom = std::max(total.bottom, b.bottom);
        }
        EmojiLayer l{};
        l.analysis = analysis;
        l.bounds = b;
        if (crun->paletteIndex == 0xFFFFu) {
            l.r = 1.0f; l.g = 1.0f; l.b = 1.0f; l.a = 1.0f;
        } else {
            l.r = srgbUnitToLin(crun->runColor.r);
            l.g = srgbUnitToLin(crun->runColor.g);
            l.b = srgbUnitToLin(crun->runColor.b);
            l.a = clampf(crun->runColor.a, 0.0f, 1.0f);
        }
        layers.push_back(l);
    }
    enumerator->Release();

    auto cleanup = [&]() {
        for (auto& l : layers) if (l.analysis) l.analysis->Release();
    };
    if (!hasAny || layers.empty()) { cleanup(); return false; }

    u32 tw = static_cast<u32>(total.right - total.left);
    u32 th = static_cast<u32>(total.bottom - total.top);
    if (tw == 0 || th == 0 || tw > 256 || th > 256) { cleanup(); return false; }

    st.rgbaScratch.assign(static_cast<size_t>(tw) * th * 4u, 0u);
    std::vector<f32> accum(static_cast<size_t>(tw) * th * 4u, 0.0f);

    for (const auto& l : layers) {
        u32 lw = static_cast<u32>(l.bounds.right - l.bounds.left);
        u32 lh = static_cast<u32>(l.bounds.bottom - l.bounds.top);
        size_t pxc = static_cast<size_t>(lw) * lh;
        st.rgbScratch.resize(pxc * 3u);
        if (FAILED(l.analysis->CreateAlphaTexture(DWRITE_TEXTURE_CLEARTYPE_3x1, &l.bounds, st.rgbScratch.data(), static_cast<UINT32>(st.rgbScratch.size())))) {
            continue;
        }
        i32 ox = l.bounds.left - total.left;
        i32 oy = l.bounds.top - total.top;
        for (u32 y = 0; y < lh; ++y) {
            for (u32 x = 0; x < lw; ++x) {
                size_t si = (static_cast<size_t>(y) * lw + x) * 3u;
                f32 cov = static_cast<f32>(st.rgbScratch[si] + st.rgbScratch[si + 1u] * 2u + st.rgbScratch[si + 2u] + 2u) / (4.0f * 255.0f);
                f32 sa = l.a * cov;
                if (sa <= 0.001f) continue;
                size_t di = (static_cast<size_t>(oy + y) * tw + (ox + x)) * 4u;
                f32 da = accum[di + 3u];
                f32 inv = 1.0f - sa;
                accum[di + 0u] = l.r * sa + accum[di + 0u] * inv;
                accum[di + 1u] = l.g * sa + accum[di + 1u] * inv;
                accum[di + 2u] = l.b * sa + accum[di + 2u] * inv;
                accum[di + 3u] = sa + da * inv;
            }
        }
    }
    cleanup();

    for (size_t i = 0; i < static_cast<size_t>(tw) * th; ++i) {
        size_t k = i * 4u;
        f32 a = accum[k + 3u];
        if (a > 1e-4f) {
            st.rgbaScratch[k + 0u] = static_cast<u8>(linUnitToSrgb(accum[k + 0u] / a) * 255.0f + 0.5f);
            st.rgbaScratch[k + 1u] = static_cast<u8>(linUnitToSrgb(accum[k + 1u] / a) * 255.0f + 0.5f);
            st.rgbaScratch[k + 2u] = static_cast<u8>(linUnitToSrgb(accum[k + 2u] / a) * 255.0f + 0.5f);
            st.rgbaScratch[k + 3u] = static_cast<u8>(clampf(a, 0.0f, 1.0f) * 255.0f + 0.5f);
        }
    }

    AtlasRect ar = st.colorAtlas.alloc(tw, th);
    if (!ar.ok) {
        if (st.colorAtlas.grow()) {
            ar = st.colorAtlas.alloc(tw, th);
        }
    }
    if (!ar.ok) {
        st.colorAtlas.markPendingReset();
        return false;
    }
    st.colorAtlas.write(ar.x, ar.y, tw, th, st.rgbaScratch.data(), tw * 4u);

    f32 aw = static_cast<f32>(st.colorAtlas.width());
    f32 ah = static_cast<f32>(st.colorAtlas.height());
    out.x = static_cast<f32>(ar.x);
    out.y = static_cast<f32>(ar.y);
    out.w = static_cast<f32>(tw) / st.dpi;
    out.h = static_cast<f32>(th) / st.dpi;
    out.advance = advLogical;
    out.bearingX = static_cast<f32>(total.left) / st.dpi;
    out.bearingY = static_cast<f32>(-total.top) / st.dpi;
    out.u0 = static_cast<f32>(ar.x) / aw;
    out.v0 = static_cast<f32>(ar.y) / ah;
    out.u1 = static_cast<f32>(ar.x + tw) / aw;
    out.v1 = static_cast<f32>(ar.y + th) / ah;
    out.valid = true;
    out.isColor = true;
    return true;
}

}

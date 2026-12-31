#include "text/dwrite/internal.h"
#include "core/str.h"
#include "text/unicode.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace laque {

namespace {

struct ScriptSpan {
    UINT32 start = 0;
    UINT32 len = 0;
    DWRITE_SCRIPT_ANALYSIS script{};
};

struct BidiSpan {
    UINT32 start = 0;
    UINT32 len = 0;
    UINT8 level = 0;
};

class LineTextAnalysis final : public IDWriteTextAnalysisSource, public IDWriteTextAnalysisSink {
public:
    LineTextAnalysis(const wchar_t* text, UINT32 len, const wchar_t* locale, bool rtlBase)
        : m_text(text), m_len(len), m_locale(locale ? locale : L"en-US"), m_rtlBase(rtlBase) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override {
        if (!out) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IDWriteTextAnalysisSource)) {
            *out = static_cast<IDWriteTextAnalysisSource*>(this);
            return S_OK;
        }
        if (riid == __uuidof(IDWriteTextAnalysisSink)) {
            *out = static_cast<IDWriteTextAnalysisSink*>(this);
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
        return m_rtlBase ? DWRITE_READING_DIRECTION_RIGHT_TO_LEFT : DWRITE_READING_DIRECTION_LEFT_TO_RIGHT;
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

    HRESULT STDMETHODCALLTYPE SetScriptAnalysis(UINT32 pos, UINT32 len, const DWRITE_SCRIPT_ANALYSIS* sa) override {
        if (sa && len > 0) scripts.push_back({ pos, len, *sa });
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetLineBreakpoints(UINT32, UINT32, const DWRITE_LINE_BREAKPOINT*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetBidiLevel(UINT32 pos, UINT32 len, UINT8, UINT8 resolved) override {
        if (len > 0) bidis.push_back({ pos, len, resolved });
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetNumberSubstitution(UINT32, UINT32, IDWriteNumberSubstitution*) override { return S_OK; }

    std::vector<ScriptSpan> scripts;
    std::vector<BidiSpan> bidis;

private:
    const wchar_t* m_text;
    UINT32 m_len;
    const wchar_t* m_locale;
    bool m_rtlBase;
};

u32 decodeUtf16At(const std::wstring& w, UINT32 pos, UINT32& outUnits) {
    u32 c = static_cast<u16>(w[pos]);
    outUnits = 1;
    if (c >= 0xD800u && c <= 0xDBFFu && pos + 1u < w.size()) {
        u32 lo = static_cast<u16>(w[pos + 1u]);
        if (lo >= 0xDC00u && lo <= 0xDFFFu) {
            outUnits = 2;
            return 0x10000u + (((c - 0xD800u) << 10) | (lo - 0xDC00u));
        }
    }
    return c;
}

IDWriteFontFace* pickFaceForCp(DWriteState& st, const FaceSlot& primary, u32 cp, Weight weight, bool italic, f32& outUpem) {
    outUpem = primary.unitsPerEm;
    if (cp == ' ' || isZeroWidthCodepoint(cp)) return primary.face;
    UINT32 ucp = cp;
    UINT16 gid = 0;
    if (SUCCEEDED(primary.face->GetGlyphIndices(&ucp, 1, &gid)) && gid != 0) {
        return primary.face;
    }
    f32 fbUpem = 2048.0f;
    u16 fbGid = 0;
    if (IDWriteFontFace* fb = resolveDWriteFallback(st, cp, weight, italic, fbUpem, fbGid)) {
        outUpem = fbUpem;
        return fb;
    }
    return primary.face;
}

struct FontRun {
    UINT32 start = 0;
    UINT32 len = 0;
    IDWriteFontFace* face = nullptr;
    f32 upem = 2048.0f;
    DWRITE_SCRIPT_ANALYSIS script{};
    UINT8 bidiLevel = 0;
};

u64 makeShapeMeta(const TextStyle& style, f32 dpi, u32 startBin) {
    u32 pxQ = static_cast<u32>(std::floor(style.size * dpi * 2.0f + 0.5f));
    u32 trkQ = static_cast<u32>(static_cast<i32>(style.tracking * 16.0f + 1024.5f) & 0xFFFFu);
    return static_cast<u64>(pxQ & 0xFFFFu)
        | (static_cast<u64>(static_cast<u8>(style.family) & 1u) << 16)
        | (static_cast<u64>(static_cast<u8>(style.weight) & 3u) << 17)
        | (style.italic ? (1ull << 19) : 0ull)
        | (static_cast<u64>(startBin & 3u) << 20)
        | (static_cast<u64>(trkQ & 0xFFFFu) << 22);
}

bool shapeUncached(DWriteState& st, Str utf8, const TextStyle& style, std::vector<ShapedGlyph>& out, f32& outAdvance, f32 startX, bool useSharedScratch) {
    out.clear();
    outAdvance = 0.0f;
    const FaceSlot& primary = ensureDWriteFace(st, style.family, style.weight, style.italic);
    if (!primary.face) return false;

    ShapeScratch localScratch;
    ShapeScratch& sc = useSharedScratch ? st.shapeScratch : localScratch;
    std::wstring& wtext = sc.wtext;
    std::vector<u32>& utf8Offsets = sc.utf8Offsets;
    wtext.clear();
    utf8Offsets.clear();
    if (wtext.capacity() < utf8.size()) wtext.reserve(utf8.size());
    if (utf8Offsets.capacity() < utf8.size()) utf8Offsets.reserve(utf8.size());

    bool anyRtl = false;
    bool hasTab = false;
    size_t bp = 0;
    while (bp < utf8.size()) {
        u32 startByte = static_cast<u32>(bp);
        u8 b0 = static_cast<u8>(utf8[bp]);
        if (b0 < 0x80u) {
            ++bp;
            if (b0 == '\r' || b0 == '\n') continue;
            if (b0 == '\t') hasTab = true;
            utf8Offsets.push_back(startByte);
            wtext.push_back(static_cast<wchar_t>(b0));
            continue;
        }
        u32 cp = utf8Decode(utf8, bp);
        if (cp == '\r' || cp == '\n') continue;
        if (isRtlCodepoint(cp)) anyRtl = true;
        if (cp < 0x10000u) {
            utf8Offsets.push_back(startByte);
            wtext.push_back(static_cast<wchar_t>(cp));
        } else {
            u32 v = cp - 0x10000u;
            utf8Offsets.push_back(startByte);
            wtext.push_back(static_cast<wchar_t>(0xD800u + (v >> 10)));
            utf8Offsets.push_back(startByte);
            wtext.push_back(static_cast<wchar_t>(0xDC00u + (v & 0x3FFu)));
        }
    }
    UINT32 tlen = static_cast<UINT32>(wtext.size());
    if (tlen == 0) return true;

    f32 spAdv = measureDWriteAdvance(st, ' ', style.family, style.size, style.weight);
    if (hasTab) {
        f32 cx = startX;
        UINT32 sub = 0;
        std::vector<ShapedGlyph> subOut;
        while (sub < tlen) {
            if (wtext[sub] == L'\t') {
                cx += spAdv * 4.0f;
                ++sub;
                continue;
            }
            UINT32 segEnd = sub;
            while (segEnd < tlen && wtext[segEnd] != L'\t') ++segEnd;
            size_t bEnd = (segEnd < tlen) ? utf8Offsets[segEnd] : utf8.size();
            Str slice = utf8.substr(utf8Offsets[sub], bEnd - utf8Offsets[sub]);
            f32 subAdv = 0.0f;
            if (shapeUncached(st, slice, style, subOut, subAdv, cx, false)) {
                out.insert(out.end(), subOut.begin(), subOut.end());
                cx += subAdv;
            }
            sub = segEnd;
        }
        outAdvance = cx - startX;
        return true;
    }

    LineTextAnalysis analysis(wtext.c_str(), tlen, st.locale, false);
    if (FAILED(st.analyzer->AnalyzeScript(&analysis, 0, tlen, &analysis))) return false;
    if (anyRtl) {
        st.analyzer->AnalyzeBidi(&analysis, 0, tlen, &analysis);
    }

    auto bidiAt = [&](UINT32 pos) -> UINT8 {
        for (const BidiSpan& b : analysis.bidis) {
            if (pos >= b.start && pos < b.start + b.len) return b.level;
        }
        return 0;
    };

    FontRun runsStack[16];
    std::vector<FontRun> runsVec;
    FontRun* runs = runsStack;
    u32 runCount = 0;
    u32 runCap = 16;
    auto pushRun = [&](const FontRun& fr) {
        if (runCount < runCap) {
            runs[runCount++] = fr;
            return;
        }
        if (runs == runsStack) {
            runsVec.assign(runsStack, runsStack + runCount);
        }
        runsVec.push_back(fr);
        runs = runsVec.data();
        runCap = static_cast<u32>(runsVec.capacity());
        runCount = static_cast<u32>(runsVec.size());
    };

    for (const ScriptSpan& ss : analysis.scripts) {
        UINT32 pos = ss.start;
        UINT32 end = std::min<UINT32>(ss.start + ss.len, tlen);
        while (pos < end) {
            UINT32 units = 1;
            u32 cp = decodeUtf16At(wtext, pos, units);
            f32 upem = primary.unitsPerEm;
            IDWriteFontFace* face = pickFaceForCp(st, primary, cp, style.weight, style.italic, upem);
            UINT8 lvl = anyRtl ? bidiAt(pos) : 0u;
            if (runCount > 0 && runs[runCount - 1].face == face && runs[runCount - 1].bidiLevel == lvl &&
                runs[runCount - 1].script.script == ss.script.script && runs[runCount - 1].script.shapes == ss.script.shapes &&
                runs[runCount - 1].start + runs[runCount - 1].len == pos) {
                runs[runCount - 1].len += units;
            } else {
                pushRun({ pos, units, face, upem, ss.script, lvl });
            }
            pos += units;
        }
    }

    if (anyRtl && runCount > 1) {
        UINT8 maxLevel = 0;
        for (u32 ri = 0; ri < runCount; ++ri) maxLevel = std::max(maxLevel, runs[ri].bidiLevel);
        for (UINT8 lvl = maxLevel; lvl > 0; --lvl) {
            u32 i = 0;
            while (i < runCount) {
                if (runs[i].bidiLevel < lvl) { ++i; continue; }
                u32 j = i;
                while (j < runCount && runs[j].bidiLevel >= lvl) ++j;
                std::reverse(runs + i, runs + j);
                i = j;
            }
        }
    }

    f32 cx = startX;
    for (u32 ri = 0; ri < runCount; ++ri) {
        const FontRun& r = runs[ri];
        if (!r.face || r.len == 0) continue;

        UINT32 maxGlyphs = r.len * 3u / 2u + 16u;
        sc.clusterMap.resize(r.len);
        sc.textProps.resize(r.len);
        sc.glyphIndices.resize(maxGlyphs);
        sc.glyphProps.resize(maxGlyphs);
        UINT32 actualGlyphs = 0;
        HRESULT hr = E_FAIL;
        for (int attempt = 0; attempt < 3; ++attempt) {
            hr = st.analyzer->GetGlyphs(
                wtext.c_str() + r.start, r.len, r.face,
                FALSE, (r.bidiLevel & 1u) != 0,
                &r.script, st.locale, nullptr,
                nullptr, nullptr, 0,
                maxGlyphs,
                sc.clusterMap.data(), sc.textProps.data(),
                sc.glyphIndices.data(), sc.glyphProps.data(), &actualGlyphs);
            if (hr != HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER)) break;
            maxGlyphs = maxGlyphs * 2u + 16u;
            sc.glyphIndices.resize(maxGlyphs);
            sc.glyphProps.resize(maxGlyphs);
        }
        if (FAILED(hr) || actualGlyphs == 0) continue;

        sc.advances.resize(actualGlyphs);
        sc.offsets.resize(actualGlyphs);
        hr = st.analyzer->GetGlyphPlacements(
            wtext.c_str() + r.start, sc.clusterMap.data(), sc.textProps.data(), r.len,
            sc.glyphIndices.data(), sc.glyphProps.data(), actualGlyphs,
            r.face, style.size,
            FALSE, (r.bidiLevel & 1u) != 0,
            &r.script, st.locale,
            nullptr, nullptr, 0,
            sc.advances.data(), sc.offsets.data());
        if (FAILED(hr)) continue;

        sc.glyphCp.assign(actualGlyphs, 0);
        for (UINT32 ci = 0; ci < r.len; ) {
            UINT32 units = 1;
            u32 cp = decodeUtf16At(wtext, r.start + ci, units);
            UINT16 gi = sc.clusterMap[ci];
            if (gi < actualGlyphs && sc.glyphCp[gi] == 0) sc.glyphCp[gi] = cp;
            ci += units;
        }

        for (UINT32 gi = 0; gi < actualGlyphs; ++gi) {
            u32 cp = sc.glyphCp[gi];
            f32 adv = sc.advances[gi];
            if (isZeroWidthCodepoint(cp)) continue;
            f32 gx = cx + sc.offsets[gi].advanceOffset;
            f32 gy = -sc.offsets[gi].ascenderOffset;
            f32 subX = (gx * st.dpi) - std::floor(gx * st.dpi);
            GlyphInfo info = rasterizeDWriteFaceGlyph(st, r.face, r.upem, sc.glyphIndices[gi], cp, style.size, subX);
            if (info.valid) {
                ShapedGlyph sg{};
                sg.glyph = info;
                sg.glyph.advance = adv;
                sg.x = gx;
                sg.y = gy;
                sg.cluster = r.start + gi;
                sg.codepoint = cp;
                out.push_back(sg);
            }
            cx += adv + style.tracking;
        }
    }

    outAdvance = cx - startX;
    return true;
}

}

bool shapeDWriteLine(DWriteState& st, Str utf8, const TextStyle& style, f32 startX, std::vector<ShapedGlyph>& out, f32& outAdvance) {
    out.clear();
    outAdvance = 0.0f;
    if (!st.ready || !st.analyzer || !st.factory || utf8.empty()) return true;

    u32 curAtlasGen = st.atlas.generation();
    u32 curColorGen = st.colorAtlas.generation();
    if (st.lastShapeAtlasGen != curAtlasGen || st.lastShapeColorGen != curColorGen) {
        st.shapeCache.clear();
        st.lastShapeAtlasGen = curAtlasGen;
        st.lastShapeColorGen = curColorGen;
    }

    bool canCache = utf8.size() <= 256u;
    u64 meta = 0;
    u64 ck = 0;
    f32 cacheBaseX = 0.0f;
    if (canCache) {
        u32 startBin = (st.dpi < 1.75f) ? quantizeSubpixelBin(startX * st.dpi) : 0u;
        cacheBaseX = subpixelBinOffset(startBin) / st.dpi;
        meta = makeShapeMeta(style, st.dpi, startBin);
        ck = hashCombine(hashId(utf8, 0x51A7E213u), meta);
        if (const CachedShape* hit = st.shapeCache.find(ck)) {
            if (hit->meta == meta && hit->text == utf8) {
                out.resize(hit->glyphs.size());
                f32 dx = startX - cacheBaseX;
                for (size_t i = 0; i < hit->glyphs.size(); ++i) {
                    ShapedGlyph sg = hit->glyphs[i];
                    sg.x += dx;
                    out[i] = sg;
                }
                outAdvance = hit->advance;
                return true;
            }
        }
    }

    u32 genBefore = st.atlas.generation();
    u32 cgenBefore = st.colorAtlas.generation();
    if (!shapeUncached(st, utf8, style, out, outAdvance, canCache ? cacheBaseX : startX, true)) {
        return false;
    }

    bool atlasChanged = (st.atlas.generation() != genBefore) || (st.colorAtlas.generation() != cgenBefore);
    if (canCache && !atlasChanged) {
        if (st.shapeCache.size() > 2048u) st.shapeCache.clear();
        CachedShape& dst = st.shapeCache.getOrInsert(ck);
        dst.text.assign(utf8.data(), utf8.size());
        dst.glyphs = out;
        dst.advance = outAdvance;
        dst.meta = meta;
        f32 dx = startX - cacheBaseX;
        if (dx != 0.0f) {
            for (ShapedGlyph& sg : out) sg.x += dx;
        }
    } else if (canCache && atlasChanged) {
        st.shapeCache.clear();
        st.lastShapeAtlasGen = st.atlas.generation();
        st.lastShapeColorGen = st.colorAtlas.generation();
        f32 dx = startX - cacheBaseX;
        if (dx != 0.0f) {
            for (ShapedGlyph& sg : out) sg.x += dx;
        }
    }
    return true;
}

}

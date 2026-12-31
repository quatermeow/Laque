#pragma once

#include "text/ttf/cff.h"
#include "text/ttf/gpos.h"
#include <backend.h>
#include <string>
#include <vector>

namespace laque {

TextEngine* createTtfTextEngine();

namespace ttf {

struct Edge {
    f32 x0 = 0.0f;
    f32 y0 = 0.0f;
    f32 x1 = 0.0f;
    f32 y1 = 0.0f;
};

struct GlyphBox {
    i32 x0 = 0;
    i32 y0 = 0;
    i32 x1 = 0;
    i32 y1 = 0;
    bool ok = false;
};

class Font {
public:
    bool load(Span<const u8> bytes, u32 faceIndex = 0);
    bool valid() const { return m_valid; }
    static u32 collectionFaceCount(Span<const u8> bytes);

    u16 glyphIndex(u32 codepoint) const;
    bool hasGlyph(u32 codepoint) const { return glyphIndex(codepoint) != 0; }
    i32 advanceWidth(u16 gid) const;
    i32 leftSideBearing(u16 gid) const;
    i32 kerning(u16 leftGid, u16 rightGid) const;
    f32 scaleForPx(f32 px) const;

    i32 ascent() const { return m_ascent; }
    i32 descent() const { return m_descent; }
    i32 lineGap() const { return m_lineGap; }
    i32 capHeight() const { return m_capHeight; }
    i32 xHeight() const { return m_xHeight; }
    i32 underlinePos() const { return m_underlinePos; }
    i32 underlineThick() const { return m_underlineThick; }
    i32 strikePos() const { return m_strikePos; }
    i32 strikeThick() const { return m_strikeThick; }
    i32 unitsPerEm() const { return m_unitsPerEm; }
    u16 weightClass() const { return m_weightClass; }
    bool isItalicFace() const { return m_isItalic; }
    bool isCff() const { return m_isCff; }
    std::string familyName() const;

    bool buildEdges(u16 gid, f32 scale, f32 subX, bool fauxItalic, std::vector<Edge>& out, GlyphBox& box) const;
    bool rasterizeColorGlyph(u16 gid, f32 scale, f32 targetPx, std::vector<u8>& outRgba, u32& outW, u32& outH, GlyphBox& outBox) const;

private:
    struct ContourPt {
        f32 x = 0.0f;
        f32 y = 0.0f;
        bool onCurve = false;
    };

    u32 findTable(u32 tag, u32& outLen) const;
    u32 glyphOffset(u16 gid, u32& outLen) const;
    void appendGlyphEdges(u16 gid, f32 m00, f32 m01, f32 m10, f32 m11, f32 tx, f32 ty,
        f32 scale, i32 depth, std::vector<Edge>& out) const;
    static void flattenContour(const ContourPt* pts, u32 count, std::vector<Edge>& out);
    static void flattenQuad(f32 x0, f32 y0, f32 cx, f32 cy, f32 x1, f32 y1, std::vector<Edge>& out, i32 depth);

    std::vector<u8> m_data;
    CffFont m_cff;
    GposKerning m_gpos;
    bool m_valid = false;
    bool m_isCff = false;
    bool m_isItalic = false;
    u16 m_weightClass = 400;
    u32 m_dirOffset = 0;
    u16 m_numTables = 0;
    u32 m_cmapOff = 0;
    u32 m_cmapLen = 0;
    u32 m_cmapFmt4 = 0;
    u32 m_cmapFmt6 = 0;
    u32 m_cmapFmt12 = 0;
    u32 m_glyfOff = 0;
    u32 m_glyfLen = 0;
    u32 m_locaOff = 0;
    u32 m_hmtxOff = 0;
    u32 m_kernOff = 0;
    u32 m_kernLen = 0;
    u32 m_nameOff = 0;
    u32 m_nameLen = 0;
    u32 m_cbdtOff = 0;
    u32 m_cbdtLen = 0;
    u32 m_cblcOff = 0;
    u32 m_cblcLen = 0;
    u32 m_sbixOff = 0;
    u32 m_sbixLen = 0;
    u16 m_numGlyphs = 0;
    u16 m_numHMetrics = 0;
    u16 m_locaFormat = 0;
    i32 m_unitsPerEm = 1000;
    i32 m_ascent = 800;
    i32 m_descent = -200;
    i32 m_lineGap = 0;
    i32 m_capHeight = 700;
    i32 m_xHeight = 520;
    i32 m_underlinePos = -100;
    i32 m_underlineThick = 50;
    i32 m_strikePos = 260;
    i32 m_strikeThick = 50;
};

void rasterizeEdges(const std::vector<Edge>& edges, const GlyphBox& box, std::vector<u8>& outAlpha, u32& outW, u32& outH, bool fauxBold = false);

}

}

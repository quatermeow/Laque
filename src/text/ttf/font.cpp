#include "text/ttf/font.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace laque::ttf {

namespace {

inline u16 rdU16(const u8* p, size_t off, size_t sz) {
    if (off + 2 > sz) return 0;
    return static_cast<u16>((static_cast<u16>(p[off]) << 8) | p[off + 1]);
}

inline std::int16_t rdI16(const u8* p, size_t off, size_t sz) {
    return static_cast<std::int16_t>(rdU16(p, off, sz));
}

inline u32 rdU32(const u8* p, size_t off, size_t sz) {
    if (off + 4 > sz) return 0;
    return (static_cast<u32>(p[off]) << 24) |
           (static_cast<u32>(p[off + 1]) << 16) |
           (static_cast<u32>(p[off + 2]) << 8) |
           static_cast<u32>(p[off + 3]);
}

constexpr u32 makeTag(char a, char b, char c, char d) {
    return (static_cast<u32>(static_cast<u8>(a)) << 24) |
           (static_cast<u32>(static_cast<u8>(b)) << 16) |
           (static_cast<u32>(static_cast<u8>(c)) << 8) |
           static_cast<u32>(static_cast<u8>(d));
}

inline f32 rdF2Dot14(const u8* p, size_t off, size_t sz) {
    return static_cast<f32>(rdI16(p, off, sz)) / 16384.0f;
}

}

u32 Font::findTable(u32 tag, u32& outLen) const {
    const u8* p = m_data.data();
    size_t sz = m_data.size();
    for (u16 i = 0; i < m_numTables; ++i) {
        size_t off = static_cast<size_t>(m_dirOffset) + 12u + static_cast<size_t>(i) * 16u;
        if (off + 16 > sz) break;
        if (rdU32(p, off, sz) == tag) {
            u32 toff = rdU32(p, off + 8, sz);
            u32 tlen = rdU32(p, off + 12, sz);
            if (toff <= sz && tlen <= sz - toff) {
                outLen = tlen;
                return toff;
            }
            return 0;
        }
    }
    outLen = 0;
    return 0;
}

u32 Font::collectionFaceCount(Span<const u8> bytes) {
    if (!bytes.ptr || bytes.count < 16) return 0;
    u32 tag = rdU32(bytes.ptr, 0, bytes.count);
    if (tag == makeTag('t', 't', 'c', 'f')) return rdU32(bytes.ptr, 8, bytes.count);
    if (tag == 0x00010000u || tag == makeTag('t', 'r', 'u', 'e') || tag == makeTag('t', 'y', 'p', '1')) return 1;
    return 0;
}

bool Font::load(Span<const u8> bytes, u32 faceIndex) {
    m_valid = false;
    m_data.clear();
    m_dirOffset = 0;
    if (!bytes.ptr || bytes.count < 64) return false;
    m_data.assign(bytes.ptr, bytes.ptr + bytes.count);
    const u8* p = m_data.data();
    size_t sz = m_data.size();

    u32 topTag = rdU32(p, 0, sz);
    if (topTag == makeTag('t', 't', 'c', 'f')) {
        u32 numFonts = rdU32(p, 8, sz);
        if (numFonts == 0 || faceIndex >= numFonts) return false;
        size_t offPos = 12u + static_cast<size_t>(faceIndex) * 4u;
        if (offPos + 4 > sz) return false;
        m_dirOffset = rdU32(p, offPos, sz);
        if (static_cast<size_t>(m_dirOffset) + 12u > sz) return false;
    }

    u32 sfnt = rdU32(p, m_dirOffset, sz);
    if (sfnt != 0x00010000u && sfnt != makeTag('t', 'r', 'u', 'e') && sfnt != makeTag('t', 'y', 'p', '1')) {
        return false;
    }
    m_numTables = rdU16(p, static_cast<size_t>(m_dirOffset) + 4u, sz);

    u32 headLen = 0, hheaLen = 0, maxpLen = 0, locaLen = 0, hmtxLen = 0, os2Len = 0;
    u32 headOff = findTable(makeTag('h', 'e', 'a', 'd'), headLen);
    u32 hheaOff = findTable(makeTag('h', 'h', 'e', 'a'), hheaLen);
    u32 maxpOff = findTable(makeTag('m', 'a', 'x', 'p'), maxpLen);
    m_locaOff = findTable(makeTag('l', 'o', 'c', 'a'), locaLen);
    m_glyfOff = findTable(makeTag('g', 'l', 'y', 'f'), m_glyfLen);
    m_hmtxOff = findTable(makeTag('h', 'm', 't', 'x'), hmtxLen);
    m_cmapOff = findTable(makeTag('c', 'm', 'a', 'p'), m_cmapLen);
    m_kernOff = findTable(makeTag('k', 'e', 'r', 'n'), m_kernLen);
    u32 os2Off = findTable(makeTag('O', 'S', '/', '2'), os2Len);

    if (!headOff || headLen < 54 || !hheaOff || hheaLen < 36 || !maxpOff || maxpLen < 6) return false;
    if (!m_locaOff || !m_glyfOff || !m_hmtxOff || !m_cmapOff) return false;

    m_unitsPerEm = rdU16(p, headOff + 18, sz);
    if (m_unitsPerEm == 0) m_unitsPerEm = 1000;
    m_locaFormat = rdU16(p, headOff + 50, sz);

    m_ascent = rdI16(p, hheaOff + 4, sz);
    m_descent = rdI16(p, hheaOff + 6, sz);
    m_lineGap = rdI16(p, hheaOff + 8, sz);
    m_numHMetrics = rdU16(p, hheaOff + 34, sz);
    m_numGlyphs = rdU16(p, maxpOff + 4, sz);

    if (os2Off && os2Len >= 90) {
        u16 ver = rdU16(p, os2Off, sz);
        std::int16_t cap = ver >= 2 ? rdI16(p, os2Off + 88, sz) : 0;
        m_capHeight = cap > 0 ? cap : static_cast<i32>(static_cast<f32>(m_ascent) * 0.72f);
    } else {
        m_capHeight = static_cast<i32>(static_cast<f32>(m_ascent) * 0.72f);
    }

    m_cmapFmt4 = 0;
    m_cmapFmt12 = 0;
    u16 numEnc = rdU16(p, m_cmapOff + 2, sz);
    for (u16 i = 0; i < numEnc; ++i) {
        size_t eo = m_cmapOff + 4u + static_cast<size_t>(i) * 8u;
        if (eo + 8 > sz) break;
        u16 pid = rdU16(p, eo, sz);
        u16 eid = rdU16(p, eo + 2, sz);
        u32 subOff = m_cmapOff + rdU32(p, eo + 4, sz);
        if (subOff + 4 > sz) continue;
        u16 fmt = rdU16(p, subOff, sz);
        bool unicode = (pid == 0) || (pid == 3 && (eid == 1 || eid == 10));
        if (!unicode) continue;
        if (fmt == 12) m_cmapFmt12 = subOff;
        else if (fmt == 4 && !m_cmapFmt4) m_cmapFmt4 = subOff;
    }

    m_valid = (m_cmapFmt4 != 0 || m_cmapFmt12 != 0);
    return m_valid;
}

f32 Font::scaleForPx(f32 px) const {
    if (!m_valid || m_unitsPerEm <= 0) return 0.0f;
    return px / static_cast<f32>(m_unitsPerEm);
}

u16 Font::glyphIndex(u32 cp) const {
    if (!m_valid) return 0;
    const u8* p = m_data.data();
    size_t sz = m_data.size();

    if (m_cmapFmt12) {
        u32 nGroups = rdU32(p, m_cmapFmt12 + 12, sz);
        u32 lo = 0, hi = nGroups;
        while (lo < hi) {
            u32 mid = lo + (hi - lo) / 2u;
            size_t go = m_cmapFmt12 + 16u + static_cast<size_t>(mid) * 12u;
            u32 start = rdU32(p, go, sz);
            u32 end = rdU32(p, go + 4, sz);
            if (cp < start) hi = mid;
            else if (cp > end) lo = mid + 1;
            else return static_cast<u16>(rdU32(p, go + 8, sz) + (cp - start));
        }
        return 0;
    }

    if (m_cmapFmt4 && cp <= 0xFFFFu) {
        u16 segCount = rdU16(p, m_cmapFmt4 + 6, sz) / 2u;
        size_t endBase = m_cmapFmt4 + 14u;
        size_t startBase = endBase + static_cast<size_t>(segCount) * 2u + 2u;
        size_t deltaBase = startBase + static_cast<size_t>(segCount) * 2u;
        size_t rangeBase = deltaBase + static_cast<size_t>(segCount) * 2u;
        for (u16 i = 0; i < segCount; ++i) {
            u16 endC = rdU16(p, endBase + i * 2u, sz);
            if (cp > endC) continue;
            u16 startC = rdU16(p, startBase + i * 2u, sz);
            if (cp < startC) return 0;
            std::int16_t delta = rdI16(p, deltaBase + i * 2u, sz);
            size_t ro = rangeBase + i * 2u;
            u16 rangeOff = rdU16(p, ro, sz);
            if (rangeOff == 0) return static_cast<u16>((cp + delta) & 0xFFFFu);
            size_t go = ro + rangeOff + (cp - startC) * 2u;
            u16 gid = rdU16(p, go, sz);
            return gid ? static_cast<u16>((gid + delta) & 0xFFFFu) : 0;
        }
    }
    return 0;
}

i32 Font::advanceWidth(u16 gid) const {
    if (!m_valid || m_numHMetrics == 0) return 0;
    u16 idx = gid < m_numHMetrics ? gid : static_cast<u16>(m_numHMetrics - 1u);
    return rdU16(m_data.data(), m_hmtxOff + static_cast<size_t>(idx) * 4u, m_data.size());
}

i32 Font::leftSideBearing(u16 gid) const {
    if (!m_valid || m_numHMetrics == 0) return 0;
    const u8* p = m_data.data();
    size_t sz = m_data.size();
    if (gid < m_numHMetrics) return rdI16(p, m_hmtxOff + static_cast<size_t>(gid) * 4u + 2u, sz);
    size_t extra = m_hmtxOff + static_cast<size_t>(m_numHMetrics) * 4u + static_cast<size_t>(gid - m_numHMetrics) * 2u;
    return rdI16(p, extra, sz);
}

i32 Font::kerning(u16 leftGid, u16 rightGid) const {
    if (!m_valid || !m_kernOff || m_kernLen < 18) return 0;
    const u8* p = m_data.data();
    size_t sz = m_data.size();
    u16 nTables = rdU16(p, m_kernOff + 2, sz);
    size_t off = m_kernOff + 4u;
    u32 key = (static_cast<u32>(leftGid) << 16) | rightGid;
    for (u16 t = 0; t < nTables && off + 14 <= sz; ++t) {
        u16 len = rdU16(p, off + 2, sz);
        u16 cov = rdU16(p, off + 4, sz);
        if ((cov >> 8) == 0 && (cov & 1u) != 0 && (cov & 2u) == 0 && len >= 14) {
            u16 nPairs = rdU16(p, off + 6, sz);
            u32 lo = 0, hi = nPairs;
            while (lo < hi) {
                u32 mid = lo + (hi - lo) / 2u;
                size_t po = off + 14u + static_cast<size_t>(mid) * 6u;
                u32 pk = rdU32(p, po, sz);
                if (key < pk) hi = mid;
                else if (key > pk) lo = mid + 1;
                else return rdI16(p, po + 4, sz);
            }
        }
        if (len == 0) break;
        off += len;
    }
    return 0;
}

u32 Font::glyphOffset(u16 gid, u32& outLen) const {
    outLen = 0;
    if (gid >= m_numGlyphs) return 0;
    const u8* p = m_data.data();
    size_t sz = m_data.size();
    u32 o0 = 0, o1 = 0;
    if (m_locaFormat == 0) {
        o0 = static_cast<u32>(rdU16(p, m_locaOff + static_cast<size_t>(gid) * 2u, sz)) * 2u;
        o1 = static_cast<u32>(rdU16(p, m_locaOff + static_cast<size_t>(gid + 1u) * 2u, sz)) * 2u;
    } else {
        o0 = rdU32(p, m_locaOff + static_cast<size_t>(gid) * 4u, sz);
        o1 = rdU32(p, m_locaOff + static_cast<size_t>(gid + 1u) * 4u, sz);
    }
    if (o1 <= o0 || o1 > m_glyfLen) return 0;
    outLen = o1 - o0;
    return m_glyfOff + o0;
}

void Font::flattenQuad(f32 x0, f32 y0, f32 cx, f32 cy, f32 x1, f32 y1, std::vector<Edge>& out, i32 depth) {
    f32 mx = 0.5f * (x0 + x1);
    f32 my = 0.5f * (y0 + y1);
    f32 dx = cx - mx;
    f32 dy = cy - my;
    if (depth >= 5 || (dx * dx + dy * dy) < 0.06f) {
        if (std::fabs(y1 - y0) > 0.0001f) out.push_back({ x0, y0, x1, y1 });
        return;
    }
    f32 x01 = 0.5f * (x0 + cx), y01 = 0.5f * (y0 + cy);
    f32 x12 = 0.5f * (cx + x1), y12 = 0.5f * (cy + y1);
    f32 x012 = 0.5f * (x01 + x12), y012 = 0.5f * (y01 + y12);
    flattenQuad(x0, y0, x01, y01, x012, y012, out, depth + 1);
    flattenQuad(x012, y012, x12, y12, x1, y1, out, depth + 1);
}

void Font::flattenContour(const ContourPt* pts, u32 count, std::vector<Edge>& out) {
    if (count < 2) return;
    u32 firstOn = count;
    for (u32 i = 0; i < count; ++i) {
        if (pts[i].onCurve) { firstOn = i; break; }
    }
    f32 sx = 0.0f, sy = 0.0f;
    u32 startIdx = 0;
    if (firstOn == count) {
        sx = 0.5f * (pts[count - 1].x + pts[0].x);
        sy = 0.5f * (pts[count - 1].y + pts[0].y);
        startIdx = 0;
    } else {
        sx = pts[firstOn].x;
        sy = pts[firstOn].y;
        startIdx = (firstOn + 1u) % count;
    }
    f32 cx = sx, cy = sy;
    bool hasCtrl = false;
    f32 ctrlX = 0.0f, ctrlY = 0.0f;
    for (u32 step = 0; step < count; ++step) {
        const ContourPt& pt = pts[(startIdx + step) % count];
        if (pt.onCurve) {
            if (hasCtrl) {
                flattenQuad(cx, cy, ctrlX, ctrlY, pt.x, pt.y, out, 0);
                hasCtrl = false;
            } else {
                if (std::fabs(pt.y - cy) > 0.0001f) out.push_back({ cx, cy, pt.x, pt.y });
            }
            cx = pt.x; cy = pt.y;
        } else {
            if (hasCtrl) {
                f32 mx = 0.5f * (ctrlX + pt.x);
                f32 my = 0.5f * (ctrlY + pt.y);
                flattenQuad(cx, cy, ctrlX, ctrlY, mx, my, out, 0);
                cx = mx; cy = my;
            }
            ctrlX = pt.x; ctrlY = pt.y;
            hasCtrl = true;
        }
    }
    if (hasCtrl) flattenQuad(cx, cy, ctrlX, ctrlY, sx, sy, out, 0);
    else if (std::fabs(sy - cy) > 0.0001f) out.push_back({ cx, cy, sx, sy });
}

void Font::appendGlyphEdges(u16 gid, f32 m00, f32 m01, f32 m10, f32 m11, f32 tx, f32 ty,
    f32 scale, i32 depth, std::vector<Edge>& out) const {
    if (depth > 6) return;
    u32 gLen = 0;
    u32 gOff = glyphOffset(gid, gLen);
    if (!gOff || gLen < 10) return;

    const u8* p = m_data.data();
    size_t sz = m_data.size();
    std::int16_t numContours = rdI16(p, gOff, sz);

    if (numContours >= 0) {
        if (numContours == 0) return;
        size_t endPtsOff = gOff + 10u;
        size_t insLenOff = endPtsOff + static_cast<size_t>(numContours) * 2u;
        if (insLenOff + 2 > sz) return;
        u16 numPts = static_cast<u16>(rdU16(p, insLenOff - 2u, sz) + 1u);
        u16 insLen = rdU16(p, insLenOff, sz);
        size_t pos = insLenOff + 2u + insLen;
        if (pos > sz) return;

        std::vector<u8> flags(numPts);
        for (u32 i = 0; i < numPts && pos < sz;) {
            u8 fl = p[pos++];
            flags[i++] = fl;
            if (fl & 8u) {
                if (pos >= sz) return;
                u8 rep = p[pos++];
                for (u32 r = 0; r < rep && i < numPts; ++r) flags[i++] = fl;
            }
        }
        std::vector<i32> xs(numPts), ys(numPts);
        i32 cur = 0;
        for (u32 i = 0; i < numPts; ++i) {
            u8 fl = flags[i];
            if (fl & 2u) {
                if (pos >= sz) return;
                i32 d = p[pos++];
                cur += (fl & 16u) ? d : -d;
            } else if (!(fl & 16u)) {
                cur += rdI16(p, pos, sz);
                pos += 2;
            }
            xs[i] = cur;
        }
        cur = 0;
        for (u32 i = 0; i < numPts; ++i) {
            u8 fl = flags[i];
            if (fl & 4u) {
                if (pos >= sz) return;
                i32 d = p[pos++];
                cur += (fl & 32u) ? d : -d;
            } else if (!(fl & 32u)) {
                cur += rdI16(p, pos, sz);
                pos += 2;
            }
            ys[i] = cur;
        }
        std::vector<ContourPt> pts(numPts);
        for (u32 i = 0; i < numPts; ++i) {
            f32 lx = static_cast<f32>(xs[i]);
            f32 ly = static_cast<f32>(ys[i]);
            pts[i].x = (m00 * lx + m01 * ly + tx) * scale;
            pts[i].y = -(m10 * lx + m11 * ly + ty) * scale;
            pts[i].onCurve = (flags[i] & 1u) != 0;
        }
        u32 start = 0;
        for (std::int16_t c = 0; c < numContours; ++c) {
            u16 end = rdU16(p, endPtsOff + static_cast<size_t>(c) * 2u, sz);
            if (end >= start && end < numPts) {
                flattenContour(pts.data() + start, static_cast<u32>(end - start + 1u), out);
            }
            start = static_cast<u32>(end + 1u);
        }
        return;
    }

    size_t pos = gOff + 10u;
    u16 compFlags = 0x20u;
    while ((compFlags & 0x20u) != 0 && pos + 4 <= sz) {
        compFlags = rdU16(p, pos, sz);
        u16 subGid = rdU16(p, pos + 2, sz);
        pos += 4;
        f32 atx = 0.0f, aty = 0.0f;
        if (compFlags & 1u) {
            if (compFlags & 2u) { atx = rdI16(p, pos, sz); aty = rdI16(p, pos + 2, sz); }
            pos += 4;
        } else {
            if (compFlags & 2u) { atx = static_cast<std::int8_t>(p[pos]); aty = static_cast<std::int8_t>(p[pos + 1]); }
            pos += 2;
        }
        f32 sm00 = 1.0f, sm01 = 0.0f, sm10 = 0.0f, sm11 = 1.0f;
        if (compFlags & 8u) {
            sm00 = sm11 = rdF2Dot14(p, pos, sz); pos += 2;
        } else if (compFlags & 64u) {
            sm00 = rdF2Dot14(p, pos, sz); sm11 = rdF2Dot14(p, pos + 2, sz); pos += 4;
        } else if (compFlags & 128u) {
            sm00 = rdF2Dot14(p, pos, sz); sm01 = rdF2Dot14(p, pos + 2, sz);
            sm10 = rdF2Dot14(p, pos + 4, sz); sm11 = rdF2Dot14(p, pos + 6, sz); pos += 8;
        }
        f32 cm00 = m00 * sm00 + m01 * sm10;
        f32 cm01 = m00 * sm01 + m01 * sm11;
        f32 cm10 = m10 * sm00 + m11 * sm10;
        f32 cm11 = m10 * sm01 + m11 * sm11;
        f32 ctx = m00 * atx + m01 * aty + tx;
        f32 cty = m10 * atx + m11 * aty + ty;
        appendGlyphEdges(subGid, cm00, cm01, cm10, cm11, ctx, cty, scale, depth + 1, out);
    }
}

bool Font::buildEdges(u16 gid, f32 scale, std::vector<Edge>& out, GlyphBox& box) const {
    out.clear();
    box = {};
    if (!m_valid || gid == 0 || scale <= 0.0f) return false;
    appendGlyphEdges(gid, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, scale, 0, out);
    if (out.empty()) return false;
    f32 minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
    for (const Edge& e : out) {
        minX = std::min(minX, std::min(e.x0, e.x1));
        minY = std::min(minY, std::min(e.y0, e.y1));
        maxX = std::max(maxX, std::max(e.x0, e.x1));
        maxY = std::max(maxY, std::max(e.y0, e.y1));
    }
    box.x0 = static_cast<i32>(std::floor(minX));
    box.y0 = static_cast<i32>(std::floor(minY));
    box.x1 = static_cast<i32>(std::ceil(maxX));
    box.y1 = static_cast<i32>(std::ceil(maxY));
    if (box.x1 <= box.x0) box.x1 = box.x0 + 1;
    if (box.y1 <= box.y0) box.y1 = box.y0 + 1;
    box.ok = (box.x1 - box.x0) <= 512 && (box.y1 - box.y0) <= 512;
    return box.ok;
}

}

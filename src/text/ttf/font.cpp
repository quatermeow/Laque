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

bool isValidSfnt(u32 tag) {
    return tag == 0x00010000u ||
           tag == makeTag('t', 'r', 'u', 'e') ||
           tag == makeTag('t', 'y', 'p', '1') ||
           tag == makeTag('O', 'T', 'T', 'O');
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
    if (isValidSfnt(tag)) return 1;
    return 0;
}

bool Font::load(Span<const u8> bytes, u32 faceIndex) {
    m_valid = false;
    m_isCff = false;
    m_isItalic = false;
    m_weightClass = 400;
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
    if (!isValidSfnt(sfnt)) return false;
    m_numTables = rdU16(p, static_cast<size_t>(m_dirOffset) + 4u, sz);

    u32 headLen = 0, hheaLen = 0, maxpLen = 0, locaLen = 0, hmtxLen = 0;
    u32 os2Len = 0, postLen = 0, cffLen = 0, gposLen = 0;
    u32 headOff = findTable(makeTag('h', 'e', 'a', 'd'), headLen);
    u32 hheaOff = findTable(makeTag('h', 'h', 'e', 'a'), hheaLen);
    u32 maxpOff = findTable(makeTag('m', 'a', 'x', 'p'), maxpLen);
    m_locaOff = findTable(makeTag('l', 'o', 'c', 'a'), locaLen);
    m_glyfOff = findTable(makeTag('g', 'l', 'y', 'f'), m_glyfLen);
    m_hmtxOff = findTable(makeTag('h', 'm', 't', 'x'), hmtxLen);
    m_cmapOff = findTable(makeTag('c', 'm', 'a', 'p'), m_cmapLen);
    m_kernOff = findTable(makeTag('k', 'e', 'r', 'n'), m_kernLen);
    m_nameOff = findTable(makeTag('n', 'a', 'm', 'e'), m_nameLen);
    m_cbdtOff = findTable(makeTag('C', 'B', 'D', 'T'), m_cbdtLen);
    m_cblcOff = findTable(makeTag('C', 'B', 'L', 'C'), m_cblcLen);
    m_sbixOff = findTable(makeTag('s', 'b', 'i', 'x'), m_sbixLen);
    u32 os2Off = findTable(makeTag('O', 'S', '/', '2'), os2Len);
    u32 postOff = findTable(makeTag('p', 'o', 's', 't'), postLen);
    u32 cffOff = findTable(makeTag('C', 'F', 'F', ' '), cffLen);
    u32 gposOff = findTable(makeTag('G', 'P', 'O', 'S'), gposLen);

    if (!headOff || headLen < 54 || !hheaOff || hheaLen < 36 || !maxpOff || maxpLen < 6) return false;
    if (!m_hmtxOff || !m_cmapOff) return false;

    bool hasGlyf = (m_locaOff != 0 && m_glyfOff != 0);
    bool hasCff = (cffOff != 0 && m_cff.parse(p, sz, cffOff, cffLen));
    bool hasBitmap = ((m_cbdtOff && m_cblcOff) || m_sbixOff);
    if (!hasGlyf && !hasCff && !hasBitmap) return false;
    m_isCff = !hasGlyf && hasCff;

    m_unitsPerEm = rdU16(p, headOff + 18, sz);
    if (m_unitsPerEm == 0) m_unitsPerEm = 1000;
    m_locaFormat = rdU16(p, headOff + 50, sz);
    u16 macStyle = rdU16(p, headOff + 44, sz);
    if (macStyle & 2u) m_isItalic = true;

    m_ascent = rdI16(p, hheaOff + 4, sz);
    m_descent = rdI16(p, hheaOff + 6, sz);
    m_lineGap = rdI16(p, hheaOff + 8, sz);
    m_numHMetrics = rdU16(p, hheaOff + 34, sz);
    m_numGlyphs = rdU16(p, maxpOff + 4, sz);

    m_capHeight = static_cast<i32>(static_cast<f32>(m_ascent) * 0.72f);
    m_xHeight = static_cast<i32>(static_cast<f32>(m_capHeight) * 0.72f);
    m_underlinePos = -static_cast<i32>(static_cast<f32>(m_unitsPerEm) * 0.10f);
    m_underlineThick = std::max<i32>(1, static_cast<i32>(static_cast<f32>(m_unitsPerEm) * 0.055f));
    m_strikePos = static_cast<i32>(static_cast<f32>(m_xHeight) * 0.56f);
    m_strikeThick = m_underlineThick;

    if (os2Off && os2Len >= 68) {
        m_weightClass = rdU16(p, os2Off + 4, sz);
        u16 fsSel = rdU16(p, os2Off + 62, sz);
        if (fsSel & 1u) m_isItalic = true;
        std::int16_t sPos = rdI16(p, os2Off + 28, sz);
        std::int16_t sThick = rdI16(p, os2Off + 26, sz);
        if (sPos > 0) m_strikePos = sPos;
        if (sThick > 0) m_strikeThick = sThick;
        if (os2Len >= 90) {
            u16 ver = rdU16(p, os2Off, sz);
            if (ver >= 2) {
                std::int16_t xh = rdI16(p, os2Off + 86, sz);
                std::int16_t cap = rdI16(p, os2Off + 88, sz);
                if (xh > 0) m_xHeight = xh;
                if (cap > 0) m_capHeight = cap;
            }
        }
    }
    if (postOff && postLen >= 12) {
        std::int16_t up = rdI16(p, postOff + 8, sz);
        std::int16_t ut = rdI16(p, postOff + 10, sz);
        if (up != 0) m_underlinePos = up;
        if (ut > 0) m_underlineThick = ut;
        i32 italicAngle = static_cast<i32>(rdU32(p, postOff + 4, sz));
        if (italicAngle != 0) m_isItalic = true;
    }

    if (gposOff && gposLen >= 10) {
        m_gpos.parse(p, sz, gposOff, gposLen);
    }

    m_cmapFmt4 = 0;
    m_cmapFmt6 = 0;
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
        else if (fmt == 6 && !m_cmapFmt6) m_cmapFmt6 = subOff;
    }

    m_valid = (m_cmapFmt4 != 0 || m_cmapFmt6 != 0 || m_cmapFmt12 != 0);
    return m_valid;
}

std::string Font::familyName() const {
    if (!m_nameOff || m_nameLen < 6) return {};
    const u8* p = m_data.data();
    size_t sz = m_data.size();
    u16 count = rdU16(p, m_nameOff + 2, sz);
    u16 strOff = rdU16(p, m_nameOff + 4, sz);
    size_t storage = static_cast<size_t>(m_nameOff) + strOff;
    for (u16 i = 0; i < count; ++i) {
        size_t ro = m_nameOff + 6u + static_cast<size_t>(i) * 12u;
        if (ro + 12 > sz) break;
        u16 pid = rdU16(p, ro, sz);
        u16 nid = rdU16(p, ro + 6, sz);
        if (nid != 1 && nid != 16) continue;
        u16 len = rdU16(p, ro + 8, sz);
        u16 off = rdU16(p, ro + 10, sz);
        if (storage + off + len > sz || len == 0) continue;
        if (pid == 3 || pid == 0) {
            std::string out;
            for (u16 j = 0; j + 1 < len; j += 2) {
                u16 ch = rdU16(p, storage + off + j, sz);
                if (ch < 128) out.push_back(static_cast<char>(ch));
            }
            if (!out.empty()) return out;
        } else if (pid == 1) {
            return std::string(reinterpret_cast<const char*>(p + storage + off), len);
        }
    }
    return {};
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
            else {
                u32 gid = rdU32(p, go + 8, sz) + (cp - start);
                return gid < m_numGlyphs ? static_cast<u16>(gid) : 0;
            }
        }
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
            if (rangeOff == 0) {
                u16 gid = static_cast<u16>((cp + delta) & 0xFFFFu);
                return gid < m_numGlyphs ? gid : 0;
            }
            size_t go = ro + rangeOff + (cp - startC) * 2u;
            u16 gid = rdU16(p, go, sz);
            gid = gid ? static_cast<u16>((gid + delta) & 0xFFFFu) : 0;
            return gid < m_numGlyphs ? gid : 0;
        }
    }

    if (m_cmapFmt6 && cp <= 0xFFFFu) {
        u16 first = rdU16(p, m_cmapFmt6 + 6, sz);
        u16 count = rdU16(p, m_cmapFmt6 + 8, sz);
        if (cp >= first && cp < static_cast<u32>(first) + count) {
            u16 gid = rdU16(p, m_cmapFmt6 + 10u + static_cast<size_t>(cp - first) * 2u, sz);
            return gid < m_numGlyphs ? gid : 0;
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
    if (!m_valid) return 0;
    if (m_gpos.valid()) {
        i32 gk = m_gpos.kerning(leftGid, rightGid);
        if (gk != 0) return gk;
    }
    if (!m_kernOff || m_kernLen < 18) return 0;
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

}

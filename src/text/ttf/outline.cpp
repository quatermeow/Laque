#include "text/ttf/font.h"
#include <algorithm>
#include <cmath>

namespace laque::ttf {

namespace {

inline u16 olU16(const u8* p, size_t off, size_t sz) {
    if (off + 2 > sz) return 0;
    return static_cast<u16>((static_cast<u16>(p[off]) << 8) | p[off + 1]);
}

inline std::int16_t olI16(const u8* p, size_t off, size_t sz) {
    return static_cast<std::int16_t>(olU16(p, off, sz));
}

inline u32 olU32(const u8* p, size_t off, size_t sz) {
    if (off + 4 > sz) return 0;
    return (static_cast<u32>(p[off]) << 24) |
           (static_cast<u32>(p[off + 1]) << 16) |
           (static_cast<u32>(p[off + 2]) << 8) |
           static_cast<u32>(p[off + 3]);
}

inline f32 olF2Dot14(const u8* p, size_t off, size_t sz) {
    return static_cast<f32>(olI16(p, off, sz)) / 16384.0f;
}

}

u32 Font::glyphOffset(u16 gid, u32& outLen) const {
    outLen = 0;
    if (!m_locaOff || !m_glyfOff || gid >= m_numGlyphs) return 0;
    const u8* p = m_data.data();
    size_t sz = m_data.size();
    u32 o0 = 0, o1 = 0;
    if (m_locaFormat == 0) {
        o0 = static_cast<u32>(olU16(p, m_locaOff + static_cast<size_t>(gid) * 2u, sz)) * 2u;
        o1 = static_cast<u32>(olU16(p, m_locaOff + static_cast<size_t>(gid + 1u) * 2u, sz)) * 2u;
    } else {
        o0 = olU32(p, m_locaOff + static_cast<size_t>(gid) * 4u, sz);
        o1 = olU32(p, m_locaOff + static_cast<size_t>(gid + 1u) * 4u, sz);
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
    if (depth >= 6 || (dx * dx + dy * dy) < 0.03f) {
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
            } else if (std::fabs(pt.y - cy) > 0.0001f) {
                out.push_back({ cx, cy, pt.x, pt.y });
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
    std::int16_t numContours = olI16(p, gOff, sz);

    if (numContours >= 0) {
        if (numContours == 0) return;
        size_t endPtsOff = gOff + 10u;
        size_t insLenOff = endPtsOff + static_cast<size_t>(numContours) * 2u;
        if (insLenOff + 2 > sz) return;
        u16 numPts = static_cast<u16>(olU16(p, insLenOff - 2u, sz) + 1u);
        u16 insLen = olU16(p, insLenOff, sz);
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
                cur += olI16(p, pos, sz);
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
                cur += olI16(p, pos, sz);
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
            u16 end = olU16(p, endPtsOff + static_cast<size_t>(c) * 2u, sz);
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
        compFlags = olU16(p, pos, sz);
        u16 subGid = olU16(p, pos + 2, sz);
        pos += 4;
        f32 atx = 0.0f, aty = 0.0f;
        if (compFlags & 1u) {
            if (compFlags & 2u) { atx = olI16(p, pos, sz); aty = olI16(p, pos + 2, sz); }
            pos += 4;
        } else {
            if (compFlags & 2u) { atx = static_cast<std::int8_t>(p[pos]); aty = static_cast<std::int8_t>(p[pos + 1]); }
            pos += 2;
        }
        f32 sm00 = 1.0f, sm01 = 0.0f, sm10 = 0.0f, sm11 = 1.0f;
        if (compFlags & 8u) {
            sm00 = sm11 = olF2Dot14(p, pos, sz); pos += 2;
        } else if (compFlags & 64u) {
            sm00 = olF2Dot14(p, pos, sz); sm11 = olF2Dot14(p, pos + 2, sz); pos += 4;
        } else if (compFlags & 128u) {
            sm00 = olF2Dot14(p, pos, sz); sm01 = olF2Dot14(p, pos + 2, sz);
            sm10 = olF2Dot14(p, pos + 4, sz); sm11 = olF2Dot14(p, pos + 6, sz); pos += 8;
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

bool Font::buildEdges(u16 gid, f32 scale, f32 subX, bool fauxItalic, std::vector<Edge>& out, GlyphBox& box) const {
    out.clear();
    box = {};
    if (!m_valid || gid == 0 || scale <= 0.0f) return false;
    if (m_isCff) {
        std::vector<CffEdge> ce;
        if (!m_cff.buildGlyphEdges(gid, scale, ce)) return false;
        out.reserve(ce.size());
        for (const CffEdge& e : ce) {
            f32 x0 = e.x0, y0 = e.y0, x1 = e.x1, y1 = e.y1;
            if (fauxItalic) {
                x0 -= y0 * 0.2125f;
                x1 -= y1 * 0.2125f;
            }
            out.push_back({ x0 + subX, y0, x1 + subX, y1 });
        }
    } else {
        appendGlyphEdges(gid, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, scale, 0, out);
        if (fauxItalic || subX != 0.0f) {
            for (Edge& e : out) {
                if (fauxItalic) {
                    e.x0 -= e.y0 * 0.2125f;
                    e.x1 -= e.y1 * 0.2125f;
                }
                e.x0 += subX;
                e.x1 += subX;
            }
        }
    }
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

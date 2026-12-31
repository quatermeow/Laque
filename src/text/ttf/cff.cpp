#include "text/ttf/cff.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace laque::ttf {

namespace {

inline u16 cffU16(const u8* p, size_t off, size_t sz) {
    if (off + 2 > sz) return 0;
    return static_cast<u16>((static_cast<u16>(p[off]) << 8) | p[off + 1]);
}

inline u32 cffOffset(const u8* p, size_t off, u8 offSize, size_t sz) {
    if (off + offSize > sz) return 0;
    u32 v = 0;
    for (u8 i = 0; i < offSize; ++i) v = (v << 8) | p[off + i];
    return v;
}

inline f32 readDictNumber(const u8* p, size_t& pos, size_t end) {
    u8 b0 = p[pos++];
    if (b0 >= 32 && b0 <= 246) return static_cast<f32>(static_cast<i32>(b0) - 139);
    if (b0 >= 247 && b0 <= 250 && pos < end) {
        return static_cast<f32>((static_cast<i32>(b0) - 247) * 256 + p[pos++] + 108);
    }
    if (b0 >= 251 && b0 <= 254 && pos < end) {
        return static_cast<f32>(-((static_cast<i32>(b0) - 251) * 256) - p[pos++] - 108);
    }
    if (b0 == 28 && pos + 1 < end) {
        i32 v = static_cast<std::int16_t>((static_cast<u16>(p[pos]) << 8) | p[pos + 1]);
        pos += 2;
        return static_cast<f32>(v);
    }
    if (b0 == 29 && pos + 3 < end) {
        i32 v = static_cast<i32>(
            (static_cast<u32>(p[pos]) << 24) |
            (static_cast<u32>(p[pos + 1]) << 16) |
            (static_cast<u32>(p[pos + 2]) << 8) |
            static_cast<u32>(p[pos + 3]));
        pos += 4;
        return static_cast<f32>(v);
    }
    if (b0 == 30) {
        char buf[64];
        size_t n = 0;
        while (pos < end && n + 2 < sizeof(buf)) {
            u8 b = p[pos++];
            u8 nibs[2] = { static_cast<u8>(b >> 4), static_cast<u8>(b & 0x0Fu) };
            for (u8 nb : nibs) {
                if (nb <= 9) buf[n++] = static_cast<char>('0' + nb);
                else if (nb == 10) buf[n++] = '.';
                else if (nb == 11) buf[n++] = 'E';
                else if (nb == 12) { buf[n++] = 'E'; buf[n++] = '-'; }
                else if (nb == 14) buf[n++] = '-';
                else if (nb == 15) { buf[n] = '\0'; return static_cast<f32>(std::strtod(buf, nullptr)); }
            }
        }
        buf[n] = '\0';
        return static_cast<f32>(std::strtod(buf, nullptr));
    }
    return 0.0f;
}

void pushEdge(std::vector<CffEdge>& out, f32 x0, f32 y0, f32 x1, f32 y1) {
    if (std::fabs(y1 - y0) > 0.0001f) out.push_back({ x0, y0, x1, y1 });
}

void flattenCubic(f32 x0, f32 y0, f32 x1, f32 y1, f32 x2, f32 y2, f32 x3, f32 y3,
    std::vector<CffEdge>& out, i32 depth) {
    f32 d1 = std::fabs((x1 - x3) * (y0 - y3) - (y1 - y3) * (x0 - x3));
    f32 d2 = std::fabs((x2 - x3) * (y0 - y3) - (y2 - y3) * (x0 - x3));
    f32 dx = x3 - x0;
    f32 dy = y3 - y0;
    f32 len2 = dx * dx + dy * dy;
    f32 tol = (d1 + d2);
    if (depth >= 6 || tol * tol <= 0.12f * (len2 + 1e-4f)) {
        pushEdge(out, x0, y0, x3, y3);
        return;
    }
    f32 x01 = 0.5f * (x0 + x1), y01 = 0.5f * (y0 + y1);
    f32 x12 = 0.5f * (x1 + x2), y12 = 0.5f * (y1 + y2);
    f32 x23 = 0.5f * (x2 + x3), y23 = 0.5f * (y2 + y3);
    f32 x012 = 0.5f * (x01 + x12), y012 = 0.5f * (y01 + y12);
    f32 x123 = 0.5f * (x12 + x23), y123 = 0.5f * (y12 + y23);
    f32 x0123 = 0.5f * (x012 + x123), y0123 = 0.5f * (y012 + y123);
    flattenCubic(x0, y0, x01, y01, x012, y012, x0123, y0123, out, depth + 1);
    flattenCubic(x0123, y0123, x123, y123, x23, y23, x3, y3, out, depth + 1);
}

struct ExecState {
    f32 stack[48] = {};
    i32 sp = 0;
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 firstX = 0.0f;
    f32 firstY = 0.0f;
    bool hasMove = false;
    bool open = false;
    i32 nStems = 0;
    f32 scale = 1.0f;
    std::vector<CffEdge>* out = nullptr;

    void push(f32 v) { if (sp < 48) stack[sp++] = v; }
    void clear() { sp = 0; }
    void closePath() {
        if (open) { pushEdge(*out, x * scale, -y * scale, firstX * scale, -firstY * scale); open = false; }
    }
    void moveTo(f32 nx, f32 ny) { closePath(); x = nx; y = ny; firstX = x; firstY = y; hasMove = true; open = true; }
    void lineTo(f32 nx, f32 ny) { pushEdge(*out, x * scale, -y * scale, nx * scale, -ny * scale); x = nx; y = ny; open = true; }
    void curveTo(f32 dx1, f32 dy1, f32 dx2, f32 dy2, f32 dx3, f32 dy3) {
        f32 x1 = x + dx1, y1 = y + dy1, x2 = x1 + dx2, y2 = y1 + dy2, x3 = x2 + dx3, y3 = y2 + dy3;
        flattenCubic(x * scale, -y * scale, x1 * scale, -y1 * scale, x2 * scale, -y2 * scale, x3 * scale, -y3 * scale, *out, 0);
        x = x3; y = y3; open = true;
    }
};

}

i32 CffFont::calcBias(u32 count) const {
    if (count < 1240) return 107;
    if (count < 33900) return 1131;
    return 32768;
}

CffFont::IndexInfo CffFont::parseIndex(size_t pos) const {
    IndexInfo info{};
    if (pos + 2 > m_end) return info;
    info.count = cffU16(m_data, pos, m_end);
    if (info.count == 0) {
        info.offTable = pos + 2;
        info.dataBase = pos + 2;
        info.valid = true;
        return info;
    }
    if (pos + 3 > m_end) return info;
    info.offSize = m_data[pos + 2];
    if (info.offSize < 1 || info.offSize > 4) return info;
    info.offTable = pos + 3;
    size_t tableBytes = static_cast<size_t>(info.count + 1u) * info.offSize;
    if (info.offTable + tableBytes > m_end) return info;
    info.dataBase = info.offTable + tableBytes - 1u;
    info.valid = true;
    return info;
}

bool CffFont::getIndexItem(const IndexInfo& idx, u32 i, size_t& outStart, size_t& outLen) const {
    if (!idx.valid || i >= idx.count) return false;
    u32 o0 = cffOffset(m_data, idx.offTable + static_cast<size_t>(i) * idx.offSize, idx.offSize, m_end);
    u32 o1 = cffOffset(m_data, idx.offTable + static_cast<size_t>(i + 1u) * idx.offSize, idx.offSize, m_end);
    if (o1 < o0) return false;
    outStart = idx.dataBase + o0;
    outLen = static_cast<size_t>(o1 - o0);
    return outStart <= m_end && outLen <= m_end - outStart;
}

void CffFont::parseTopDict(size_t start, size_t len) {
    size_t pos = start;
    size_t end = start + len;
    f32 args[48] = {};
    i32 n = 0;
    while (pos < end) {
        u8 b = m_data[pos];
        if (b >= 28) {
            f32 v = readDictNumber(m_data, pos, end);
            if (n < 48) args[n++] = v;
        } else if (b == 12) {
            ++pos;
            if (pos >= end) break;
            u8 op = m_data[pos++];
            if (op == 30) m_isCid = true;
            else if (op == 36 && n >= 1) m_fdArrayOff = static_cast<u32>(args[0]);
            else if (op == 37 && n >= 1) m_fdSelectOff = static_cast<u32>(args[0]);
            n = 0;
        } else {
            ++pos;
            if (b == 17 && n >= 1) m_charStringsOff = static_cast<u32>(args[0]);
            else if (b == 18 && n >= 2) {
                m_privateSize = static_cast<u32>(args[0]);
                m_privateOff = static_cast<u32>(args[1]);
            }
            n = 0;
        }
    }
}

void CffFont::parsePrivateDict(size_t start, size_t len, u32 privBase, SubrData& outSubrs) const {
    outSubrs = {};
    if (start >= m_end || len == 0 || len > m_end - start) return;
    size_t pos = start;
    size_t end = start + len;
    f32 args[48] = {};
    i32 n = 0;
    while (pos < end) {
        u8 b = m_data[pos];
        if (b >= 28) {
            f32 v = readDictNumber(m_data, pos, end);
            if (n < 48) args[n++] = v;
        } else if (b == 12) {
            pos += 2;
            n = 0;
        } else {
            ++pos;
            if (b == 19 && n >= 1) {
                size_t subOff = m_base + privBase + static_cast<u32>(args[0]);
                outSubrs.idx = parseIndex(subOff);
                outSubrs.bias = calcBias(outSubrs.idx.count);
            }
            n = 0;
        }
    }
}

u8 CffFont::selectFd(u16 gid) const {
    if (!m_isCid || m_fdSelectOff == 0 || m_fdSubrs.empty()) return 0;
    size_t p = m_base + m_fdSelectOff;
    if (p >= m_end) return 0;
    u8 fmt = m_data[p++];
    if (fmt == 0) {
        return (p + gid < m_end) ? m_data[p + gid] : 0;
    }
    if (fmt == 3 && p + 2 <= m_end) {
        u16 nRanges = cffU16(m_data, p, m_end);
        p += 2;
        for (u16 i = 0; i < nRanges && p + 5 <= m_end; ++i) {
            u16 first = cffU16(m_data, p, m_end);
            u8 fd = m_data[p + 2];
            u16 last = cffU16(m_data, p + 3, m_end);
            if (gid >= first && gid < last) return fd;
            p += 3;
        }
    }
    return 0;
}

bool CffFont::parse(const u8* fileData, size_t fileSize, u32 cffOff, u32 cffLen) {
    m_valid = false;
    m_fdSubrs.clear();
    if (!fileData || cffOff >= fileSize || cffLen < 8 || cffLen > fileSize - cffOff) return false;
    m_data = fileData;
    m_size = fileSize;
    m_base = cffOff;
    m_end = cffOff + cffLen;
    u8 major = m_data[m_base];
    u8 hdrSize = m_data[m_base + 2];
    if (major != 1 || hdrSize < 4 || m_base + hdrSize > m_end) return false;

    auto indexEnd = [&](const IndexInfo& idx) -> size_t {
        if (!idx.valid) return m_end;
        if (idx.count == 0) return idx.offTable;
        size_t s = 0, l = 0;
        if (!getIndexItem(idx, idx.count - 1u, s, l)) return m_end;
        return s + l;
    };

    IndexInfo nameIdx = parseIndex(m_base + hdrSize);
    if (!nameIdx.valid) return false;
    IndexInfo topDictIdx = parseIndex(indexEnd(nameIdx));
    if (!topDictIdx.valid || topDictIdx.count == 0) return false;
    IndexInfo strIdx = parseIndex(indexEnd(topDictIdx));
    if (!strIdx.valid) return false;
    m_globalSubrs.idx = parseIndex(indexEnd(strIdx));
    m_globalSubrs.bias = calcBias(m_globalSubrs.idx.count);

    size_t tdStart = 0, tdLen = 0;
    if (!getIndexItem(topDictIdx, 0, tdStart, tdLen)) return false;
    parseTopDict(tdStart, tdLen);
    if (m_charStringsOff == 0) return false;

    m_charStrings = parseIndex(m_base + m_charStringsOff);
    if (!m_charStrings.valid || m_charStrings.count == 0) return false;
    m_numGlyphs = static_cast<u16>(std::min<u32>(m_charStrings.count, 65535u));

    if (m_privateOff != 0 && m_privateSize != 0) {
        parsePrivateDict(m_base + m_privateOff, m_privateSize, m_privateOff, m_localSubrs);
    }

    if (m_isCid && m_fdArrayOff != 0) {
        IndexInfo fdIdx = parseIndex(m_base + m_fdArrayOff);
        if (fdIdx.valid) {
            m_fdSubrs.resize(fdIdx.count);
            for (u32 i = 0; i < fdIdx.count; ++i) {
                size_t fs = 0, fl = 0;
                if (!getIndexItem(fdIdx, i, fs, fl)) continue;
                size_t pos = fs, end = fs + fl;
                f32 args[48] = {};
                i32 n = 0;
                u32 pOff = 0, pSz = 0;
                while (pos < end) {
                    u8 b = m_data[pos];
                    if (b >= 28) {
                        f32 v = readDictNumber(m_data, pos, end);
                        if (n < 48) args[n++] = v;
                    } else if (b == 12) {
                        pos += 2; n = 0;
                    } else {
                        ++pos;
                        if (b == 18 && n >= 2) {
                            pSz = static_cast<u32>(args[0]);
                            pOff = static_cast<u32>(args[1]);
                        }
                        n = 0;
                    }
                }
                if (pOff && pSz) parsePrivateDict(m_base + pOff, pSz, pOff, m_fdSubrs[i]);
            }
        }
    }

    m_valid = true;
    return true;
}

bool CffFont::buildGlyphEdges(u16 gid, f32 scale, std::vector<CffEdge>& out) const {
    out.clear();
    if (!m_valid || gid >= m_numGlyphs || scale <= 0.0f) return false;
    size_t csStart = 0, csLen = 0;
    if (!getIndexItem(m_charStrings, gid, csStart, csLen)) return false;

    const SubrData* local = &m_localSubrs;
    if (m_isCid && !m_fdSubrs.empty()) {
        u8 fd = selectFd(gid);
        if (fd < m_fdSubrs.size()) local = &m_fdSubrs[fd];
    }

    ExecState st{};
    st.scale = scale;
    st.out = &out;

    auto exec = [&](auto&& self, size_t start, size_t len, i32 depth) -> bool {
        if (depth > 10 || start >= m_end || len > m_end - start) return false;
        size_t pos = start;
        size_t end = start + len;
        while (pos < end) {
            u8 b0 = m_data[pos++];
            if (b0 >= 32 && b0 <= 246) {
                st.push(static_cast<f32>(static_cast<i32>(b0) - 139));
            } else if (b0 >= 247 && b0 <= 250) {
                if (pos >= end) return false;
                st.push(static_cast<f32>((static_cast<i32>(b0) - 247) * 256 + m_data[pos++] + 108));
            } else if (b0 >= 251 && b0 <= 254) {
                if (pos >= end) return false;
                st.push(static_cast<f32>(-((static_cast<i32>(b0) - 251) * 256) - m_data[pos++] - 108));
            } else if (b0 == 28) {
                if (pos + 2 > end) return false;
                st.push(static_cast<f32>(static_cast<std::int16_t>((static_cast<u16>(m_data[pos]) << 8) | m_data[pos + 1])));
                pos += 2;
            } else if (b0 == 255) {
                if (pos + 4 > end) return false;
                i32 v = static_cast<i32>(
                    (static_cast<u32>(m_data[pos]) << 24) |
                    (static_cast<u32>(m_data[pos + 1]) << 16) |
                    (static_cast<u32>(m_data[pos + 2]) << 8) |
                    static_cast<u32>(m_data[pos + 3]));
                pos += 4;
                st.push(static_cast<f32>(v) / 65536.0f);
            } else if (b0 == 1 || b0 == 3 || b0 == 18 || b0 == 23) {
                st.nStems += st.sp / 2;
                st.clear();
            } else if (b0 == 19 || b0 == 20) {
                st.nStems += st.sp / 2;
                st.clear();
                size_t maskBytes = static_cast<size_t>((st.nStems + 7) / 8);
                if (pos + maskBytes > end) return false;
                pos += maskBytes;
            } else if (b0 == 21) {
                if (st.sp < 2) { st.clear(); continue; }
                i32 i = st.sp >= 3 ? st.sp - 2 : 0;
                st.moveTo(st.x + st.stack[i], st.y + st.stack[i + 1]);
                st.clear();
            } else if (b0 == 22) {
                if (st.sp < 1) { st.clear(); continue; }
                st.moveTo(st.x + st.stack[st.sp - 1], st.y);
                st.clear();
            } else if (b0 == 4) {
                if (st.sp < 1) { st.clear(); continue; }
                st.moveTo(st.x, st.y + st.stack[st.sp - 1]);
                st.clear();
            } else if (b0 == 5) {
                for (i32 i = 0; i + 1 < st.sp; i += 2) st.lineTo(st.x + st.stack[i], st.y + st.stack[i + 1]);
                st.clear();
            } else if (b0 == 6 || b0 == 7) {
                bool horiz = (b0 == 6);
                for (i32 i = 0; i < st.sp; ++i) {
                    if (horiz) st.lineTo(st.x + st.stack[i], st.y);
                    else st.lineTo(st.x, st.y + st.stack[i]);
                    horiz = !horiz;
                }
                st.clear();
            } else if (b0 == 8) {
                for (i32 i = 0; i + 5 < st.sp; i += 6) {
                    st.curveTo(st.stack[i], st.stack[i + 1], st.stack[i + 2], st.stack[i + 3], st.stack[i + 4], st.stack[i + 5]);
                }
                st.clear();
            } else if (b0 == 24) {
                i32 i = 0;
                for (; i + 7 < st.sp; i += 6) {
                    st.curveTo(st.stack[i], st.stack[i + 1], st.stack[i + 2], st.stack[i + 3], st.stack[i + 4], st.stack[i + 5]);
                }
                if (i + 1 < st.sp) st.lineTo(st.x + st.stack[i], st.y + st.stack[i + 1]);
                st.clear();
            } else if (b0 == 25) {
                i32 i = 0;
                for (; i + 7 < st.sp; i += 2) st.lineTo(st.x + st.stack[i], st.y + st.stack[i + 1]);
                if (i + 5 < st.sp) {
                    st.curveTo(st.stack[i], st.stack[i + 1], st.stack[i + 2], st.stack[i + 3], st.stack[i + 4], st.stack[i + 5]);
                }
                st.clear();
            } else if (b0 == 26) {
                i32 i = 0;
                f32 dx1 = 0.0f;
                if (st.sp & 1) dx1 = st.stack[i++];
                for (; i + 3 < st.sp; i += 4) {
                    st.curveTo(dx1, st.stack[i], st.stack[i + 1], st.stack[i + 2], 0.0f, st.stack[i + 3]);
                    dx1 = 0.0f;
                }
                st.clear();
            } else if (b0 == 27) {
                i32 i = 0;
                f32 dy1 = 0.0f;
                if (st.sp & 1) dy1 = st.stack[i++];
                for (; i + 3 < st.sp; i += 4) {
                    st.curveTo(st.stack[i], dy1, st.stack[i + 1], st.stack[i + 2], st.stack[i + 3], 0.0f);
                    dy1 = 0.0f;
                }
                st.clear();
            } else if (b0 == 30 || b0 == 31) {
                bool startV = (b0 == 30);
                i32 i = 0;
                while (i + 3 < st.sp) {
                    bool lastOdd = (st.sp - i == 5);
                    if (startV) {
                        st.curveTo(0.0f, st.stack[i], st.stack[i + 1], st.stack[i + 2], st.stack[i + 3], lastOdd ? st.stack[i + 4] : 0.0f);
                    } else {
                        st.curveTo(st.stack[i], 0.0f, st.stack[i + 1], st.stack[i + 2], lastOdd ? st.stack[i + 4] : 0.0f, st.stack[i + 3]);
                    }
                    i += lastOdd ? 5 : 4;
                    startV = !startV;
                }
                st.clear();
            } else if (b0 == 10 || b0 == 29) {
                if (st.sp < 1) return false;
                const SubrData* sd = (b0 == 10) ? local : &m_globalSubrs;
                i32 idx = static_cast<i32>(st.stack[--st.sp]) + sd->bias;
                if (idx >= 0) {
                    size_t ss = 0, sl = 0;
                    if (getIndexItem(sd->idx, static_cast<u32>(idx), ss, sl)) {
                        if (!self(self, ss, sl, depth + 1)) return false;
                    }
                }
            } else if (b0 == 11) {
                return true;
            } else if (b0 == 14) {
                st.closePath();
                return true;
            } else if (b0 == 12) {
                if (pos >= end) return false;
                u8 op = m_data[pos++];
                if (op == 34 && st.sp >= 7) {
                    st.curveTo(st.stack[0], 0.0f, st.stack[1], st.stack[2], st.stack[3], 0.0f);
                    st.curveTo(st.stack[4], 0.0f, st.stack[5], -st.stack[2], st.stack[6], 0.0f);
                } else if (op == 35 && st.sp >= 12) {
                    st.curveTo(st.stack[0], st.stack[1], st.stack[2], st.stack[3], st.stack[4], st.stack[5]);
                    st.curveTo(st.stack[6], st.stack[7], st.stack[8], st.stack[9], st.stack[10], st.stack[11]);
                } else if (op == 36 && st.sp >= 9) {
                    f32 sdy = st.stack[1] + st.stack[3] + st.stack[5] + st.stack[7];
                    st.curveTo(st.stack[0], st.stack[1], st.stack[2], st.stack[3], st.stack[4], 0.0f);
                    st.curveTo(st.stack[5], 0.0f, st.stack[6], st.stack[7], st.stack[8], -sdy);
                } else if (op == 37 && st.sp >= 11) {
                    f32 dx = st.stack[0] + st.stack[2] + st.stack[4] + st.stack[6] + st.stack[8];
                    f32 dy = st.stack[1] + st.stack[3] + st.stack[5] + st.stack[7] + st.stack[9];
                    bool hor = std::fabs(dx) > std::fabs(dy);
                    st.curveTo(st.stack[0], st.stack[1], st.stack[2], st.stack[3], st.stack[4], st.stack[5]);
                    if (hor) st.curveTo(st.stack[6], st.stack[7], st.stack[8], st.stack[9], st.stack[10], -dy);
                    else st.curveTo(st.stack[6], st.stack[7], st.stack[8], st.stack[9], -dx, st.stack[10]);
                }
                st.clear();
            }
        }
        return true;
    };

    if (!exec(exec, csStart, csLen, 0)) {
        out.clear();
        return false;
    }
    st.closePath();
    return !out.empty();
}

}

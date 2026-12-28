#include "render/pngcodec.h"
#include <algorithm>
#include <cstring>

namespace laque::png {

namespace {

inline u32 rdBe32(const u8* p) {
    return (static_cast<u32>(p[0]) << 24) | (static_cast<u32>(p[1]) << 16) |
           (static_cast<u32>(p[2]) << 8) | static_cast<u32>(p[3]);
}

struct BitReader {
    const u8* data = nullptr;
    size_t len = 0;
    size_t bytePos = 0;
    u64 buf = 0;
    int bits = 0;

    void fill() {
        while (bits <= 56 && bytePos < len) {
            buf |= static_cast<u64>(data[bytePos++]) << bits;
            bits += 8;
        }
    }
    u32 read(int n) {
        fill();
        if (n <= 0) return 0;
        if (bits < n) return 0;
        u32 v = static_cast<u32>(buf & ((1ull << n) - 1ull));
        buf >>= n;
        bits -= n;
        return v;
    }
    void alignByte() {
        int drop = bits & 7;
        buf >>= drop;
        bits -= drop;
    }
    bool ok() const { return bytePos <= len; }
};

struct HuffTable {
    static constexpr int kMaxBits = 15;
    int count[kMaxBits + 1] = {};
    std::vector<u16> syms;
    int maxLen = 0;

    bool build(const u8* lengths, int n) {
        std::memset(count, 0, sizeof(count));
        maxLen = 0;
        for (int i = 0; i < n; ++i) {
            if (lengths[i] > kMaxBits) return false;
            if (lengths[i] > 0) {
                ++count[lengths[i]];
                if (lengths[i] > maxLen) maxLen = lengths[i];
            }
        }
        int offsets[kMaxBits + 1] = {};
        int sum = 0;
        for (int i = 1; i <= kMaxBits; ++i) {
            offsets[i] = sum;
            sum += count[i];
        }
        syms.assign(static_cast<size_t>(sum), 0);
        for (int i = 0; i < n; ++i) {
            if (lengths[i] > 0) syms[static_cast<size_t>(offsets[lengths[i]]++)] = static_cast<u16>(i);
        }
        return true;
    }

    int decode(BitReader& br) const {
        br.fill();
        int code = 0, first = 0, index = 0;
        for (int len = 1; len <= maxLen; ++len) {
            if (br.bits < 1) { br.fill(); if (br.bits < 1) return -1; }
            code |= static_cast<int>(br.buf & 1ull);
            br.buf >>= 1;
            --br.bits;
            int cnt = count[len];
            if (code - cnt < first) {
                size_t idx = static_cast<size_t>(index + (code - first));
                return idx < syms.size() ? static_cast<int>(syms[idx]) : -1;
            }
            index += cnt;
            first = (first + cnt) << 1;
            code <<= 1;
        }
        return -1;
    }
};

bool inflateZlib(const u8* src, size_t len, std::vector<u8>& out) {
    if (len < 6) return false;
    u8 cmf = src[0], flg = src[1];
    if ((cmf & 0x0Fu) != 8u) return false;
    if (((static_cast<u32>(cmf) << 8) + flg) % 31u != 0) return false;
    if (flg & 0x20u) return false;

    static const int kLenBase[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
    static const int kLenExt[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
    static const int kDistBase[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
    static const int kDistExt[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };
    static const int kOrder[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };

    BitReader br{ src + 2, len - 6, 0, 0, 0 };
    out.clear();
    u32 bfinal = 0;
    while (!bfinal) {
        bfinal = br.read(1);
        u32 btype = br.read(2);
        if (btype == 0) {
            br.alignByte();
            u32 rlen = br.read(16);
            u32 nlen = br.read(16);
            if (((rlen ^ nlen) & 0xFFFFu) != 0xFFFFu) return false;
            for (u32 i = 0; i < rlen; ++i) out.push_back(static_cast<u8>(br.read(8)));
        } else if (btype == 1 || btype == 2) {
            HuffTable litTab, distTab;
            if (btype == 1) {
                u8 ll[288], dl[32];
                for (int i = 0; i <= 143; ++i) ll[i] = 8;
                for (int i = 144; i <= 255; ++i) ll[i] = 9;
                for (int i = 256; i <= 279; ++i) ll[i] = 7;
                for (int i = 280; i <= 287; ++i) ll[i] = 8;
                for (int i = 0; i < 32; ++i) dl[i] = 5;
                if (!litTab.build(ll, 288) || !distTab.build(dl, 32)) return false;
            } else {
                int hlit = static_cast<int>(br.read(5)) + 257;
                int hdist = static_cast<int>(br.read(5)) + 1;
                int hclen = static_cast<int>(br.read(4)) + 4;
                if (hlit > 286 || hdist > 30) return false;
                u8 cl[19] = {};
                for (int i = 0; i < hclen; ++i) cl[kOrder[i]] = static_cast<u8>(br.read(3));
                HuffTable codeTab;
                if (!codeTab.build(cl, 19)) return false;
                u8 lens[320] = {};
                int total = hlit + hdist;
                for (int i = 0; i < total;) {
                    int sym = codeTab.decode(br);
                    if (sym < 0) return false;
                    if (sym < 16) {
                        lens[i++] = static_cast<u8>(sym);
                    } else if (sym == 16) {
                        if (i == 0) return false;
                        int rep = static_cast<int>(br.read(2)) + 3;
                        u8 prev = lens[i - 1];
                        while (rep-- > 0 && i < total) lens[i++] = prev;
                    } else if (sym == 17) {
                        int rep = static_cast<int>(br.read(3)) + 3;
                        while (rep-- > 0 && i < total) lens[i++] = 0;
                    } else if (sym == 18) {
                        int rep = static_cast<int>(br.read(7)) + 11;
                        while (rep-- > 0 && i < total) lens[i++] = 0;
                    } else {
                        return false;
                    }
                }
                if (!litTab.build(lens, hlit) || !distTab.build(lens + hlit, hdist)) return false;
            }
            for (;;) {
                int sym = litTab.decode(br);
                if (sym < 0) return false;
                if (sym < 256) {
                    out.push_back(static_cast<u8>(sym));
                } else if (sym == 256) {
                    break;
                } else {
                    int li = sym - 257;
                    if (li < 0 || li >= 29) return false;
                    int matchLen = kLenBase[li] + static_cast<int>(br.read(kLenExt[li]));
                    int ds = distTab.decode(br);
                    if (ds < 0 || ds >= 30) return false;
                    size_t dist = static_cast<size_t>(kDistBase[ds] + static_cast<int>(br.read(kDistExt[ds])));
                    if (dist == 0 || dist > out.size()) return false;
                    for (int k = 0; k < matchLen; ++k) out.push_back(out[out.size() - dist]);
                }
            }
        } else {
            return false;
        }
    }
    return br.ok();
}

u8 paeth(u8 a, u8 b, u8 c) {
    int p = static_cast<int>(a) + static_cast<int>(b) - static_cast<int>(c);
    int pa = p >= a ? p - a : a - p;
    int pb = p >= b ? p - b : b - p;
    int pc = p >= c ? p - c : c - p;
    if (pa <= pb && pa <= pc) return a;
    if (pb <= pc) return b;
    return c;
}

}

bool decodeRgba(Span<const u8> bytes, u32& outW, u32& outH, std::vector<u8>& outRgba) {
    static const u8 kSig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    if (!bytes.ptr || bytes.count < 33 || std::memcmp(bytes.ptr, kSig, 8) != 0) return false;

    u32 w = 0, h = 0;
    u8 bitDepth = 0, colorType = 0, interlace = 0;
    std::vector<u8> idat;
    u8 pal[256][4] = {};
    u32 palCount = 0;
    for (int i = 0; i < 256; ++i) pal[i][3] = 255;

    size_t pos = 8;
    bool gotIhdr = false, gotEnd = false;
    while (pos + 12 <= bytes.count) {
        u32 clen = rdBe32(bytes.ptr + pos);
        const char* ctype = reinterpret_cast<const char*>(bytes.ptr + pos + 4);
        if (pos + 12 + clen > bytes.count) return false;
        const u8* cdata = bytes.ptr + pos + 8;
        if (std::memcmp(ctype, "IHDR", 4) == 0 && clen >= 13) {
            w = rdBe32(cdata);
            h = rdBe32(cdata + 4);
            bitDepth = cdata[8];
            colorType = cdata[9];
            interlace = cdata[12];
            gotIhdr = (w > 0 && h > 0 && w <= 16384 && h <= 16384 && (bitDepth == 8 || bitDepth == 16) && interlace == 0);
            if (!gotIhdr) return false;
        } else if (std::memcmp(ctype, "PLTE", 4) == 0) {
            palCount = std::min<u32>(clen / 3u, 256u);
            for (u32 i = 0; i < palCount; ++i) {
                pal[i][0] = cdata[i * 3u + 0u];
                pal[i][1] = cdata[i * 3u + 1u];
                pal[i][2] = cdata[i * 3u + 2u];
            }
        } else if (std::memcmp(ctype, "tRNS", 4) == 0 && colorType == 3) {
            u32 tc = std::min<u32>(clen, 256u);
            for (u32 i = 0; i < tc; ++i) pal[i][3] = cdata[i];
        } else if (std::memcmp(ctype, "IDAT", 4) == 0) {
            idat.insert(idat.end(), cdata, cdata + clen);
        } else if (std::memcmp(ctype, "IEND", 4) == 0) {
            gotEnd = true;
            break;
        }
        pos += 12 + clen;
    }
    if (!gotIhdr || !gotEnd || idat.empty()) return false;

    u32 ch = (colorType == 6) ? 4u : (colorType == 2 ? 3u : (colorType == 4 ? 2u : (colorType == 0 || colorType == 3 ? 1u : 0u)));
    if (ch == 0) return false;
    u32 bpp = ch * (bitDepth / 8u);
    size_t stride = static_cast<size_t>(w) * bpp;
    std::vector<u8> raw;
    if (!inflateZlib(idat.data(), idat.size(), raw)) return false;
    if (raw.size() < static_cast<size_t>(h) * (stride + 1u)) return false;

    std::vector<u8> prev(stride, 0), cur(stride, 0);
    outRgba.assign(static_cast<size_t>(w) * h * 4u, 255u);
    for (u32 y = 0; y < h; ++y) {
        const u8* rowIn = raw.data() + static_cast<size_t>(y) * (stride + 1u);
        u8 flt = rowIn[0];
        const u8* src = rowIn + 1;
        for (size_t x = 0; x < stride; ++x) {
            u8 a = x >= bpp ? cur[x - bpp] : 0;
            u8 b = prev[x];
            u8 c = x >= bpp ? prev[x - bpp] : 0;
            u8 v = src[x];
            if (flt == 0) cur[x] = v;
            else if (flt == 1) cur[x] = static_cast<u8>(v + a);
            else if (flt == 2) cur[x] = static_cast<u8>(v + b);
            else if (flt == 3) cur[x] = static_cast<u8>(v + ((static_cast<int>(a) + static_cast<int>(b)) >> 1));
            else if (flt == 4) cur[x] = static_cast<u8>(v + paeth(a, b, c));
            else return false;
        }
        u8* dst = outRgba.data() + static_cast<size_t>(y) * w * 4u;
        u32 step = bitDepth / 8u;
        for (u32 x = 0; x < w; ++x) {
            const u8* px = cur.data() + static_cast<size_t>(x) * bpp;
            if (colorType == 6) {
                dst[x * 4u + 0u] = px[0]; dst[x * 4u + 1u] = px[step];
                dst[x * 4u + 2u] = px[step * 2u]; dst[x * 4u + 3u] = px[step * 3u];
            } else if (colorType == 2) {
                dst[x * 4u + 0u] = px[0]; dst[x * 4u + 1u] = px[step];
                dst[x * 4u + 2u] = px[step * 2u]; dst[x * 4u + 3u] = 255u;
            } else if (colorType == 4) {
                dst[x * 4u + 0u] = px[0]; dst[x * 4u + 1u] = px[0];
                dst[x * 4u + 2u] = px[0]; dst[x * 4u + 3u] = px[step];
            } else if (colorType == 0) {
                dst[x * 4u + 0u] = px[0]; dst[x * 4u + 1u] = px[0];
                dst[x * 4u + 2u] = px[0]; dst[x * 4u + 3u] = 255u;
            } else {
                u8 idx = px[0];
                dst[x * 4u + 0u] = pal[idx][0]; dst[x * 4u + 1u] = pal[idx][1];
                dst[x * 4u + 2u] = pal[idx][2]; dst[x * 4u + 3u] = pal[idx][3];
            }
        }
        prev.swap(cur);
    }
    outW = w; outH = h;
    return true;
}

}

#include "render/pngcodec.h"
#include <algorithm>
#include <cstring>

namespace laque::png {

namespace {

inline void pushBe32(std::vector<u8>& out, u32 v) {
    out.push_back(static_cast<u8>((v >> 24) & 255u));
    out.push_back(static_cast<u8>((v >> 16) & 255u));
    out.push_back(static_cast<u8>((v >> 8) & 255u));
    out.push_back(static_cast<u8>(v & 255u));
}

u32 crc32(const u8* buf, size_t len) {
    u32 crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= buf[i];
        for (int b = 0; b < 8; ++b) crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
    }
    return ~crc;
}

void pushChunk(std::vector<u8>& out, const char type[4], const u8* data, size_t len) {
    pushBe32(out, static_cast<u32>(len));
    size_t start = out.size();
    out.insert(out.end(), type, type + 4);
    if (len > 0) out.insert(out.end(), data, data + len);
    pushBe32(out, crc32(out.data() + start, 4 + len));
}

struct BitWriter {
    std::vector<u8> out;
    u64 buf = 0;
    int bits = 0;

    void put(u32 val, int n) {
        buf |= static_cast<u64>(val) << bits;
        bits += n;
        while (bits >= 8) {
            out.push_back(static_cast<u8>(buf & 255u));
            buf >>= 8;
            bits -= 8;
        }
    }
    void putRev(u32 code, int n) {
        u32 r = 0;
        for (int i = 0; i < n; ++i) r = (r << 1) | ((code >> i) & 1u);
        put(r, n);
    }
    void flush() {
        if (bits > 0) { out.push_back(static_cast<u8>(buf & 255u)); buf = 0; bits = 0; }
    }
};

void emitFixedLit(BitWriter& bw, int sym) {
    if (sym <= 143) bw.putRev(static_cast<u32>(0x30 + sym), 8);
    else if (sym <= 255) bw.putRev(static_cast<u32>(0x190 + (sym - 144)), 9);
    else if (sym <= 279) bw.putRev(static_cast<u32>(sym - 256), 7);
    else bw.putRev(static_cast<u32>(0xC0 + (sym - 280)), 8);
}

void emitMatch(BitWriter& bw, int len, int dist) {
    static const int kLenBase[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
    static const int kLenExt[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
    static const int kDistBase[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
    static const int kDistExt[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };
    int li = 28;
    for (int i = 0; i < 28; ++i) {
        if (len < kLenBase[i + 1]) { li = i; break; }
    }
    emitFixedLit(bw, 257 + li);
    if (kLenExt[li]) bw.put(static_cast<u32>(len - kLenBase[li]), kLenExt[li]);
    int di = 29;
    for (int i = 0; i < 29; ++i) {
        if (dist < kDistBase[i + 1]) { di = i; break; }
    }
    bw.putRev(static_cast<u32>(di), 5);
    if (kDistExt[di]) bw.put(static_cast<u32>(dist - kDistBase[di]), kDistExt[di]);
}

void deflateZlib(const std::vector<u8>& raw, std::vector<u8>& outZ) {
    BitWriter bw;
    bw.out.reserve(raw.size() / 2u + 64u);
    bw.out.push_back(0x78);
    bw.out.push_back(0x5E);
    bw.put(1, 1);
    bw.put(1, 2);

    constexpr u32 kHashBits = 14;
    constexpr u32 kHashMask = (1u << kHashBits) - 1u;
    std::vector<i32> head(1u << kHashBits, -1);
    size_t n = raw.size();
    u32 a = 1u, b = 0u;
    size_t i = 0;
    auto adlerStep = [&](size_t idx) {
        a = (a + raw[idx]) % 65521u;
        b = (b + a) % 65521u;
    };

    while (i < n) {
        int bestLen = 0, bestDist = 0;
        if (i + 3 < n) {
            u32 h = ((static_cast<u32>(raw[i]) << 10) ^ (static_cast<u32>(raw[i + 1]) << 5) ^ raw[i + 2] ^ (static_cast<u32>(raw[i + 3]) << 3)) & kHashMask;
            i32 prev = head[h];
            head[h] = static_cast<i32>(i);
            if (prev >= 0 && i - static_cast<size_t>(prev) <= 32768u) {
                size_t p = static_cast<size_t>(prev);
                int maxL = static_cast<int>(std::min<size_t>(258u, n - i));
                int m = 0;
                while (m < maxL && raw[p + m] == raw[i + m]) ++m;
                if (m >= 4) {
                    bestLen = m;
                    bestDist = static_cast<int>(i - p);
                }
            }
        }
        if (bestLen >= 4) {
            emitMatch(bw, bestLen, bestDist);
            for (int k = 0; k < bestLen; ++k) adlerStep(i + k);
            i += static_cast<size_t>(bestLen);
        } else {
            emitFixedLit(bw, raw[i]);
            adlerStep(i);
            ++i;
        }
    }
    emitFixedLit(bw, 256);
    bw.flush();
    pushBe32(bw.out, (b << 16) | a);
    outZ.swap(bw.out);
}

bool packCompressedPng(u32 w, u32 h, const std::vector<u8>& raw, std::vector<u8>& out) {
    out.clear();
    std::vector<u8> z;
    deflateZlib(raw, z);
    static const u8 sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    out.insert(out.end(), sig, sig + 8);
    u8 ihdr[13] = {};
    ihdr[0] = static_cast<u8>(w >> 24); ihdr[1] = static_cast<u8>(w >> 16);
    ihdr[2] = static_cast<u8>(w >> 8); ihdr[3] = static_cast<u8>(w);
    ihdr[4] = static_cast<u8>(h >> 24); ihdr[5] = static_cast<u8>(h >> 16);
    ihdr[6] = static_cast<u8>(h >> 8); ihdr[7] = static_cast<u8>(h);
    ihdr[8] = 8; ihdr[9] = 6;
    pushChunk(out, "IHDR", ihdr, 13);
    pushChunk(out, "IDAT", z.data(), z.size());
    pushChunk(out, "IEND", nullptr, 0);
    return true;
}

}

bool encodeRgba(u32 width, u32 height, const u8* rgba, u32 rowPitch, bool flipY, std::vector<u8>& outPng) {
    if (width == 0 || height == 0 || !rgba || rowPitch < width * 4u) return false;
    std::vector<u8> raw;
    raw.reserve(static_cast<size_t>(height) * (1u + static_cast<size_t>(width) * 4u));
    for (u32 y = 0; y < height; ++y) {
        u32 sy = flipY ? (height - 1u - y) : y;
        const u8* src = rgba + static_cast<size_t>(sy) * rowPitch;
        raw.push_back(1);
        for (u32 x = 0; x < width; ++x) {
            for (u32 c = 0; c < 4u; ++c) {
                u8 cur = src[x * 4u + c];
                u8 left = x > 0 ? src[(x - 1u) * 4u + c] : 0;
                raw.push_back(static_cast<u8>(cur - left));
            }
        }
    }
    return packCompressedPng(width, height, raw, outPng);
}

bool encodeBgra(u32 width, u32 height, const u8* bgra, u32 rowPitch, std::vector<u8>& outPng) {
    if (width == 0 || height == 0 || !bgra || rowPitch < width * 4u) return false;
    std::vector<u8> raw;
    raw.reserve(static_cast<size_t>(height) * (1u + static_cast<size_t>(width) * 4u));
    for (u32 y = 0; y < height; ++y) {
        const u8* src = bgra + static_cast<size_t>(y) * rowPitch;
        raw.push_back(1);
        for (u32 x = 0; x < width; ++x) {
            u8 cur[4] = { src[x * 4u + 2u], src[x * 4u + 1u], src[x * 4u + 0u], 255u };
            u8 left[4] = { x > 0 ? src[(x - 1u) * 4u + 2u] : u8{0}, x > 0 ? src[(x - 1u) * 4u + 1u] : u8{0},
                           x > 0 ? src[(x - 1u) * 4u + 0u] : u8{0}, x > 0 ? u8{255} : u8{0} };
            for (u32 c = 0; c < 4u; ++c) raw.push_back(static_cast<u8>(cur[c] - left[c]));
        }
    }
    return packCompressedPng(width, height, raw, outPng);
}

}

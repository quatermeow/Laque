#include "text/ttf/fallback.h"
#include <algorithm>
#include <fstream>

namespace laque::ttf {

namespace {

constexpr u8 kIdSans = 0;
constexpr u8 kIdSansBold = 1;
constexpr u8 kIdSansItalic = 2;
constexpr u8 kIdMono = 3;
constexpr u8 kIdMonoBold = 4;
constexpr u8 kIdFallbackBase = 5;
constexpr size_t kMaxFallbacks = 26;

static const char* const kSansRegular[] = {
    "/system/fonts/Roboto-Regular.ttf",
    "/system/fonts/NotoSans-Regular.ttf",
    "/system/fonts/DroidSans.ttf",
    "/System/Library/Fonts/SFNS.ttf",
    "/System/Library/Fonts/Supplemental/Arial.ttf",
    "/System/Library/Fonts/Helvetica.ttc",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
    "/usr/share/fonts/truetype/ubuntu/Ubuntu-R.ttf",
    "/usr/share/fonts/TTF/DejaVuSans.ttf",
    "/usr/share/fonts/noto/NotoSans-Regular.ttf",
    "C:/Windows/Fonts/segoeui.ttf",
    "C:/Windows/Fonts/arial.ttf",
};

static const char* const kSansBold[] = {
    "/system/fonts/Roboto-Bold.ttf",
    "/system/fonts/NotoSans-Bold.ttf",
    "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
    "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
    "/usr/share/fonts/truetype/ubuntu/Ubuntu-B.ttf",
    "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
    "C:/Windows/Fonts/segoeuib.ttf",
    "C:/Windows/Fonts/arialbd.ttf",
};

static const char* const kSansItalic[] = {
    "/system/fonts/Roboto-Italic.ttf",
    "/system/fonts/NotoSans-Italic.ttf",
    "/System/Library/Fonts/Supplemental/Arial Italic.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans-Oblique.ttf",
    "/usr/share/fonts/truetype/noto/NotoSans-Italic.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationSans-Italic.ttf",
    "/usr/share/fonts/truetype/ubuntu/Ubuntu-RI.ttf",
    "/usr/share/fonts/TTF/DejaVuSans-Oblique.ttf",
    "C:/Windows/Fonts/segoeuii.ttf",
    "C:/Windows/Fonts/ariali.ttf",
};

static const char* const kMonoRegular[] = {
    "/system/fonts/DroidSansMono.ttf",
    "/system/fonts/RobotoMono-Regular.ttf",
    "/System/Library/Fonts/Menlo.ttc",
    "/System/Library/Fonts/Supplemental/Courier New.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
    "/usr/share/fonts/truetype/noto/NotoSansMono-Regular.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
    "/usr/share/fonts/TTF/DejaVuSansMono.ttf",
    "C:/Windows/Fonts/consola.ttf",
};

static const char* const kMonoBold[] = {
    "/system/fonts/RobotoMono-Bold.ttf",
    "/System/Library/Fonts/Supplemental/Courier New Bold.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationMono-Bold.ttf",
    "/usr/share/fonts/TTF/DejaVuSansMono-Bold.ttf",
    "C:/Windows/Fonts/consolab.ttf",
};

static const char* const kFallbackCandidates[] = {
    "/system/fonts/NotoColorEmoji.ttf",
    "/system/fonts/NotoSansArabic-Regular.ttf",
    "/system/fonts/NotoSansHebrew-Regular.ttf",
    "/system/fonts/NotoSansSymbols-Regular.ttf",
    "/system/fonts/NotoSansSymbols2-Regular.ttf",
    "/system/fonts/NotoSansCJK-Regular.ttc",
    "/System/Library/Fonts/Apple Color Emoji.ttc",
    "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
    "/System/Library/Fonts/Hiragino Sans GB.ttc",
    "/System/Library/Fonts/AppleSDGothicNeo.ttc",
    "/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "/usr/share/fonts/truetype/noto/NotoSansArabic-Regular.ttf",
    "/usr/share/fonts/truetype/noto/NotoSansHebrew-Regular.ttf",
    "/usr/share/fonts/truetype/noto/NotoSansSymbols-Regular.ttf",
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/truetype/freefont/FreeSans.ttf",
    "C:/Windows/Fonts/seguiemj.ttf",
    "C:/Windows/Fonts/seguisym.ttf",
    "C:/Windows/Fonts/tahoma.ttf",
    "C:/Windows/Fonts/msyh.ttc",
    "C:/Windows/Fonts/malgun.ttf",
};

u32 decodeNextUtf8(const char*& p, const char* end) {
    unsigned char b0 = static_cast<unsigned char>(*p++);
    if (b0 < 0x80) return b0;
    if ((b0 & 0xE0) == 0xC0 && p < end) {
        return ((b0 & 0x1Fu) << 6) | (static_cast<unsigned char>(*p++) & 0x3Fu);
    }
    if ((b0 & 0xF0) == 0xE0 && p + 1 < end) {
        u32 b1 = static_cast<unsigned char>(*p++);
        u32 b2 = static_cast<unsigned char>(*p++);
        return ((b0 & 0x0Fu) << 12) | ((b1 & 0x3Fu) << 6) | (b2 & 0x3Fu);
    }
    if ((b0 & 0xF8) == 0xF0 && p + 2 < end) {
        u32 b1 = static_cast<unsigned char>(*p++);
        u32 b2 = static_cast<unsigned char>(*p++);
        u32 b3 = static_cast<unsigned char>(*p++);
        return ((b0 & 0x07u) << 18) | ((b1 & 0x3Fu) << 12) | ((b2 & 0x3Fu) << 6) | (b3 & 0x3Fu);
    }
    return b0;
}

}

bool isRtlCodepoint(u32 cp) {
    return (cp >= 0x0590u && cp <= 0x08FFu) ||
           (cp >= 0xFB1Du && cp <= 0xFDFFu) ||
           (cp >= 0xFE70u && cp <= 0xFEFFu) ||
           (cp >= 0x1EE00u && cp <= 0x1EEFFu);
}

bool isAsciiDigit(u32 cp) {
    return cp >= '0' && cp <= '9';
}

bool isBidiNeutral(u32 cp) {
    return cp <= 0x2Fu || (cp >= 0x3Au && cp <= 0x40u) ||
           (cp >= 0x5Bu && cp <= 0x60u) || (cp >= 0x7Bu && cp <= 0xBFu) ||
           (cp >= 0x2000u && cp <= 0x206Fu);
}

bool hasRtlText(Str utf8) {
    const char* p = utf8.data();
    const char* end = p + utf8.size();
    while (p < end) {
        if (static_cast<unsigned char>(*p) < 0x80) { ++p; continue; }
        if (isRtlCodepoint(decodeNextUtf8(p, end))) return true;
    }
    return false;
}

u32 mirrorBracket(u32 cp) {
    switch (cp) {
    case '(': return ')';
    case ')': return '(';
    case '[': return ']';
    case ']': return '[';
    case '{': return '}';
    case '}': return '{';
    case '<': return '>';
    case '>': return '<';
    case 0x00ABu: return 0x00BBu;
    case 0x00BBu: return 0x00ABu;
    default: return cp;
    }
}

void reorderBidiLine(const u32* inCps, u32 count, std::vector<u32>& outCps) {
    outCps.clear();
    if (!inCps || count == 0) return;
    bool anyRtl = false;
    for (u32 i = 0; i < count; ++i) {
        if (isRtlCodepoint(inCps[i])) { anyRtl = true; break; }
    }
    if (!anyRtl) {
        outCps.assign(inCps, inCps + count);
        return;
    }

    std::vector<u8> level(count, 1u);
    for (u32 i = 0; i < count; ++i) {
        u32 cp = inCps[i];
        if (isRtlCodepoint(cp)) {
            level[i] = 1u;
        } else if (isAsciiDigit(cp)) {
            level[i] = 2u;
        } else if (isBidiNeutral(cp)) {
            level[i] = 1u;
        } else {
            level[i] = 2u;
        }
    }
    for (u32 i = 1; i + 1 < count; ++i) {
        if (isBidiNeutral(inCps[i]) && level[i - 1] == 2u && level[i + 1] == 2u) {
            level[i] = 2u;
        }
    }

    outCps.assign(inCps, inCps + count);
    u32 i = 0;
    while (i < count) {
        if (level[i] == 2u) {
            u32 j = i;
            while (j < count && level[j] == 2u) ++j;
            std::reverse(outCps.begin() + i, outCps.begin() + j);
            i = j;
        } else {
            outCps[i] = mirrorBracket(outCps[i]);
            ++i;
        }
    }
    std::reverse(outCps.begin(), outCps.end());
}

bool readFontFile(const char* path, std::vector<u8>& out) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs) return false;
    auto sz = ifs.tellg();
    if (sz <= 0 || sz > 64 * 1024 * 1024) return false;
    out.resize(static_cast<size_t>(sz));
    ifs.seekg(0, std::ios::beg);
    return static_cast<bool>(ifs.read(reinterpret_cast<char*>(out.data()), sz));
}

bool FontStack::isLoadedPath(const std::string& p) const {
    for (const auto& s : m_loadedPaths) {
        if (s == p) return true;
    }
    return false;
}

bool FontStack::tryLoadSlot(Font& dst, const char* const* paths, size_t count) {
    std::vector<u8> bytes;
    for (size_t i = 0; i < count; ++i) {
        if (readFontFile(paths[i], bytes) && dst.load({ bytes.data(), static_cast<u32>(bytes.size()) }, 0)) {
            m_loadedPaths.emplace_back(paths[i]);
            return true;
        }
    }
    return false;
}

void FontStack::initSystemFonts() {
    m_loadedPaths.clear();
    m_pendingFallbacks.clear();
    m_nextFallbackIdx = 0;
    if (!m_sans.valid()) tryLoadSlot(m_sans, kSansRegular, sizeof(kSansRegular) / sizeof(kSansRegular[0]));
    if (!m_sansBold.valid()) tryLoadSlot(m_sansBold, kSansBold, sizeof(kSansBold) / sizeof(kSansBold[0]));
    if (!m_sansItalic.valid()) tryLoadSlot(m_sansItalic, kSansItalic, sizeof(kSansItalic) / sizeof(kSansItalic[0]));
    if (!m_mono.valid()) tryLoadSlot(m_mono, kMonoRegular, sizeof(kMonoRegular) / sizeof(kMonoRegular[0]));
    if (!m_monoBold.valid()) tryLoadSlot(m_monoBold, kMonoBold, sizeof(kMonoBold) / sizeof(kMonoBold[0]));
    for (const char* p : kFallbackCandidates) {
        if (!isLoadedPath(p)) m_pendingFallbacks.emplace_back(p);
    }
}

bool FontStack::setPrimary(TextFamily slot, Span<const u8> bytes, u32 faceIndex) {
    Font& dst = (slot == TextFamily::Mono) ? m_mono : m_sans;
    return dst.load(bytes, faceIndex);
}

bool FontStack::addFallback(Span<const u8> bytes, u32 faceIndex) {
    if (m_fallbacks.size() >= kMaxFallbacks) return false;
    Font f;
    if (!f.load(bytes, faceIndex)) return false;
    m_fallbacks.push_back(std::move(f));
    return true;
}

bool FontStack::addFallbackPath(Str path) {
    std::string p(path);
    if (isLoadedPath(p)) return true;
    std::vector<u8> bytes;
    if (!readFontFile(p.c_str(), bytes)) return false;
    if (!addFallback({ bytes.data(), static_cast<u32>(bytes.size()) }, 0)) return false;
    m_loadedPaths.push_back(std::move(p));
    return true;
}

const Font& FontStack::primary(TextFamily family, bool bold, bool italic) const {
    if (family == TextFamily::Mono) {
        if (bold && m_monoBold.valid()) return m_monoBold;
        if (m_mono.valid()) return m_mono;
    }
    if (bold && m_sansBold.valid()) return m_sansBold;
    if (italic && m_sansItalic.valid()) return m_sansItalic;
    return m_sans;
}

const Font* FontStack::fontById(u8 fontId) const {
    switch (fontId) {
    case kIdSans: return m_sans.valid() ? &m_sans : nullptr;
    case kIdSansBold: return m_sansBold.valid() ? &m_sansBold : nullptr;
    case kIdSansItalic: return m_sansItalic.valid() ? &m_sansItalic : nullptr;
    case kIdMono: return m_mono.valid() ? &m_mono : nullptr;
    case kIdMonoBold: return m_monoBold.valid() ? &m_monoBold : nullptr;
    default: break;
    }
    size_t idx = static_cast<size_t>(fontId - kIdFallbackBase);
    if (idx < m_fallbacks.size() && m_fallbacks[idx].valid()) return &m_fallbacks[idx];
    return m_sans.valid() ? &m_sans : nullptr;
}

void FontStack::ensureFallbacksFor(u32 cp) {
    std::vector<u8> bytes;
    while (m_nextFallbackIdx < m_pendingFallbacks.size() && m_fallbacks.size() < kMaxFallbacks) {
        const std::string& p = m_pendingFallbacks[m_nextFallbackIdx++];
        if (isLoadedPath(p)) continue;
        if (!readFontFile(p.c_str(), bytes)) continue;
        Font f;
        if (!f.load({ bytes.data(), static_cast<u32>(bytes.size()) }, 0)) continue;
        m_loadedPaths.push_back(p);
        bool hit = f.hasGlyph(cp);
        m_fallbacks.push_back(std::move(f));
        if (hit) return;
    }
}

ResolvedGlyph FontStack::resolve(u32 cp, TextFamily family, bool bold, bool italic) {
    auto tryFont = [&](const Font& f, u8 id) -> ResolvedGlyph {
        if (!f.valid()) return {};
        u16 g = f.glyphIndex(cp);
        if (g != 0) return { &f, g, id };
        return {};
    };

    if (family == TextFamily::Mono) {
        if (bold) {
            if (auto r = tryFont(m_monoBold, kIdMonoBold); r.font) return r;
        }
        if (auto r = tryFont(m_mono, kIdMono); r.font) return r;
    } else {
        if (bold) {
            if (auto r = tryFont(m_sansBold, kIdSansBold); r.font) return r;
        }
        if (italic) {
            if (auto r = tryFont(m_sansItalic, kIdSansItalic); r.font) return r;
        }
        if (auto r = tryFont(m_sans, kIdSans); r.font) return r;
    }

    if (auto r = tryFont(m_sans, kIdSans); r.font) return r;
    for (size_t i = 0; i < m_fallbacks.size(); ++i) {
        if (auto r = tryFont(m_fallbacks[i], static_cast<u8>(kIdFallbackBase + i)); r.font) return r;
    }

    if (cp > 32) {
        size_t before = m_fallbacks.size();
        ensureFallbacksFor(cp);
        for (size_t i = before; i < m_fallbacks.size(); ++i) {
            if (auto r = tryFont(m_fallbacks[i], static_cast<u8>(kIdFallbackBase + i)); r.font) return r;
        }
    }

    const Font& pf = primary(family, bold, italic);
    u8 pid = (family == TextFamily::Mono && m_mono.valid()) ? kIdMono : kIdSans;
    return { pf.valid() ? &pf : nullptr, 0, pid };
}

}

#include "text/ttf/fallback.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace laque::ttf {

namespace {

constexpr u8 kIdFallbackBase = 8;
constexpr size_t kMaxFallbacks = 48;
constexpr std::streamoff kMaxFontBytes = 256ll * 1024ll * 1024ll;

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

static const char* const kSansBoldItalic[] = {
    "/system/fonts/Roboto-BoldItalic.ttf",
    "/system/fonts/NotoSans-BoldItalic.ttf",
    "/System/Library/Fonts/Supplemental/Arial Bold Italic.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans-BoldOblique.ttf",
    "/usr/share/fonts/truetype/noto/NotoSans-BoldItalic.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationSans-BoldItalic.ttf",
    "/usr/share/fonts/truetype/ubuntu/Ubuntu-BI.ttf",
    "/usr/share/fonts/TTF/DejaVuSans-BoldOblique.ttf",
    "C:/Windows/Fonts/segoeuiz.ttf",
    "C:/Windows/Fonts/arialbi.ttf",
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

static const char* const kMonoItalic[] = {
    "/system/fonts/RobotoMono-Italic.ttf",
    "/System/Library/Fonts/Supplemental/Courier New Italic.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Oblique.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationMono-Italic.ttf",
    "/usr/share/fonts/TTF/DejaVuSansMono-Oblique.ttf",
    "C:/Windows/Fonts/consolai.ttf",
};

static const char* const kMonoBoldItalic[] = {
    "/system/fonts/RobotoMono-BoldItalic.ttf",
    "/System/Library/Fonts/Supplemental/Courier New Bold Italic.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-BoldOblique.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationMono-BoldItalic.ttf",
    "/usr/share/fonts/TTF/DejaVuSansMono-BoldOblique.ttf",
    "C:/Windows/Fonts/consolaz.ttf",
};

static const char* const kFallbackCandidates[] = {
    "/system/fonts/NotoColorEmoji.ttf",
    "/system/fonts/NotoSansArabic-Regular.ttf",
    "/system/fonts/NotoSansHebrew-Regular.ttf",
    "/system/fonts/NotoSansDevanagari-Regular.ttf",
    "/system/fonts/NotoSansThai-Regular.ttf",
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
    "C:/Windows/Fonts/YuGothR.ttc",
};

std::string lowerAscii(Str s) {
    std::string out(s);
    for (char& ch : out) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return out;
}

bool hasFontExtension(const std::filesystem::path& p) {
    std::string ext = lowerAscii(p.extension().string());
    return ext == ".ttf" || ext == ".otf" || ext == ".ttc" || ext == ".otc";
}

void collectSystemFontDirs(std::vector<std::string>& outDirs) {
#if defined(_WIN32)
    outDirs.emplace_back("C:/Windows/Fonts");
    char localBuf[512] = {};
    size_t len = 0;
    if (getenv_s(&len, localBuf, sizeof(localBuf), "LOCALAPPDATA") == 0 && len > 1) {
        outDirs.emplace_back(std::string(localBuf) + "/Microsoft/Windows/Fonts");
    }
#elif defined(__APPLE__)
    outDirs.emplace_back("/System/Library/Fonts");
    outDirs.emplace_back("/System/Library/Fonts/Supplemental");
    outDirs.emplace_back("/Library/Fonts");
    if (const char* home = std::getenv("HOME")) {
        outDirs.emplace_back(std::string(home) + "/Library/Fonts");
    }
#elif defined(__ANDROID__)
    outDirs.emplace_back("/system/fonts");
#else
    outDirs.emplace_back("/usr/share/fonts");
    outDirs.emplace_back("/usr/local/share/fonts");
    if (const char* home = std::getenv("HOME")) {
        outDirs.emplace_back(std::string(home) + "/.local/share/fonts");
        outDirs.emplace_back(std::string(home) + "/.fonts");
    }
#endif
}

u8 slotId(u32 fi, u32 bi, u32 ii) {
    return static_cast<u8>((fi << 2) | (bi << 1) | ii);
}

}

bool readFontFile(const char* path, std::vector<u8>& out) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs) return false;
    std::streamoff sz = static_cast<std::streamoff>(ifs.tellg());
    if (sz <= 0 || sz > kMaxFontBytes) return false;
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

void FontStack::loadSystemSlotsFor(u32 fi) {
    if (fi == 0) {
        if (!m_slots[0][0][0].valid()) tryLoadSlot(m_slots[0][0][0], kSansRegular, sizeof(kSansRegular) / sizeof(kSansRegular[0]));
        if (!m_slots[0][1][0].valid()) tryLoadSlot(m_slots[0][1][0], kSansBold, sizeof(kSansBold) / sizeof(kSansBold[0]));
        if (!m_slots[0][0][1].valid()) tryLoadSlot(m_slots[0][0][1], kSansItalic, sizeof(kSansItalic) / sizeof(kSansItalic[0]));
        if (!m_slots[0][1][1].valid()) tryLoadSlot(m_slots[0][1][1], kSansBoldItalic, sizeof(kSansBoldItalic) / sizeof(kSansBoldItalic[0]));
    } else {
        if (!m_slots[1][0][0].valid()) tryLoadSlot(m_slots[1][0][0], kMonoRegular, sizeof(kMonoRegular) / sizeof(kMonoRegular[0]));
        if (!m_slots[1][1][0].valid()) tryLoadSlot(m_slots[1][1][0], kMonoBold, sizeof(kMonoBold) / sizeof(kMonoBold[0]));
        if (!m_slots[1][0][1].valid()) tryLoadSlot(m_slots[1][0][1], kMonoItalic, sizeof(kMonoItalic) / sizeof(kMonoItalic[0]));
        if (!m_slots[1][1][1].valid()) tryLoadSlot(m_slots[1][1][1], kMonoBoldItalic, sizeof(kMonoBoldItalic) / sizeof(kMonoBoldItalic[0]));
    }
}

void FontStack::initSystemFonts() {
    m_loadedPaths.clear();
    m_pendingFallbacks.clear();
    m_nextFallbackIdx = 0;
    loadSystemSlotsFor(0);
    loadSystemSlotsFor(1);
    for (const char* p : kFallbackCandidates) {
        if (!isLoadedPath(p)) m_pendingFallbacks.emplace_back(p);
    }
}

bool FontStack::setPrimary(TextFamily slot, Span<const u8> bytes, u32 faceIndex) {
    u32 fi = static_cast<u32>(slot) & 1u;
    Font base;
    if (!base.load(bytes, faceIndex)) return false;
    for (u32 b = 0; b < 2; ++b) {
        for (u32 it = 0; it < 2; ++it) m_slots[fi][b][it] = Font{};
    }
    u32 bi = base.weightClass() >= 600 ? 1u : 0u;
    u32 ii = base.isItalicFace() ? 1u : 0u;
    m_slots[fi][bi][ii] = std::move(base);
    if (bi != 0 || ii != 0) m_slots[fi][0][0].load(bytes, faceIndex);
    u32 faces = Font::collectionFaceCount(bytes);
    for (u32 f = 0; f < faces && f < 16u; ++f) {
        if (f == faceIndex) continue;
        Font sub;
        if (!sub.load(bytes, f)) continue;
        u32 sb = sub.weightClass() >= 600 ? 1u : 0u;
        u32 si = sub.isItalicFace() ? 1u : 0u;
        if (!m_slots[fi][sb][si].valid()) m_slots[fi][sb][si] = std::move(sub);
    }
    m_customSlot[fi] = true;
    return true;
}

bool FontStack::setStyled(TextFamily slot, Weight weight, bool italic, Span<const u8> bytes, u32 faceIndex) {
    u32 fi = static_cast<u32>(slot) & 1u;
    u32 bi = (weight == Weight::SemiBold || weight == Weight::Bold) ? 1u : 0u;
    u32 ii = italic ? 1u : 0u;
    Font f;
    if (!f.load(bytes, faceIndex)) return false;
    if (!m_customSlot[fi]) {
        for (u32 b = 0; b < 2; ++b) {
            for (u32 it = 0; it < 2; ++it) m_slots[fi][b][it] = Font{};
        }
        m_customSlot[fi] = true;
    }
    m_slots[fi][bi][ii] = std::move(f);
    return true;
}

bool FontStack::loadFamily(Str familyName, TextFamily slot) {
    if (familyName.empty()) return false;
    std::string target = lowerAscii(familyName);
    std::vector<std::string> dirs;
    collectSystemFontDirs(dirs);
    u32 fi = static_cast<u32>(slot) & 1u;
    bool foundAny = false;
    std::vector<u8> bytes;
    std::error_code ec;
    for (const std::string& dir : dirs) {
        if (!std::filesystem::exists(dir, ec)) continue;
        for (auto it = std::filesystem::recursive_directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec);
             it != std::filesystem::recursive_directory_iterator(); ++it) {
            if (ec) break;
            if (!it->is_regular_file(ec) || !hasFontExtension(it->path())) continue;
            if (!readFontFile(it->path().string().c_str(), bytes)) continue;
            Span<const u8> sp{ bytes.data(), static_cast<u32>(bytes.size()) };
            u32 nf = std::min<u32>(Font::collectionFaceCount(sp), 16u);
            for (u32 f = 0; f < nf; ++f) {
                Font cand;
                if (!cand.load(sp, f)) continue;
                std::string fn = lowerAscii(cand.familyName());
                if (fn != target) continue;
                if (!foundAny) {
                    for (u32 b = 0; b < 2; ++b) {
                        for (u32 ii = 0; ii < 2; ++ii) m_slots[fi][b][ii] = Font{};
                    }
                    m_customSlot[fi] = true;
                    foundAny = true;
                }
                u32 bi = cand.weightClass() >= 600 ? 1u : 0u;
                u32 ii = cand.isItalicFace() ? 1u : 0u;
                if (!m_slots[fi][bi][ii].valid()) m_slots[fi][bi][ii] = std::move(cand);
            }
        }
    }
    return foundAny;
}

void FontStack::clearCustom(TextFamily slot) {
    u32 fi = static_cast<u32>(slot) & 1u;
    for (u32 b = 0; b < 2; ++b) {
        for (u32 ii = 0; ii < 2; ++ii) m_slots[fi][b][ii] = Font{};
    }
    m_customSlot[fi] = false;
    loadSystemSlotsFor(fi);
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
    u32 fi = static_cast<u32>(family) & 1u;
    u32 bi = bold ? 1u : 0u;
    u32 ii = italic ? 1u : 0u;
    if (m_slots[fi][bi][ii].valid()) return m_slots[fi][bi][ii];
    if (bi && m_slots[fi][1][0].valid()) return m_slots[fi][1][0];
    if (ii && m_slots[fi][0][1].valid()) return m_slots[fi][0][1];
    if (m_slots[fi][0][0].valid()) return m_slots[fi][0][0];
    if (m_slots[0][bi][ii].valid()) return m_slots[0][bi][ii];
    return m_slots[0][0][0];
}

const Font* FontStack::fontById(u8 fontId) const {
    if (fontId < kIdFallbackBase) {
        u32 fi = (fontId >> 2) & 1u;
        u32 bi = (fontId >> 1) & 1u;
        u32 ii = fontId & 1u;
        return m_slots[fi][bi][ii].valid() ? &m_slots[fi][bi][ii] : nullptr;
    }
    size_t idx = static_cast<size_t>(fontId - kIdFallbackBase);
    if (idx < m_fallbacks.size() && m_fallbacks[idx].valid()) return &m_fallbacks[idx];
    return m_slots[0][0][0].valid() ? &m_slots[0][0][0] : nullptr;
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
    auto trySlot = [&](u32 fi, u32 bi, u32 ii) -> ResolvedGlyph {
        const Font& f = m_slots[fi][bi][ii];
        if (!f.valid()) return {};
        u16 g = f.glyphIndex(cp);
        if (g == 0) return {};
        bool fb = bold && (bi == 0 && f.weightClass() < 600);
        bool fit = italic && (ii == 0 && !f.isItalicFace());
        return { &f, g, slotId(fi, bi, ii), fb, fit };
    };

    u32 fi = static_cast<u32>(family) & 1u;
    u32 bi = bold ? 1u : 0u;
    u32 ii = italic ? 1u : 0u;

    if (auto r = trySlot(fi, bi, ii); r.font) return r;
    if (bi) {
        if (auto r = trySlot(fi, 1, 0); r.font) return r;
    }
    if (ii) {
        if (auto r = trySlot(fi, 0, 1); r.font) return r;
    }
    if (auto r = trySlot(fi, 0, 0); r.font) return r;
    if (fi != 0) {
        if (auto r = trySlot(0, bi, ii); r.font) return r;
        if (auto r = trySlot(0, 0, 0); r.font) return r;
    }

    for (size_t i = 0; i < m_fallbacks.size(); ++i) {
        if (!m_fallbacks[i].valid()) continue;
        u16 g = m_fallbacks[i].glyphIndex(cp);
        if (g != 0) {
            return { &m_fallbacks[i], g, static_cast<u8>(kIdFallbackBase + i),
                bold && m_fallbacks[i].weightClass() < 600,
                italic && !m_fallbacks[i].isItalicFace() };
        }
    }

    if (cp > 32 && !isZeroWidthCodepoint(cp)) {
        size_t before = m_fallbacks.size();
        ensureFallbacksFor(cp);
        for (size_t i = before; i < m_fallbacks.size(); ++i) {
            u16 g = m_fallbacks[i].glyphIndex(cp);
            if (g != 0) {
                return { &m_fallbacks[i], g, static_cast<u8>(kIdFallbackBase + i),
                    bold && m_fallbacks[i].weightClass() < 600,
                    italic && !m_fallbacks[i].isItalicFace() };
            }
        }
    }

    const Font& pf = primary(family, bold, italic);
    return { pf.valid() ? &pf : nullptr, 0, slotId(fi, 0, 0), false, false };
}

}

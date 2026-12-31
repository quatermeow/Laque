#include "text/unicode.h"
#include "core/str.h"
#include <algorithm>
#include <cmath>

namespace laque {

bool isZeroWidthCodepoint(u32 cp) {
    if (cp < 0x20u && cp != '\n' && cp != '\r' && cp != '\t') return true;
    if (cp >= 0x7Fu && cp <= 0x9Fu) return true;
    if (cp == 0x00ADu || cp == 0x034Fu || cp == 0x061Cu || cp == 0x180Eu) return true;
    if (cp >= 0x200Bu && cp <= 0x200Fu) return true;
    if (cp >= 0x202Au && cp <= 0x202Eu) return true;
    if (cp >= 0x2060u && cp <= 0x206Fu) return true;
    if (cp >= 0xFE00u && cp <= 0xFE0Fu) return true;
    if (cp == 0xFEFFu) return true;
    if (cp >= 0xFFF9u && cp <= 0xFFFBu) return true;
    if (cp >= 0xE0100u && cp <= 0xE01EFu) return true;
    return false;
}

bool isCombiningMark(u32 cp) {
    if (cp >= 0x0300u && cp <= 0x036Fu) return true;
    if (cp >= 0x0483u && cp <= 0x0489u) return true;
    if (cp >= 0x0591u && cp <= 0x05BDu) return true;
    if (cp == 0x05BFu || cp == 0x05C1u || cp == 0x05C2u || cp == 0x05C4u || cp == 0x05C5u || cp == 0x05C7u) return true;
    if (cp >= 0x0610u && cp <= 0x061Au) return true;
    if (cp >= 0x064Bu && cp <= 0x065Fu) return true;
    if (cp == 0x0670u || (cp >= 0x06D6u && cp <= 0x06DCu) || (cp >= 0x06DFu && cp <= 0x06E4u)) return true;
    if (cp == 0x06E7u || cp == 0x06E8u || (cp >= 0x06EAu && cp <= 0x06EDu)) return true;
    if (cp == 0x0711u || (cp >= 0x0730u && cp <= 0x074Au)) return true;
    if (cp >= 0x0900u && cp <= 0x0903u) return true;
    if (cp >= 0x093Au && cp <= 0x094Fu) return true;
    if (cp >= 0x0951u && cp <= 0x0957u) return true;
    if (cp == 0x0E31u || (cp >= 0x0E34u && cp <= 0x0E3Au) || (cp >= 0x0E47u && cp <= 0x0E4Eu)) return true;
    if (cp >= 0x1AB0u && cp <= 0x1AFFu) return true;
    if (cp >= 0x1DC0u && cp <= 0x1DFFu) return true;
    if (cp >= 0x20D0u && cp <= 0x20FFu) return true;
    if (cp >= 0x3099u && cp <= 0x309Au) return true;
    if (cp >= 0xFE20u && cp <= 0xFE2Fu) return true;
    return false;
}

bool isCjkWide(u32 cp) {
    return (cp >= 0x1100u && cp <= 0x115Fu) ||
           (cp >= 0x2E80u && cp <= 0xA4CFu) ||
           (cp >= 0xAC00u && cp <= 0xD7A3u) ||
           (cp >= 0xF900u && cp <= 0xFAFFu) ||
           (cp >= 0xFE10u && cp <= 0xFE6Fu) ||
           (cp >= 0xFF00u && cp <= 0xFF60u) ||
           (cp >= 0xFFE0u && cp <= 0xFFE6u) ||
           (cp >= 0x20000u && cp <= 0x2FFFDu) ||
           (cp >= 0x30000u && cp <= 0x3FFFDu);
}

bool isEmojiCandidate(u32 cp) {
    if (cp >= 0x1F000u && cp <= 0x1FAFFu) return true;
    if (cp >= 0x2600u && cp <= 0x27BFu) return true;
    if (cp >= 0x2B00u && cp <= 0x2BFFu) return true;
    if (cp >= 0x2300u && cp <= 0x23FFu) return true;
    if (cp == 0x00A9u || cp == 0x00AEu || cp == 0x203Cu || cp == 0x2049u) return true;
    if (cp == 0x2122u || cp == 0x2139u || (cp >= 0x2194u && cp <= 0x2199u) || cp == 0x21A9u || cp == 0x21AAu) return true;
    if (cp == 0x24C2u || cp == 0x25AAu || cp == 0x25ABu || cp == 0x25B6u || cp == 0x25C0u || (cp >= 0x25FBu && cp <= 0x25FEu)) return true;
    if (cp == 0x2934u || cp == 0x2935u || (cp >= 0x2B05u && cp <= 0x2B07u) || cp == 0x3030u || cp == 0x303Du || cp == 0x3297u || cp == 0x3299u) return true;
    return false;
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
    size_t pos = 0;
    while (pos < utf8.size()) {
        if (static_cast<u8>(utf8[pos]) < 0x80u) {
            ++pos;
            continue;
        }
        if (isRtlCodepoint(utf8Decode(utf8, pos))) return true;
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
    case 0x2039u: return 0x203Au;
    case 0x203Au: return 0x2039u;
    default: return cp;
    }
}

void reorderBidiLine(const u32* inCps, u32 count, std::vector<u32>& outCps) {
    outCps.clear();
    if (!inCps || count == 0) return;
    bool anyRtl = false;
    for (u32 i = 0; i < count; ++i) {
        if (isRtlCodepoint(inCps[i])) {
            anyRtl = true;
            break;
        }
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
        } else if (isBidiNeutral(cp) || isZeroWidthCodepoint(cp) || isCombiningMark(cp)) {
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
    for (u32 i = 1; i < count; ++i) {
        if (isCombiningMark(inCps[i]) && level[i - 1] == 2u) {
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

f32 srgbUnitToLin(f32 c) {
    c = clampf(c, 0.0f, 1.0f);
    return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
}

f32 linUnitToSrgb(f32 c) {
    c = clampf(c, 0.0f, 1.0f);
    return c <= 0.0031308f ? c * 12.92f : (1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f);
}

f32 computeTextGammaBoost(Color textColor, bool darkBg) {
    f32 luma = 0.2126f * clampf(textColor.r, 0.0f, 1.0f)
             + 0.7152f * clampf(textColor.g, 0.0f, 1.0f)
             + 0.0722f * clampf(textColor.b, 0.0f, 1.0f);
    f32 darkBoost = lerpf(1.22f, 0.96f, luma);
    f32 lightBoost = lerpf(1.42f, 1.04f, luma);
    return darkBg ? darkBoost : lightBoost;
}

u32 quantizeSubpixelBin(f32 fracPx) {
    f32 wrapped = fracPx - std::floor(fracPx);
    u32 bin = static_cast<u32>(wrapped * 4.0f + 0.5f);
    return bin & 3u;
}

f32 subpixelBinOffset(u32 bin) {
    return static_cast<f32>(bin & 3u) * 0.25f;
}

}

#pragma once

#include <geom.h>
#include <types.h>
#include <vector>

namespace laque {

bool isZeroWidthCodepoint(u32 cp);
bool isCombiningMark(u32 cp);
bool isCjkWide(u32 cp);
bool isEmojiCandidate(u32 cp);
bool isRtlCodepoint(u32 cp);
bool isBidiNeutral(u32 cp);
bool isAsciiDigit(u32 cp);
bool hasRtlText(Str utf8);
u32 mirrorBracket(u32 cp);
void reorderBidiLine(const u32* inCps, u32 count, std::vector<u32>& outCps);
f32 computeTextGammaBoost(Color textColor, bool darkBg);
f32 srgbUnitToLin(f32 c);
f32 linUnitToSrgb(f32 c);
u32 quantizeSubpixelBin(f32 fracPx);
f32 subpixelBinOffset(u32 bin);

}

#pragma once

#include <types.h>
#include <vector>

namespace laque::png {

bool encodeRgba(u32 width, u32 height, const u8* rgba, u32 rowPitch, bool flipY, std::vector<u8>& outPng);
bool encodeBgra(u32 width, u32 height, const u8* bgra, u32 rowPitch, std::vector<u8>& outPng);
bool decodeRgba(Span<const u8> bytes, u32& outW, u32& outH, std::vector<u8>& outRgba);

}

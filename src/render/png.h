#pragma once

#include <types.h>
#include <vector>

namespace laque {

bool writePngBgra(Str path, u32 width, u32 height, const u8* bgra, u32 rowPitch);
bool writePngRgba(Str path, u32 width, u32 height, const u8* rgba, u32 rowPitch, bool flipY = false);
bool loadImageRgba(Str path, u32& outW, u32& outH, std::vector<u8>& outRgba);
bool loadImageRgbaFromMemory(Span<const u8> data, u32& outW, u32& outH, std::vector<u8>& outRgba);

}

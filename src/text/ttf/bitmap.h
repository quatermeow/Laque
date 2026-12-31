#pragma once

#include <types.h>
#include <vector>

namespace laque::ttf {

bool decodeBitmapColorGlyph(const u8* data, size_t size,
    u32 cbdtOff, u32 cbdtLen, u32 cblcOff, u32 cblcLen,
    u32 sbixOff, u32 sbixLen, u16 numGlyphs,
    u16 gid, f32 targetPx,
    std::vector<u8>& outRgba, u32& outW, u32& outH,
    i32& outBearingX, i32& outBearingY);

}

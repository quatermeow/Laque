#pragma once

#include "geom.h"
#include "types.h"

namespace laque {

enum QuadKind : u32 {
    QuadSolid = 0,
    QuadShadow = 1,
    QuadInsetShadow = 2,
    QuadImage = 3,
    QuadBackdrop = 4,
};

struct QuadInst {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 w = 0.0f;
    f32 h = 0.0f;
    f32 clipX = 0.0f;
    f32 clipY = 0.0f;
    f32 clipW = 0.0f;
    f32 clipH = 0.0f;
    f32 clipRadTL = 0.0f;
    f32 clipRadTR = 0.0f;
    f32 clipRadBR = 0.0f;
    f32 clipRadBL = 0.0f;
    f32 radTL = 0.0f;
    f32 radTR = 0.0f;
    f32 radBR = 0.0f;
    f32 radBL = 0.0f;
    f32 bdrT = 0.0f;
    f32 bdrR = 0.0f;
    f32 bdrB = 0.0f;
    f32 bdrL = 0.0f;
    u32 bg0 = 0;
    u32 bg1 = 0;
    u32 borderColor = 0;
    u32 shadowColor = 0;
    f32 gradX = 0.0f;
    f32 gradY = 1.0f;
    f32 gradMode = 0.0f;
    f32 opacity = 1.0f;
    f32 shdOx = 0.0f;
    f32 shdOy = 0.0f;
    f32 shdBlur = 0.0f;
    f32 shdSpread = 0.0f;
    f32 u0 = 0.0f;
    f32 v0 = 0.0f;
    f32 u1 = 1.0f;
    f32 v1 = 1.0f;
    u32 kind = QuadSolid;
    u32 texId = 0;
    u32 pad0 = 0;
    u32 pad1 = 0;
};

struct GlyphInst {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 w = 0.0f;
    f32 h = 0.0f;
    f32 u0 = 0.0f;
    f32 v0 = 0.0f;
    f32 u1 = 0.0f;
    f32 v1 = 0.0f;
    f32 clipX = 0.0f;
    f32 clipY = 0.0f;
    f32 clipW = 0.0f;
    f32 clipH = 0.0f;
    f32 clipRad = 0.0f;
    u32 color = 0;
    f32 gammaBoost = 1.0f;
    u32 pad0 = 0;
};

struct TriVert {
    f32 x = 0.0f;
    f32 y = 0.0f;
    u32 color = 0;
    f32 clipX = 0.0f;
    f32 clipY = 0.0f;
    f32 clipW = 0.0f;
    f32 clipH = 0.0f;
};

enum class CmdKind : u8 {
    Quads,
    Glyphs,
    Tris,
    Blur,
};

struct DrawCmd {
    CmdKind kind = CmdKind::Quads;
    u8 layer = 0;
    u32 offset = 0;
    u32 count = 0;
    f32 blurRadius = 0.0f;
    Rect blurRect = {};
};

struct DrawList {
    f32 width = 0.0f;
    f32 height = 0.0f;
    f32 dpiScale = 1.0f;
    Color clearColor = Color::hex(0x0D0F14);

    const QuadInst* quads = nullptr;
    u32 quadCount = 0;
    const GlyphInst* glyphs = nullptr;
    u32 glyphCount = 0;
    const TriVert* tris = nullptr;
    u32 triCount = 0;
    const DrawCmd* cmds = nullptr;
    u32 cmdCount = 0;

    const u8* atlasData = nullptr;
    u32 atlasW = 0;
    u32 atlasH = 0;
    bool atlasDirty = false;
};

}

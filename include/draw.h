#pragma once

#include "geom.h"
#include "types.h"

namespace laque {

using TextureId = u32;
using ShaderId = u32;

constexpr TextureId kNoTexture = 0;
constexpr ShaderId kNoShader = 0;

enum class ImageFit : u8 {
    Fill,
    Cover,
    Contain,
};

enum class BlendMode : u8 {
    Normal,
    Additive,
    Screen,
    Multiply,
    Overlay,
};

enum QuadKind : u32 {
    QuadSolid = 0,
    QuadShadow = 1,
    QuadInsetShadow = 2,
    QuadImage = 3,
    QuadBackdrop = 4,
    QuadShader = 5,
};

struct ShaderParams {
    Vec4 p0 = {};
    Vec4 p1 = {};
    Vec4 p2 = {};
    Vec4 p3 = {};
};

struct ShaderCall {
    ShaderId shader = kNoShader;
    TextureId texId = kNoTexture;
    Rect rect = {};
    Rect clip = {};
    Vec4 clipRad = {};
    Vec4 radius = {};
    f32 opacity = 1.0f;
    f32 emissive = 0.0f;
    ShaderParams params = {};
};

struct BloomConfig {
    bool enabled = false;
    f32 threshold = 0.65f;
    f32 knee = 0.35f;
    f32 intensity = 0.85f;
    f32 radius = 16.0f;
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
    f32 rotRad = 0.0f;
    f32 scaleX = 1.0f;
    f32 scaleY = 1.0f;
    f32 emissive = 0.0f;
    f32 blurSat = 1.0f;
    f32 blurGrain = 0.0f;
    f32 blurBright = 1.0f;
    f32 blurContrast = 1.0f;
    f32 blurVibrancy = 0.0f;
    f32 blurTintMix = 1.0f;
    f32 cornerSmooth = 0.0f;
    f32 qpad0 = 0.0f;
    f32 qpad1 = 0.0f;
    f32 qpad2 = 0.0f;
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
    f32 clipRadTL = 0.0f;
    f32 clipRadTR = 0.0f;
    f32 clipRadBR = 0.0f;
    f32 clipRadBL = 0.0f;
    u32 color = 0;
    f32 gammaBoost = 1.0f;
    f32 emissive = 0.0f;
};

struct TriVert {
    f32 x = 0.0f;
    f32 y = 0.0f;
    u32 color = 0;
    f32 clipX = 0.0f;
    f32 clipY = 0.0f;
    f32 clipW = 0.0f;
    f32 clipH = 0.0f;
    f32 clipRadTL = 0.0f;
    f32 clipRadTR = 0.0f;
    f32 clipRadBR = 0.0f;
    f32 clipRadBL = 0.0f;
    f32 emissive = 0.0f;
};

enum class CmdKind : u8 {
    Quads,
    Glyphs,
    Tris,
    Blur,
    Shader,
    PushLayer,
    PopLayer,
};

struct DrawCmd {
    CmdKind kind = CmdKind::Quads;
    u8 layer = 0;
    u32 offset = 0;
    u32 count = 0;
    f32 blurRadius = 0.0f;
    Rect blurRect = {};
    f32 layerOpacity = 1.0f;
    bool blurPerElement = false;
    u8 blendMode = 0;
};

struct DrawList {
    f32 width = 0.0f;
    f32 height = 0.0f;
    f32 dpiScale = 1.0f;
    f32 time = 0.0f;
    Vec2 mouse = {};
    Color clearColor = Color::hex(0x0D0F14);
    BloomConfig bloom = {};

    const QuadInst* quads = nullptr;
    u32 quadCount = 0;
    const GlyphInst* glyphs = nullptr;
    u32 glyphCount = 0;
    const TriVert* tris = nullptr;
    u32 triCount = 0;
    const DrawCmd* cmds = nullptr;
    u32 cmdCount = 0;
    const ShaderCall* shaderCalls = nullptr;
    u32 shaderCallCount = 0;

    const u8* atlasData = nullptr;
    u32 atlasW = 0;
    u32 atlasH = 0;
    u32 atlasDirtyX0 = 0;
    u32 atlasDirtyY0 = 0;
    u32 atlasDirtyX1 = 0;
    u32 atlasDirtyY1 = 0;
    bool atlasDirty = false;
    bool atlasReset = false;
};

}

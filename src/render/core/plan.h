#pragma once

#include <draw.h>
#include <vector>

namespace laque::rcore {

constexpr u32 kBlurLevels = 5;

struct BlurPlan {
    u32 lo = 0;
    u32 hi = 0;
    f32 mixFrac = 0.0f;
    f32 downOffsets[kBlurLevels] = {};
    f32 upOffsets[kBlurLevels] = {};
};

struct LayerOpTable {
    std::vector<f32> quadOp;
    std::vector<f32> glyphOp;
    std::vector<f32> triOp;
};

f32 srgbToLin(f32 c);
f32 linToSrgb(f32 c);
void unpackRgba(u32 packed, f32& r, f32& g, f32& b, f32& a);
u32 scalePackedAlpha(u32 packed, f32 factor);
f32 quadBoundsPad(const QuadInst& q);

BlurPlan computeBlurPlan(f32 radius);
void resolveLayerOpacities(const DrawList& list, LayerOpTable& out);
void gradeGlassCpu(f32& r, f32& g, f32& b, const QuadInst& q, f32 px, f32 py);

}

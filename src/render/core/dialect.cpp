#include "render/core/dialect.h"

namespace laque::rcore {

std::string buildColorHelpers(ShaderDialect dialect) {
    if (dialect == ShaderDialect::Glsl330) {
        return R"(
vec3 srgbToLin(vec3 c) {
    c = max(c, 0.0);
    return mix(c / 12.92, pow(max((c + 0.055) / 1.055, vec3(1e-6)), vec3(2.4)), step(vec3(0.04045), c));
}
vec3 linToSrgb(vec3 c) {
    c = clamp(c, 0.0, 1.0);
    return mix(c * 12.92, 1.055 * pow(max(c, vec3(1e-6)), vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c));
}
float ignNoise(vec2 p) {
    return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715))));
}
)";
    }
    return R"(
float3 srgbToLin(float3 c) {
    c = max(c, 0.0);
    return lerp(c / 12.92, pow(max((c + 0.055) / 1.055, 1e-6), 2.4), step(0.04045, c));
}
float3 linToSrgb(float3 c) {
    c = clamp(c, 0.0, 1.0);
    return lerp(c * 12.92, 1.055 * pow(max(c, 1e-6), 1.0 / 2.4) - 0.055, step(0.0031308, c));
}
float ignNoise(float2 p) {
    return frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715))));
}
)";
}

std::string buildGlassGradeFunc(ShaderDialect dialect) {
    if (dialect == ShaderDialect::Glsl330) {
        return R"(
vec3 gradeGlass(vec3 col, vec4 tint, float sat, float bright, float cont, float vib, float grain, float tintMix, vec2 px) {
    col = max((col - 0.5) * cont + 0.5, vec3(0.0)) * bright;
    float luma = dot(col, vec3(0.2126, 0.7152, 0.0722));
    float hi = max(col.r, max(col.g, col.b));
    float lo = min(col.r, min(col.g, col.b));
    float sb = sat + vib * (1.0 - (hi - lo));
    col = max(mix(vec3(luma), col, sb), vec3(0.0));
    float g = (ignNoise(px) - 0.5) * grain * 0.22 * sqrt(clamp(luma, 0.02, 1.0));
    return max(mix(col, tint.rgb, clamp(tint.a * tintMix, 0.0, 1.0)) + g, vec3(0.0));
}
)";
    }
    return R"(
float3 gradeGlass(float3 col, float4 tint, float sat, float bright, float cont, float vib, float grain, float tintMix, float2 px) {
    col = max((col - 0.5) * cont + 0.5, 0.0) * bright;
    float luma = dot(col, float3(0.2126, 0.7152, 0.0722));
    float hi = max(col.r, max(col.g, col.b));
    float lo = min(col.r, min(col.g, col.b));
    float sb = sat + vib * (1.0 - (hi - lo));
    col = max(lerp(float3(luma, luma, luma), col, sb), 0.0);
    float g = (ignNoise(px) - 0.5) * grain * 0.22 * sqrt(clamp(luma, 0.02, 1.0));
    return max(lerp(col, tint.rgb, clamp(tint.a * tintMix, 0.0, 1.0)) + g, 0.0);
}
)";
}

}

#pragma once

#include <types.h>
#include <string>

namespace laque::rcore {

enum class ShaderLang : u8 {
    Auto,
    Hlsl,
    Glsl,
};

enum class FxTarget : u8 {
    Hlsl5,
    Hlsl3,
    Glsl330,
    GlslEs300,
    Msl,
};

ShaderLang detectShaderLang(Str src);
std::string buildFxPrelude(FxTarget target);
std::string transpileFxSource(Str userSrc, FxTarget target, ShaderLang lang = ShaderLang::Auto);
std::string buildFxProgram(Str userSrc, FxTarget target, ShaderLang lang = ShaderLang::Auto);

}

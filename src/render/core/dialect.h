#pragma once

#include <string>

namespace laque::rcore {

enum class ShaderDialect {
    Hlsl5,
    Hlsl3,
    Glsl330,
};

std::string buildColorHelpers(ShaderDialect dialect);
std::string buildGlassGradeFunc(ShaderDialect dialect);

}

#include "render/core/shaderx.h"
#include <cctype>
#include <string>
#include <vector>

namespace laque::rcore {

namespace {

enum class TokKind : u8 {
    Word,
    Num,
    Space,
    Sym,
};

struct Tok {
    TokKind kind = TokKind::Sym;
    std::string text;
};

bool isIdentStart(unsigned char c) {
    return std::isalpha(c) != 0 || c == '_';
}

bool isIdentChar(unsigned char c) {
    return std::isalnum(c) != 0 || c == '_';
}

std::vector<Tok> tokenize(Str src) {
    std::vector<Tok> out;
    size_t i = 0;
    const size_t n = src.size();
    while (i < n) {
        char c = src[i];
        if (c == '/' && i + 1 < n && src[i + 1] == '/') {
            i += 2;
            while (i < n && src[i] != '\n') ++i;
            continue;
        }
        if (c == '/' && i + 1 < n && src[i + 1] == '*') {
            i += 2;
            while (i + 1 < n && !(src[i] == '*' && src[i + 1] == '/')) ++i;
            if (i + 1 < n) i += 2;
            out.push_back({ TokKind::Space, " " });
            continue;
        }
        unsigned char uc = static_cast<unsigned char>(c);
        if (std::isspace(uc) != 0) {
            size_t s = i;
            while (i < n && std::isspace(static_cast<unsigned char>(src[i])) != 0) ++i;
            out.push_back({ TokKind::Space, std::string(src.substr(s, i - s)) });
            continue;
        }
        if (isIdentStart(uc)) {
            size_t s = i;
            while (i < n && isIdentChar(static_cast<unsigned char>(src[i]))) ++i;
            out.push_back({ TokKind::Word, std::string(src.substr(s, i - s)) });
            continue;
        }
        if (std::isdigit(uc) != 0 || (c == '.' && i + 1 < n && std::isdigit(static_cast<unsigned char>(src[i + 1])) != 0)) {
            size_t s = i;
            while (i < n && (std::isalnum(static_cast<unsigned char>(src[i])) != 0 || src[i] == '.')) {
                if ((src[i] == 'e' || src[i] == 'E') && i + 1 < n && (src[i + 1] == '+' || src[i + 1] == '-')) {
                    i += 2;
                    continue;
                }
                ++i;
            }
            if (i > s && (src[i - 1] == 'f' || src[i - 1] == 'F')) {
                out.push_back({ TokKind::Num, std::string(src.substr(s, i - s - 1)) });
            } else {
                out.push_back({ TokKind::Num, std::string(src.substr(s, i - s)) });
            }
            continue;
        }
        out.push_back({ TokKind::Sym, std::string(1, c) });
        ++i;
    }
    return out;
}

size_t skipSpaces(const std::vector<Tok>& toks, size_t idx) {
    while (idx < toks.size() && toks[idx].kind == TokKind::Space) ++idx;
    return idx;
}

bool parseCallArgs(const std::vector<Tok>& toks, size_t openParen, size_t& outClose, std::vector<std::pair<size_t, size_t>>& outArgs) {
    outArgs.clear();
    if (openParen >= toks.size() || toks[openParen].text != "(") return false;
    int depth = 1;
    size_t i = openParen + 1;
    size_t argStart = i;
    while (i < toks.size()) {
        const std::string& t = toks[i].text;
        if (t == "(") ++depth;
        else if (t == ")") {
            --depth;
            if (depth == 0) {
                if (skipSpaces(toks, argStart) < i) outArgs.push_back({ argStart, i });
                outClose = i;
                return true;
            }
        } else if (t == "," && depth == 1) {
            outArgs.push_back({ argStart, i });
            argStart = i + 1;
        }
        ++i;
    }
    return false;
}

bool isGlslTarget(FxTarget t) {
    return t == FxTarget::Glsl330 || t == FxTarget::GlslEs300;
}

bool isHlslTarget(FxTarget t) {
    return t == FxTarget::Hlsl5 || t == FxTarget::Hlsl3;
}

std::string mapWord(const std::string& w, ShaderLang src, FxTarget dst) {
    if (isGlslTarget(dst)) {
        if (w == "float2") return "vec2";
        if (w == "float3") return "vec3";
        if (w == "float4") return "vec4";
        if (w == "int2") return "ivec2";
        if (w == "int3") return "ivec3";
        if (w == "int4") return "ivec4";
        if (w == "uint2") return "uvec2";
        if (w == "uint3") return "uvec3";
        if (w == "uint4") return "uvec4";
        if (w == "bool2") return "bvec2";
        if (w == "bool3") return "bvec3";
        if (w == "bool4") return "bvec4";
        if (w == "float2x2") return "mat2";
        if (w == "float3x3") return "mat3";
        if (w == "float4x4") return "mat4";
        if (w == "half") return "float";
        if (w == "half2") return "vec2";
        if (w == "half3") return "vec3";
        if (w == "half4") return "vec4";
        if (w == "frac") return "fract";
        if (w == "lerp") return "mix";
        if (w == "rsqrt") return "inversesqrt";
        if (w == "atan2") return "atan";
        if (w == "fmod") return "mod";
        if (w == "ddx") return "dFdx";
        if (w == "ddy") return "dFdy";
        if (w == "saturate") return "lqSaturate";
        if (w == "pow") return "lqPow";
        if (w == "round") return "lqRound";
        if (w == "asfloat") return "intBitsToFloat";
        if (w == "asint") return "floatBitsToInt";
        if (w == "asuint") return "floatBitsToUint";
        return w;
    }
    if (dst == FxTarget::Msl) {
        if (w == "vec2") return "float2";
        if (w == "vec3") return "float3";
        if (w == "vec4") return "float4";
        if (w == "ivec2") return "int2";
        if (w == "ivec3") return "int3";
        if (w == "ivec4") return "int4";
        if (w == "uvec2") return "uint2";
        if (w == "uvec3") return "uint3";
        if (w == "uvec4") return "uint4";
        if (w == "bvec2") return "bool2";
        if (w == "bvec3") return "bool3";
        if (w == "bvec4") return "bool4";
        if (w == "mat2") return "float2x2";
        if (w == "mat3") return "float3x3";
        if (w == "mat4") return "float4x4";
        if (w == "half") return "float";
        if (w == "half2") return "float2";
        if (w == "half3") return "float3";
        if (w == "half4") return "float4";
        if (w == "frac") return "fract";
        if (w == "lerp") return "mix";
        if (w == "inversesqrt") return "rsqrt";
        if (w == "dFdx" || w == "ddx") return "dfdx";
        if (w == "dFdy" || w == "ddy") return "dfdy";
        if (w == "mod") return "fmod";
        if (w == "saturate") return "lqSaturate";
        if (w == "pow") return "lqPow";
        if (w == "round") return "lqRound";
        if (w == "fwidth") return "lqFwidth";
        if (w == "atan" && src == ShaderLang::Glsl) return "atan2";
        return w;
    }
    if (isHlslTarget(dst)) {
        if (w == "vec2") return "float2";
        if (w == "vec3") return "float3";
        if (w == "vec4") return "float4";
        if (w == "ivec2") return "int2";
        if (w == "ivec3") return "int3";
        if (w == "ivec4") return "int4";
        if (w == "uvec2") return "uint2";
        if (w == "uvec3") return "uint3";
        if (w == "uvec4") return "uint4";
        if (w == "bvec2") return "bool2";
        if (w == "bvec3") return "bool3";
        if (w == "bvec4") return "bool4";
        if (w == "mat2") return "float2x2";
        if (w == "mat3") return "float3x3";
        if (w == "mat4") return "float4x4";
        if (w == "fract") return "frac";
        if (w == "mix") return "lerp";
        if (w == "inversesqrt") return "rsqrt";
        if (w == "mod") return "fmod";
        if (w == "dFdx") return "ddx";
        if (w == "dFdy") return "ddy";
        if (w == "round" && dst == FxTarget::Hlsl3) return "lqRound";
        if (w == "intBitsToFloat") return "asfloat";
        if (w == "floatBitsToInt") return "asint";
        if (w == "floatBitsToUint") return "asuint";
        if (w == "atan" && src == ShaderLang::Glsl) return "atan2";
        return w;
    }
    return w;
}

bool isKnownTex(const std::string& w) {
    return w == "gImage" || w == "gScene" || w == "gBlur";
}

std::string emitRange(const std::vector<Tok>& toks, size_t start, size_t end, ShaderLang src, FxTarget dst) {
    std::string out;
    size_t i = start;
    while (i < end) {
        const Tok& tk = toks[i];
        if (tk.kind == TokKind::Space) {
            out += tk.text;
            ++i;
            continue;
        }
        if (tk.kind == TokKind::Num) {
            out += tk.text;
            ++i;
            continue;
        }
        if (tk.kind == TokKind::Sym) {
            out += tk.text;
            ++i;
            continue;
        }
        const std::string& w = tk.text;

        if (w == "static" && (isGlslTarget(dst) || dst == FxTarget::Msl)) {
            size_t nxt = skipSpaces(toks, i + 1);
            if (nxt < end && toks[nxt].kind == TokKind::Word && toks[nxt].text == "const") {
                i = nxt;
                continue;
            }
        }

        if (w == "mul") {
            size_t p = skipSpaces(toks, i + 1);
            size_t closeP = 0;
            std::vector<std::pair<size_t, size_t>> args;
            if (p < end && parseCallArgs(toks, p, closeP, args) && closeP < end && args.size() == 2) {
                std::string a = emitRange(toks, args[0].first, args[0].second, src, dst);
                std::string b = emitRange(toks, args[1].first, args[1].second, src, dst);
                if (isGlslTarget(dst) || dst == FxTarget::Msl) {
                    out += "((" + a + ") * (" + b + "))";
                    i = closeP + 1;
                    continue;
                }
            }
        }

        if (w == "pow" && dst == FxTarget::Msl) {
            size_t p = skipSpaces(toks, i + 1);
            size_t closeP = 0;
            std::vector<std::pair<size_t, size_t>> args;
            if (p < end && parseCallArgs(toks, p, closeP, args) && closeP < end && args.size() == 2) {
                std::string a = emitRange(toks, args[0].first, args[0].second, src, dst);
                std::string b = emitRange(toks, args[1].first, args[1].second, src, dst);
                out += "lqPow(" + a + ", " + b + ")";
                i = closeP + 1;
                continue;
            }
        }

        if (isKnownTex(w)) {
            size_t dot = skipSpaces(toks, i + 1);
            if (dot < end && toks[dot].text == ".") {
                size_t mem = skipSpaces(toks, dot + 1);
                if (mem < end && toks[mem].kind == TokKind::Word) {
                    const std::string& m = toks[mem].text;
                    size_t p = skipSpaces(toks, mem + 1);
                    size_t closeP = 0;
                    std::vector<std::pair<size_t, size_t>> args;
                    if (m == "Sample" && p < end && parseCallArgs(toks, p, closeP, args) && closeP < end && args.size() == 2) {
                        std::string uv = emitRange(toks, args[1].first, args[1].second, src, dst);
                        if (isGlslTarget(dst)) out += "texture(" + w + ", " + uv + ")";
                        else if (dst == FxTarget::Msl) out += w + ".sample(gLinear, " + uv + ")";
                        else if (dst == FxTarget::Hlsl3) out += "tex2D(" + w + ", " + uv + ")";
                        else out += w + ".Sample(gLinear, " + uv + ")";
                        i = closeP + 1;
                        continue;
                    }
                    if (m == "Load" && p < end && parseCallArgs(toks, p, closeP, args) && closeP < end && args.size() == 1) {
                        size_t ctor = skipSpaces(toks, args[0].first);
                        size_t cOpen = ctor < args[0].second ? skipSpaces(toks, ctor + 1) : args[0].second;
                        size_t cClose = 0;
                        std::vector<std::pair<size_t, size_t>> cArgs;
                        if ((toks[ctor].text == "int3" || toks[ctor].text == "ivec3") &&
                            cOpen < args[0].second && parseCallArgs(toks, cOpen, cClose, cArgs) && cArgs.size() == 3) {
                            std::string ax = emitRange(toks, cArgs[0].first, cArgs[0].second, src, dst);
                            std::string ay = emitRange(toks, cArgs[1].first, cArgs[1].second, src, dst);
                            std::string al = emitRange(toks, cArgs[2].first, cArgs[2].second, src, dst);
                            if (isGlslTarget(dst)) {
                                out += "texelFetch(" + w + ", ivec2(" + ax + ", " + ay + "), " + al + ")";
                                i = closeP + 1;
                                continue;
                            }
                            if (dst == FxTarget::Msl) {
                                out += w + ".read(uint2(int(" + ax + "), int(" + ay + ")), uint(" + al + "))";
                                i = closeP + 1;
                                continue;
                            }
                        }
                    }
                }
            }
        }

        if (w == "texture") {
            size_t p = skipSpaces(toks, i + 1);
            size_t closeP = 0;
            std::vector<std::pair<size_t, size_t>> args;
            if (p < end && parseCallArgs(toks, p, closeP, args) && closeP < end && args.size() == 2) {
                std::string tex = emitRange(toks, args[0].first, args[0].second, src, dst);
                std::string uv = emitRange(toks, args[1].first, args[1].second, src, dst);
                if (dst == FxTarget::Hlsl5) {
                    out += tex + ".Sample(gLinear, " + uv + ")";
                    i = closeP + 1;
                    continue;
                }
                if (dst == FxTarget::Hlsl3) {
                    out += "tex2D(" + tex + ", " + uv + ")";
                    i = closeP + 1;
                    continue;
                }
                if (dst == FxTarget::Msl) {
                    out += tex + ".sample(gLinear, " + uv + ")";
                    i = closeP + 1;
                    continue;
                }
            }
        }

        if (w == "texelFetch") {
            size_t p = skipSpaces(toks, i + 1);
            size_t closeP = 0;
            std::vector<std::pair<size_t, size_t>> args;
            if (p < end && parseCallArgs(toks, p, closeP, args) && closeP < end && args.size() == 3) {
                std::string tex = emitRange(toks, args[0].first, args[0].second, src, dst);
                std::string xy = emitRange(toks, args[1].first, args[1].second, src, dst);
                std::string lod = emitRange(toks, args[2].first, args[2].second, src, dst);
                if (dst == FxTarget::Hlsl5) {
                    out += tex + ".Load(int3(" + xy + ", " + lod + "))";
                    i = closeP + 1;
                    continue;
                }
                if (dst == FxTarget::Msl) {
                    out += tex + ".read(uint2(" + xy + "), uint(" + lod + "))";
                    i = closeP + 1;
                    continue;
                }
            }
        }

        if (w == "tex2D") {
            size_t p = skipSpaces(toks, i + 1);
            size_t closeP = 0;
            std::vector<std::pair<size_t, size_t>> args;
            if (p < end && parseCallArgs(toks, p, closeP, args) && closeP < end && args.size() == 2) {
                std::string tex = emitRange(toks, args[0].first, args[0].second, src, dst);
                std::string uv = emitRange(toks, args[1].first, args[1].second, src, dst);
                if (isGlslTarget(dst)) {
                    out += "texture(" + tex + ", " + uv + ")";
                    i = closeP + 1;
                    continue;
                }
                if (dst == FxTarget::Msl) {
                    out += tex + ".sample(gLinear, " + uv + ")";
                    i = closeP + 1;
                    continue;
                }
                if (dst == FxTarget::Hlsl5) {
                    out += tex + ".Sample(gLinear, " + uv + ")";
                    i = closeP + 1;
                    continue;
                }
            }
        }

        if (w == "atan" && isHlslTarget(dst)) {
            size_t p = skipSpaces(toks, i + 1);
            size_t closeP = 0;
            std::vector<std::pair<size_t, size_t>> args;
            if (p < end && parseCallArgs(toks, p, closeP, args) && closeP < end && args.size() == 2) {
                std::string y = emitRange(toks, args[0].first, args[0].second, src, dst);
                std::string x = emitRange(toks, args[1].first, args[1].second, src, dst);
                out += "atan2(" + y + ", " + x + ")";
                i = closeP + 1;
                continue;
            }
        }

        if (w == "atan" && dst == FxTarget::Msl) {
            size_t p = skipSpaces(toks, i + 1);
            size_t closeP = 0;
            std::vector<std::pair<size_t, size_t>> args;
            if (p < end && parseCallArgs(toks, p, closeP, args) && closeP < end && args.size() == 2) {
                std::string y = emitRange(toks, args[0].first, args[0].second, src, dst);
                std::string x = emitRange(toks, args[1].first, args[1].second, src, dst);
                out += "atan2(" + y + ", " + x + ")";
                i = closeP + 1;
                continue;
            }
        }

        if (w == "pow" && isGlslTarget(dst)) {
            size_t p = skipSpaces(toks, i + 1);
            size_t closeP = 0;
            std::vector<std::pair<size_t, size_t>> args;
            if (p < end && parseCallArgs(toks, p, closeP, args) && closeP < end && args.size() == 2) {
                std::string a = emitRange(toks, args[0].first, args[0].second, src, dst);
                std::string b = emitRange(toks, args[1].first, args[1].second, src, dst);
                out += "lqPow(" + a + ", " + b + ")";
                i = closeP + 1;
                continue;
            }
        }

        out += mapWord(w, src, dst);
        ++i;
    }
    return out;
}

}

ShaderLang detectShaderLang(Str src) {
    if (src.find("vec4 shade(") != Str::npos || src.find("vec3 ") != Str::npos ||
        src.find("vec2 ") != Str::npos || src.find("fract(") != Str::npos ||
        src.find("texture(") != Str::npos || src.find("texelFetch(") != Str::npos) {
        return ShaderLang::Glsl;
    }
    return ShaderLang::Hlsl;
}

std::string transpileFxSource(Str userSrc, FxTarget target, ShaderLang lang) {
    ShaderLang srcLang = (lang == ShaderLang::Auto) ? detectShaderLang(userSrc) : lang;
    auto toks = tokenize(userSrc);
    return emitRange(toks, 0, toks.size(), srcLang, target);
}

std::string buildFxProgram(Str userSrc, FxTarget target, ShaderLang lang) {
    if (userSrc.empty()) return {};
    if (target == FxTarget::Hlsl5 && userSrc.find("psMain(") != Str::npos) {
        return std::string(userSrc);
    }
    std::string body = transpileFxSource(userSrc, target, lang);
    std::string out = buildFxPrelude(target);
    if (target == FxTarget::Msl) {
        const std::string marker = "//LQ_BODY";
        size_t pos = out.find(marker);
        if (pos != std::string::npos) {
            out.replace(pos, marker.size(), body);
            return out;
        }
    }
    out.push_back('\n');
    out.append(body);
    return out;
}

}

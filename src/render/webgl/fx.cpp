#if defined(__EMSCRIPTEN__)

#include "render/webgl/internal.h"
#include <algorithm>
#include <vector>

namespace laque::web {

namespace {

constexpr const char* kWebFxVS = R"(#version 300 es
precision highp float;
uniform vec2 uView;
uniform vec4 uRect;
out vec2 vLocalPos;
out vec2 vUv;
void main() {
    vec2 crn[6] = vec2[](vec2(0,0), vec2(1,0), vec2(1,1), vec2(0,0), vec2(1,1), vec2(0,1));
    vec2 uv = crn[gl_VertexID];
    vec2 pt = uRect.xy + uv * uRect.zw;
    gl_Position = vec4(pt.x / uView.x * 2.0 - 1.0, 1.0 - pt.y / uView.y * 2.0, 0.0, 1.0);
    vLocalPos = pt;
    vUv = uv;
}
)";

constexpr const char* kWebBlurFS = R"(#version 300 es
precision highp float;
in vec2 vUv;
uniform sampler2D uSrc;
uniform vec2 uInvSize;
out vec4 oColor;
void main() {
    vec2 o = uInvSize * 2.5;
    vec4 s = texture(uSrc, vUv) * 4.0;
    s += texture(uSrc, vUv + vec2(-o.x, -o.y));
    s += texture(uSrc, vUv + vec2(o.x, -o.y));
    s += texture(uSrc, vUv + vec2(-o.x, o.y));
    s += texture(uSrc, vUv + vec2(o.x, o.y));
    s += texture(uSrc, vUv + vec2(-o.x * 2.0, 0.0));
    s += texture(uSrc, vUv + vec2(o.x * 2.0, 0.0));
    s += texture(uSrc, vUv + vec2(0.0, -o.y * 2.0));
    s += texture(uSrc, vUv + vec2(0.0, o.y * 2.0));
    oColor = s * (1.0 / 12.0);
}
)";

}

GLuint compileWebProg(const char* vsSrc, const char* fsSrc, std::string* errOut) {
    auto comp = [&](GLenum type, const char* src) -> GLuint {
        GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            if (errOut) {
                GLint len = 0;
                glGetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
                if (len > 1) {
                    std::vector<char> log(static_cast<size_t>(len));
                    glGetShaderInfoLog(s, len, nullptr, log.data());
                    errOut->assign(log.data());
                }
            }
            glDeleteShader(s);
            return 0;
        }
        return s;
    };
    GLuint vs = comp(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = comp(GL_FRAGMENT_SHADER, fsSrc);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return 0;
    }
    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    glDeleteShader(vs);
    glDeleteShader(fs);
    if (!ok) {
        if (errOut) {
            GLint len = 0;
            glGetProgramiv(p, GL_INFO_LOG_LENGTH, &len);
            if (len > 1) {
                std::vector<char> log(static_cast<size_t>(len));
                glGetProgramInfoLog(p, len, nullptr, log.data());
                errOut->assign(log.data());
            }
        }
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

bool initWebFx(WebFxState& fx) {
    glGenVertexArrays(1, &fx.fxVao);
    fx.blurProg = compileWebProg(kWebFxVS, kWebBlurFS, &fx.lastError);
    return fx.fxVao != 0;
}

void releaseWebFx(WebFxState& fx) {
    for (auto& t : fx.textures) if (t.id) glDeleteTextures(1, &t.id);
    fx.textures.clear();
    for (GLuint p : fx.fxProgs) if (p) glDeleteProgram(p);
    fx.fxProgs.clear();
    if (fx.blurTex) { glDeleteTextures(1, &fx.blurTex); fx.blurTex = 0; }
    if (fx.sceneTex) { glDeleteTextures(1, &fx.sceneTex); fx.sceneTex = 0; }
    if (fx.blurFbo) { glDeleteFramebuffers(1, &fx.blurFbo); fx.blurFbo = 0; }
    if (fx.blurProg) { glDeleteProgram(fx.blurProg); fx.blurProg = 0; }
    if (fx.fxVao) { glDeleteVertexArrays(1, &fx.fxVao); fx.fxVao = 0; }
}

ShaderId createWebShader(WebFxState& fx, Str src) {
    fx.lastError.clear();
    if (src.empty()) return kNoShader;
    std::string full = rcore::buildFxProgram(src, rcore::FxTarget::GlslEs300);
    GLuint p = compileWebProg(kWebFxVS, full.c_str(), &fx.lastError);
    if (!p) return kNoShader;
    fx.fxProgs.push_back(p);
    return static_cast<ShaderId>(fx.fxProgs.size());
}

void destroyWebShader(WebFxState& fx, ShaderId sh) {
    if (sh == kNoShader || sh > fx.fxProgs.size() || !fx.fxProgs[sh - 1]) return;
    glDeleteProgram(fx.fxProgs[sh - 1]);
    fx.fxProgs[sh - 1] = 0;
}

void runWebBlur(WebFxState& fx) {
    if (!fx.blurProg || !fx.fxVao) return;
    u32 bw = std::max(1u, fx.w / 2u);
    u32 bh = std::max(1u, fx.h / 2u);
    if (!fx.sceneTex || !fx.blurTex || !fx.blurFbo || fx.blurW != bw || fx.blurH != bh) {
        if (!fx.sceneTex) glGenTextures(1, &fx.sceneTex);
        glBindTexture(GL_TEXTURE_2D, fx.sceneTex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, static_cast<GLsizei>(fx.w), static_cast<GLsizei>(fx.h), 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        if (!fx.blurTex) glGenTextures(1, &fx.blurTex);
        glBindTexture(GL_TEXTURE_2D, fx.blurTex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, static_cast<GLsizei>(bw), static_cast<GLsizei>(bh), 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        if (!fx.blurFbo) glGenFramebuffers(1, &fx.blurFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fx.blurFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fx.blurTex, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        fx.blurW = bw;
        fx.blurH = bh;
    }
    glBindTexture(GL_TEXTURE_2D, fx.sceneTex);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, static_cast<GLsizei>(fx.w), static_cast<GLsizei>(fx.h));
    glBindFramebuffer(GL_FRAMEBUFFER, fx.blurFbo);
    glViewport(0, 0, static_cast<GLsizei>(bw), static_cast<GLsizei>(bh));
    glDisable(GL_BLEND);
    glUseProgram(fx.blurProg);
    glUniform2f(glGetUniformLocation(fx.blurProg, "uView"), static_cast<f32>(bw), static_cast<f32>(bh));
    glUniform4f(glGetUniformLocation(fx.blurProg, "uRect"), 0.0f, 0.0f, static_cast<f32>(bw), static_cast<f32>(bh));
    glUniform2f(glGetUniformLocation(fx.blurProg, "uInvSize"), 1.0f / static_cast<f32>(fx.w), 1.0f / static_cast<f32>(fx.h));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, fx.sceneTex);
    glUniform1i(glGetUniformLocation(fx.blurProg, "uSrc"), 0);
    glBindVertexArray(fx.fxVao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, static_cast<GLsizei>(fx.w), static_cast<GLsizei>(fx.h));
    glEnable(GL_BLEND);
    fx.blurValid = true;
}

void drawWebShader(WebFxState& fx, const DrawList& list, const ShaderCall& sc) {
    if (sc.shader == kNoShader || sc.shader > fx.fxProgs.size() || !fx.fxProgs[sc.shader - 1]) return;
    GLuint p = fx.fxProgs[sc.shader - 1];
    glUseProgram(p);
    glUniform2f(glGetUniformLocation(p, "uView"), list.width, list.height);
    glUniform1f(glGetUniformLocation(p, "uDpi"), list.dpiScale);
    glUniform1f(glGetUniformLocation(p, "uTime"), list.time);
    glUniform2f(glGetUniformLocation(p, "uMouse"), list.mouse.x, list.mouse.y);
    glUniform4f(glGetUniformLocation(p, "uRect"), sc.rect.x, sc.rect.y, sc.rect.w, sc.rect.h);
    glUniform4f(glGetUniformLocation(p, "uClip"), sc.clip.x, sc.clip.y, sc.clip.w, sc.clip.h);
    glUniform4f(glGetUniformLocation(p, "uClipRad"), sc.clipRad.x, sc.clipRad.y, sc.clipRad.z, sc.clipRad.w);
    glUniform4f(glGetUniformLocation(p, "uRad"), sc.radius.x, sc.radius.y, sc.radius.z, sc.radius.w);
    glUniform4f(glGetUniformLocation(p, "uMeta"), sc.opacity, sc.emissive, 0.0f, 0.0f);
    glUniform4f(glGetUniformLocation(p, "sP0"), sc.params.p0.x, sc.params.p0.y, sc.params.p0.z, sc.params.p0.w);
    glUniform4f(glGetUniformLocation(p, "sP1"), sc.params.p1.x, sc.params.p1.y, sc.params.p1.z, sc.params.p1.w);
    glUniform4f(glGetUniformLocation(p, "sP2"), sc.params.p2.x, sc.params.p2.y, sc.params.p2.z, sc.params.p2.w);
    glUniform4f(glGetUniformLocation(p, "sP3"), sc.params.p3.x, sc.params.p3.y, sc.params.p3.z, sc.params.p3.w);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, fx.blurValid ? fx.sceneTex : 0u);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, fx.blurValid ? fx.blurTex : 0u);
    GLuint itex = (sc.texId != kNoTexture && sc.texId <= fx.textures.size()) ? fx.textures[sc.texId - 1].id : 0u;
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, itex);
    glUniform1i(glGetUniformLocation(p, "gScene"), 0);
    glUniform1i(glGetUniformLocation(p, "gBlur"), 1);
    glUniform1i(glGetUniformLocation(p, "gImage"), 2);
    glBindVertexArray(fx.fxVao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glActiveTexture(GL_TEXTURE0);
}

TextureId createWebTexRgba(WebFxState& fx, u32 w, u32 h, const u8* rgba) {
    if (!rgba || w == 0 || h == 0) return kNoTexture;
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, static_cast<GLsizei>(w), static_cast<GLsizei>(h), 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    fx.textures.push_back({ id, w, h, false });
    return static_cast<TextureId>(fx.textures.size());
}

bool updateWebTexRgba(WebFxState& fx, TextureId tex, u32 w, u32 h, const u8* rgba) {
    if (tex == kNoTexture || tex > fx.textures.size() || !fx.textures[tex - 1].id || !rgba) return false;
    auto& t = fx.textures[tex - 1];
    glBindTexture(GL_TEXTURE_2D, t.id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    if (t.w != w || t.h != h) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, static_cast<GLsizei>(w), static_cast<GLsizei>(h), 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        t.w = w; t.h = h;
    } else {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, static_cast<GLsizei>(w), static_cast<GLsizei>(h), GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    }
    return true;
}

TextureId createWebTexFloat(WebFxState& fx, u32 w, u32 h, const f32* rgba) {
    if (!rgba || w == 0 || h == 0) return kNoTexture;
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, static_cast<GLsizei>(w), static_cast<GLsizei>(h), 0, GL_RGBA, GL_FLOAT, rgba);
    fx.textures.push_back({ id, w, h, true });
    return static_cast<TextureId>(fx.textures.size());
}

bool updateWebTexFloat(WebFxState& fx, TextureId tex, u32 w, u32 h, const f32* rgba) {
    if (tex == kNoTexture || tex > fx.textures.size() || !fx.textures[tex - 1].id || !rgba) return false;
    auto& t = fx.textures[tex - 1];
    glBindTexture(GL_TEXTURE_2D, t.id);
    if (t.w != w || t.h != h) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, static_cast<GLsizei>(w), static_cast<GLsizei>(h), 0, GL_RGBA, GL_FLOAT, rgba);
        t.w = w; t.h = h;
    } else {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, static_cast<GLsizei>(w), static_cast<GLsizei>(h), GL_RGBA, GL_FLOAT, rgba);
    }
    return true;
}

void destroyWebTex(WebFxState& fx, TextureId tex) {
    if (tex == kNoTexture || tex > fx.textures.size() || !fx.textures[tex - 1].id) return;
    glDeleteTextures(1, &fx.textures[tex - 1].id);
    fx.textures[tex - 1] = {};
}

}

#endif

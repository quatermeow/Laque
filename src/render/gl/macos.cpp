#if defined(__APPLE__)

#include "platform/macos/objc.h"
#include "platform/macos/platform.h"
#include "render/core/plan.h"
#include "render/core/shaderx.h"
#include "render/gl/fxshaders.h"
#include "render/gl/shaders.h"
#include "render/png.h"
#include "render/registry.h"
#include <dlfcn.h>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

namespace laque {

namespace {

using GLuint = unsigned int;
using GLint = int;
using GLenum = unsigned int;
using GLsizei = int;
using GLsizeiptr = ptrdiff_t;
using GLbitfield = unsigned int;
using GLboolean = unsigned char;
using GLchar = char;

constexpr GLenum kArrayBuffer = 0x8892, kDynamicDraw = 0x88E8, kFloat = 0x1406, kTriangles = 0x0004;
constexpr GLenum kTexture2D = 0x0DE1, kTexture0 = 0x84C0, kRed = 0x1903, kR8 = 0x8229, kRgba = 0x1908, kRgba8 = 0x8058;
constexpr GLenum kUnsignedByte = 0x1401, kLinear = 0x2601, kClampToEdge = 0x812F;
constexpr GLenum kMinFilter = 0x2801, kMagFilter = 0x2800, kWrapS = 0x2802, kWrapT = 0x2803;
constexpr GLenum kUnpackAlign = 0x0CF5, kBlend = 0x0BE2, kOne = 1, kOneMinusSrcAlpha = 0x0303;
constexpr GLenum kColorBufBit = 0x00004000, kFramebufferSrgb = 0x8DB9, kVertexShader = 0x8B31, kFragmentShader = 0x8B30;
constexpr GLenum kCompileStatus = 0x8B81, kLinkStatus = 0x8B82;

struct MacGLQuadVert {
    f32 x, y, r, g, b, a;
    f32 rx, ry, rw, rh;
    f32 radTL, radTR, radBR, radBL;
    f32 bdrT, bdrR, bdrB, bdrL;
    f32 c2r, c2g, c2b, c2a;
    f32 cx, cy, cw, ch;
    f32 crTL, crTR, crBR, crBL;
    f32 u0, v0, u1, v1;
    f32 kind, opacity, gradMode, cornerSmooth;
    f32 shdOx, shdOy, shdBlur, shdSpread;
    f32 rotRad, scaleX, scaleY, gradAngle;
    f32 br, bg, bb, ba;
};

struct MacGLGlyphVert {
    f32 x, y, u, v, r, g, b, a;
    f32 cx, cy, cw, ch;
    f32 crTL, crTR, crBR, crBL;
};

struct MacGLTriVert {
    f32 x, y, r, g, b, a;
    f32 cx, cy, cw, ch;
    f32 crTL, crTR, crBR, crBL;
};

struct MacGLTex { GLuint id = 0; u32 w = 0; u32 h = 0; };

struct MacGLApi {
    void* lib = nullptr;
    void (*viewport)(GLint, GLint, GLsizei, GLsizei) = nullptr;
    void (*clearColor)(f32, f32, f32, f32) = nullptr;
    void (*clear)(GLbitfield) = nullptr;
    void (*enable)(GLenum) = nullptr;
    void (*blendFunc)(GLenum, GLenum) = nullptr;
    void (*genVAOs)(GLsizei, GLuint*) = nullptr;
    void (*bindVAO)(GLuint) = nullptr;
    void (*deleteVAOs)(GLsizei, const GLuint*) = nullptr;
    void (*genBufs)(GLsizei, GLuint*) = nullptr;
    void (*bindBuf)(GLenum, GLuint) = nullptr;
    void (*bufData)(GLenum, GLsizeiptr, const void*, GLenum) = nullptr;
    void (*deleteBufs)(GLsizei, const GLuint*) = nullptr;
    void (*enableAttr)(GLuint) = nullptr;
    void (*attrPtr)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) = nullptr;
    GLuint (*createShader)(GLenum) = nullptr;
    void (*shaderSrc)(GLuint, GLsizei, const GLchar* const*, const GLint*) = nullptr;
    void (*compileShader)(GLuint) = nullptr;
    void (*getShaderiv)(GLuint, GLenum, GLint*) = nullptr;
    void (*deleteShader)(GLuint) = nullptr;
    GLuint (*createProg)() = nullptr;
    void (*attachShader)(GLuint, GLuint) = nullptr;
    void (*linkProg)(GLuint) = nullptr;
    void (*getProgiv)(GLuint, GLenum, GLint*) = nullptr;
    void (*useProg)(GLuint) = nullptr;
    void (*deleteProg)(GLuint) = nullptr;
    GLint (*getUniLoc)(GLuint, const GLchar*) = nullptr;
    void (*uni1i)(GLint, GLint) = nullptr;
    void (*uni1f)(GLint, f32) = nullptr;
    void (*uni2f)(GLint, f32, f32) = nullptr;
    void (*uni4f)(GLint, f32, f32, f32, f32) = nullptr;
    void (*drawArrays)(GLenum, GLint, GLsizei) = nullptr;
    void (*genTex)(GLsizei, GLuint*) = nullptr;
    void (*bindTex)(GLenum, GLuint) = nullptr;
    void (*deleteTex)(GLsizei, const GLuint*) = nullptr;
    void (*activeTex)(GLenum) = nullptr;
    void (*pixelStorei)(GLenum, GLint) = nullptr;
    void (*texParami)(GLenum, GLenum, GLint) = nullptr;
    void (*texImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) = nullptr;
    void (*texSubImage2D)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*) = nullptr;
    void (*readPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*) = nullptr;

    bool load() {
        lib = dlopen("/System/Library/Frameworks/OpenGL.framework/OpenGL", RTLD_NOW | RTLD_LOCAL);
        if (!lib) return false;
        auto g = [&](auto& fn, const char* s) {
            fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(dlsym(lib, s));
            return fn != nullptr;
        };
        return g(viewport, "glViewport") && g(clearColor, "glClearColor") && g(clear, "glClear") &&
               g(enable, "glEnable") && g(blendFunc, "glBlendFunc") &&
               g(genVAOs, "glGenVertexArrays") && g(bindVAO, "glBindVertexArray") && g(deleteVAOs, "glDeleteVertexArrays") &&
               g(genBufs, "glGenBuffers") && g(bindBuf, "glBindBuffer") && g(bufData, "glBufferData") && g(deleteBufs, "glDeleteBuffers") &&
               g(enableAttr, "glEnableVertexAttribArray") && g(attrPtr, "glVertexAttribPointer") &&
               g(createShader, "glCreateShader") && g(shaderSrc, "glShaderSource") && g(compileShader, "glCompileShader") &&
               g(getShaderiv, "glGetShaderiv") && g(deleteShader, "glDeleteShader") &&
               g(createProg, "glCreateProgram") && g(attachShader, "glAttachShader") && g(linkProg, "glLinkProgram") &&
               g(getProgiv, "glGetProgramiv") && g(useProg, "glUseProgram") && g(deleteProg, "glDeleteProgram") &&
               g(getUniLoc, "glGetUniformLocation") && g(uni1i, "glUniform1i") && g(uni1f, "glUniform1f") && g(uni2f, "glUniform2f") && g(uni4f, "glUniform4f") &&
               g(drawArrays, "glDrawArrays") && g(genTex, "glGenTextures") && g(bindTex, "glBindTexture") &&
               g(deleteTex, "glDeleteTextures") && g(activeTex, "glActiveTexture") && g(pixelStorei, "glPixelStorei") &&
               g(texParami, "glTexParameteri") && g(texImage2D, "glTexImage2D") && g(texSubImage2D, "glTexSubImage2D") &&
               g(readPixels, "glReadPixels");
    }

    GLuint compile(const char* vsSrc, const char* fsSrc) const {
        auto comp = [&](GLenum type, const char* src) -> GLuint {
            GLuint s = createShader(type);
            shaderSrc(s, 1, &src, nullptr);
            compileShader(s);
            GLint ok = 0;
            getShaderiv(s, kCompileStatus, &ok);
            if (!ok) { deleteShader(s); return 0; }
            return s;
        };
        GLuint vs = comp(kVertexShader, vsSrc);
        GLuint fs = comp(kFragmentShader, fsSrc);
        if (!vs || !fs) { if (vs) deleteShader(vs); if (fs) deleteShader(fs); return 0; }
        GLuint p = createProg();
        attachShader(p, vs); attachShader(p, fs);
        linkProg(p);
        GLint ok = 0;
        getProgiv(p, kLinkStatus, &ok);
        deleteShader(vs); deleteShader(fs);
        if (!ok) { deleteProg(p); return 0; }
        return p;
    }
};

class MacOSGLRenderer final : public Renderer {
public:
    bool init(void* nativeWindow, u32 width, u32 height, bool) override {
        m_win = static_cast<id>(nativeWindow);
        m_view = static_cast<id>(macosContentView(nativeWindow));
        m_w = width > 1 ? width : 1;
        m_h = height > 1 ? height : 1;
        if (!m_view || !m_gl.load()) return false;

        uint32_t attrs[] = { 99, 0x3200, 5, 8, 24, 11, 8, 73, 0 };
        id pf = mac::send<id>(mac::send<id>(mac::cls("NSOpenGLPixelFormat"), "alloc"), "initWithAttributes:", attrs);
        if (!pf) return false;
        m_ctx = mac::send<id>(mac::send<id>(mac::cls("NSOpenGLContext"), "alloc"), "initWithFormat:shareContext:", pf, static_cast<id>(nullptr));
        mac::send<void>(pf, "release");
        if (!m_ctx) return false;
        mac::send<void>(m_ctx, "setView:", m_view);
        mac::send<void>(m_ctx, "makeCurrentContext");

        m_quadProg = m_gl.compile(glapi::kQuadVS, glapi::kQuadFS);
        m_glyphProg = m_gl.compile(glapi::kGlyphVS, glapi::kGlyphFS);
        m_triProg = m_gl.compile(glapi::kTriVS, glapi::kTriFS);
        if (!m_quadProg || !m_glyphProg || !m_triProg) return false;

        m_gl.genVAOs(1, &m_qVao); m_gl.genBufs(1, &m_qVbo);
        m_gl.bindVAO(m_qVao); m_gl.bindBuf(kArrayBuffer, m_qVbo);
        auto qa = [&](GLuint loc, GLint cnt, size_t off) {
            m_gl.enableAttr(loc);
            m_gl.attrPtr(loc, cnt, kFloat, 0, sizeof(MacGLQuadVert), reinterpret_cast<const void*>(off));
        };
        qa(0, 2, offsetof(MacGLQuadVert, x)); qa(1, 4, offsetof(MacGLQuadVert, r));
        qa(2, 4, offsetof(MacGLQuadVert, rx)); qa(3, 4, offsetof(MacGLQuadVert, radTL));
        qa(4, 4, offsetof(MacGLQuadVert, bdrT)); qa(5, 4, offsetof(MacGLQuadVert, c2r));
        qa(6, 4, offsetof(MacGLQuadVert, cx)); qa(7, 4, offsetof(MacGLQuadVert, crTL));
        qa(8, 4, offsetof(MacGLQuadVert, u0)); qa(9, 4, offsetof(MacGLQuadVert, kind));
        qa(10, 4, offsetof(MacGLQuadVert, shdOx)); qa(11, 4, offsetof(MacGLQuadVert, rotRad));
        qa(12, 4, offsetof(MacGLQuadVert, br));

        m_gl.genVAOs(1, &m_gVao); m_gl.genBufs(1, &m_gVbo);
        m_gl.bindVAO(m_gVao); m_gl.bindBuf(kArrayBuffer, m_gVbo);
        auto ga = [&](GLuint loc, GLint cnt, size_t off) {
            m_gl.enableAttr(loc);
            m_gl.attrPtr(loc, cnt, kFloat, 0, sizeof(MacGLGlyphVert), reinterpret_cast<const void*>(off));
        };
        ga(0, 2, offsetof(MacGLGlyphVert, x)); ga(1, 2, offsetof(MacGLGlyphVert, u));
        ga(2, 4, offsetof(MacGLGlyphVert, r)); ga(3, 4, offsetof(MacGLGlyphVert, cx));
        ga(4, 4, offsetof(MacGLGlyphVert, crTL));

        m_gl.genVAOs(1, &m_tVao); m_gl.genBufs(1, &m_tVbo);
        m_gl.bindVAO(m_tVao); m_gl.bindBuf(kArrayBuffer, m_tVbo);
        auto ta = [&](GLuint loc, GLint cnt, size_t off) {
            m_gl.enableAttr(loc);
            m_gl.attrPtr(loc, cnt, kFloat, 0, sizeof(MacGLTriVert), reinterpret_cast<const void*>(off));
        };
        ta(0, 2, offsetof(MacGLTriVert, x)); ta(1, 4, offsetof(MacGLTriVert, r));
        ta(2, 4, offsetof(MacGLTriVert, cx)); ta(3, 4, offsetof(MacGLTriVert, crTL));
        return true;
    }

    void shutdown() override {
        if (m_ctx) mac::send<void>(m_ctx, "makeCurrentContext");
        for (auto& t : m_textures) if (t.id) m_gl.deleteTex(1, &t.id);
        m_textures.clear();
        for (GLuint p : m_fxProgs) if (p) m_gl.deleteProg(p);
        m_fxProgs.clear();
        if (m_atlas) { m_gl.deleteTex(1, &m_atlas); m_atlas = 0; }
        if (m_qVbo) { m_gl.deleteBufs(1, &m_qVbo); m_qVbo = 0; }
        if (m_qVao) { m_gl.deleteVAOs(1, &m_qVao); m_qVao = 0; }
        if (m_gVbo) { m_gl.deleteBufs(1, &m_gVbo); m_gVbo = 0; }
        if (m_gVao) { m_gl.deleteVAOs(1, &m_gVao); m_gVao = 0; }
        if (m_tVbo) { m_gl.deleteBufs(1, &m_tVbo); m_tVbo = 0; }
        if (m_tVao) { m_gl.deleteVAOs(1, &m_tVao); m_tVao = 0; }
        if (m_quadProg) { m_gl.deleteProg(m_quadProg); m_quadProg = 0; }
        if (m_glyphProg) { m_gl.deleteProg(m_glyphProg); m_glyphProg = 0; }
        if (m_triProg) { m_gl.deleteProg(m_triProg); m_triProg = 0; }
        if (m_ctx) { mac::send<void>(m_ctx, "release"); m_ctx = nullptr; }
    }

    void resize(u32 width, u32 height) override {
        m_w = width > 1 ? width : 1; m_h = height > 1 ? height : 1;
        if (m_ctx) mac::send<void>(m_ctx, "update");
    }

    void render(const DrawList& list) override {
        if (!m_ctx) return;
        mac::send<void>(m_ctx, "makeCurrentContext");
        uploadAtlas(list);
        pack(list);

        m_gl.viewport(0, 0, static_cast<GLsizei>(m_w), static_cast<GLsizei>(m_h));
        m_gl.enable(kFramebufferSrgb);
        m_gl.clearColor(0.0f, 0.0f, 0.0f, 1.0f);
        m_gl.clear(kColorBufBit);
        m_gl.enable(kBlend);
        m_gl.blendFunc(kOne, kOneMinusSrcAlpha);

        f32 logW = list.width > 1.0f ? list.width : static_cast<f32>(m_w);
        f32 logH = list.height > 1.0f ? list.height : static_cast<f32>(m_h);
        f32 dpi = list.dpiScale > 0.25f ? list.dpiScale : 1.0f;

        for (u32 i = 0; i < list.cmdCount; ++i) {
            const DrawCmd& cmd = list.cmds[i];
            if (cmd.kind == CmdKind::Quads && cmd.count > 0) {
                m_gl.useProg(m_quadProg);
                m_gl.uni2f(m_gl.getUniLoc(m_quadProg, "uView"), logW, logH);
                m_gl.uni1f(m_gl.getUniLoc(m_quadProg, "uDpi"), dpi);
                m_gl.uni1i(m_gl.getUniLoc(m_quadProg, "uTex"), 0);
                m_gl.bindVAO(m_qVao);
                u32 cur = cmd.offset, end = cmd.offset + cmd.count;
                while (cur < end) {
                    u32 tex = list.quads[cur].kind == QuadImage ? list.quads[cur].texId : 0u;
                    u32 runEnd = cur + 1;
                    while (runEnd < end && (list.quads[runEnd].kind == QuadImage ? list.quads[runEnd].texId : 0u) == tex) ++runEnd;
                    m_gl.activeTex(kTexture0);
                    m_gl.bindTex(kTexture2D, (tex != kNoTexture && tex <= m_textures.size()) ? m_textures[tex - 1].id : 0);
                    m_gl.drawArrays(kTriangles, static_cast<GLint>(cur * 6), static_cast<GLsizei>((runEnd - cur) * 6));
                    cur = runEnd;
                }
            } else if (cmd.kind == CmdKind::Glyphs && cmd.count > 0 && m_atlas) {
                m_gl.useProg(m_glyphProg);
                m_gl.uni2f(m_gl.getUniLoc(m_glyphProg, "uView"), logW, logH);
                m_gl.uni1f(m_gl.getUniLoc(m_glyphProg, "uDpi"), dpi);
                m_gl.uni1i(m_gl.getUniLoc(m_glyphProg, "uAtlas"), 0);
                m_gl.activeTex(kTexture0); m_gl.bindTex(kTexture2D, m_atlas);
                m_gl.bindVAO(m_gVao);
                m_gl.drawArrays(kTriangles, static_cast<GLint>(cmd.offset * 6), static_cast<GLsizei>(cmd.count * 6));
            } else if (cmd.kind == CmdKind::Tris && cmd.count > 0) {
                m_gl.useProg(m_triProg);
                m_gl.uni2f(m_gl.getUniLoc(m_triProg, "uView"), logW, logH);
                m_gl.uni1f(m_gl.getUniLoc(m_triProg, "uDpi"), dpi);
                m_gl.bindVAO(m_tVao);
                m_gl.drawArrays(kTriangles, static_cast<GLint>(cmd.offset), static_cast<GLsizei>(cmd.count));
            } else if (cmd.kind == CmdKind::Shader && cmd.offset < list.shaderCallCount) {
                drawFx(list, list.shaderCalls[cmd.offset], logW, logH, dpi);
            }
        }
    }

    void present(bool vsync) override {
        if (!m_ctx) return;
        GLint iv = vsync ? 1 : 0;
        mac::send<void>(m_ctx, "setValues:forParameter:", &iv, static_cast<int64_t>(222));
        mac::send<void>(m_ctx, "flushBuffer");
    }

    bool saveSnapshot(Str path) override {
        if (!m_ctx || m_w == 0 || m_h == 0) return false;
        mac::send<void>(m_ctx, "makeCurrentContext");
        std::vector<u8> raw(static_cast<size_t>(m_w) * m_h * 4u);
        std::vector<u8> flipped(raw.size());
        m_gl.pixelStorei(kUnpackAlign, 1);
        m_gl.readPixels(0, 0, static_cast<GLsizei>(m_w), static_cast<GLsizei>(m_h), kRgba, kUnsignedByte, raw.data());
        size_t stride = static_cast<size_t>(m_w) * 4u;
        for (u32 y = 0; y < m_h; ++y) std::memcpy(flipped.data() + y * stride, raw.data() + (m_h - 1u - y) * stride, stride);
        return writePngRgba(path, m_w, m_h, flipped.data(), static_cast<u32>(stride));
    }

    TextureId createTextureRgba(u32 w, u32 h, const u8* rgba) override {
        if (!rgba || w == 0 || h == 0) return kNoTexture;
        GLuint id = 0; m_gl.genTex(1, &id);
        m_gl.bindTex(kTexture2D, id);
        m_gl.texParami(kTexture2D, kMinFilter, kLinear); m_gl.texParami(kTexture2D, kMagFilter, kLinear);
        m_gl.texParami(kTexture2D, kWrapS, kClampToEdge); m_gl.texParami(kTexture2D, kWrapT, kClampToEdge);
        m_gl.texImage2D(kTexture2D, 0, kRgba8, static_cast<GLsizei>(w), static_cast<GLsizei>(h), 0, kRgba, kUnsignedByte, rgba);
        m_textures.push_back({ id, w, h });
        return static_cast<TextureId>(m_textures.size());
    }
    TextureId loadTexture(Str path) override {
        u32 w = 0, h = 0; std::vector<u8> rgba;
        return loadImageRgba(path, w, h, rgba) ? createTextureRgba(w, h, rgba.data()) : kNoTexture;
    }
    TextureId loadTextureFromMemory(Span<const u8> data) override {
        u32 w = 0, h = 0; std::vector<u8> rgba;
        return loadImageRgbaFromMemory(data, w, h, rgba) ? createTextureRgba(w, h, rgba.data()) : kNoTexture;
    }
    Vec2 textureSize(TextureId tex) const override {
        if (tex == kNoTexture || tex > m_textures.size()) return {};
        return { static_cast<f32>(m_textures[tex - 1].w), static_cast<f32>(m_textures[tex - 1].h) };
    }
    void destroyTexture(TextureId tex) override {
        if (tex == kNoTexture || tex > m_textures.size() || !m_textures[tex - 1].id) return;
        m_gl.deleteTex(1, &m_textures[tex - 1].id);
        m_textures[tex - 1] = {};
    }
    TextureId createTextureFloat(u32 w, u32 h, const f32* rgba) override {
        if (!rgba || w == 0 || h == 0) return kNoTexture;
        if (m_ctx) mac::send<void>(m_ctx, "makeCurrentContext");
        GLuint id = 0; m_gl.genTex(1, &id); m_gl.bindTex(kTexture2D, id);
        m_gl.texParami(kTexture2D, kMinFilter, 0x2600); m_gl.texParami(kTexture2D, kMagFilter, 0x2600);
        m_gl.texParami(kTexture2D, kWrapS, kClampToEdge); m_gl.texParami(kTexture2D, kWrapT, kClampToEdge);
        m_gl.texImage2D(kTexture2D, 0, 0x8814, static_cast<GLsizei>(w), static_cast<GLsizei>(h), 0, kRgba, kFloat, rgba);
        m_textures.push_back({ id, w, h });
        return static_cast<TextureId>(m_textures.size());
    }
    bool updateTextureFloat(TextureId tex, u32 w, u32 h, const f32* rgba) override {
        if (tex == kNoTexture || tex > m_textures.size() || !m_textures[tex - 1].id || !rgba) return false;
        if (m_ctx) mac::send<void>(m_ctx, "makeCurrentContext");
        m_gl.bindTex(kTexture2D, m_textures[tex - 1].id);
        m_gl.texSubImage2D(kTexture2D, 0, 0, 0, static_cast<GLsizei>(w), static_cast<GLsizei>(h), kRgba, kFloat, rgba);
        return true;
    }
    ShaderId createShader(Str src, Str) override { return createShaderGlsl(src); }
    ShaderId createShaderGlsl(Str src) override {
        if (!m_ctx || src.empty()) return kNoShader;
        mac::send<void>(m_ctx, "makeCurrentContext");
        std::string full = rcore::buildFxProgram(src, rcore::FxTarget::Glsl330);
        GLuint p = m_gl.compile(glapi::kFxVS, full.c_str());
        if (!p) return kNoShader;
        m_fxProgs.push_back(p);
        return static_cast<ShaderId>(m_fxProgs.size());
    }
    ShaderId createShaderBuiltin(u32 id) override { return id < 7u ? createShaderGlsl(glapi::kFxBodiesGL[id]) : kNoShader; }
    void destroyShader(ShaderId sh) override {
        if (sh == kNoShader || sh > m_fxProgs.size() || !m_fxProgs[sh - 1]) return;
        m_gl.deleteProg(m_fxProgs[sh - 1]); m_fxProgs[sh - 1] = 0;
    }

private:
    void drawFx(const DrawList& list, const ShaderCall& sc, f32 logW, f32 logH, f32 dpi) {
        if (sc.shader == kNoShader || sc.shader > m_fxProgs.size() || !m_fxProgs[sc.shader - 1]) return;
        GLuint p = m_fxProgs[sc.shader - 1];
        m_gl.useProg(p);
        m_gl.uni2f(m_gl.getUniLoc(p, "uView"), logW, logH); m_gl.uni1f(m_gl.getUniLoc(p, "uDpi"), dpi);
        m_gl.uni1f(m_gl.getUniLoc(p, "uTime"), list.time); m_gl.uni2f(m_gl.getUniLoc(p, "uMouse"), list.mouse.x, list.mouse.y);
        m_gl.uni4f(m_gl.getUniLoc(p, "uRect"), sc.rect.x, sc.rect.y, sc.rect.w, sc.rect.h);
        m_gl.uni4f(m_gl.getUniLoc(p, "uClip"), sc.clip.x, sc.clip.y, sc.clip.w, sc.clip.h);
        m_gl.uni4f(m_gl.getUniLoc(p, "uClipRad"), sc.clipRad.x, sc.clipRad.y, sc.clipRad.z, sc.clipRad.w);
        m_gl.uni4f(m_gl.getUniLoc(p, "uRad"), sc.radius.x, sc.radius.y, sc.radius.z, sc.radius.w);
        m_gl.uni4f(m_gl.getUniLoc(p, "uMeta"), sc.opacity, sc.emissive, 0.0f, 0.0f);
        m_gl.uni4f(m_gl.getUniLoc(p, "sP0"), sc.params.p0.x, sc.params.p0.y, sc.params.p0.z, sc.params.p0.w);
        m_gl.uni4f(m_gl.getUniLoc(p, "sP1"), sc.params.p1.x, sc.params.p1.y, sc.params.p1.z, sc.params.p1.w);
        m_gl.uni4f(m_gl.getUniLoc(p, "sP2"), sc.params.p2.x, sc.params.p2.y, sc.params.p2.z, sc.params.p2.w);
        m_gl.uni4f(m_gl.getUniLoc(p, "sP3"), sc.params.p3.x, sc.params.p3.y, sc.params.p3.z, sc.params.p3.w);
        m_gl.activeTex(kTexture0 + 2);
        m_gl.bindTex(kTexture2D, (sc.texId != kNoTexture && sc.texId <= m_textures.size()) ? m_textures[sc.texId - 1].id : 0);
        m_gl.uni1i(m_gl.getUniLoc(p, "gImage"), 2);
        m_gl.bindVAO(m_qVao); m_gl.drawArrays(kTriangles, 0, 6);
        m_gl.activeTex(kTexture0);
    }
    void pack(const DrawList& list) {
        rcore::LayerOpTable ops;
        rcore::resolveLayerOpacities(list, ops);
        m_qVerts.clear(); m_gVerts.clear(); m_tVerts.clear();
        for (u32 i = 0; i < list.quadCount; ++i) {
            const QuadInst& q = list.quads[i];
            f32 r0, g0, b0, a0, r1, g1, b1, a1, br, bg, bb, ba;
            rcore::unpackRgba(q.kind == QuadShadow || q.kind == QuadInsetShadow ? q.shadowColor : q.bg0, r0, g0, b0, a0);
            rcore::unpackRgba(q.bg1, r1, g1, b1, a1); rcore::unpackRgba(q.borderColor, br, bg, bb, ba);
            f32 pad = rcore::quadBoundsPad(q);
            f32 cx = q.x + q.w * 0.5f, cy = q.y + q.h * 0.5f, hx = q.w * 0.5f + pad, hy = q.h * 0.5f + pad;
            f32 ca = std::cos(q.rotRad), sa = std::sin(q.rotRad);
            f32 gAng = q.gradMode > 0.5f ? (std::atan2(q.gradY, q.gradX) + 1.0f) : 0.0f;
            f32 crn[6][2] = { {-1,-1},{1,-1},{1,1},{-1,-1},{1,1},{-1,1} };
            for (int k = 0; k < 6; ++k) {
                f32 lx = crn[k][0] * hx * q.scaleX, ly = crn[k][1] * hy * q.scaleY;
                m_qVerts.push_back({ cx + lx * ca - ly * sa, cy + lx * sa + ly * ca, r0, g0, b0, a0,
                    q.x, q.y, q.w, q.h, q.radTL, q.radTR, q.radBR, q.radBL, q.bdrT, q.bdrR, q.bdrB, q.bdrL,
                    r1, g1, b1, a1, q.clipX, q.clipY, q.clipW, q.clipH, q.clipRadTL, q.clipRadTR, q.clipRadBR, q.clipRadBL,
                    q.u0, q.v0, q.u1, q.v1, static_cast<f32>(q.kind), q.opacity * ops.quadOp[i], q.gradMode, q.cornerSmooth,
                    q.shdOx, q.shdOy, q.shdBlur, q.shdSpread, q.rotRad, q.scaleX, q.scaleY, gAng, br, bg, bb, ba });
            }
        }
        if (!m_qVerts.empty()) {
            m_gl.bindBuf(kArrayBuffer, m_qVbo);
            m_gl.bufData(kArrayBuffer, static_cast<GLsizeiptr>(m_qVerts.size() * sizeof(MacGLQuadVert)), m_qVerts.data(), kDynamicDraw);
        }
        for (u32 i = 0; i < list.glyphCount; ++i) {
            const GlyphInst& g = list.glyphs[i];
            f32 r, gg, b, a; rcore::unpackRgba(g.color, r, gg, b, a); a *= ops.glyphOp[i];
            f32 uvs[6][2] = { {0,0},{1,0},{1,1},{0,0},{1,1},{0,1} };
            for (int k = 0; k < 6; ++k) {
                m_gVerts.push_back({ g.x + uvs[k][0] * g.w, g.y + uvs[k][1] * g.h, lerpf(g.u0, g.u1, uvs[k][0]), lerpf(g.v0, g.v1, uvs[k][1]),
                    r, gg, b, a, g.clipX, g.clipY, g.clipW, g.clipH, g.clipRadTL, g.clipRadTR, g.clipRadBR, g.clipRadBL });
            }
        }
        if (!m_gVerts.empty()) {
            m_gl.bindBuf(kArrayBuffer, m_gVbo);
            m_gl.bufData(kArrayBuffer, static_cast<GLsizeiptr>(m_gVerts.size() * sizeof(MacGLGlyphVert)), m_gVerts.data(), kDynamicDraw);
        }
        for (u32 i = 0; i < list.triCount; ++i) {
            const TriVert& tv = list.tris[i];
            f32 r, g, b, a; rcore::unpackRgba(tv.color, r, g, b, a); a *= ops.triOp[i];
            m_tVerts.push_back({ tv.x, tv.y, r, g, b, a, tv.clipX, tv.clipY, tv.clipW, tv.clipH, tv.clipRadTL, tv.clipRadTR, tv.clipRadBR, tv.clipRadBL });
        }
        if (!m_tVerts.empty()) {
            m_gl.bindBuf(kArrayBuffer, m_tVbo);
            m_gl.bufData(kArrayBuffer, static_cast<GLsizeiptr>(m_tVerts.size() * sizeof(MacGLTriVert)), m_tVerts.data(), kDynamicDraw);
        }
    }

    void uploadAtlas(const DrawList& list) {
        if (!list.atlasData || list.atlasW == 0 || list.atlasH == 0) return;
        if (!m_atlas || m_atlasW != list.atlasW || m_atlasH != list.atlasH) {
            if (!m_atlas) m_gl.genTex(1, &m_atlas);
            m_atlasW = list.atlasW; m_atlasH = list.atlasH;
            m_gl.bindTex(kTexture2D, m_atlas); m_gl.pixelStorei(kUnpackAlign, 1);
            m_gl.texParami(kTexture2D, kMinFilter, kLinear); m_gl.texParami(kTexture2D, kMagFilter, kLinear);
            m_gl.texParami(kTexture2D, kWrapS, kClampToEdge); m_gl.texParami(kTexture2D, kWrapT, kClampToEdge);
            m_gl.texImage2D(kTexture2D, 0, kR8, static_cast<GLsizei>(m_atlasW), static_cast<GLsizei>(m_atlasH), 0, kRed, kUnsignedByte, list.atlasData);
            return;
        }
        if (list.atlasDirty) {
            m_gl.bindTex(kTexture2D, m_atlas); m_gl.pixelStorei(kUnpackAlign, 1);
            m_gl.texSubImage2D(kTexture2D, 0, 0, 0, static_cast<GLsizei>(m_atlasW), static_cast<GLsizei>(m_atlasH), kRed, kUnsignedByte, list.atlasData);
        }
    }

    MacGLApi m_gl{};
    id m_win = nullptr;
    id m_view = nullptr;
    id m_ctx = nullptr;
    u32 m_w = 1280, m_h = 800;
    GLuint m_quadProg = 0, m_glyphProg = 0, m_triProg = 0;
    GLuint m_qVao = 0, m_qVbo = 0, m_gVao = 0, m_gVbo = 0, m_tVao = 0, m_tVbo = 0;
    GLuint m_atlas = 0;
    u32 m_atlasW = 0, m_atlasH = 0;
    std::vector<MacGLTex> m_textures;
    std::vector<GLuint> m_fxProgs;
    std::vector<MacGLQuadVert> m_qVerts;
    std::vector<MacGLGlyphVert> m_gVerts;
    std::vector<MacGLTriVert> m_tVerts;
};

}

Renderer* createMacOSGLRenderer() { return new MacOSGLRenderer(); }

}

#endif

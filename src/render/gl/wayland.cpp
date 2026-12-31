#if defined(__linux__) && !defined(__ANDROID__)

#include "platform/linux/platform.h"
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
#include <type_traits>
#include <vector>

namespace laque {

namespace {

using EGLDisplay = void*;
using EGLConfig = void*;
using EGLSurface = void*;
using EGLContext = void*;
using EGLint = int32_t;
using EGLBoolean = unsigned int;
using EGLenum = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLenum = unsigned int;
using GLsizei = int;
using GLsizeiptr = ptrdiff_t;
using GLbitfield = unsigned int;
using GLboolean = unsigned char;
using GLchar = char;

constexpr EGLint kEglNone = 0x3038;
constexpr EGLint kEglSurfaceType = 0x3033, kEglWindowBit = 0x0004;
constexpr EGLint kEglRed = 0x3024, kEglGreen = 0x3023, kEglBlue = 0x3022, kEglAlpha = 0x3021;
constexpr EGLint kEglRenderable = 0x3040, kEglOpenGLBit = 0x0008;
constexpr EGLenum kEglOpenGLApi = 0x30A2;
constexpr EGLint kEglCtxMajor = 0x3098, kEglCtxMinor = 0x30FB;

constexpr GLenum kArrayBuf = 0x8892, kDynDraw = 0x88E8, kFloat = 0x1406, kTris = 0x0004;
constexpr GLenum kTex2D = 0x0DE1, kTex0 = 0x84C0, kRed = 0x1903, kR8 = 0x8229, kRgba = 0x1908, kRgba8 = 0x8058;
constexpr GLenum kU8 = 0x1401, kLinear = 0x2601, kClamp = 0x812F;
constexpr GLenum kMinF = 0x2801, kMagF = 0x2800, kWrapS = 0x2802, kWrapT = 0x2803;
constexpr GLenum kUnpack = 0x0CF5, kBlend = 0x0BE2, kOne = 1, kOneMinusSrcA = 0x0303;
constexpr GLenum kColorBit = 0x4000, kFbSrgb = 0x8DB9, kVS = 0x8B31, kFS = 0x8B30;
constexpr GLenum kCompStat = 0x8B81, kLinkStat = 0x8B82;

struct WlQuadV {
    f32 x, y, r, g, b, a, rx, ry, rw, rh;
    f32 radTL, radTR, radBR, radBL, bdrT, bdrR, bdrB, bdrL;
    f32 c2r, c2g, c2b, c2a, cx, cy, cw, ch, crTL, crTR, crBR, crBL;
    f32 u0, v0, u1, v1, kind, op, gradMode, cornerSmooth;
    f32 shdOx, shdOy, shdBlur, shdSpread, rotRad, scaleX, scaleY, gradAng;
    f32 br, bg, bb, ba;
};
struct WlGlyphV { f32 x, y, u, v, r, g, b, a, cx, cy, cw, ch, crTL, crTR, crBR, crBL; };
struct WlTriV { f32 x, y, r, g, b, a, cx, cy, cw, ch, crTL, crTR, crBR, crBL; };
struct WlTex { GLuint id = 0; u32 w = 0; u32 h = 0; };

struct WaylandGLApi {
    void* wlEglLib = nullptr;
    void* eglLib = nullptr;
    void* glLib = nullptr;
    void* (*wlWinCreate)(void*, int, int) = nullptr;
    void (*wlWinDestroy)(void*) = nullptr;
    void (*wlWinResize)(void*, int, int, int, int) = nullptr;
    EGLDisplay (*eglGetDisplay)(void*) = nullptr;
    EGLBoolean (*eglInit)(EGLDisplay, EGLint*, EGLint*) = nullptr;
    EGLBoolean (*eglBindAPI)(EGLenum) = nullptr;
    EGLBoolean (*eglChooseConfig)(EGLDisplay, const EGLint*, EGLConfig*, EGLint, EGLint*) = nullptr;
    EGLContext (*eglCreateContext)(EGLDisplay, EGLConfig, EGLContext, const EGLint*) = nullptr;
    EGLSurface (*eglCreateWindowSurface)(EGLDisplay, EGLConfig, void*, const EGLint*) = nullptr;
    EGLBoolean (*eglMakeCurrent)(EGLDisplay, EGLSurface, EGLSurface, EGLContext) = nullptr;
    EGLBoolean (*eglSwapBuffers)(EGLDisplay, EGLSurface) = nullptr;
    EGLBoolean (*eglSwapInterval)(EGLDisplay, EGLint) = nullptr;
    EGLBoolean (*eglDestroySurface)(EGLDisplay, EGLSurface) = nullptr;
    EGLBoolean (*eglDestroyContext)(EGLDisplay, EGLContext) = nullptr;
    EGLBoolean (*eglTerminate)(EGLDisplay) = nullptr;
    void* (*eglGetProc)(const char*) = nullptr;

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

    bool init() {
        wlEglLib = dlopen("libwayland-egl.so.1", RTLD_NOW | RTLD_LOCAL);
        eglLib = dlopen("libEGL.so.1", RTLD_NOW | RTLD_LOCAL);
        glLib = dlopen("libGL.so.1", RTLD_NOW | RTLD_LOCAL);
        if (!wlEglLib || !eglLib || !glLib) { shutdown(); return false; }
        auto ld = [](void* lib, auto& fn, const char* s) {
            fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(dlsym(lib, s));
            return fn != nullptr;
        };
        bool ok = ld(wlEglLib, wlWinCreate, "wl_egl_window_create") &&
                  ld(wlEglLib, wlWinDestroy, "wl_egl_window_destroy") &&
                  ld(wlEglLib, wlWinResize, "wl_egl_window_resize") &&
                  ld(eglLib, eglGetDisplay, "eglGetDisplay") &&
                  ld(eglLib, eglInit, "eglInitialize") &&
                  ld(eglLib, eglBindAPI, "eglBindAPI") &&
                  ld(eglLib, eglChooseConfig, "eglChooseConfig") &&
                  ld(eglLib, eglCreateContext, "eglCreateContext") &&
                  ld(eglLib, eglCreateWindowSurface, "eglCreateWindowSurface") &&
                  ld(eglLib, eglMakeCurrent, "eglMakeCurrent") &&
                  ld(eglLib, eglSwapBuffers, "eglSwapBuffers") &&
                  ld(eglLib, eglSwapInterval, "eglSwapInterval") &&
                  ld(eglLib, eglDestroySurface, "eglDestroySurface") &&
                  ld(eglLib, eglDestroyContext, "eglDestroyContext") &&
                  ld(eglLib, eglTerminate, "eglTerminate") &&
                  ld(eglLib, eglGetProc, "eglGetProcAddress");
        if (!ok) { shutdown(); return false; }
        return true;
    }

    bool loadGL() {
        auto g = [&](auto& fn, const char* s) {
            void* p = eglGetProc(s);
            if (!p) p = dlsym(glLib, s);
            fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(p);
            return fn != nullptr;
        };
        return g(viewport, "glViewport") && g(clearColor, "glClearColor") && g(clear, "glClear") && g(enable, "glEnable") && g(blendFunc, "glBlendFunc") &&
               g(genVAOs, "glGenVertexArrays") && g(bindVAO, "glBindVertexArray") && g(deleteVAOs, "glDeleteVertexArrays") &&
               g(genBufs, "glGenBuffers") && g(bindBuf, "glBindBuffer") && g(bufData, "glBufferData") && g(deleteBufs, "glDeleteBuffers") &&
               g(enableAttr, "glEnableVertexAttribArray") && g(attrPtr, "glVertexAttribPointer") &&
               g(createShader, "glCreateShader") && g(shaderSrc, "glShaderSource") && g(compileShader, "glCompileShader") && g(getShaderiv, "glGetShaderiv") && g(deleteShader, "glDeleteShader") &&
               g(createProg, "glCreateProgram") && g(attachShader, "glAttachShader") && g(linkProg, "glLinkProgram") && g(getProgiv, "glGetProgramiv") && g(useProg, "glUseProgram") && g(deleteProg, "glDeleteProgram") &&
               g(getUniLoc, "glGetUniformLocation") && g(uni1i, "glUniform1i") && g(uni1f, "glUniform1f") && g(uni2f, "glUniform2f") && g(uni4f, "glUniform4f") &&
               g(drawArrays, "glDrawArrays") && g(genTex, "glGenTextures") && g(bindTex, "glBindTexture") && g(deleteTex, "glDeleteTextures") && g(activeTex, "glActiveTexture") &&
               g(pixelStorei, "glPixelStorei") && g(texParami, "glTexParameteri") && g(texImage2D, "glTexImage2D") && g(texSubImage2D, "glTexSubImage2D") && g(readPixels, "glReadPixels");
    }

    GLuint compile(const char* vsSrc, const char* fsSrc) const {
        auto comp = [&](GLenum type, const char* src) -> GLuint {
            GLuint s = createShader(type);
            shaderSrc(s, 1, &src, nullptr);
            compileShader(s);
            GLint ok = 0; getShaderiv(s, kCompStat, &ok);
            if (!ok) { deleteShader(s); return 0; }
            return s;
        };
        GLuint vs = comp(kVS, vsSrc), fs = comp(kFS, fsSrc);
        if (!vs || !fs) { if (vs) deleteShader(vs); if (fs) deleteShader(fs); return 0; }
        GLuint p = createProg(); attachShader(p, vs); attachShader(p, fs); linkProg(p);
        GLint ok = 0; getProgiv(p, kLinkStat, &ok);
        deleteShader(vs); deleteShader(fs);
        if (!ok) { deleteProg(p); return 0; }
        return p;
    }

    void shutdown() {
        if (glLib) { dlclose(glLib); glLib = nullptr; }
        if (eglLib) { dlclose(eglLib); eglLib = nullptr; }
        if (wlEglLib) { dlclose(wlEglLib); wlEglLib = nullptr; }
    }
};

class WaylandGLRenderer final : public Renderer {
public:
    bool init(void* nativeWindow, u32 width, u32 height, bool) override {
        void* wlDpy = linuxCurrentWaylandDisplay();
        if (!nativeWindow || !wlDpy || !m_gl.init()) return false;
        m_w = width > 1 ? width : 1; m_h = height > 1 ? height : 1;
        m_eglDpy = m_gl.eglGetDisplay(wlDpy);
        EGLint maj = 0, min = 0;
        if (!m_eglDpy || !m_gl.eglInit(m_eglDpy, &maj, &min) || !m_gl.eglBindAPI(kEglOpenGLApi)) return false;
        const EGLint cfgAttrs[] = { kEglSurfaceType, kEglWindowBit, kEglRed, 8, kEglGreen, 8, kEglBlue, 8, kEglAlpha, 8, kEglRenderable, kEglOpenGLBit, kEglNone };
        EGLConfig cfg = nullptr; EGLint nCfg = 0;
        if (!m_gl.eglChooseConfig(m_eglDpy, cfgAttrs, &cfg, 1, &nCfg) || nCfg < 1) return false;
        const EGLint ctxAttrs[] = { kEglCtxMajor, 3, kEglCtxMinor, 3, kEglNone };
        m_ctx = m_gl.eglCreateContext(m_eglDpy, cfg, nullptr, ctxAttrs);
        m_wlWin = m_gl.wlWinCreate(nativeWindow, static_cast<int>(m_w), static_cast<int>(m_h));
        if (!m_ctx || !m_wlWin) return false;
        m_surf = m_gl.eglCreateWindowSurface(m_eglDpy, cfg, m_wlWin, nullptr);
        if (!m_surf || !m_gl.eglMakeCurrent(m_eglDpy, m_surf, m_surf, m_ctx) || !m_gl.loadGL()) return false;

        m_qProg = m_gl.compile(glapi::kQuadVS, glapi::kQuadFS);
        m_gProg = m_gl.compile(glapi::kGlyphVS, glapi::kGlyphFS);
        m_tProg = m_gl.compile(glapi::kTriVS, glapi::kTriFS);
        if (!m_qProg || !m_gProg || !m_tProg) return false;

        m_gl.genVAOs(1, &m_qVao); m_gl.genBufs(1, &m_qVbo); m_gl.bindVAO(m_qVao); m_gl.bindBuf(kArrayBuf, m_qVbo);
        auto qa = [&](GLuint loc, GLint cnt, size_t off) { m_gl.enableAttr(loc); m_gl.attrPtr(loc, cnt, kFloat, 0, sizeof(WlQuadV), reinterpret_cast<const void*>(off)); };
        qa(0, 2, offsetof(WlQuadV, x)); qa(1, 4, offsetof(WlQuadV, r)); qa(2, 4, offsetof(WlQuadV, rx)); qa(3, 4, offsetof(WlQuadV, radTL));
        qa(4, 4, offsetof(WlQuadV, bdrT)); qa(5, 4, offsetof(WlQuadV, c2r)); qa(6, 4, offsetof(WlQuadV, cx)); qa(7, 4, offsetof(WlQuadV, crTL));
        qa(8, 4, offsetof(WlQuadV, u0)); qa(9, 4, offsetof(WlQuadV, kind)); qa(10, 4, offsetof(WlQuadV, shdOx)); qa(11, 4, offsetof(WlQuadV, rotRad));
        qa(12, 4, offsetof(WlQuadV, br));

        m_gl.genVAOs(1, &m_gVao); m_gl.genBufs(1, &m_gVbo); m_gl.bindVAO(m_gVao); m_gl.bindBuf(kArrayBuf, m_gVbo);
        auto ga = [&](GLuint loc, GLint cnt, size_t off) { m_gl.enableAttr(loc); m_gl.attrPtr(loc, cnt, kFloat, 0, sizeof(WlGlyphV), reinterpret_cast<const void*>(off)); };
        ga(0, 2, offsetof(WlGlyphV, x)); ga(1, 2, offsetof(WlGlyphV, u)); ga(2, 4, offsetof(WlGlyphV, r)); ga(3, 4, offsetof(WlGlyphV, cx)); ga(4, 4, offsetof(WlGlyphV, crTL));

        m_gl.genVAOs(1, &m_tVao); m_gl.genBufs(1, &m_tVbo); m_gl.bindVAO(m_tVao); m_gl.bindBuf(kArrayBuf, m_tVbo);
        auto ta = [&](GLuint loc, GLint cnt, size_t off) { m_gl.enableAttr(loc); m_gl.attrPtr(loc, cnt, kFloat, 0, sizeof(WlTriV), reinterpret_cast<const void*>(off)); };
        ta(0, 2, offsetof(WlTriV, x)); ta(1, 4, offsetof(WlTriV, r)); ta(2, 4, offsetof(WlTriV, cx)); ta(3, 4, offsetof(WlTriV, crTL));
        return true;
    }

    void shutdown() override {
        if (m_eglDpy && m_surf && m_ctx) m_gl.eglMakeCurrent(m_eglDpy, m_surf, m_surf, m_ctx);
        for (auto& t : m_tex) if (t.id) m_gl.deleteTex(1, &t.id);
        m_tex.clear();
        for (GLuint p : m_fxProgs) if (p) m_gl.deleteProg(p);
        m_fxProgs.clear();
        if (m_atlas) { m_gl.deleteTex(1, &m_atlas); m_atlas = 0; }
        auto db = [&](GLuint& b) { if (b) { m_gl.deleteBufs(1, &b); b = 0; } };
        auto dv = [&](GLuint& v) { if (v) { m_gl.deleteVAOs(1, &v); v = 0; } };
        auto dp = [&](GLuint& p) { if (p) { m_gl.deleteProg(p); p = 0; } };
        db(m_qVbo); dv(m_qVao); db(m_gVbo); dv(m_gVao); db(m_tVbo); dv(m_tVao);
        dp(m_qProg); dp(m_gProg); dp(m_tProg);
        if (m_eglDpy) {
            m_gl.eglMakeCurrent(m_eglDpy, nullptr, nullptr, nullptr);
            if (m_surf) { m_gl.eglDestroySurface(m_eglDpy, m_surf); m_surf = nullptr; }
            if (m_ctx) { m_gl.eglDestroyContext(m_eglDpy, m_ctx); m_ctx = nullptr; }
            m_gl.eglTerminate(m_eglDpy); m_eglDpy = nullptr;
        }
        if (m_wlWin) { m_gl.wlWinDestroy(m_wlWin); m_wlWin = nullptr; }
        m_gl.shutdown();
    }

    void resize(u32 width, u32 height) override {
        m_w = width > 1 ? width : 1; m_h = height > 1 ? height : 1;
        if (m_wlWin && m_gl.wlWinResize) m_gl.wlWinResize(m_wlWin, static_cast<int>(m_w), static_cast<int>(m_h), 0, 0);
    }

    void render(const DrawList& list) override {
        if (!m_eglDpy || !m_surf || !m_ctx) return;
        m_gl.eglMakeCurrent(m_eglDpy, m_surf, m_surf, m_ctx);
        uploadAtlas(list);
        pack(list);
        m_gl.viewport(0, 0, static_cast<GLsizei>(m_w), static_cast<GLsizei>(m_h));
        m_gl.enable(kFbSrgb); m_gl.clearColor(0, 0, 0, 1); m_gl.clear(kColorBit);
        m_gl.enable(kBlend); m_gl.blendFunc(kOne, kOneMinusSrcA);
        f32 logW = list.width > 1.0f ? list.width : static_cast<f32>(m_w);
        f32 logH = list.height > 1.0f ? list.height : static_cast<f32>(m_h);
        f32 dpi = list.dpiScale > 0.25f ? list.dpiScale : 1.0f;
        for (u32 i = 0; i < list.cmdCount; ++i) {
            const DrawCmd& cmd = list.cmds[i];
            if (cmd.kind == CmdKind::Quads && cmd.count > 0) {
                m_gl.useProg(m_qProg);
                m_gl.uni2f(m_gl.getUniLoc(m_qProg, "uView"), logW, logH);
                m_gl.uni1f(m_gl.getUniLoc(m_qProg, "uDpi"), dpi);
                m_gl.uni1i(m_gl.getUniLoc(m_qProg, "uTex"), 0);
                m_gl.bindVAO(m_qVao);
                u32 cur = cmd.offset, end = cmd.offset + cmd.count;
                while (cur < end) {
                    u32 tex = list.quads[cur].kind == QuadImage ? list.quads[cur].texId : 0u;
                    u32 runEnd = cur + 1;
                    while (runEnd < end && (list.quads[runEnd].kind == QuadImage ? list.quads[runEnd].texId : 0u) == tex) ++runEnd;
                    m_gl.activeTex(kTex0);
                    m_gl.bindTex(kTex2D, (tex != kNoTexture && tex <= m_tex.size()) ? m_tex[tex - 1].id : 0);
                    m_gl.drawArrays(kTris, static_cast<GLint>(cur * 6), static_cast<GLsizei>((runEnd - cur) * 6));
                    cur = runEnd;
                }
            } else if (cmd.kind == CmdKind::Glyphs && cmd.count > 0 && m_atlas) {
                m_gl.useProg(m_gProg);
                m_gl.uni2f(m_gl.getUniLoc(m_gProg, "uView"), logW, logH);
                m_gl.uni1f(m_gl.getUniLoc(m_gProg, "uDpi"), dpi);
                m_gl.uni1i(m_gl.getUniLoc(m_gProg, "uAtlas"), 0);
                m_gl.activeTex(kTex0); m_gl.bindTex(kTex2D, m_atlas);
                m_gl.bindVAO(m_gVao);
                m_gl.drawArrays(kTris, static_cast<GLint>(cmd.offset * 6), static_cast<GLsizei>(cmd.count * 6));
            } else if (cmd.kind == CmdKind::Tris && cmd.count > 0) {
                m_gl.useProg(m_tProg);
                m_gl.uni2f(m_gl.getUniLoc(m_tProg, "uView"), logW, logH);
                m_gl.uni1f(m_gl.getUniLoc(m_tProg, "uDpi"), dpi);
                m_gl.bindVAO(m_tVao);
                m_gl.drawArrays(kTris, static_cast<GLint>(cmd.offset), static_cast<GLsizei>(cmd.count));
            } else if (cmd.kind == CmdKind::Shader && cmd.offset < list.shaderCallCount) {
                drawFx(list, list.shaderCalls[cmd.offset], logW, logH, dpi);
            }
        }
    }

    void present(bool vsync) override {
        if (!m_eglDpy || !m_surf) return;
        m_gl.eglSwapInterval(m_eglDpy, vsync ? 1 : 0);
        m_gl.eglSwapBuffers(m_eglDpy, m_surf);
    }

    bool saveSnapshot(Str path) override {
        if (!m_eglDpy || !m_surf || m_w == 0 || m_h == 0) return false;
        std::vector<u8> raw(static_cast<size_t>(m_w) * m_h * 4u), flip(raw.size());
        m_gl.pixelStorei(kUnpack, 1);
        m_gl.readPixels(0, 0, static_cast<GLsizei>(m_w), static_cast<GLsizei>(m_h), kRgba, kU8, raw.data());
        size_t stride = static_cast<size_t>(m_w) * 4u;
        for (u32 y = 0; y < m_h; ++y) std::memcpy(flip.data() + y * stride, raw.data() + (m_h - 1u - y) * stride, stride);
        return writePngRgba(path, m_w, m_h, flip.data(), static_cast<u32>(stride));
    }

    TextureId createTextureRgba(u32 w, u32 h, const u8* rgba) override {
        if (!rgba || w == 0 || h == 0) return kNoTexture;
        GLuint id = 0; m_gl.genTex(1, &id); m_gl.bindTex(kTex2D, id);
        m_gl.texParami(kTex2D, kMinF, kLinear); m_gl.texParami(kTex2D, kMagF, kLinear);
        m_gl.texParami(kTex2D, kWrapS, kClamp); m_gl.texParami(kTex2D, kWrapT, kClamp);
        m_gl.texImage2D(kTex2D, 0, kRgba8, static_cast<GLsizei>(w), static_cast<GLsizei>(h), 0, kRgba, kU8, rgba);
        m_tex.push_back({ id, w, h });
        return static_cast<TextureId>(m_tex.size());
    }
    bool updateTextureRgba(TextureId tex, u32 w, u32 h, const u8* rgba) override {
        if (tex == kNoTexture || tex > m_tex.size() || !m_tex[tex - 1].id || !rgba) return false;
        m_gl.bindTex(kTex2D, m_tex[tex - 1].id);
        if (m_tex[tex - 1].w == w && m_tex[tex - 1].h == h) {
            m_gl.texSubImage2D(kTex2D, 0, 0, 0, static_cast<GLsizei>(w), static_cast<GLsizei>(h), kRgba, kU8, rgba);
        } else {
            m_gl.texImage2D(kTex2D, 0, kRgba8, static_cast<GLsizei>(w), static_cast<GLsizei>(h), 0, kRgba, kU8, rgba);
            m_tex[tex - 1].w = w; m_tex[tex - 1].h = h;
        }
        return true;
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
        if (tex == kNoTexture || tex > m_tex.size()) return {};
        return { static_cast<f32>(m_tex[tex - 1].w), static_cast<f32>(m_tex[tex - 1].h) };
    }
    void destroyTexture(TextureId tex) override {
        if (tex == kNoTexture || tex > m_tex.size() || !m_tex[tex - 1].id) return;
        m_gl.deleteTex(1, &m_tex[tex - 1].id); m_tex[tex - 1] = {};
    }
    TextureId createTextureFloat(u32 w, u32 h, const f32* rgba) override {
        if (!rgba || w == 0 || h == 0) return kNoTexture;
        if (m_eglDpy && m_surf && m_ctx) m_gl.eglMakeCurrent(m_eglDpy, m_surf, m_surf, m_ctx);
        GLuint id = 0; m_gl.genTex(1, &id); m_gl.bindTex(kTex2D, id);
        m_gl.texParami(kTex2D, kMinF, 0x2600); m_gl.texParami(kTex2D, kMagF, 0x2600);
        m_gl.texParami(kTex2D, kWrapS, kClamp); m_gl.texParami(kTex2D, kWrapT, kClamp);
        m_gl.texImage2D(kTex2D, 0, 0x8814, static_cast<GLsizei>(w), static_cast<GLsizei>(h), 0, kRgba, kFloat, rgba);
        m_tex.push_back({ id, w, h }); return static_cast<TextureId>(m_tex.size());
    }
    bool updateTextureFloat(TextureId tex, u32 w, u32 h, const f32* rgba) override {
        if (tex == kNoTexture || tex > m_tex.size() || !m_tex[tex - 1].id || !rgba) return false;
        if (m_eglDpy && m_surf && m_ctx) m_gl.eglMakeCurrent(m_eglDpy, m_surf, m_surf, m_ctx);
        m_gl.bindTex(kTex2D, m_tex[tex - 1].id);
        m_gl.texSubImage2D(kTex2D, 0, 0, 0, static_cast<GLsizei>(w), static_cast<GLsizei>(h), kRgba, kFloat, rgba);
        return true;
    }
    ShaderId createShader(Str src, Str) override { return createShaderGlsl(src); }
    ShaderId createShaderGlsl(Str src) override {
        if (!m_eglDpy || !m_surf || !m_ctx || src.empty()) return kNoShader;
        m_gl.eglMakeCurrent(m_eglDpy, m_surf, m_surf, m_ctx);
        std::string full = rcore::buildFxProgram(src, rcore::FxTarget::Glsl330);
        GLuint p = m_gl.compile(glapi::kFxVS, full.c_str());
        if (!p) return kNoShader;
        m_fxProgs.push_back(p); return static_cast<ShaderId>(m_fxProgs.size());
    }
    ShaderId createShaderBuiltin(u32 id) override { return id < 7u ? createShaderGlsl(glapi::kFxBodiesGL[id]) : kNoShader; }
    void destroyShader(ShaderId sh) override {
        if (sh == kNoShader || sh > m_fxProgs.size() || !m_fxProgs[sh - 1]) return;
        m_gl.deleteProg(m_fxProgs[sh - 1]); m_fxProgs[sh - 1] = 0;
    }

private:
    void drawFx(const DrawList& list, const ShaderCall& sc, f32 logW, f32 logH, f32 dpi) {
        if (sc.shader == kNoShader || sc.shader > m_fxProgs.size() || !m_fxProgs[sc.shader - 1]) return;
        GLuint p = m_fxProgs[sc.shader - 1]; m_gl.useProg(p);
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
        m_gl.activeTex(kTex0 + 2);
        m_gl.bindTex(kTex2D, (sc.texId != kNoTexture && sc.texId <= m_tex.size()) ? m_tex[sc.texId - 1].id : 0);
        m_gl.uni1i(m_gl.getUniLoc(p, "gImage"), 2);
        m_gl.bindVAO(m_qVao); m_gl.drawArrays(kTris, 0, 6); m_gl.activeTex(kTex0);
    }
    void pack(const DrawList& list) {
        rcore::LayerOpTable ops;
        rcore::resolveLayerOpacities(list, ops);
        m_qV.clear(); m_gV.clear(); m_tV.clear();
        for (u32 i = 0; i < list.quadCount; ++i) {
            const QuadInst& q = list.quads[i];
            f32 r0, g0, b0, a0, r1, g1, b1, a1, br, bg, bb, ba;
            rcore::unpackRgba(q.kind == QuadShadow || q.kind == QuadInsetShadow ? q.shadowColor : q.bg0, r0, g0, b0, a0);
            rcore::unpackRgba(q.bg1, r1, g1, b1, a1); rcore::unpackRgba(q.borderColor, br, bg, bb, ba);
            f32 pad = rcore::quadBoundsPad(q);
            f32 cx = q.x + q.w * 0.5f, cy = q.y + q.h * 0.5f, hx = q.w * 0.5f + pad, hy = q.h * 0.5f + pad;
            f32 ca = std::cos(q.rotRad), sa = std::sin(q.rotRad);
            f32 ga = q.gradMode > 0.5f ? (std::atan2(q.gradY, q.gradX) + 1.0f) : 0.0f;
            f32 crn[6][2] = { {-1,-1},{1,-1},{1,1},{-1,-1},{1,1},{-1,1} };
            for (int k = 0; k < 6; ++k) {
                f32 lx = crn[k][0] * hx * q.scaleX, ly = crn[k][1] * hy * q.scaleY;
                m_qV.push_back({ cx + lx * ca - ly * sa, cy + lx * sa + ly * ca, r0, g0, b0, a0, q.x, q.y, q.w, q.h,
                    q.radTL, q.radTR, q.radBR, q.radBL, q.bdrT, q.bdrR, q.bdrB, q.bdrL, r1, g1, b1, a1,
                    q.clipX, q.clipY, q.clipW, q.clipH, q.clipRadTL, q.clipRadTR, q.clipRadBR, q.clipRadBL,
                    q.u0, q.v0, q.u1, q.v1, static_cast<f32>(q.kind), q.opacity * ops.quadOp[i], q.gradMode, q.cornerSmooth,
                    q.shdOx, q.shdOy, q.shdBlur, q.shdSpread, q.rotRad, q.scaleX, q.scaleY, ga, br, bg, bb, ba });
            }
        }
        if (!m_qV.empty()) { m_gl.bindBuf(kArrayBuf, m_qVbo); m_gl.bufData(kArrayBuf, static_cast<GLsizeiptr>(m_qV.size() * sizeof(WlQuadV)), m_qV.data(), kDynDraw); }
        for (u32 i = 0; i < list.glyphCount; ++i) {
            const GlyphInst& g = list.glyphs[i];
            f32 r, gg, b, a; rcore::unpackRgba(g.color, r, gg, b, a); a *= ops.glyphOp[i];
            f32 uvs[6][2] = { {0,0},{1,0},{1,1},{0,0},{1,1},{0,1} };
            for (int k = 0; k < 6; ++k) m_gV.push_back({ g.x + uvs[k][0] * g.w, g.y + uvs[k][1] * g.h, lerpf(g.u0, g.u1, uvs[k][0]), lerpf(g.v0, g.v1, uvs[k][1]), r, gg, b, a, g.clipX, g.clipY, g.clipW, g.clipH, g.clipRadTL, g.clipRadTR, g.clipRadBR, g.clipRadBL });
        }
        if (!m_gV.empty()) { m_gl.bindBuf(kArrayBuf, m_gVbo); m_gl.bufData(kArrayBuf, static_cast<GLsizeiptr>(m_gV.size() * sizeof(WlGlyphV)), m_gV.data(), kDynDraw); }
        for (u32 i = 0; i < list.triCount; ++i) {
            const TriVert& tv = list.tris[i];
            f32 r, g, b, a; rcore::unpackRgba(tv.color, r, g, b, a); a *= ops.triOp[i];
            m_tV.push_back({ tv.x, tv.y, r, g, b, a, tv.clipX, tv.clipY, tv.clipW, tv.clipH, tv.clipRadTL, tv.clipRadTR, tv.clipRadBR, tv.clipRadBL });
        }
        if (!m_tV.empty()) { m_gl.bindBuf(kArrayBuf, m_tVbo); m_gl.bufData(kArrayBuf, static_cast<GLsizeiptr>(m_tV.size() * sizeof(WlTriV)), m_tV.data(), kDynDraw); }
    }

    void uploadAtlas(const DrawList& list) {
        if (!list.atlasData || list.atlasW == 0 || list.atlasH == 0) return;
        if (!m_atlas || m_atlasW != list.atlasW || m_atlasH != list.atlasH) {
            if (!m_atlas) m_gl.genTex(1, &m_atlas);
            m_atlasW = list.atlasW; m_atlasH = list.atlasH;
            m_gl.bindTex(kTex2D, m_atlas); m_gl.pixelStorei(kUnpack, 1);
            m_gl.texParami(kTex2D, kMinF, kLinear); m_gl.texParami(kTex2D, kMagF, kLinear);
            m_gl.texParami(kTex2D, kWrapS, kClamp); m_gl.texParami(kTex2D, kWrapT, kClamp);
            m_gl.texImage2D(kTex2D, 0, kR8, static_cast<GLsizei>(m_atlasW), static_cast<GLsizei>(m_atlasH), 0, kRed, kU8, list.atlasData);
            return;
        }
        if (list.atlasDirty) {
            m_gl.bindTex(kTex2D, m_atlas); m_gl.pixelStorei(kUnpack, 1);
            m_gl.texSubImage2D(kTex2D, 0, 0, 0, static_cast<GLsizei>(m_atlasW), static_cast<GLsizei>(m_atlasH), kRed, kU8, list.atlasData);
        }
    }

    WaylandGLApi m_gl{};
    EGLDisplay m_eglDpy = nullptr;
    EGLSurface m_surf = nullptr;
    EGLContext m_ctx = nullptr;
    void* m_wlWin = nullptr;
    u32 m_w = 1280, m_h = 800;
    GLuint m_qProg = 0, m_gProg = 0, m_tProg = 0;
    GLuint m_qVao = 0, m_qVbo = 0, m_gVao = 0, m_gVbo = 0, m_tVao = 0, m_tVbo = 0;
    GLuint m_atlas = 0;
    u32 m_atlasW = 0, m_atlasH = 0;
    std::vector<WlTex> m_tex;
    std::vector<GLuint> m_fxProgs;
    std::vector<WlQuadV> m_qV;
    std::vector<WlGlyphV> m_gV;
    std::vector<WlTriV> m_tV;
};

}

Renderer* createWaylandGLRenderer() { return new WaylandGLRenderer(); }

}

#endif

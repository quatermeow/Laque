#if defined(__ANDROID__)

#include "render/core/plan.h"
#include "render/gles/shaders.h"
#include "render/png.h"
#include "render/registry.h"
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/native_window.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace laque {

namespace {

struct ESQuadInst {
    f32 rx, ry, rw, rh;
    f32 r, g, b, a;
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

struct ESGlyphInst {
    f32 x, y, w, h;
    f32 u0, v0, u1, v1;
    f32 r, g, b, a;
    f32 cx, cy, cw, ch;
    f32 crTL, crTR, crBR, crBL;
};

struct ESTriVert {
    f32 x, y;
    f32 r, g, b, a;
    f32 cx, cy, cw, ch;
    f32 crTL, crTR, crBR, crBL;
};

struct ESTexSlot {
    GLuint id = 0;
    u32 w = 0;
    u32 h = 0;
};

GLuint compileESProg(const char* vsSrc, const char* fsSrc) {
    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vsSrc, nullptr);
    glCompileShader(vs);
    GLint ok = 0;
    glGetShaderiv(vs, GL_COMPILE_STATUS, &ok);
    if (!ok) { glDeleteShader(vs); return 0; }

    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fsSrc, nullptr);
    glCompileShader(fs);
    glGetShaderiv(fs, GL_COMPILE_STATUS, &ok);
    if (!ok) { glDeleteShader(vs); glDeleteShader(fs); return 0; }

    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    glDeleteShader(vs);
    glDeleteShader(fs);
    if (!ok) { glDeleteProgram(prog); return 0; }
    return prog;
}

class GLESRenderer final : public Renderer {
public:
    bool init(void* nativeWindow, u32 width, u32 height, bool) override {
        m_win = static_cast<EGLNativeWindowType>(nativeWindow);
        m_w = width > 1 ? width : 1;
        m_h = height > 1 ? height : 1;

        m_dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (m_dpy == EGL_NO_DISPLAY) return false;
        if (!eglInitialize(m_dpy, nullptr, nullptr)) return false;

        const EGLint cfgAttrs[] = {
            EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
            EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
            EGL_RED_SIZE, 8,
            EGL_GREEN_SIZE, 8,
            EGL_BLUE_SIZE, 8,
            EGL_ALPHA_SIZE, 8,
            EGL_NONE
        };
        EGLint numCfg = 0;
        if (!eglChooseConfig(m_dpy, cfgAttrs, &m_cfg, 1, &numCfg) || numCfg == 0) return false;

        const EGLint ctxAttrs[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
        m_ctx = eglCreateContext(m_dpy, m_cfg, EGL_NO_CONTEXT, ctxAttrs);
        if (m_ctx == EGL_NO_CONTEXT) return false;

        if (!createWindowSurface(m_win)) return false;
        return createResources();
    }

    bool recreateSurface(void* nativeWindow, u32 width, u32 height) override {
        if (m_dpy == EGL_NO_DISPLAY || m_ctx == EGL_NO_CONTEXT) return init(nativeWindow, width, height, false);
        suspendSurface();
        m_win = static_cast<EGLNativeWindowType>(nativeWindow);
        m_w = width > 1 ? width : 1;
        m_h = height > 1 ? height : 1;
        return createWindowSurface(m_win);
    }

    void suspendSurface() override {
        if (m_dpy != EGL_NO_DISPLAY) {
            eglMakeCurrent(m_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            m_isCurrent = false;
            if (m_surf != EGL_NO_SURFACE) {
                eglDestroySurface(m_dpy, m_surf);
                m_surf = EGL_NO_SURFACE;
            }
        }
    }

    void shutdown() override {
        if (m_dpy != EGL_NO_DISPLAY) {
            if (ensureCurrent()) {
                for (auto& t : m_textures) if (t.id) glDeleteTextures(1, &t.id);
                if (m_atlas) glDeleteTextures(1, &m_atlas);
                if (m_qVbo) glDeleteBuffers(1, &m_qVbo);
                if (m_gVbo) glDeleteBuffers(1, &m_gVbo);
                if (m_tVbo) glDeleteBuffers(1, &m_tVbo);
                if (m_qVao) glDeleteVertexArrays(1, &m_qVao);
                if (m_gVao) glDeleteVertexArrays(1, &m_gVao);
                if (m_tVao) glDeleteVertexArrays(1, &m_tVao);
                if (m_quadProg) glDeleteProgram(m_quadProg);
                if (m_glyphProg) glDeleteProgram(m_glyphProg);
                if (m_triProg) glDeleteProgram(m_triProg);
            }
            eglMakeCurrent(m_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            m_isCurrent = false;
            if (m_surf != EGL_NO_SURFACE) eglDestroySurface(m_dpy, m_surf);
            if (m_ctx != EGL_NO_CONTEXT) eglDestroyContext(m_dpy, m_ctx);
            eglTerminate(m_dpy);
        }
        m_surf = EGL_NO_SURFACE;
        m_ctx = EGL_NO_CONTEXT;
        m_dpy = EGL_NO_DISPLAY;
    }

    void resize(u32 width, u32 height) override {
        m_w = width > 1 ? width : 1;
        m_h = height > 1 ? height : 1;
    }

    void render(const DrawList& list) override {
        if (!ensureCurrent()) return;
        uploadAtlas(list);
        uploadGeometry(list);

        glViewport(0, 0, static_cast<GLsizei>(m_w), static_cast<GLsizei>(m_h));
        glClearColor(list.clearColor.r, list.clearColor.g, list.clearColor.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

        for (u32 i = 0; i < list.cmdCount; ++i) {
            const DrawCmd& cmd = list.cmds[i];
            if (cmd.kind == CmdKind::Quads && cmd.count > 0 && !m_qInsts.empty()) {
                glUseProgram(m_quadProg);
                glUniform2f(m_uQuadView, list.width, list.height);
                glUniform1f(m_uQuadDpi, list.dpiScale);
                glUniform1i(m_uQuadTex, 0);
                glBindVertexArray(m_qVao);
                glBindBuffer(GL_ARRAY_BUFFER, m_qVbo);
                glActiveTexture(GL_TEXTURE0);
                u32 cur = cmd.offset, end = cmd.offset + cmd.count;
                while (cur < end) {
                    u32 tex = list.quads[cur].kind == QuadImage ? list.quads[cur].texId : 0u;
                    u32 runEnd = cur + 1;
                    while (runEnd < end && (list.quads[runEnd].kind == QuadImage ? list.quads[runEnd].texId : 0u) == tex) ++runEnd;
                    GLuint glTex = (tex != kNoTexture && tex <= m_textures.size()) ? m_textures[tex - 1].id : 0u;
                    glBindTexture(GL_TEXTURE_2D, glTex);
                    if (cur == 0) {
                        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(runEnd - cur));
                    } else {
                        bindQuadAttrs(static_cast<size_t>(cur) * sizeof(ESQuadInst));
                        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(runEnd - cur));
                        bindQuadAttrs(0);
                    }
                    cur = runEnd;
                }
            } else if (cmd.kind == CmdKind::Glyphs && cmd.count > 0 && !m_gInsts.empty() && m_atlas) {
                glUseProgram(m_glyphProg);
                glUniform2f(m_uGlyphView, list.width, list.height);
                glUniform1f(m_uGlyphDpi, list.dpiScale);
                glUniform1i(m_uGlyphAtlas, 0);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, m_atlas);
                glBindVertexArray(m_gVao);
                glBindBuffer(GL_ARRAY_BUFFER, m_gVbo);
                if (cmd.offset == 0) {
                    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(cmd.count));
                } else {
                    bindGlyphAttrs(static_cast<size_t>(cmd.offset) * sizeof(ESGlyphInst));
                    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(cmd.count));
                    bindGlyphAttrs(0);
                }
            } else if (cmd.kind == CmdKind::Tris && cmd.count > 0 && !m_tVerts.empty()) {
                glUseProgram(m_triProg);
                glUniform2f(m_uTriView, list.width, list.height);
                glUniform1f(m_uTriDpi, list.dpiScale);
                glBindVertexArray(m_tVao);
                glDrawArrays(GL_TRIANGLES, static_cast<GLint>(cmd.offset), static_cast<GLsizei>(cmd.count));
            }
        }
    }

    void present(bool vsync) override {
        if (m_dpy == EGL_NO_DISPLAY || m_surf == EGL_NO_SURFACE) return;
        i32 want = vsync ? 1 : 0;
        if (want != m_swapInterval) {
            eglSwapInterval(m_dpy, want);
            m_swapInterval = want;
        }
        eglSwapBuffers(m_dpy, m_surf);
    }

    bool saveSnapshot(Str path) override {
        if (!ensureCurrent() || m_w == 0 || m_h == 0) return false;
        std::vector<u8> rgba(static_cast<size_t>(m_w) * m_h * 4u);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, static_cast<GLsizei>(m_w), static_cast<GLsizei>(m_h), GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        return writePngRgba(path, m_w, m_h, rgba.data(), m_w * 4u, true);
    }

    TextureId createTextureRgba(u32 width, u32 height, const u8* rgba) override {
        if (!ensureCurrent() || !rgba || width == 0 || height == 0) return kNoTexture;
        GLuint id = 0;
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        m_textures.push_back({ id, width, height });
        return static_cast<TextureId>(m_textures.size());
    }

    bool updateTextureRgba(TextureId tex, u32 width, u32 height, const u8* rgba) override {
        if (!ensureCurrent() || tex == kNoTexture || tex > m_textures.size() || !rgba) return false;
        auto& t = m_textures[tex - 1];
        if (!t.id) return false;
        glBindTexture(GL_TEXTURE_2D, t.id);
        if (t.w != width || t.h != height) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
            t.w = width; t.h = height;
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, static_cast<GLsizei>(width), static_cast<GLsizei>(height), GL_RGBA, GL_UNSIGNED_BYTE, rgba);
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
        if (tex == kNoTexture || tex > m_textures.size()) return {};
        return { static_cast<f32>(m_textures[tex - 1].w), static_cast<f32>(m_textures[tex - 1].h) };
    }

    void destroyTexture(TextureId tex) override {
        if (tex == kNoTexture || tex > m_textures.size()) return;
        if (m_textures[tex - 1].id && m_surf != EGL_NO_SURFACE) glDeleteTextures(1, &m_textures[tex - 1].id);
        m_textures[tex - 1] = {};
    }

private:
    bool ensureCurrent() {
        if (m_dpy == EGL_NO_DISPLAY || m_surf == EGL_NO_SURFACE || m_ctx == EGL_NO_CONTEXT) return false;
        if (m_isCurrent) return true;
        m_isCurrent = eglMakeCurrent(m_dpy, m_surf, m_surf, m_ctx) == EGL_TRUE;
        return m_isCurrent;
    }

    bool createWindowSurface(EGLNativeWindowType win) {
        if (!win) return false;
        m_surf = eglCreateWindowSurface(m_dpy, m_cfg, win, nullptr);
        if (m_surf == EGL_NO_SURFACE) return false;
        m_isCurrent = false;
        m_swapInterval = -1;
        if (!ensureCurrent()) return false;
        EGLint sw = 0, sh = 0;
        eglQuerySurface(m_dpy, m_surf, EGL_WIDTH, &sw);
        eglQuerySurface(m_dpy, m_surf, EGL_HEIGHT, &sh);
        if (sw > 0 && sh > 0) { m_w = static_cast<u32>(sw); m_h = static_cast<u32>(sh); }
        return true;
    }

    void bindQuadAttrs(size_t baseByte) {
        const size_t offs[12] = {
            offsetof(ESQuadInst, rx), offsetof(ESQuadInst, r), offsetof(ESQuadInst, radTL),
            offsetof(ESQuadInst, bdrT), offsetof(ESQuadInst, c2r), offsetof(ESQuadInst, cx),
            offsetof(ESQuadInst, crTL), offsetof(ESQuadInst, u0), offsetof(ESQuadInst, kind),
            offsetof(ESQuadInst, shdOx), offsetof(ESQuadInst, rotRad), offsetof(ESQuadInst, br),
        };
        for (GLuint i = 0; i < 12; ++i) {
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(i, 4, GL_FLOAT, GL_FALSE, sizeof(ESQuadInst), reinterpret_cast<const void*>(baseByte + offs[i]));
            glVertexAttribDivisor(i, 1);
        }
    }

    void bindGlyphAttrs(size_t baseByte) {
        const size_t offs[5] = {
            offsetof(ESGlyphInst, x), offsetof(ESGlyphInst, u0), offsetof(ESGlyphInst, r),
            offsetof(ESGlyphInst, cx), offsetof(ESGlyphInst, crTL),
        };
        for (GLuint i = 0; i < 5; ++i) {
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(i, 4, GL_FLOAT, GL_FALSE, sizeof(ESGlyphInst), reinterpret_cast<const void*>(baseByte + offs[i]));
            glVertexAttribDivisor(i, 1);
        }
    }

    bool createResources() {
        m_quadProg = compileESProg(glesapi::kQuadVS, glesapi::kQuadFS);
        m_glyphProg = compileESProg(glesapi::kGlyphVS, glesapi::kGlyphFS);
        m_triProg = compileESProg(glesapi::kTriVS, glesapi::kTriFS);
        if (!m_quadProg || !m_glyphProg || !m_triProg) return false;

        m_uQuadView = glGetUniformLocation(m_quadProg, "uView");
        m_uQuadDpi = glGetUniformLocation(m_quadProg, "uDpi");
        m_uQuadTex = glGetUniformLocation(m_quadProg, "uTex");
        m_uGlyphView = glGetUniformLocation(m_glyphProg, "uView");
        m_uGlyphDpi = glGetUniformLocation(m_glyphProg, "uDpi");
        m_uGlyphAtlas = glGetUniformLocation(m_glyphProg, "uAtlas");
        m_uTriView = glGetUniformLocation(m_triProg, "uView");
        m_uTriDpi = glGetUniformLocation(m_triProg, "uDpi");

        glGenVertexArrays(1, &m_qVao); glGenBuffers(1, &m_qVbo);
        glBindVertexArray(m_qVao); glBindBuffer(GL_ARRAY_BUFFER, m_qVbo);
        bindQuadAttrs(0);

        glGenVertexArrays(1, &m_gVao); glGenBuffers(1, &m_gVbo);
        glBindVertexArray(m_gVao); glBindBuffer(GL_ARRAY_BUFFER, m_gVbo);
        bindGlyphAttrs(0);

        glGenVertexArrays(1, &m_tVao); glGenBuffers(1, &m_tVbo);
        glBindVertexArray(m_tVao); glBindBuffer(GL_ARRAY_BUFFER, m_tVbo);
        auto ta = [](GLuint loc, GLint cnt, size_t off) {
            glEnableVertexAttribArray(loc);
            glVertexAttribPointer(loc, cnt, GL_FLOAT, GL_FALSE, sizeof(ESTriVert), reinterpret_cast<const void*>(off));
        };
        ta(0, 2, offsetof(ESTriVert, x)); ta(1, 4, offsetof(ESTriVert, r));
        ta(2, 4, offsetof(ESTriVert, cx)); ta(3, 4, offsetof(ESTriVert, crTL));
        return true;
    }

    void uploadAtlas(const DrawList& list) {
        if (!list.atlasData || list.atlasW == 0 || list.atlasH == 0) return;
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        if (!m_atlas || m_atlasW != list.atlasW || m_atlasH != list.atlasH) {
            if (!m_atlas) glGenTextures(1, &m_atlas);
            glBindTexture(GL_TEXTURE_2D, m_atlas);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, static_cast<GLsizei>(list.atlasW), static_cast<GLsizei>(list.atlasH), 0, GL_RED, GL_UNSIGNED_BYTE, list.atlasData);
            m_atlasW = list.atlasW; m_atlasH = list.atlasH;
            return;
        }
        if (!list.atlasDirty) return;
        glBindTexture(GL_TEXTURE_2D, m_atlas);
        u32 x0 = list.atlasDirtyX0, y0 = list.atlasDirtyY0, x1 = list.atlasDirtyX1, y1 = list.atlasDirtyY1;
        if (x1 > x0 && y1 > y0 && x1 <= m_atlasW && y1 <= m_atlasH) {
            glPixelStorei(GL_UNPACK_ROW_LENGTH, static_cast<GLint>(m_atlasW));
            const u8* src = list.atlasData + static_cast<size_t>(y0) * m_atlasW + x0;
            glTexSubImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(x0), static_cast<GLint>(y0),
                static_cast<GLsizei>(x1 - x0), static_cast<GLsizei>(y1 - y0), GL_RED, GL_UNSIGNED_BYTE, src);
            glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, static_cast<GLsizei>(m_atlasW), static_cast<GLsizei>(m_atlasH), GL_RED, GL_UNSIGNED_BYTE, list.atlasData);
        }
    }

    void uploadBuf(GLuint vbo, size_t& capBytes, const void* data, size_t bytes) {
        if (bytes == 0) return;
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        if (bytes > capBytes) {
            capBytes = std::max<size_t>(bytes * 2u, 32768u);
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(capBytes), nullptr, GL_STREAM_DRAW);
        } else {
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(capBytes), nullptr, GL_STREAM_DRAW);
        }
        glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(bytes), data);
    }

    void uploadGeometry(const DrawList& list) {
        m_qInsts.resize(list.quadCount);
        for (u32 i = 0; i < list.quadCount; ++i) {
            const QuadInst& q = list.quads[i];
            f32 r0, g0, b0, a0, r1, g1, b1, a1, br, bg, bb, ba;
            rcore::unpackRgba(q.kind == QuadShadow || q.kind == QuadInsetShadow ? q.shadowColor : q.bg0, r0, g0, b0, a0);
            rcore::unpackRgba(q.bg1, r1, g1, b1, a1);
            rcore::unpackRgba(q.borderColor, br, bg, bb, ba);
            f32 ga = (q.gradMode > 0.5f && q.gradMode < 1.5f) ? (std::atan2(q.gradY, q.gradX) + 1.0f) : 0.0f;
            m_qInsts[i] = { q.x, q.y, q.w, q.h, r0, g0, b0, a0, q.radTL, q.radTR, q.radBR, q.radBL,
                q.bdrT, q.bdrR, q.bdrB, q.bdrL, r1, g1, b1, a1, q.clipX, q.clipY, q.clipW, q.clipH,
                q.clipRadTL, q.clipRadTR, q.clipRadBR, q.clipRadBL, q.u0, q.v0, q.u1, q.v1,
                static_cast<f32>(q.kind), q.opacity, q.gradMode, q.cornerSmooth,
                q.shdOx, q.shdOy, q.shdBlur, q.shdSpread, q.rotRad, q.scaleX, q.scaleY, ga, br, bg, bb, ba };
        }
        uploadBuf(m_qVbo, m_qCap, m_qInsts.data(), m_qInsts.size() * sizeof(ESQuadInst));

        m_gInsts.resize(list.glyphCount);
        for (u32 i = 0; i < list.glyphCount; ++i) {
            const GlyphInst& g = list.glyphs[i];
            f32 r, gr, b, a; rcore::unpackRgba(g.color, r, gr, b, a);
            m_gInsts[i] = { g.x, g.y, g.w, g.h, g.u0, g.v0, g.u1, g.v1, r, gr, b, a,
                g.clipX, g.clipY, g.clipW, g.clipH, g.clipRadTL, g.clipRadTR, g.clipRadBR, g.clipRadBL };
        }
        uploadBuf(m_gVbo, m_gCap, m_gInsts.data(), m_gInsts.size() * sizeof(ESGlyphInst));

        m_tVerts.resize(list.triCount);
        for (u32 i = 0; i < list.triCount; ++i) {
            const TriVert& t = list.tris[i];
            f32 r, g, b, a; rcore::unpackRgba(t.color, r, g, b, a);
            m_tVerts[i] = { t.x, t.y, r, g, b, a, t.clipX, t.clipY, t.clipW, t.clipH, t.clipRadTL, t.clipRadTR, t.clipRadBR, t.clipRadBL };
        }
        uploadBuf(m_tVbo, m_tCap, m_tVerts.data(), m_tVerts.size() * sizeof(ESTriVert));
    }

    EGLDisplay m_dpy = EGL_NO_DISPLAY;
    EGLConfig m_cfg = nullptr;
    EGLContext m_ctx = EGL_NO_CONTEXT;
    EGLSurface m_surf = EGL_NO_SURFACE;
    EGLNativeWindowType m_win = nullptr;
    bool m_isCurrent = false;
    i32 m_swapInterval = -1;
    u32 m_w = 1080, m_h = 2400;
    u32 m_atlasW = 0, m_atlasH = 0;
    GLuint m_atlas = 0;
    GLuint m_quadProg = 0, m_glyphProg = 0, m_triProg = 0;
    GLint m_uQuadView = -1, m_uQuadDpi = -1, m_uQuadTex = -1;
    GLint m_uGlyphView = -1, m_uGlyphDpi = -1, m_uGlyphAtlas = -1;
    GLint m_uTriView = -1, m_uTriDpi = -1;
    GLuint m_qVao = 0, m_qVbo = 0, m_gVao = 0, m_gVbo = 0, m_tVao = 0, m_tVbo = 0;
    size_t m_qCap = 0, m_gCap = 0, m_tCap = 0;
    std::vector<ESQuadInst> m_qInsts;
    std::vector<ESGlyphInst> m_gInsts;
    std::vector<ESTriVert> m_tVerts;
    std::vector<ESTexSlot> m_textures;
};

}

Renderer* createGLESRenderer() {
    return new GLESRenderer();
}

}

#endif

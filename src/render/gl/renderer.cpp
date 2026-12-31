#include "render/core/plan.h"
#include "render/core/shaderx.h"
#include "render/gl/fxshaders.h"
#include "render/gl/internal.h"
#include "render/gl/shaders.h"
#include "render/png.h"
#include "render/registry.h"
#include <embed.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace laque {

namespace {

struct GLQuadVert {
    f32 x, y;
    f32 r, g, b, a;
    f32 rx, ry, rw, rh;
    f32 radTL, radTR, radBR, radBL;
    f32 bdrT, bdrR, bdrB, bdrL;
    f32 c2r, c2g, c2b, c2a;
    f32 cx, cy, cw, ch;
    f32 crTL, crTR, crBR, crBL;
    f32 u0, v0, u1, v1;
    f32 kind, opacity, gradMode, texId;
    f32 shdOx, shdOy, shdBlur, shdSpread;
    f32 rotRad, scaleX, scaleY, gradAngle;
    f32 br, bg, bb, ba;
};

struct GLGlyphVert {
    f32 x, y, u, v;
    f32 r, g, b, a;
    f32 cx, cy, cw, ch;
    f32 crTL, crTR, crBR, crBL;
};

struct GLTriVert {
    f32 x, y;
    f32 r, g, b, a;
    f32 cx, cy, cw, ch;
    f32 crTL, crTR, crBR, crBL;
};

void unpackRgba(u32 packed, f32& r, f32& g, f32& b, f32& a) {
    r = static_cast<f32>(packed & 255u) / 255.0f;
    g = static_cast<f32>((packed >> 8) & 255u) / 255.0f;
    b = static_cast<f32>((packed >> 16) & 255u) / 255.0f;
    a = static_cast<f32>((packed >> 24) & 255u) / 255.0f;
}

class GLRenderer final : public Renderer {
public:
    bool init(void* nativeWindow, u32 width, u32 height, bool) override {
        m_hwnd = static_cast<HWND>(nativeWindow);
        m_fx.gl = &m_gl;
        m_fx.w = width > 1 ? width : 1;
        m_fx.h = height > 1 ? height : 1;

        if (m_external) {
            m_rc = wglGetCurrentContext();
            m_hdc = wglGetCurrentDC();
            if (!m_rc || !m_gl.load()) return false;
        } else {
            m_hdc = GetDC(m_hwnd);
            if (!m_hdc) return false;
            PIXELFORMATDESCRIPTOR pfd{};
            pfd.nSize = sizeof(pfd); pfd.nVersion = 1;
            pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
            pfd.iPixelType = PFD_TYPE_RGBA; pfd.cColorBits = 32; pfd.cAlphaBits = 8;
            pfd.iLayerType = PFD_MAIN_PLANE;
            int pf = ChoosePixelFormat(m_hdc, &pfd);
            if (!pf || !SetPixelFormat(m_hdc, pf, &pfd)) return false;

            m_rc = wglCreateContext(m_hdc);
            if (!m_rc || !wglMakeCurrent(m_hdc, m_rc) || !m_gl.load()) return false;
        }

        m_quadProg = glapi::compileGLProgram(m_gl, glapi::kQuadVS, glapi::kQuadFS);
        m_glyphProg = glapi::compileGLProgram(m_gl, glapi::kGlyphVS, glapi::kGlyphFS);
        m_triProg = glapi::compileGLProgram(m_gl, glapi::kTriVS, glapi::kTriFS);
        m_fx.blurProg = glapi::compileGLProgram(m_gl, glapi::kFxVS, glapi::kBlurFS);
        if (!m_quadProg || !m_glyphProg || !m_triProg) return false;
        m_gl.genVertexArrays(1, &m_fx.fxVao);

        m_gl.genVertexArrays(1, &m_qVao);
        m_gl.genBuffers(1, &m_qVbo);
        m_gl.bindVertexArray(m_qVao);
        m_gl.bindBuffer(glapi::kArrayBuffer, m_qVbo);
        auto qa = [&](GLuint loc, GLint cnt, size_t off) {
            m_gl.enableVertexAttribArray(loc);
            m_gl.vertexAttribPointer(loc, cnt, GL_FLOAT, GL_FALSE, sizeof(GLQuadVert), reinterpret_cast<const void*>(off));
        };
        qa(0, 2, offsetof(GLQuadVert, x)); qa(1, 4, offsetof(GLQuadVert, r));
        qa(2, 4, offsetof(GLQuadVert, rx)); qa(3, 4, offsetof(GLQuadVert, radTL));
        qa(4, 4, offsetof(GLQuadVert, bdrT)); qa(5, 4, offsetof(GLQuadVert, c2r));
        qa(6, 4, offsetof(GLQuadVert, cx)); qa(7, 4, offsetof(GLQuadVert, crTL));
        qa(8, 4, offsetof(GLQuadVert, u0)); qa(9, 4, offsetof(GLQuadVert, kind));
        qa(10, 4, offsetof(GLQuadVert, shdOx)); qa(11, 4, offsetof(GLQuadVert, rotRad));
        qa(12, 4, offsetof(GLQuadVert, br));

        m_gl.genVertexArrays(1, &m_gVao);
        m_gl.genBuffers(1, &m_gVbo);
        m_gl.bindVertexArray(m_gVao);
        m_gl.bindBuffer(glapi::kArrayBuffer, m_gVbo);
        auto ga = [&](GLuint loc, GLint cnt, size_t off) {
            m_gl.enableVertexAttribArray(loc);
            m_gl.vertexAttribPointer(loc, cnt, GL_FLOAT, GL_FALSE, sizeof(GLGlyphVert), reinterpret_cast<const void*>(off));
        };
        ga(0, 2, offsetof(GLGlyphVert, x)); ga(1, 2, offsetof(GLGlyphVert, u));
        ga(2, 4, offsetof(GLGlyphVert, r)); ga(3, 4, offsetof(GLGlyphVert, cx));
        ga(4, 4, offsetof(GLGlyphVert, crTL));

        m_gl.genVertexArrays(1, &m_tVao);
        m_gl.genBuffers(1, &m_tVbo);
        m_gl.bindVertexArray(m_tVao);
        m_gl.bindBuffer(glapi::kArrayBuffer, m_tVbo);
        auto ta = [&](GLuint loc, GLint cnt, size_t off) {
            m_gl.enableVertexAttribArray(loc);
            m_gl.vertexAttribPointer(loc, cnt, GL_FLOAT, GL_FALSE, sizeof(GLTriVert), reinterpret_cast<const void*>(off));
        };
        ta(0, 2, offsetof(GLTriVert, x)); ta(1, 4, offsetof(GLTriVert, r));
        ta(2, 4, offsetof(GLTriVert, cx)); ta(3, 4, offsetof(GLTriVert, crTL));

        glEnable(GL_BLEND);
        if (m_gl.blendFuncSeparate) m_gl.blendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        else glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(glapi::kFramebufferSrgb);
        return true;
    }

    void shutdown() override {
        if (m_rc) wglMakeCurrent(m_hdc, m_rc);
        glapi::releaseGLFx(m_fx);
        if (m_atlas) { glDeleteTextures(1, &m_atlas); m_atlas = 0; }
        if (m_qVbo) { m_gl.deleteBuffers(1, &m_qVbo); m_qVbo = 0; }
        if (m_gVbo) { m_gl.deleteBuffers(1, &m_gVbo); m_gVbo = 0; }
        if (m_tVbo) { m_gl.deleteBuffers(1, &m_tVbo); m_tVbo = 0; }
        if (m_qVao) { m_gl.deleteVertexArrays(1, &m_qVao); m_qVao = 0; }
        if (m_gVao) { m_gl.deleteVertexArrays(1, &m_gVao); m_gVao = 0; }
        if (m_tVao) { m_gl.deleteVertexArrays(1, &m_tVao); m_tVao = 0; }
        if (m_quadProg) { m_gl.deleteProgram(m_quadProg); m_quadProg = 0; }
        if (m_glyphProg) { m_gl.deleteProgram(m_glyphProg); m_glyphProg = 0; }
        if (m_triProg) { m_gl.deleteProgram(m_triProg); m_triProg = 0; }
        if (!m_external) {
            if (m_rc) { wglMakeCurrent(nullptr, nullptr); wglDeleteContext(m_rc); m_rc = nullptr; }
            if (m_hdc && m_hwnd) { ReleaseDC(m_hwnd, m_hdc); m_hdc = nullptr; }
        } else {
            m_rc = nullptr; m_hdc = nullptr;
        }
    }

    void resize(u32 width, u32 height) override {
        if (width == 0 || height == 0) return;
        m_fx.w = width; m_fx.h = height;
    }

    void render(const DrawList& list) override {
        if (!m_rc) return;
        wglMakeCurrent(m_hdc, m_rc);
        m_fx.blurValid = false;
        uploadAtlas(list);
        glViewport(0, 0, static_cast<GLsizei>(m_fx.w), static_cast<GLsizei>(m_fx.h));
        auto lin = [](f32 c) {
            c = clampf(c, 0.0f, 1.0f);
            return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
        };
        if (!m_external) {
            glClearColor(lin(list.clearColor.r), lin(list.clearColor.g), lin(list.clearColor.b), 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
        }
        uploadGeometry(list);

        for (u32 i = 0; i < list.cmdCount; ++i) {
            const DrawCmd& cmd = list.cmds[i];
            if (cmd.kind == CmdKind::Quads && !m_qVerts.empty()) {
                m_gl.useProgram(m_quadProg);
                m_gl.uniform2f(m_gl.getUniformLocation(m_quadProg, "uView"), list.width, list.height);
                m_gl.uniform1f(m_gl.getUniformLocation(m_quadProg, "uDpi"), list.dpiScale);
                m_gl.uniform1i(m_gl.getUniformLocation(m_quadProg, "uTex"), 0);
                m_gl.bindVertexArray(m_qVao);
                m_gl.activeTexture(glapi::kTexture0);
                u32 cur = cmd.offset, end = cmd.offset + cmd.count;
                while (cur < end) {
                    u32 tex = list.quads[cur].kind == QuadImage ? list.quads[cur].texId : 0u;
                    u32 runEnd = cur + 1;
                    while (runEnd < end && (list.quads[runEnd].kind == QuadImage ? list.quads[runEnd].texId : 0u) == tex) ++runEnd;
                    GLuint glTex = (tex != kNoTexture && tex <= m_fx.textures.size()) ? m_fx.textures[tex - 1].id : 0u;
                    glBindTexture(GL_TEXTURE_2D, glTex);
                    glDrawArrays(GL_TRIANGLES, static_cast<GLint>(cur * 6u), static_cast<GLsizei>((runEnd - cur) * 6u));
                    cur = runEnd;
                }
            } else if (cmd.kind == CmdKind::Glyphs && !m_gVerts.empty() && m_atlas) {
                m_gl.useProgram(m_glyphProg);
                m_gl.uniform2f(m_gl.getUniformLocation(m_glyphProg, "uView"), list.width, list.height);
                m_gl.uniform1f(m_gl.getUniformLocation(m_glyphProg, "uDpi"), list.dpiScale);
                m_gl.uniform1i(m_gl.getUniformLocation(m_glyphProg, "uAtlas"), 0);
                m_gl.activeTexture(glapi::kTexture0);
                glBindTexture(GL_TEXTURE_2D, m_atlas);
                m_gl.bindVertexArray(m_gVao);
                glDrawArrays(GL_TRIANGLES, static_cast<GLint>(cmd.offset * 6u), static_cast<GLsizei>(cmd.count * 6u));
            } else if (cmd.kind == CmdKind::Tris && !m_tVerts.empty()) {
                m_gl.useProgram(m_triProg);
                m_gl.uniform2f(m_gl.getUniformLocation(m_triProg, "uView"), list.width, list.height);
                m_gl.uniform1f(m_gl.getUniformLocation(m_triProg, "uDpi"), list.dpiScale);
                m_gl.bindVertexArray(m_tVao);
                glDrawArrays(GL_TRIANGLES, static_cast<GLint>(cmd.offset), static_cast<GLsizei>(cmd.count));
            } else if (cmd.kind == CmdKind::Blur) {
                glapi::runGLBlurPass(m_fx);
            } else if (cmd.kind == CmdKind::Shader && cmd.offset < list.shaderCallCount) {
                glapi::drawGLFxShader(m_fx, list, list.shaderCalls[cmd.offset]);
            }
        }
    }

    void present(bool vsync) override {
        if (m_external || !m_hdc) return;
        if (m_gl.swapInterval) m_gl.swapInterval(vsync ? 1 : 0);
        SwapBuffers(m_hdc);
    }

    bool saveSnapshot(Str path) override {
        if (!m_rc || m_fx.w == 0 || m_fx.h == 0) return false;
        wglMakeCurrent(m_hdc, m_rc);
        std::vector<u8> rgba(static_cast<size_t>(m_fx.w) * m_fx.h * 4u);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, static_cast<GLsizei>(m_fx.w), static_cast<GLsizei>(m_fx.h), GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        return writePngRgba(path, m_fx.w, m_fx.h, rgba.data(), m_fx.w * 4u, true);
    }

    TextureId createTextureRgba(u32 width, u32 height, const u8* rgba) override {
        if (!m_rc || width == 0 || height == 0 || !rgba) return kNoTexture;
        wglMakeCurrent(m_hdc, m_rc);
        GLuint id = 0; glGenTextures(1, &id); glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, glapi::kClampToEdge);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, glapi::kClampToEdge);
        glTexImage2D(GL_TEXTURE_2D, 0, glapi::kSrgbAlpha, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        m_fx.textures.push_back({ id, width, height });
        return static_cast<TextureId>(m_fx.textures.size());
    }
    bool updateTextureRgba(TextureId tex, u32 width, u32 height, const u8* rgba) override {
        if (!m_rc || tex == kNoTexture || tex > m_fx.textures.size() || !rgba || width == 0 || height == 0) return false;
        wglMakeCurrent(m_hdc, m_rc);
        auto& t = m_fx.textures[tex - 1];
        if (!t.id) return false;
        glBindTexture(GL_TEXTURE_2D, t.id);
        if (t.w != width || t.h != height) {
            glTexImage2D(GL_TEXTURE_2D, 0, glapi::kSrgbAlpha, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
            t.w = width; t.h = height;
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, static_cast<GLsizei>(width), static_cast<GLsizei>(height), GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        }
        return true;
    }
    TextureId createTextureFloat(u32 width, u32 height, const f32* rgba) override {
        if (!m_rc || width == 0 || height == 0 || !rgba) return kNoTexture;
        wglMakeCurrent(m_hdc, m_rc);
        GLuint id = 0; glGenTextures(1, &id); glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, glapi::kClampToEdge);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, glapi::kClampToEdge);
        glTexImage2D(GL_TEXTURE_2D, 0, 0x8814, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, GL_RGBA, GL_FLOAT, rgba);
        m_fx.textures.push_back({ id, width, height });
        return static_cast<TextureId>(m_fx.textures.size());
    }
    bool updateTextureFloat(TextureId tex, u32 width, u32 height, const f32* rgba) override {
        if (!m_rc || tex == kNoTexture || tex > m_fx.textures.size() || !rgba || width == 0 || height == 0) return false;
        wglMakeCurrent(m_hdc, m_rc);
        auto& t = m_fx.textures[tex - 1];
        if (!t.id) return false;
        glBindTexture(GL_TEXTURE_2D, t.id);
        if (t.w != width || t.h != height) {
            glTexImage2D(GL_TEXTURE_2D, 0, 0x8814, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, GL_RGBA, GL_FLOAT, rgba);
            t.w = width; t.h = height;
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, static_cast<GLsizei>(width), static_cast<GLsizei>(height), GL_RGBA, GL_FLOAT, rgba);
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
        if (tex == kNoTexture || tex > m_fx.textures.size()) return {};
        return { static_cast<f32>(m_fx.textures[tex - 1].w), static_cast<f32>(m_fx.textures[tex - 1].h) };
    }
    void destroyTexture(TextureId tex) override {
        if (tex == kNoTexture || tex > m_fx.textures.size()) return;
        if (m_fx.textures[tex - 1].id) { glDeleteTextures(1, &m_fx.textures[tex - 1].id); m_fx.textures[tex - 1] = {}; }
    }
    ShaderId createShader(Str hlslPixelSrc, Str) override {
        return createShaderGlsl(hlslPixelSrc);
    }
    ShaderId createShaderGlsl(Str glslFragSrc) override {
        if (!m_rc || glslFragSrc.empty()) return kNoShader;
        wglMakeCurrent(m_hdc, m_rc);
        std::string full = rcore::buildFxProgram(glslFragSrc, rcore::FxTarget::Glsl330);
        GLuint p = glapi::compileGLProgram(m_gl, glapi::kFxVS, full.c_str());
        if (!p) return kNoShader;
        m_fx.fxProgs.push_back(p);
        return static_cast<ShaderId>(m_fx.fxProgs.size());
    }
    ShaderId createShaderBuiltin(u32 builtinId) override {
        return builtinId < 7u ? createShaderGlsl(glapi::kFxBodiesGL[builtinId]) : kNoShader;
    }
    void destroyShader(ShaderId shader) override {
        if (shader == kNoShader || shader > m_fx.fxProgs.size()) return;
        if (m_fx.fxProgs[shader - 1]) { m_gl.deleteProgram(m_fx.fxProgs[shader - 1]); m_fx.fxProgs[shader - 1] = 0; }
    }

private:
    void uploadGeometry(const DrawList& list) {
        m_qVerts.clear(); m_qVerts.reserve(static_cast<size_t>(list.quadCount) * 6u);
        m_gVerts.clear(); m_gVerts.reserve(static_cast<size_t>(list.glyphCount) * 6u);
        m_tVerts.clear(); m_tVerts.reserve(list.triCount);
        rcore::LayerOpTable ops;
        rcore::resolveLayerOpacities(list, ops);
        for (u32 i = 0; i < list.quadCount; ++i) {
            const QuadInst& q = list.quads[i];
            f32 pad = rcore::quadBoundsPad(q);
            f32 ox = q.kind == QuadShadow ? q.shdOx : 0.0f, oy = q.kind == QuadShadow ? q.shdOy : 0.0f;
            f32 hx = q.w * 0.5f + pad, hy = q.h * 0.5f + pad;
            f32 cx = q.x + q.w * 0.5f + ox, cy = q.y + q.h * 0.5f + oy;
            f32 ca = std::cos(q.rotRad), sa = std::sin(q.rotRad);
            f32 r0, g0, b0, a0, r1, g1, b1, a1, br, bg, bb, ba;
            rcore::unpackRgba(q.kind == QuadShadow || q.kind == QuadInsetShadow ? q.shadowColor : q.bg0, r0, g0, b0, a0);
            rcore::unpackRgba(q.bg1, r1, g1, b1, a1);
            rcore::unpackRgba(q.borderColor, br, bg, bb, ba);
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
            m_gl.bindBuffer(glapi::kArrayBuffer, m_qVbo);
            m_gl.bufferData(glapi::kArrayBuffer, static_cast<glapi::GLsizeiptr>(m_qVerts.size() * sizeof(GLQuadVert)), m_qVerts.data(), glapi::kDynamicDraw);
        }
        for (u32 i = 0; i < list.glyphCount; ++i) {
            const GlyphInst& g = list.glyphs[i];
            f32 r, gg, b, a; rcore::unpackRgba(g.color, r, gg, b, a);
            a *= ops.glyphOp[i];
            f32 uvs[6][2] = { {0,0},{1,0},{1,1},{0,0},{1,1},{0,1} };
            for (int k = 0; k < 6; ++k) {
                m_gVerts.push_back({ g.x + uvs[k][0] * g.w, g.y + uvs[k][1] * g.h, lerpf(g.u0, g.u1, uvs[k][0]), lerpf(g.v0, g.v1, uvs[k][1]),
                    r, gg, b, a, g.clipX, g.clipY, g.clipW, g.clipH, g.clipRadTL, g.clipRadTR, g.clipRadBR, g.clipRadBL });
            }
        }
        if (!m_gVerts.empty()) {
            m_gl.bindBuffer(glapi::kArrayBuffer, m_gVbo);
            m_gl.bufferData(glapi::kArrayBuffer, static_cast<glapi::GLsizeiptr>(m_gVerts.size() * sizeof(GLGlyphVert)), m_gVerts.data(), glapi::kDynamicDraw);
        }
        for (u32 i = 0; i < list.triCount; ++i) {
            const TriVert& tv = list.tris[i];
            f32 r, g, b, a; rcore::unpackRgba(tv.color, r, g, b, a);
            a *= ops.triOp[i];
            m_tVerts.push_back({ tv.x, tv.y, r, g, b, a, tv.clipX, tv.clipY, tv.clipW, tv.clipH, tv.clipRadTL, tv.clipRadTR, tv.clipRadBR, tv.clipRadBL });
        }
        if (!m_tVerts.empty()) {
            m_gl.bindBuffer(glapi::kArrayBuffer, m_tVbo);
            m_gl.bufferData(glapi::kArrayBuffer, static_cast<glapi::GLsizeiptr>(m_tVerts.size() * sizeof(GLTriVert)), m_tVerts.data(), glapi::kDynamicDraw);
        }
    }

    void uploadAtlas(const DrawList& list) {
        if (!list.atlasData || list.atlasW == 0 || list.atlasH == 0) return;
        if (!m_atlas || m_atlasW != list.atlasW || m_atlasH != list.atlasH) {
            if (!m_atlas) glGenTextures(1, &m_atlas);
            m_atlasW = list.atlasW; m_atlasH = list.atlasH;
            glBindTexture(GL_TEXTURE_2D, m_atlas); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, glapi::kClampToEdge);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, glapi::kClampToEdge);
            glTexImage2D(GL_TEXTURE_2D, 0, glapi::kR8, static_cast<GLsizei>(m_atlasW), static_cast<GLsizei>(m_atlasH), 0, glapi::kRed, GL_UNSIGNED_BYTE, list.atlasData);
            return;
        }
        if (list.atlasDirty || list.atlasReset) {
            glBindTexture(GL_TEXTURE_2D, m_atlas); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            u32 y0 = (!list.atlasReset && list.atlasDirtyY1 > list.atlasDirtyY0 && list.atlasDirtyY1 <= m_atlasH) ? list.atlasDirtyY0 : 0u;
            u32 y1 = (!list.atlasReset && list.atlasDirtyY1 > list.atlasDirtyY0 && list.atlasDirtyY1 <= m_atlasH) ? list.atlasDirtyY1 : m_atlasH;
            const u8* src = list.atlasData + static_cast<size_t>(y0) * m_atlasW;
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, static_cast<GLint>(y0), static_cast<GLsizei>(m_atlasW), static_cast<GLsizei>(y1 - y0), glapi::kRed, GL_UNSIGNED_BYTE, src);
        }
    }

    HWND m_hwnd = nullptr;
    HDC m_hdc = nullptr;
    HGLRC m_rc = nullptr;
    bool m_external = false;
    glapi::GLProcs m_gl{};
    glapi::GLFxState m_fx{};
    GLuint m_quadProg = 0, m_glyphProg = 0, m_triProg = 0;
    GLuint m_qVao = 0, m_qVbo = 0, m_gVao = 0, m_gVbo = 0, m_tVao = 0, m_tVbo = 0;
    GLuint m_atlas = 0;
    u32 m_atlasW = 0, m_atlasH = 0;
    std::vector<GLQuadVert> m_qVerts;
    std::vector<GLGlyphVert> m_gVerts;
    std::vector<GLTriVert> m_tVerts;
public:
    void setExternalMode() { m_external = true; }
};

}

Renderer* createGLRenderer() { return new GLRenderer(); }
Renderer* createGLExternalRenderer(void*) {
    auto* r = new GLRenderer();
    r->setExternalMode();
    return r;
}

}

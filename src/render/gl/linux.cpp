#if defined(__linux__) && !defined(__ANDROID__)

#include "render/core/plan.h"
#include "render/core/shaderx.h"
#include "render/gl/fxshaders.h"
#include "render/gl/linuxabi.h"
#include "render/gl/shaders.h"
#include "render/png.h"
#include "render/registry.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace laque {

namespace {

using namespace lgl;

struct LGLQuadVert {
    f32 x, y, r, g, b, a;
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

struct LGLGlyphVert {
    f32 x, y, u, v, r, g, b, a;
    f32 cx, cy, cw, ch;
    f32 crTL, crTR, crBR, crBL;
};

struct LGLTriVert {
    f32 x, y, r, g, b, a;
    f32 cx, cy, cw, ch;
    f32 crTL, crTR, crBR, crBL;
};

struct LGLTexSlot { GLuint id = 0; u32 w = 0; u32 h = 0; };

class LinuxGLRenderer final : public Renderer {
public:
    bool init(void* nativeWindow, u32 width, u32 height, bool) override {
        m_win = reinterpret_cast<XID>(nativeWindow);
        m_w = width > 1 ? width : 1;
        m_h = height > 1 ? height : 1;
        if (!m_win || !m_gl.loadBase()) return false;
        m_dpy = m_gl.openDisplay(nullptr);
        if (!m_dpy) return false;
        int attrs[] = { 4, 8, 9, 8, 10, 8, 11, 8, 5, 0 };
        XVisualInfoRaw* vi = m_gl.chooseVisual(m_dpy, m_gl.defaultScreen(m_dpy), attrs);
        if (!vi) return false;
        m_ctx = m_gl.createContext(m_dpy, vi, nullptr, 1);
        if (m_gl.xFree) m_gl.xFree(vi);
        if (!m_ctx || !m_gl.makeCurrent(m_dpy, m_win, m_ctx) || !m_gl.loadGL()) return false;

        m_quadProg = m_gl.compileProg(glapi::kQuadVS, glapi::kQuadFS);
        m_glyphProg = m_gl.compileProg(glapi::kGlyphVS, glapi::kGlyphFS);
        m_triProg = m_gl.compileProg(glapi::kTriVS, glapi::kTriFS);
        if (!m_quadProg || !m_glyphProg || !m_triProg) return false;

        m_gl.genVertexArrays(1, &m_qVao);
        m_gl.genBuffers(1, &m_qVbo);
        m_gl.bindVertexArray(m_qVao);
        m_gl.bindBuffer(kArrayBuffer, m_qVbo);
        auto qa = [&](GLuint loc, GLint cnt, size_t off) {
            m_gl.enableVertexAttribArray(loc);
            m_gl.vertexAttribPointer(loc, cnt, kFloat, 0, sizeof(LGLQuadVert), reinterpret_cast<const void*>(off));
        };
        qa(0, 2, offsetof(LGLQuadVert, x)); qa(1, 4, offsetof(LGLQuadVert, r));
        qa(2, 4, offsetof(LGLQuadVert, rx)); qa(3, 4, offsetof(LGLQuadVert, radTL));
        qa(4, 4, offsetof(LGLQuadVert, bdrT)); qa(5, 4, offsetof(LGLQuadVert, c2r));
        qa(6, 4, offsetof(LGLQuadVert, cx)); qa(7, 4, offsetof(LGLQuadVert, crTL));
        qa(8, 4, offsetof(LGLQuadVert, u0)); qa(9, 4, offsetof(LGLQuadVert, kind));
        qa(10, 4, offsetof(LGLQuadVert, shdOx)); qa(11, 4, offsetof(LGLQuadVert, rotRad));
        qa(12, 4, offsetof(LGLQuadVert, br));

        m_gl.genVertexArrays(1, &m_gVao);
        m_gl.genBuffers(1, &m_gVbo);
        m_gl.bindVertexArray(m_gVao);
        m_gl.bindBuffer(kArrayBuffer, m_gVbo);
        auto ga = [&](GLuint loc, size_t off) {
            m_gl.enableVertexAttribArray(loc);
            m_gl.vertexAttribPointer(loc, 4, kFloat, 0, sizeof(LGLGlyphVert), reinterpret_cast<const void*>(off));
        };
        ga(0, offsetof(LGLGlyphVert, x)); ga(1, offsetof(LGLGlyphVert, r));
        ga(2, offsetof(LGLGlyphVert, cx)); ga(3, offsetof(LGLGlyphVert, crTL));

        m_gl.genVertexArrays(1, &m_tVao);
        m_gl.genBuffers(1, &m_tVbo);
        m_gl.bindVertexArray(m_tVao);
        m_gl.bindBuffer(kArrayBuffer, m_tVbo);
        auto ta = [&](GLuint loc, GLint cnt, size_t off) {
            m_gl.enableVertexAttribArray(loc);
            m_gl.vertexAttribPointer(loc, cnt, kFloat, 0, sizeof(LGLTriVert), reinterpret_cast<const void*>(off));
        };
        ta(0, 2, offsetof(LGLTriVert, x)); ta(1, 4, offsetof(LGLTriVert, r));
        ta(2, 4, offsetof(LGLTriVert, cx)); ta(3, 4, offsetof(LGLTriVert, crTL));

        m_gl.genVertexArrays(1, &m_fxVao);
        return true;
    }

    void shutdown() override {
        if (m_ctx && m_dpy) {
            m_gl.makeCurrent(m_dpy, m_win, m_ctx);
            for (auto& t : m_textures) if (t.id) m_gl.deleteTextures(1, &t.id);
            for (GLuint p : m_fxProgs) if (p) m_gl.deleteProgram(p);
            if (m_atlas) m_gl.deleteTextures(1, &m_atlas);
            if (m_qVbo) m_gl.deleteBuffers(1, &m_qVbo);
            if (m_gVbo) m_gl.deleteBuffers(1, &m_gVbo);
            if (m_tVbo) m_gl.deleteBuffers(1, &m_tVbo);
            if (m_qVao) m_gl.deleteVertexArrays(1, &m_qVao);
            if (m_gVao) m_gl.deleteVertexArrays(1, &m_gVao);
            if (m_tVao) m_gl.deleteVertexArrays(1, &m_tVao);
            if (m_fxVao) m_gl.deleteVertexArrays(1, &m_fxVao);
            if (m_quadProg) m_gl.deleteProgram(m_quadProg);
            if (m_glyphProg) m_gl.deleteProgram(m_glyphProg);
            if (m_triProg) m_gl.deleteProgram(m_triProg);
            m_gl.destroyContext(m_dpy, m_ctx);
        }
        if (m_dpy && m_gl.closeDisplay) m_gl.closeDisplay(m_dpy);
        m_ctx = nullptr;
        m_dpy = nullptr;
        m_gl.closeLibs();
    }

    void resize(u32 width, u32 height) override {
        m_w = width > 1 ? width : 1;
        m_h = height > 1 ? height : 1;
    }

    void render(const DrawList& list) override {
        if (!m_ctx || !m_dpy) return;
        m_gl.makeCurrent(m_dpy, m_win, m_ctx);
        uploadAtlas(list);
        uploadGeometry(list);
        m_gl.viewport(0, 0, static_cast<GLsizei>(m_w), static_cast<GLsizei>(m_h));
        m_gl.enable(kFramebufferSrgb);
        m_gl.clearColor(rcore::srgbToLin(list.clearColor.r), rcore::srgbToLin(list.clearColor.g), rcore::srgbToLin(list.clearColor.b), 1.0f);
        m_gl.clear(kColorBufferBit);
        m_gl.enable(kBlend);
        m_gl.blendEquation(kFuncAdd);
        m_gl.blendFunc(kOne, kOneMinusSrcAlpha);

        for (u32 i = 0; i < list.cmdCount; ++i) {
            const DrawCmd& cmd = list.cmds[i];
            if (cmd.kind == CmdKind::Quads && cmd.count > 0) {
                m_gl.useProgram(m_quadProg);
                m_gl.uniform2f(m_gl.getUniformLocation(m_quadProg, "uView"), list.width, list.height);
                m_gl.uniform1f(m_gl.getUniformLocation(m_quadProg, "uDpi"), list.dpiScale);
                m_gl.uniform1i(m_gl.getUniformLocation(m_quadProg, "uTex"), 0);
                m_gl.activeTexture(kTexture0);
                m_gl.bindVertexArray(m_qVao);
                u32 cur = cmd.offset, end = cmd.offset + cmd.count;
                while (cur < end) {
                    u32 tex = list.quads[cur].kind == QuadImage ? list.quads[cur].texId : 0u;
                    u32 runEnd = cur + 1;
                    while (runEnd < end && (list.quads[runEnd].kind == QuadImage ? list.quads[runEnd].texId : 0u) == tex) ++runEnd;
                    GLuint glTex = (tex != kNoTexture && tex <= m_textures.size()) ? m_textures[tex - 1].id : 0u;
                    m_gl.bindTexture(kTexture2D, glTex);
                    m_gl.drawArrays(kTriangles, static_cast<GLint>(cur * 6u), static_cast<GLsizei>((runEnd - cur) * 6u));
                    cur = runEnd;
                }
            } else if (cmd.kind == CmdKind::Glyphs && cmd.count > 0 && m_atlas) {
                m_gl.useProgram(m_glyphProg);
                m_gl.uniform2f(m_gl.getUniformLocation(m_glyphProg, "uView"), list.width, list.height);
                m_gl.uniform1f(m_gl.getUniformLocation(m_glyphProg, "uDpi"), list.dpiScale);
                m_gl.uniform1i(m_gl.getUniformLocation(m_glyphProg, "uAtlas"), 0);
                m_gl.activeTexture(kTexture0);
                m_gl.bindTexture(kTexture2D, m_atlas);
                m_gl.bindVertexArray(m_gVao);
                m_gl.drawArrays(kTriangles, static_cast<GLint>(cmd.offset * 6u), static_cast<GLsizei>(cmd.count * 6u));
            } else if (cmd.kind == CmdKind::Tris && cmd.count > 0) {
                m_gl.useProgram(m_triProg);
                m_gl.uniform2f(m_gl.getUniformLocation(m_triProg, "uView"), list.width, list.height);
                m_gl.uniform1f(m_gl.getUniformLocation(m_triProg, "uDpi"), list.dpiScale);
                m_gl.bindVertexArray(m_tVao);
                m_gl.drawArrays(kTriangles, static_cast<GLint>(cmd.offset), static_cast<GLsizei>(cmd.count));
            } else if (cmd.kind == CmdKind::Shader && cmd.offset < list.shaderCallCount) {
                const ShaderCall& sc = list.shaderCalls[cmd.offset];
                if (sc.shader != kNoShader && sc.shader <= m_fxProgs.size() && m_fxProgs[sc.shader - 1]) {
                    GLuint p = m_fxProgs[sc.shader - 1];
                    m_gl.useProgram(p);
                    m_gl.uniform2f(m_gl.getUniformLocation(p, "uView"), list.width, list.height);
                    m_gl.uniform1f(m_gl.getUniformLocation(p, "uDpi"), list.dpiScale);
                    m_gl.uniform1f(m_gl.getUniformLocation(p, "uTime"), list.time);
                    m_gl.uniform2f(m_gl.getUniformLocation(p, "uMouse"), list.mouse.x, list.mouse.y);
                    m_gl.uniform4f(m_gl.getUniformLocation(p, "uRect"), sc.rect.x, sc.rect.y, sc.rect.w, sc.rect.h);
                    m_gl.uniform4f(m_gl.getUniformLocation(p, "uClip"), sc.clip.x, sc.clip.y, sc.clip.w, sc.clip.h);
                    m_gl.uniform4f(m_gl.getUniformLocation(p, "uClipRad"), sc.clipRad.x, sc.clipRad.y, sc.clipRad.z, sc.clipRad.w);
                    m_gl.uniform4f(m_gl.getUniformLocation(p, "uRad"), sc.radius.x, sc.radius.y, sc.radius.z, sc.radius.w);
                    m_gl.uniform4f(m_gl.getUniformLocation(p, "uMeta"), sc.opacity, sc.emissive, 0.0f, 0.0f);
                    m_gl.uniform4f(m_gl.getUniformLocation(p, "sP0"), sc.params.p0.x, sc.params.p0.y, sc.params.p0.z, sc.params.p0.w);
                    m_gl.uniform4f(m_gl.getUniformLocation(p, "sP1"), sc.params.p1.x, sc.params.p1.y, sc.params.p1.z, sc.params.p1.w);
                    m_gl.uniform4f(m_gl.getUniformLocation(p, "sP2"), sc.params.p2.x, sc.params.p2.y, sc.params.p2.z, sc.params.p2.w);
                    m_gl.uniform4f(m_gl.getUniformLocation(p, "sP3"), sc.params.p3.x, sc.params.p3.y, sc.params.p3.z, sc.params.p3.w);
                    GLuint itex = (sc.texId != kNoTexture && sc.texId <= m_textures.size()) ? m_textures[sc.texId - 1].id : 0u;
                    m_gl.activeTexture(kTexture0 + 2); m_gl.bindTexture(kTexture2D, itex);
                    m_gl.uniform1i(m_gl.getUniformLocation(p, "gImage"), 2);
                    m_gl.bindVertexArray(m_fxVao);
                    m_gl.drawArrays(kTriangles, 0, 6);
                    m_gl.activeTexture(kTexture0);
                }
            }
        }
    }

    void present(bool vsync) override {
        if (!m_dpy || !m_win) return;
        if (m_gl.swapIntervalExt) m_gl.swapIntervalExt(m_dpy, m_win, vsync ? 1 : 0);
        m_gl.swapBuffers(m_dpy, m_win);
    }

    bool saveSnapshot(Str path) override {
        if (!m_ctx || !m_dpy || !m_gl.readPixels || m_w == 0 || m_h == 0) return false;
        m_gl.makeCurrent(m_dpy, m_win, m_ctx);
        std::vector<u8> rgba(static_cast<size_t>(m_w) * m_h * 4u);
        if (m_gl.pixelStorei) m_gl.pixelStorei(kUnpackAlignment, 1);
        m_gl.readPixels(0, 0, static_cast<GLsizei>(m_w), static_cast<GLsizei>(m_h), kRgba, kUnsignedByte, rgba.data());
        return writePngRgba(path, m_w, m_h, rgba.data(), m_w * 4u, true);
    }

    TextureId createTextureRgba(u32 width, u32 height, const u8* rgba) override {
        if (!m_ctx || !rgba || width == 0 || height == 0) return kNoTexture;
        m_gl.makeCurrent(m_dpy, m_win, m_ctx);
        GLuint id = 0;
        m_gl.genTextures(1, &id);
        m_gl.bindTexture(kTexture2D, id);
        m_gl.texParameteri(kTexture2D, kTextureMinFilter, kLinear);
        m_gl.texParameteri(kTexture2D, kTextureMagFilter, kLinear);
        m_gl.texParameteri(kTexture2D, kTextureWrapS, kClampToEdge);
        m_gl.texParameteri(kTexture2D, kTextureWrapT, kClampToEdge);
        m_gl.texImage2D(kTexture2D, 0, kRgba8, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, kRgba, kUnsignedByte, rgba);
        m_textures.push_back({ id, width, height });
        return static_cast<TextureId>(m_textures.size());
    }

    bool updateTextureRgba(TextureId tex, u32 width, u32 height, const u8* rgba) override {
        if (!m_ctx || tex == kNoTexture || tex > m_textures.size() || !rgba || width == 0 || height == 0) return false;
        m_gl.makeCurrent(m_dpy, m_win, m_ctx);
        auto& t = m_textures[tex - 1];
        if (!t.id) return false;
        m_gl.bindTexture(kTexture2D, t.id);
        if (t.w != width || t.h != height) {
            m_gl.texImage2D(kTexture2D, 0, kRgba8, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, kRgba, kUnsignedByte, rgba);
            t.w = width; t.h = height;
        } else {
            m_gl.texSubImage2D(kTexture2D, 0, 0, 0, static_cast<GLsizei>(width), static_cast<GLsizei>(height), kRgba, kUnsignedByte, rgba);
        }
        return true;
    }

    TextureId createTextureFloat(u32 width, u32 height, const f32* rgba) override {
        if (!m_ctx || !rgba || width == 0 || height == 0) return kNoTexture;
        m_gl.makeCurrent(m_dpy, m_win, m_ctx);
        GLuint id = 0;
        m_gl.genTextures(1, &id);
        m_gl.bindTexture(kTexture2D, id);
        m_gl.texParameteri(kTexture2D, kTextureMinFilter, 0x2600);
        m_gl.texParameteri(kTexture2D, kTextureMagFilter, 0x2600);
        m_gl.texParameteri(kTexture2D, kTextureWrapS, kClampToEdge);
        m_gl.texParameteri(kTexture2D, kTextureWrapT, kClampToEdge);
        m_gl.texImage2D(kTexture2D, 0, 0x8814, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, kRgba, kFloat, rgba);
        m_textures.push_back({ id, width, height });
        return static_cast<TextureId>(m_textures.size());
    }

    bool updateTextureFloat(TextureId tex, u32 width, u32 height, const f32* rgba) override {
        if (!m_ctx || tex == kNoTexture || tex > m_textures.size() || !rgba || width == 0 || height == 0) return false;
        m_gl.makeCurrent(m_dpy, m_win, m_ctx);
        auto& t = m_textures[tex - 1];
        if (!t.id) return false;
        m_gl.bindTexture(kTexture2D, t.id);
        if (t.w != width || t.h != height) {
            m_gl.texImage2D(kTexture2D, 0, 0x8814, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, kRgba, kFloat, rgba);
            t.w = width; t.h = height;
        } else {
            m_gl.texSubImage2D(kTexture2D, 0, 0, 0, static_cast<GLsizei>(width), static_cast<GLsizei>(height), kRgba, kFloat, rgba);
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
        if (m_textures[tex - 1].id) { m_gl.deleteTextures(1, &m_textures[tex - 1].id); m_textures[tex - 1] = {}; }
    }

    ShaderId createShader(Str hlslPixelSrc, Str) override {
        return createShaderGlsl(hlslPixelSrc);
    }
    ShaderId createShaderGlsl(Str glslFragSrc) override {
        if (!m_ctx || glslFragSrc.empty()) return kNoShader;
        m_gl.makeCurrent(m_dpy, m_win, m_ctx);
        std::string full = rcore::buildFxProgram(glslFragSrc, rcore::FxTarget::Glsl330);
        GLuint p = m_gl.compileProg(glapi::kFxVS, full.c_str());
        if (!p) return kNoShader;
        m_fxProgs.push_back(p);
        return static_cast<ShaderId>(m_fxProgs.size());
    }

    ShaderId createShaderBuiltin(u32 builtinId) override {
        return builtinId < 7u ? createShaderGlsl(glapi::kFxBodiesGL[builtinId]) : kNoShader;
    }

    void destroyShader(ShaderId shader) override {
        if (shader == kNoShader || shader > m_fxProgs.size()) return;
        if (m_fxProgs[shader - 1]) { m_gl.deleteProgram(m_fxProgs[shader - 1]); m_fxProgs[shader - 1] = 0; }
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
            m_gl.bindBuffer(kArrayBuffer, m_qVbo);
            m_gl.bufferData(kArrayBuffer, static_cast<GLsizeiptr>(m_qVerts.size() * sizeof(LGLQuadVert)), m_qVerts.data(), kDynamicDraw);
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
            m_gl.bindBuffer(kArrayBuffer, m_gVbo);
            m_gl.bufferData(kArrayBuffer, static_cast<GLsizeiptr>(m_gVerts.size() * sizeof(LGLGlyphVert)), m_gVerts.data(), kDynamicDraw);
        }
        for (u32 i = 0; i < list.triCount; ++i) {
            const TriVert& tv = list.tris[i];
            f32 r, g, b, a; rcore::unpackRgba(tv.color, r, g, b, a);
            a *= ops.triOp[i];
            m_tVerts.push_back({ tv.x, tv.y, r, g, b, a, tv.clipX, tv.clipY, tv.clipW, tv.clipH, tv.clipRadTL, tv.clipRadTR, tv.clipRadBR, tv.clipRadBL });
        }
        if (!m_tVerts.empty()) {
            m_gl.bindBuffer(kArrayBuffer, m_tVbo);
            m_gl.bufferData(kArrayBuffer, static_cast<GLsizeiptr>(m_tVerts.size() * sizeof(LGLTriVert)), m_tVerts.data(), kDynamicDraw);
        }
    }

    void uploadAtlas(const DrawList& list) {
        if (!list.atlasData || list.atlasW == 0 || list.atlasH == 0) return;
        if (!m_atlas || m_atlasW != list.atlasW || m_atlasH != list.atlasH) {
            if (!m_atlas) m_gl.genTextures(1, &m_atlas);
            m_atlasW = list.atlasW; m_atlasH = list.atlasH;
            m_gl.bindTexture(kTexture2D, m_atlas); m_gl.pixelStorei(kUnpackAlignment, 1);
            m_gl.texParameteri(kTexture2D, kTextureMinFilter, kLinear);
            m_gl.texParameteri(kTexture2D, kTextureMagFilter, kLinear);
            m_gl.texParameteri(kTexture2D, kTextureWrapS, kClampToEdge);
            m_gl.texParameteri(kTexture2D, kTextureWrapT, kClampToEdge);
            m_gl.texImage2D(kTexture2D, 0, kR8, static_cast<GLsizei>(m_atlasW), static_cast<GLsizei>(m_atlasH), 0, kRed, kUnsignedByte, list.atlasData);
            return;
        }
        if (list.atlasDirty) {
            m_gl.bindTexture(kTexture2D, m_atlas); m_gl.pixelStorei(kUnpackAlignment, 1);
            m_gl.texSubImage2D(kTexture2D, 0, 0, 0, static_cast<GLsizei>(m_atlasW), static_cast<GLsizei>(m_atlasH), kRed, kUnsignedByte, list.atlasData);
        }
    }

    LinuxGLApi m_gl{};
    void* m_dpy = nullptr;
    XID m_win = 0;
    GLXContext m_ctx = nullptr;
    u32 m_w = 1280, m_h = 800;
    GLuint m_quadProg = 0, m_glyphProg = 0, m_triProg = 0;
    GLuint m_qVao = 0, m_qVbo = 0, m_gVao = 0, m_gVbo = 0, m_tVao = 0, m_tVbo = 0, m_fxVao = 0;
    GLuint m_atlas = 0;
    u32 m_atlasW = 0, m_atlasH = 0;
    std::vector<GLuint> m_fxProgs;
    std::vector<LGLTexSlot> m_textures;
    std::vector<LGLQuadVert> m_qVerts;
    std::vector<LGLGlyphVert> m_gVerts;
    std::vector<LGLTriVert> m_tVerts;
};

}

Renderer* createLinuxGLRenderer() { return new LinuxGLRenderer(); }

}

#endif

#if defined(__EMSCRIPTEN__)

#include "render/core/plan.h"
#include "render/gles/shaders.h"
#include "render/registry.h"
#include <GLES3/gl3.h>
#include <emscripten/html5.h>
#include <cmath>
#include <cstddef>
#include <vector>

namespace laque {

namespace {

struct WebQuadInst {
    f32 x, y, w, h;
    f32 r0, g0, b0, a0;
    f32 r1, g1, b1, a1;
    f32 radTL, radTR, radBR, radBL;
    f32 bdrT, bdrR, bdrB, bdrL;
    f32 br, bg, bb, ba;
    f32 clipX, clipY, clipW, clipH;
    f32 clipRadTL, clipRadTR, clipRadBR, clipRadBL;
    f32 u0, v0, u1, v1;
    f32 kind, op, gradMode, cornerSmooth;
    f32 shdOx, shdOy, shdBlur, shdSpread;
    f32 rotRad, scaleX, scaleY, gradAng;
};

struct WebGlyphInst {
    f32 x, y, w, h;
    f32 u0, v0, u1, v1;
    f32 r, g, b, a;
    f32 clipX, clipY, clipW, clipH;
    f32 clipRadTL, clipRadTR, clipRadBR, clipRadBL;
};

struct WebTriVert {
    f32 x, y, r, g, b, a;
    f32 clipX, clipY, clipW, clipH;
    f32 clipRadTL, clipRadTR, clipRadBR, clipRadBL;
};

struct WebTex { GLuint id = 0; u32 w = 0; u32 h = 0; };

GLuint compileWebProg(const char* vsSrc, const char* fsSrc) {
    auto comp = [](GLenum type, const char* src) -> GLuint {
        GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) { glDeleteShader(s); return 0; }
        return s;
    };
    GLuint vs = comp(GL_VERTEX_SHADER, vsSrc), fs = comp(GL_FRAGMENT_SHADER, fsSrc);
    if (!vs || !fs) { if (vs) glDeleteShader(vs); if (fs) glDeleteShader(fs); return 0; }
    GLuint p = glCreateProgram();
    glAttachShader(p, vs); glAttachShader(p, fs);
    glLinkProgram(p);
    GLint ok = 0; glGetProgramiv(p, GL_LINK_STATUS, &ok);
    glDeleteShader(vs); glDeleteShader(fs);
    if (!ok) { glDeleteProgram(p); return 0; }
    return p;
}

class WebGL2Renderer final : public Renderer {
public:
    bool init(void* nativeWindow, u32 width, u32 height, bool) override {
        const char* selector = nativeWindow ? static_cast<const char*>(nativeWindow) : "#canvas";
        EmscriptenWebGLContextAttributes attrs;
        emscripten_webgl_init_context_attributes(&attrs);
        attrs.majorVersion = 2;
        attrs.minorVersion = 0;
        attrs.alpha = EM_TRUE;
        attrs.antialias = EM_FALSE;
        attrs.depth = EM_FALSE;
        attrs.stencil = EM_FALSE;
        m_ctx = emscripten_webgl_create_context(selector, &attrs);
        if (m_ctx <= 0) return false;
        emscripten_webgl_make_context_current(m_ctx);
        m_w = width > 1 ? width : 1; m_h = height > 1 ? height : 1;

        m_qProg = compileWebProg(gles::kQuadVS, gles::kQuadFS);
        m_gProg = compileWebProg(gles::kGlyphVS, gles::kGlyphFS);
        m_tProg = compileWebProg(gles::kTriVS, gles::kTriFS);
        if (!m_qProg || !m_gProg || !m_tProg) return false;

        glGenVertexArrays(1, &m_qVao); glGenBuffers(1, &m_qVbo);
        glBindVertexArray(m_qVao); glBindBuffer(GL_ARRAY_BUFFER, m_qVbo);
        auto qa = [](GLuint loc, GLint cnt, size_t off) {
            glEnableVertexAttribArray(loc);
            glVertexAttribPointer(loc, cnt, GL_FLOAT, GL_FALSE, sizeof(WebQuadInst), reinterpret_cast<const void*>(off));
            glVertexAttribDivisor(loc, 1);
        };
        qa(0, 4, offsetof(WebQuadInst, x)); qa(1, 4, offsetof(WebQuadInst, r0)); qa(2, 4, offsetof(WebQuadInst, r1));
        qa(3, 4, offsetof(WebQuadInst, radTL)); qa(4, 4, offsetof(WebQuadInst, bdrT)); qa(5, 4, offsetof(WebQuadInst, br));
        qa(6, 4, offsetof(WebQuadInst, clipX)); qa(7, 4, offsetof(WebQuadInst, clipRadTL));
        qa(8, 4, offsetof(WebQuadInst, u0)); qa(9, 4, offsetof(WebQuadInst, kind));
        qa(10, 4, offsetof(WebQuadInst, shdOx)); qa(11, 4, offsetof(WebQuadInst, rotRad));

        glGenVertexArrays(1, &m_gVao); glGenBuffers(1, &m_gVbo);
        glBindVertexArray(m_gVao); glBindBuffer(GL_ARRAY_BUFFER, m_gVbo);
        auto ga = [](GLuint loc, GLint cnt, size_t off) {
            glEnableVertexAttribArray(loc);
            glVertexAttribPointer(loc, cnt, GL_FLOAT, GL_FALSE, sizeof(WebGlyphInst), reinterpret_cast<const void*>(off));
            glVertexAttribDivisor(loc, 1);
        };
        ga(0, 4, offsetof(WebGlyphInst, x)); ga(1, 4, offsetof(WebGlyphInst, u0));
        ga(2, 4, offsetof(WebGlyphInst, r)); ga(3, 4, offsetof(WebGlyphInst, clipX));
        ga(4, 4, offsetof(WebGlyphInst, clipRadTL));

        glGenVertexArrays(1, &m_tVao); glGenBuffers(1, &m_tVbo);
        glBindVertexArray(m_tVao); glBindBuffer(GL_ARRAY_BUFFER, m_tVbo);
        auto ta = [](GLuint loc, GLint cnt, size_t off) {
            glEnableVertexAttribArray(loc);
            glVertexAttribPointer(loc, cnt, GL_FLOAT, GL_FALSE, sizeof(WebTriVert), reinterpret_cast<const void*>(off));
        };
        ta(0, 2, offsetof(WebTriVert, x)); ta(1, 4, offsetof(WebTriVert, r));
        ta(2, 4, offsetof(WebTriVert, clipX)); ta(3, 4, offsetof(WebTriVert, clipRadTL));
        return true;
    }

    void shutdown() override {
        if (m_ctx > 0) {
            emscripten_webgl_make_context_current(m_ctx);
            for (auto& t : m_tex) if (t.id) glDeleteTextures(1, &t.id);
            m_tex.clear();
            if (m_atlas) { glDeleteTextures(1, &m_atlas); m_atlas = 0; }
            if (m_qVbo) glDeleteBuffers(1, &m_qVbo); if (m_qVao) glDeleteVertexArrays(1, &m_qVao);
            if (m_gVbo) glDeleteBuffers(1, &m_gVbo); if (m_gVao) glDeleteVertexArrays(1, &m_gVao);
            if (m_tVbo) glDeleteBuffers(1, &m_tVbo); if (m_tVao) glDeleteVertexArrays(1, &m_tVao);
            if (m_qProg) glDeleteProgram(m_qProg); if (m_gProg) glDeleteProgram(m_gProg); if (m_tProg) glDeleteProgram(m_tProg);
            emscripten_webgl_destroy_context(m_ctx);
            m_ctx = 0;
        }
    }

    void resize(u32 w, u32 h) override { m_w = w > 1 ? w : 1; m_h = h > 1 ? h : 1; }

    void render(const DrawList& list) override {
        if (m_ctx <= 0) return;
        emscripten_webgl_make_context_current(m_ctx);
        uploadAtlas(list);
        pack(list);
        glViewport(0, 0, static_cast<GLsizei>(m_w), static_cast<GLsizei>(m_h));
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        f32 logW = list.width > 1.0f ? list.width : static_cast<f32>(m_w);
        f32 logH = list.height > 1.0f ? list.height : static_cast<f32>(m_h);
        f32 dpi = list.dpiScale > 0.25f ? list.dpiScale : 1.0f;

        for (u32 i = 0; i < list.cmdCount; ++i) {
            const DrawCmd& cmd = list.cmds[i];
            if (cmd.kind == CmdKind::Quads && cmd.count > 0) {
                glUseProgram(m_qProg);
                glUniform2f(glGetUniformLocation(m_qProg, "uView"), logW, logH);
                glUniform1f(glGetUniformLocation(m_qProg, "uDpi"), dpi);
                glUniform1i(glGetUniformLocation(m_qProg, "uTex"), 0);
                glBindVertexArray(m_qVao);
                u32 cur = cmd.offset, end = cmd.offset + cmd.count;
                while (cur < end) {
                    u32 tex = list.quads[cur].kind == QuadImage ? list.quads[cur].texId : 0u;
                    u32 runEnd = cur + 1;
                    while (runEnd < end && (list.quads[runEnd].kind == QuadImage ? list.quads[runEnd].texId : 0u) == tex) ++runEnd;
                    glActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, (tex != kNoTexture && tex <= m_tex.size()) ? m_tex[tex - 1].id : 0);
                    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(runEnd - cur));
                    cur = runEnd;
                }
            } else if (cmd.kind == CmdKind::Glyphs && cmd.count > 0 && m_atlas) {
                glUseProgram(m_gProg);
                glUniform2f(glGetUniformLocation(m_gProg, "uView"), logW, logH);
                glUniform1f(glGetUniformLocation(m_gProg, "uDpi"), dpi);
                glUniform1i(glGetUniformLocation(m_gProg, "uAtlas"), 0);
                glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, m_atlas);
                glBindVertexArray(m_gVao);
                glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(cmd.count));
            } else if (cmd.kind == CmdKind::Tris && cmd.count > 0) {
                glUseProgram(m_tProg);
                glUniform2f(glGetUniformLocation(m_tProg, "uView"), logW, logH);
                glUniform1f(glGetUniformLocation(m_tProg, "uDpi"), dpi);
                glBindVertexArray(m_tVao);
                glDrawArrays(GL_TRIANGLES, static_cast<GLint>(cmd.offset), static_cast<GLsizei>(cmd.count));
            }
        }
    }

    void present(bool) override {}
    bool saveSnapshot(Str) override { return false; }

    TextureId createTextureRgba(u32 w, u32 h, const u8* rgba) override {
        if (!rgba || w == 0 || h == 0) return kNoTexture;
        GLuint id = 0; glGenTextures(1, &id); glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, static_cast<GLsizei>(w), static_cast<GLsizei>(h), 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        m_tex.push_back({ id, w, h });
        return static_cast<TextureId>(m_tex.size());
    }
    bool updateTextureRgba(TextureId tex, u32 w, u32 h, const u8* rgba) override {
        if (tex == kNoTexture || tex > m_tex.size() || !m_tex[tex - 1].id || !rgba) return false;
        glBindTexture(GL_TEXTURE_2D, m_tex[tex - 1].id);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, static_cast<GLsizei>(w), static_cast<GLsizei>(h), GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        return true;
    }
    Vec2 textureSize(TextureId tex) const override {
        if (tex == kNoTexture || tex > m_tex.size()) return {};
        return { static_cast<f32>(m_tex[tex - 1].w), static_cast<f32>(m_tex[tex - 1].h) };
    }
    void destroyTexture(TextureId tex) override {
        if (tex == kNoTexture || tex > m_tex.size() || !m_tex[tex - 1].id) return;
        glDeleteTextures(1, &m_tex[tex - 1].id); m_tex[tex - 1] = {};
    }

private:
    void pack(const DrawList& list) {
        rcore::LayerOpTable ops;
        rcore::resolveLayerOpacities(list, ops);
        m_qV.clear(); m_gV.clear(); m_tV.clear();
        for (u32 i = 0; i < list.quadCount; ++i) {
            const QuadInst& q = list.quads[i];
            f32 r0, g0, b0, a0, r1, g1, b1, a1, br, bg, bb, ba;
            rcore::unpackRgba(q.kind == QuadShadow || q.kind == QuadInsetShadow ? q.shadowColor : q.bg0, r0, g0, b0, a0);
            rcore::unpackRgba(q.bg1, r1, g1, b1, a1); rcore::unpackRgba(q.borderColor, br, bg, bb, ba);
            f32 ga = q.gradMode > 0.5f ? (std::atan2(q.gradY, q.gradX) + 1.0f) : 0.0f;
            m_qV.push_back({ q.x, q.y, q.w, q.h, r0, g0, b0, a0, r1, g1, b1, a1,
                q.radTL, q.radTR, q.radBR, q.radBL, q.bdrT, q.bdrR, q.bdrB, q.bdrL, br, bg, bb, ba,
                q.clipX, q.clipY, q.clipW, q.clipH, q.clipRadTL, q.clipRadTR, q.clipRadBR, q.clipRadBL,
                q.u0, q.v0, q.u1, q.v1, static_cast<f32>(q.kind), q.opacity * ops.quadOp[i], q.gradMode, q.cornerSmooth,
                q.shdOx, q.shdOy, q.shdBlur, q.shdSpread, q.rotRad, q.scaleX, q.scaleY, ga });
        }
        if (!m_qV.empty()) {
            glBindBuffer(GL_ARRAY_BUFFER, m_qVbo);
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m_qV.size() * sizeof(WebQuadInst)), m_qV.data(), GL_DYNAMIC_DRAW);
        }
        for (u32 i = 0; i < list.glyphCount; ++i) {
            const GlyphInst& g = list.glyphs[i];
            f32 r, gg, b, a; rcore::unpackRgba(g.color, r, gg, b, a); a *= ops.glyphOp[i];
            m_gV.push_back({ g.x, g.y, g.w, g.h, g.u0, g.v0, g.u1, g.v1, r, gg, b, a, g.clipX, g.clipY, g.clipW, g.clipH, g.clipRadTL, g.clipRadTR, g.clipRadBR, g.clipRadBL });
        }
        if (!m_gV.empty()) {
            glBindBuffer(GL_ARRAY_BUFFER, m_gVbo);
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m_gV.size() * sizeof(WebGlyphInst)), m_gV.data(), GL_DYNAMIC_DRAW);
        }
        for (u32 i = 0; i < list.triCount; ++i) {
            const TriVert& tv = list.tris[i];
            f32 r, g, b, a; rcore::unpackRgba(tv.color, r, g, b, a); a *= ops.triOp[i];
            m_tV.push_back({ tv.x, tv.y, r, g, b, a, tv.clipX, tv.clipY, tv.clipW, tv.clipH, tv.clipRadTL, tv.clipRadTR, tv.clipRadBR, tv.clipRadBL });
        }
        if (!m_tV.empty()) {
            glBindBuffer(GL_ARRAY_BUFFER, m_tVbo);
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m_tV.size() * sizeof(WebTriVert)), m_tV.data(), GL_DYNAMIC_DRAW);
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
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, static_cast<GLsizei>(m_atlasW), static_cast<GLsizei>(m_atlasH), 0, GL_RED, GL_UNSIGNED_BYTE, list.atlasData);
            return;
        }
        if (list.atlasDirty) {
            glBindTexture(GL_TEXTURE_2D, m_atlas); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, static_cast<GLsizei>(m_atlasW), static_cast<GLsizei>(m_atlasH), GL_RED, GL_UNSIGNED_BYTE, list.atlasData);
        }
    }

    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE m_ctx = 0;
    u32 m_w = 1280, m_h = 800, m_atlasW = 0, m_atlasH = 0;
    GLuint m_qProg = 0, m_gProg = 0, m_tProg = 0;
    GLuint m_qVao = 0, m_qVbo = 0, m_gVao = 0, m_gVbo = 0, m_tVao = 0, m_tVbo = 0, m_atlas = 0;
    std::vector<WebTex> m_tex;
    std::vector<WebQuadInst> m_qV;
    std::vector<WebGlyphInst> m_gV;
    std::vector<WebTriVert> m_tV;
};

}

Renderer* createWebGL2Renderer() { return new WebGL2Renderer(); }

}

#endif

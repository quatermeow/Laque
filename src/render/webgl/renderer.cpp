#if defined(__EMSCRIPTEN__)

#include "render/gles/shaders.h"
#include "render/registry.h"
#include "render/webgl/internal.h"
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

void bindQuadAttribs(size_t baseInst) {
    const size_t base = baseInst * sizeof(WebQuadInst);
    auto qa = [base](GLuint loc, GLint cnt, size_t off) {
        glEnableVertexAttribArray(loc);
        glVertexAttribPointer(loc, cnt, GL_FLOAT, GL_FALSE, sizeof(WebQuadInst), reinterpret_cast<const void*>(base + off));
        glVertexAttribDivisor(loc, 1);
    };
    qa(0, 4, offsetof(WebQuadInst, x));
    qa(1, 4, offsetof(WebQuadInst, r0));
    qa(2, 4, offsetof(WebQuadInst, radTL));
    qa(3, 4, offsetof(WebQuadInst, bdrT));
    qa(4, 4, offsetof(WebQuadInst, r1));
    qa(5, 4, offsetof(WebQuadInst, clipX));
    qa(6, 4, offsetof(WebQuadInst, clipRadTL));
    qa(7, 4, offsetof(WebQuadInst, u0));
    qa(8, 4, offsetof(WebQuadInst, kind));
    qa(9, 4, offsetof(WebQuadInst, shdOx));
    qa(10, 4, offsetof(WebQuadInst, rotRad));
    qa(11, 4, offsetof(WebQuadInst, br));
}

void bindGlyphAttribs(size_t baseInst) {
    const size_t base = baseInst * sizeof(WebGlyphInst);
    auto ga = [base](GLuint loc, GLint cnt, size_t off) {
        glEnableVertexAttribArray(loc);
        glVertexAttribPointer(loc, cnt, GL_FLOAT, GL_FALSE, sizeof(WebGlyphInst), reinterpret_cast<const void*>(base + off));
        glVertexAttribDivisor(loc, 1);
    };
    ga(0, 4, offsetof(WebGlyphInst, x));
    ga(1, 4, offsetof(WebGlyphInst, u0));
    ga(2, 4, offsetof(WebGlyphInst, r));
    ga(3, 4, offsetof(WebGlyphInst, clipX));
    ga(4, 4, offsetof(WebGlyphInst, clipRadTL));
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
        m_fx.w = width > 1 ? width : 1;
        m_fx.h = height > 1 ? height : 1;

        m_qProg = web::compileWebProg(glesapi::kQuadVS, glesapi::kQuadFS, &m_fx.lastError);
        m_gProg = web::compileWebProg(glesapi::kGlyphVS, glesapi::kGlyphFS, &m_fx.lastError);
        m_tProg = web::compileWebProg(glesapi::kTriVS, glesapi::kTriFS, &m_fx.lastError);
        if (!m_qProg || !m_gProg || !m_tProg) return false;

        glGenVertexArrays(1, &m_qVao);
        glGenBuffers(1, &m_qVbo);
        glBindVertexArray(m_qVao);
        glBindBuffer(GL_ARRAY_BUFFER, m_qVbo);
        bindQuadAttribs(0);

        glGenVertexArrays(1, &m_gVao);
        glGenBuffers(1, &m_gVbo);
        glBindVertexArray(m_gVao);
        glBindBuffer(GL_ARRAY_BUFFER, m_gVbo);
        bindGlyphAttribs(0);

        glGenVertexArrays(1, &m_tVao);
        glGenBuffers(1, &m_tVbo);
        glBindVertexArray(m_tVao);
        glBindBuffer(GL_ARRAY_BUFFER, m_tVbo);
        auto ta = [](GLuint loc, GLint cnt, size_t off) {
            glEnableVertexAttribArray(loc);
            glVertexAttribPointer(loc, cnt, GL_FLOAT, GL_FALSE, sizeof(WebTriVert), reinterpret_cast<const void*>(off));
        };
        ta(0, 2, offsetof(WebTriVert, x));
        ta(1, 4, offsetof(WebTriVert, r));
        ta(2, 4, offsetof(WebTriVert, clipX));
        ta(3, 4, offsetof(WebTriVert, clipRadTL));
        return web::initWebFx(m_fx);
    }

    void shutdown() override {
        if (m_ctx > 0) {
            emscripten_webgl_make_context_current(m_ctx);
            web::releaseWebFx(m_fx);
            if (m_atlas) { glDeleteTextures(1, &m_atlas); m_atlas = 0; }
            if (m_qVbo) { glDeleteBuffers(1, &m_qVbo); m_qVbo = 0; }
            if (m_qVao) { glDeleteVertexArrays(1, &m_qVao); m_qVao = 0; }
            if (m_gVbo) { glDeleteBuffers(1, &m_gVbo); m_gVbo = 0; }
            if (m_gVao) { glDeleteVertexArrays(1, &m_gVao); m_gVao = 0; }
            if (m_tVbo) { glDeleteBuffers(1, &m_tVbo); m_tVbo = 0; }
            if (m_tVao) { glDeleteVertexArrays(1, &m_tVao); m_tVao = 0; }
            if (m_qProg) { glDeleteProgram(m_qProg); m_qProg = 0; }
            if (m_gProg) { glDeleteProgram(m_gProg); m_gProg = 0; }
            if (m_tProg) { glDeleteProgram(m_tProg); m_tProg = 0; }
            emscripten_webgl_destroy_context(m_ctx);
            m_ctx = 0;
        }
    }

    void resize(u32 w, u32 h) override {
        m_fx.w = w > 1 ? w : 1;
        m_fx.h = h > 1 ? h : 1;
    }

    void render(const DrawList& list) override {
        if (m_ctx <= 0) return;
        emscripten_webgl_make_context_current(m_ctx);
        m_fx.blurValid = false;
        uploadAtlas(list);
        pack(list);
        glViewport(0, 0, static_cast<GLsizei>(m_fx.w), static_cast<GLsizei>(m_fx.h));
        glClearColor(list.clearColor.r, list.clearColor.g, list.clearColor.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        f32 logW = list.width > 1.0f ? list.width : static_cast<f32>(m_fx.w);
        f32 logH = list.height > 1.0f ? list.height : static_cast<f32>(m_fx.h);
        f32 dpi = list.dpiScale > 0.25f ? list.dpiScale : 1.0f;

        for (u32 i = 0; i < list.cmdCount; ++i) {
            const DrawCmd& cmd = list.cmds[i];
            if (cmd.kind == CmdKind::Blur) {
                web::runWebBlur(m_fx);
            } else if (cmd.kind == CmdKind::Quads && cmd.count > 0) {
                glUseProgram(m_qProg);
                glUniform2f(glGetUniformLocation(m_qProg, "uView"), logW, logH);
                glUniform1f(glGetUniformLocation(m_qProg, "uDpi"), dpi);
                glUniform1i(glGetUniformLocation(m_qProg, "uTex"), 0);
                glBindVertexArray(m_qVao);
                glBindBuffer(GL_ARRAY_BUFFER, m_qVbo);
                u32 cur = cmd.offset;
                u32 end = cmd.offset + cmd.count;
                while (cur < end) {
                    u32 tex = list.quads[cur].kind == QuadImage ? list.quads[cur].texId : 0u;
                    u32 runEnd = cur + 1;
                    while (runEnd < end && (list.quads[runEnd].kind == QuadImage ? list.quads[runEnd].texId : 0u) == tex) ++runEnd;
                    bindQuadAttribs(cur);
                    glActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, (tex != kNoTexture && tex <= m_fx.textures.size()) ? m_fx.textures[tex - 1].id : 0);
                    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(runEnd - cur));
                    cur = runEnd;
                }
            } else if (cmd.kind == CmdKind::Glyphs && cmd.count > 0 && m_atlas) {
                glUseProgram(m_gProg);
                glUniform2f(glGetUniformLocation(m_gProg, "uView"), logW, logH);
                glUniform1f(glGetUniformLocation(m_gProg, "uDpi"), dpi);
                glUniform1i(glGetUniformLocation(m_gProg, "uAtlas"), 0);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, m_atlas);
                glBindVertexArray(m_gVao);
                glBindBuffer(GL_ARRAY_BUFFER, m_gVbo);
                bindGlyphAttribs(cmd.offset);
                glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(cmd.count));
            } else if (cmd.kind == CmdKind::Tris && cmd.count > 0) {
                glUseProgram(m_tProg);
                glUniform2f(glGetUniformLocation(m_tProg, "uView"), logW, logH);
                glUniform1f(glGetUniformLocation(m_tProg, "uDpi"), dpi);
                glBindVertexArray(m_tVao);
                glDrawArrays(GL_TRIANGLES, static_cast<GLint>(cmd.offset), static_cast<GLsizei>(cmd.count));
            } else if (cmd.kind == CmdKind::Shader && cmd.offset < list.shaderCallCount) {
                web::drawWebShader(m_fx, list, list.shaderCalls[cmd.offset]);
            }
        }
    }

    void present(bool) override {}
    bool saveSnapshot(Str) override { return false; }

    TextureId createTextureRgba(u32 w, u32 h, const u8* rgba) override { return web::createWebTexRgba(m_fx, w, h, rgba); }
    bool updateTextureRgba(TextureId tex, u32 w, u32 h, const u8* rgba) override { return web::updateWebTexRgba(m_fx, tex, w, h, rgba); }
    TextureId createTextureFloat(u32 w, u32 h, const f32* rgba) override { return web::createWebTexFloat(m_fx, w, h, rgba); }
    bool updateTextureFloat(TextureId tex, u32 w, u32 h, const f32* rgba) override { return web::updateWebTexFloat(m_fx, tex, w, h, rgba); }
    Vec2 textureSize(TextureId tex) const override {
        if (tex == kNoTexture || tex > m_fx.textures.size()) return {};
        return { static_cast<f32>(m_fx.textures[tex - 1].w), static_cast<f32>(m_fx.textures[tex - 1].h) };
    }
    void destroyTexture(TextureId tex) override { web::destroyWebTex(m_fx, tex); }
    ShaderId createShader(Str src, Str) override { return web::createWebShader(m_fx, src); }
    ShaderId createShaderGlsl(Str src) override { return web::createWebShader(m_fx, src); }
    void destroyShader(ShaderId sh) override { web::destroyWebShader(m_fx, sh); }
    Str lastShaderError() const override { return m_fx.lastError; }

private:
    void pack(const DrawList& list) {
        rcore::LayerOpTable ops;
        rcore::resolveLayerOpacities(list, ops);
        m_qV.clear();
        m_gV.clear();
        m_tV.clear();
        for (u32 i = 0; i < list.quadCount; ++i) {
            const QuadInst& q = list.quads[i];
            f32 r0, g0, b0, a0, r1, g1, b1, a1, br, bg, bb, ba;
            rcore::unpackRgba(q.kind == QuadShadow || q.kind == QuadInsetShadow ? q.shadowColor : q.bg0, r0, g0, b0, a0);
            rcore::unpackRgba(q.bg1, r1, g1, b1, a1);
            rcore::unpackRgba(q.borderColor, br, bg, bb, ba);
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
            f32 r, gg, b, a;
            rcore::unpackRgba(g.color, r, gg, b, a);
            a *= ops.glyphOp[i];
            m_gV.push_back({ g.x, g.y, g.w, g.h, g.u0, g.v0, g.u1, g.v1, r, gg, b, a,
                g.clipX, g.clipY, g.clipW, g.clipH, g.clipRadTL, g.clipRadTR, g.clipRadBR, g.clipRadBL });
        }
        if (!m_gV.empty()) {
            glBindBuffer(GL_ARRAY_BUFFER, m_gVbo);
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m_gV.size() * sizeof(WebGlyphInst)), m_gV.data(), GL_DYNAMIC_DRAW);
        }
        for (u32 i = 0; i < list.triCount; ++i) {
            const TriVert& tv = list.tris[i];
            f32 r, g, b, a;
            rcore::unpackRgba(tv.color, r, g, b, a);
            a *= ops.triOp[i];
            m_tV.push_back({ tv.x, tv.y, r, g, b, a, tv.clipX, tv.clipY, tv.clipW, tv.clipH,
                tv.clipRadTL, tv.clipRadTR, tv.clipRadBR, tv.clipRadBL });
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
            m_atlasW = list.atlasW;
            m_atlasH = list.atlasH;
            glBindTexture(GL_TEXTURE_2D, m_atlas);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, static_cast<GLsizei>(m_atlasW), static_cast<GLsizei>(m_atlasH), 0, GL_RED, GL_UNSIGNED_BYTE, list.atlasData);
            return;
        }
        if (list.atlasDirty) {
            glBindTexture(GL_TEXTURE_2D, m_atlas);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, static_cast<GLsizei>(m_atlasW), static_cast<GLsizei>(m_atlasH), GL_RED, GL_UNSIGNED_BYTE, list.atlasData);
        }
    }

    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE m_ctx = 0;
    web::WebFxState m_fx{};
    u32 m_atlasW = 0;
    u32 m_atlasH = 0;
    GLuint m_qProg = 0;
    GLuint m_gProg = 0;
    GLuint m_tProg = 0;
    GLuint m_qVao = 0;
    GLuint m_qVbo = 0;
    GLuint m_gVao = 0;
    GLuint m_gVbo = 0;
    GLuint m_tVao = 0;
    GLuint m_tVbo = 0;
    GLuint m_atlas = 0;
    std::vector<WebQuadInst> m_qV;
    std::vector<WebGlyphInst> m_gV;
    std::vector<WebTriVert> m_tV;
};

}

Renderer* createWebGL2Renderer() { return new WebGL2Renderer(); }

}

#endif

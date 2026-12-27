#include "render/gl/internal.h"
#include <algorithm>

namespace laque::glapi {

GLuint compileGLProgram(GLProcs& gl, const char* vsSrc, const char* fsSrc) {
    GLuint vs = gl.createShader(kVertexShader);
    gl.shaderSource(vs, 1, &vsSrc, nullptr);
    gl.compileShader(vs);
    GLint ok = 0;
    gl.getShaderiv(vs, kCompileStatus, &ok);
    if (!ok) { gl.deleteShader(vs); return 0; }

    GLuint fs = gl.createShader(kFragmentShader);
    gl.shaderSource(fs, 1, &fsSrc, nullptr);
    gl.compileShader(fs);
    gl.getShaderiv(fs, kCompileStatus, &ok);
    if (!ok) { gl.deleteShader(vs); gl.deleteShader(fs); return 0; }

    GLuint prog = gl.createProgram();
    gl.attachShader(prog, vs);
    gl.attachShader(prog, fs);
    gl.linkProgram(prog);
    gl.getProgramiv(prog, kLinkStatus, &ok);
    gl.deleteShader(vs);
    gl.deleteShader(fs);
    if (!ok) { gl.deleteProgram(prog); return 0; }
    return prog;
}

void runGLBlurPass(GLFxState& fx) {
    GLProcs& gl = *fx.gl;
    if (!fx.blurProg || !gl.genFramebuffers || !gl.bindFramebuffer || !gl.framebufferTexture2D) return;
    u32 bw = std::max(1u, fx.w / 2u), bh = std::max(1u, fx.h / 2u);
    if (!fx.sceneTex || !fx.blurTex || !fx.blurFbo || fx.blurW != bw || fx.blurH != bh) {
        if (!fx.sceneTex) glGenTextures(1, &fx.sceneTex);
        glBindTexture(GL_TEXTURE_2D, fx.sceneTex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, kClampToEdge);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, kClampToEdge);
        glTexImage2D(GL_TEXTURE_2D, 0, kRgba8, static_cast<GLsizei>(fx.w), static_cast<GLsizei>(fx.h), 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        if (!fx.blurTex) glGenTextures(1, &fx.blurTex);
        glBindTexture(GL_TEXTURE_2D, fx.blurTex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, kClampToEdge);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, kClampToEdge);
        glTexImage2D(GL_TEXTURE_2D, 0, kRgba8, static_cast<GLsizei>(bw), static_cast<GLsizei>(bh), 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        if (!fx.blurFbo) gl.genFramebuffers(1, &fx.blurFbo);
        gl.bindFramebuffer(kFramebuffer, fx.blurFbo);
        gl.framebufferTexture2D(kFramebuffer, kColorAttachment0, GL_TEXTURE_2D, fx.blurTex, 0);
        gl.bindFramebuffer(kFramebuffer, 0);
        fx.blurW = bw; fx.blurH = bh;
    }
    glBindTexture(GL_TEXTURE_2D, fx.sceneTex);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, static_cast<GLsizei>(fx.w), static_cast<GLsizei>(fx.h));
    gl.bindFramebuffer(kFramebuffer, fx.blurFbo);
    glViewport(0, 0, static_cast<GLsizei>(bw), static_cast<GLsizei>(bh));
    glDisable(GL_BLEND);
    gl.useProgram(fx.blurProg);
    gl.uniform2f(gl.getUniformLocation(fx.blurProg, "uView"), static_cast<f32>(bw), static_cast<f32>(bh));
    if (gl.uniform4f) gl.uniform4f(gl.getUniformLocation(fx.blurProg, "uRect"), 0, 0, static_cast<f32>(bw), static_cast<f32>(bh));
    gl.uniform2f(gl.getUniformLocation(fx.blurProg, "uInvSize"), 1.0f / static_cast<f32>(fx.w), 1.0f / static_cast<f32>(fx.h));
    gl.activeTexture(kTexture0);
    glBindTexture(GL_TEXTURE_2D, fx.sceneTex);
    gl.uniform1i(gl.getUniformLocation(fx.blurProg, "uSrc"), 0);
    gl.bindVertexArray(fx.fxVao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    gl.bindFramebuffer(kFramebuffer, 0);
    glViewport(0, 0, static_cast<GLsizei>(fx.w), static_cast<GLsizei>(fx.h));
    glEnable(GL_BLEND);
    fx.blurValid = true;
}

void drawGLFxShader(GLFxState& fx, const DrawList& list, const ShaderCall& call) {
    GLProcs& gl = *fx.gl;
    if (call.shader == kNoShader || call.shader > fx.fxProgs.size() || !gl.uniform4f) return;
    GLuint prog = fx.fxProgs[call.shader - 1];
    if (!prog) return;
    gl.useProgram(prog);
    gl.uniform2f(gl.getUniformLocation(prog, "uView"), list.width, list.height);
    gl.uniform1f(gl.getUniformLocation(prog, "uDpi"), list.dpiScale);
    gl.uniform1f(gl.getUniformLocation(prog, "uTime"), list.time);
    gl.uniform2f(gl.getUniformLocation(prog, "uMouse"), list.mouse.x, list.mouse.y);
    gl.uniform4f(gl.getUniformLocation(prog, "uRect"), call.rect.x, call.rect.y, call.rect.w, call.rect.h);
    gl.uniform4f(gl.getUniformLocation(prog, "uClip"), call.clip.x, call.clip.y, call.clip.w, call.clip.h);
    gl.uniform4f(gl.getUniformLocation(prog, "uClipRad"), call.clipRad.x, call.clipRad.y, call.clipRad.z, call.clipRad.w);
    gl.uniform4f(gl.getUniformLocation(prog, "uRad"), call.radius.x, call.radius.y, call.radius.z, call.radius.w);
    gl.uniform4f(gl.getUniformLocation(prog, "uMeta"), call.opacity, call.emissive, 0.0f, 0.0f);
    gl.uniform4f(gl.getUniformLocation(prog, "sP0"), call.params.p0.x, call.params.p0.y, call.params.p0.z, call.params.p0.w);
    gl.uniform4f(gl.getUniformLocation(prog, "sP1"), call.params.p1.x, call.params.p1.y, call.params.p1.z, call.params.p1.w);
    gl.uniform4f(gl.getUniformLocation(prog, "sP2"), call.params.p2.x, call.params.p2.y, call.params.p2.z, call.params.p2.w);
    gl.uniform4f(gl.getUniformLocation(prog, "sP3"), call.params.p3.x, call.params.p3.y, call.params.p3.z, call.params.p3.w);
    gl.activeTexture(kTexture0); glBindTexture(GL_TEXTURE_2D, fx.blurValid ? fx.sceneTex : 0u);
    gl.activeTexture(kTexture1); glBindTexture(GL_TEXTURE_2D, fx.blurValid ? fx.blurTex : 0u);
    GLuint itex = (call.texId != kNoTexture && call.texId <= fx.textures.size()) ? fx.textures[call.texId - 1].id : 0u;
    gl.activeTexture(kTexture2); glBindTexture(GL_TEXTURE_2D, itex);
    gl.uniform1i(gl.getUniformLocation(prog, "gScene"), 0);
    gl.uniform1i(gl.getUniformLocation(prog, "gBlur"), 1);
    gl.uniform1i(gl.getUniformLocation(prog, "gImage"), 2);
    gl.bindVertexArray(fx.fxVao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    gl.activeTexture(kTexture0);
}

void releaseGLFx(GLFxState& fx) {
    if (!fx.gl) return;
    for (auto& t : fx.textures) if (t.id) glDeleteTextures(1, &t.id);
    fx.textures.clear();
    for (auto& p : fx.fxProgs) if (p) fx.gl->deleteProgram(p);
    fx.fxProgs.clear();
    if (fx.blurTex) { glDeleteTextures(1, &fx.blurTex); fx.blurTex = 0; }
    if (fx.sceneTex) { glDeleteTextures(1, &fx.sceneTex); fx.sceneTex = 0; }
    if (fx.blurFbo && fx.gl->deleteFramebuffers) { fx.gl->deleteFramebuffers(1, &fx.blurFbo); fx.blurFbo = 0; }
    if (fx.blurProg) { fx.gl->deleteProgram(fx.blurProg); fx.blurProg = 0; }
    if (fx.fxVao) { fx.gl->deleteVertexArrays(1, &fx.fxVao); fx.fxVao = 0; }
}

}

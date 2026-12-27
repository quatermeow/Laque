#pragma once

#include <windows.h>
#include <GL/gl.h>
#include <cstddef>

namespace laque::glapi {

using GLchar = char;
using GLsizeiptr = std::ptrdiff_t;

constexpr GLenum kArrayBuffer = 0x8892;
constexpr GLenum kDynamicDraw = 0x88E8;
constexpr GLenum kFragmentShader = 0x8B30;
constexpr GLenum kVertexShader = 0x8B31;
constexpr GLenum kCompileStatus = 0x8B81;
constexpr GLenum kLinkStatus = 0x8B82;
constexpr GLenum kTexture0 = 0x84C0;
constexpr GLenum kTexture1 = 0x84C1;
constexpr GLenum kTexture2 = 0x84C2;
constexpr GLenum kFramebuffer = 0x8D40;
constexpr GLenum kColorAttachment0 = 0x8CE0;
constexpr GLenum kClampToEdge = 0x812F;
constexpr GLenum kRed = 0x1903;
constexpr GLenum kR8 = 0x8229;
constexpr GLenum kRgba8 = 0x8058;
constexpr GLenum kSrgbAlpha = 0x8C43;
constexpr GLenum kFramebufferSrgb = 0x8DB9;
constexpr GLenum kFuncAdd = 0x8006;

using PfnCreateShader = GLuint(APIENTRY*)(GLenum);
using PfnShaderSource = void(APIENTRY*)(GLuint, GLsizei, const GLchar* const*, const GLint*);
using PfnCompileShader = void(APIENTRY*)(GLuint);
using PfnGetShaderiv = void(APIENTRY*)(GLuint, GLenum, GLint*);
using PfnDeleteShader = void(APIENTRY*)(GLuint);
using PfnCreateProgram = GLuint(APIENTRY*)();
using PfnAttachShader = void(APIENTRY*)(GLuint, GLuint);
using PfnLinkProgram = void(APIENTRY*)(GLuint);
using PfnGetProgramiv = void(APIENTRY*)(GLuint, GLenum, GLint*);
using PfnUseProgram = void(APIENTRY*)(GLuint);
using PfnDeleteProgram = void(APIENTRY*)(GLuint);
using PfnGetUniformLocation = GLint(APIENTRY*)(GLuint, const GLchar*);
using PfnUniform1i = void(APIENTRY*)(GLint, GLint);
using PfnUniform2f = void(APIENTRY*)(GLint, GLfloat, GLfloat);
using PfnUniform1f = void(APIENTRY*)(GLint, GLfloat);
using PfnUniform4f = void(APIENTRY*)(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
using PfnGetShaderInfoLog = void(APIENTRY*)(GLuint, GLsizei, GLsizei*, GLchar*);
using PfnGenFramebuffers = void(APIENTRY*)(GLsizei, GLuint*);
using PfnBindFramebuffer = void(APIENTRY*)(GLenum, GLuint);
using PfnDeleteFramebuffers = void(APIENTRY*)(GLsizei, const GLuint*);
using PfnFramebufferTexture2D = void(APIENTRY*)(GLenum, GLenum, GLenum, GLuint, GLint);
using PfnGenVertexArrays = void(APIENTRY*)(GLsizei, GLuint*);
using PfnBindVertexArray = void(APIENTRY*)(GLuint);
using PfnDeleteVertexArrays = void(APIENTRY*)(GLsizei, const GLuint*);
using PfnGenBuffers = void(APIENTRY*)(GLsizei, GLuint*);
using PfnBindBuffer = void(APIENTRY*)(GLenum, GLuint);
using PfnBufferData = void(APIENTRY*)(GLenum, GLsizeiptr, const void*, GLenum);
using PfnDeleteBuffers = void(APIENTRY*)(GLsizei, const GLuint*);
using PfnEnableVertexAttribArray = void(APIENTRY*)(GLuint);
using PfnVertexAttribPointer = void(APIENTRY*)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*);
using PfnActiveTexture = void(APIENTRY*)(GLenum);
using PfnBlendFuncSeparate = void(APIENTRY*)(GLenum, GLenum, GLenum, GLenum);
using PfnSwapIntervalEXT = BOOL(APIENTRY*)(int);

struct GLProcs {
    PfnCreateShader createShader = nullptr;
    PfnShaderSource shaderSource = nullptr;
    PfnCompileShader compileShader = nullptr;
    PfnGetShaderiv getShaderiv = nullptr;
    PfnDeleteShader deleteShader = nullptr;
    PfnCreateProgram createProgram = nullptr;
    PfnAttachShader attachShader = nullptr;
    PfnLinkProgram linkProgram = nullptr;
    PfnGetProgramiv getProgramiv = nullptr;
    PfnUseProgram useProgram = nullptr;
    PfnDeleteProgram deleteProgram = nullptr;
    PfnGetUniformLocation getUniformLocation = nullptr;
    PfnUniform1i uniform1i = nullptr;
    PfnUniform2f uniform2f = nullptr;
    PfnUniform1f uniform1f = nullptr;
    PfnUniform4f uniform4f = nullptr;
    PfnGetShaderInfoLog getShaderInfoLog = nullptr;
    PfnGenFramebuffers genFramebuffers = nullptr;
    PfnBindFramebuffer bindFramebuffer = nullptr;
    PfnDeleteFramebuffers deleteFramebuffers = nullptr;
    PfnFramebufferTexture2D framebufferTexture2D = nullptr;
    PfnGenVertexArrays genVertexArrays = nullptr;
    PfnBindVertexArray bindVertexArray = nullptr;
    PfnDeleteVertexArrays deleteVertexArrays = nullptr;
    PfnGenBuffers genBuffers = nullptr;
    PfnBindBuffer bindBuffer = nullptr;
    PfnBufferData bufferData = nullptr;
    PfnDeleteBuffers deleteBuffers = nullptr;
    PfnEnableVertexAttribArray enableVertexAttribArray = nullptr;
    PfnVertexAttribPointer vertexAttribPointer = nullptr;
    PfnActiveTexture activeTexture = nullptr;
    PfnBlendFuncSeparate blendFuncSeparate = nullptr;
    PfnSwapIntervalEXT swapInterval = nullptr;

    bool load() {
        auto get = [](const char* n) -> void* {
            void* p = reinterpret_cast<void*>(wglGetProcAddress(n));
            if (!p || p == reinterpret_cast<void*>(1) || p == reinterpret_cast<void*>(2) || p == reinterpret_cast<void*>(-1)) {
                HMODULE mod = GetModuleHandleA("opengl32.dll");
                if (mod) p = reinterpret_cast<void*>(GetProcAddress(mod, n));
            }
            return p;
        };
        createShader = reinterpret_cast<PfnCreateShader>(get("glCreateShader"));
        shaderSource = reinterpret_cast<PfnShaderSource>(get("glShaderSource"));
        compileShader = reinterpret_cast<PfnCompileShader>(get("glCompileShader"));
        getShaderiv = reinterpret_cast<PfnGetShaderiv>(get("glGetShaderiv"));
        deleteShader = reinterpret_cast<PfnDeleteShader>(get("glDeleteShader"));
        createProgram = reinterpret_cast<PfnCreateProgram>(get("glCreateProgram"));
        attachShader = reinterpret_cast<PfnAttachShader>(get("glAttachShader"));
        linkProgram = reinterpret_cast<PfnLinkProgram>(get("glLinkProgram"));
        getProgramiv = reinterpret_cast<PfnGetProgramiv>(get("glGetProgramiv"));
        useProgram = reinterpret_cast<PfnUseProgram>(get("glUseProgram"));
        deleteProgram = reinterpret_cast<PfnDeleteProgram>(get("glDeleteProgram"));
        getUniformLocation = reinterpret_cast<PfnGetUniformLocation>(get("glGetUniformLocation"));
        uniform1i = reinterpret_cast<PfnUniform1i>(get("glUniform1i"));
        uniform2f = reinterpret_cast<PfnUniform2f>(get("glUniform2f"));
        uniform1f = reinterpret_cast<PfnUniform1f>(get("glUniform1f"));
        uniform4f = reinterpret_cast<PfnUniform4f>(get("glUniform4f"));
        getShaderInfoLog = reinterpret_cast<PfnGetShaderInfoLog>(get("glGetShaderInfoLog"));
        genFramebuffers = reinterpret_cast<PfnGenFramebuffers>(get("glGenFramebuffers"));
        bindFramebuffer = reinterpret_cast<PfnBindFramebuffer>(get("glBindFramebuffer"));
        deleteFramebuffers = reinterpret_cast<PfnDeleteFramebuffers>(get("glDeleteFramebuffers"));
        framebufferTexture2D = reinterpret_cast<PfnFramebufferTexture2D>(get("glFramebufferTexture2D"));
        genVertexArrays = reinterpret_cast<PfnGenVertexArrays>(get("glGenVertexArrays"));
        bindVertexArray = reinterpret_cast<PfnBindVertexArray>(get("glBindVertexArray"));
        deleteVertexArrays = reinterpret_cast<PfnDeleteVertexArrays>(get("glDeleteVertexArrays"));
        genBuffers = reinterpret_cast<PfnGenBuffers>(get("glGenBuffers"));
        bindBuffer = reinterpret_cast<PfnBindBuffer>(get("glBindBuffer"));
        bufferData = reinterpret_cast<PfnBufferData>(get("glBufferData"));
        deleteBuffers = reinterpret_cast<PfnDeleteBuffers>(get("glDeleteBuffers"));
        enableVertexAttribArray = reinterpret_cast<PfnEnableVertexAttribArray>(get("glEnableVertexAttribArray"));
        vertexAttribPointer = reinterpret_cast<PfnVertexAttribPointer>(get("glVertexAttribPointer"));
        activeTexture = reinterpret_cast<PfnActiveTexture>(get("glActiveTexture"));
        blendFuncSeparate = reinterpret_cast<PfnBlendFuncSeparate>(get("glBlendFuncSeparate"));
        swapInterval = reinterpret_cast<PfnSwapIntervalEXT>(get("wglSwapIntervalEXT"));
        return createShader && shaderSource && compileShader && getShaderiv && createProgram &&
               attachShader && linkProgram && getProgramiv && useProgram && getUniformLocation &&
               genVertexArrays && bindVertexArray && genBuffers && bindBuffer && bufferData &&
               enableVertexAttribArray && vertexAttribPointer && activeTexture;
    }
};

}

#pragma once

#if defined(__linux__)

#include <dlfcn.h>
#include <cstddef>
#include <cstring>

namespace laque::lgl {

using GLenum = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLfloat = float;
using GLboolean = unsigned char;
using GLbitfield = unsigned int;
using GLchar = char;
using GLsizeiptr = std::ptrdiff_t;
using XID = unsigned long;
using GLXContext = void*;

struct XVisualInfoRaw {
    void* visual;
    XID visualid;
    int screen;
    int depth;
    int cls;
    unsigned long redMask;
    unsigned long greenMask;
    unsigned long blueMask;
    int colormapSize;
    int bitsPerRgb;
};

constexpr GLenum kColorBufferBit = 0x00004000;
constexpr GLenum kBlend = 0x0BE2;
constexpr GLenum kOne = 1;
constexpr GLenum kOneMinusSrcAlpha = 0x0303;
constexpr GLenum kFloat = 0x1406;
constexpr GLenum kUnsignedByte = 0x1401;
constexpr GLenum kTriangles = 0x0004;
constexpr GLenum kTexture2D = 0x0DE1;
constexpr GLenum kTextureMinFilter = 0x2801;
constexpr GLenum kTextureMagFilter = 0x2800;
constexpr GLenum kTextureWrapS = 0x2802;
constexpr GLenum kTextureWrapT = 0x2803;
constexpr GLenum kLinear = 0x2601;
constexpr GLenum kRgba = 0x1908;
constexpr GLenum kRgba8 = 0x8058;
constexpr GLenum kRed = 0x1903;
constexpr GLenum kR8 = 0x8229;
constexpr GLenum kUnpackAlignment = 0x0CF5;
constexpr GLenum kClampToEdge = 0x812F;
constexpr GLenum kArrayBuffer = 0x8892;
constexpr GLenum kDynamicDraw = 0x88E8;
constexpr GLenum kFragmentShader = 0x8B30;
constexpr GLenum kVertexShader = 0x8B31;
constexpr GLenum kCompileStatus = 0x8B81;
constexpr GLenum kLinkStatus = 0x8B82;
constexpr GLenum kTexture0 = 0x84C0;
constexpr GLenum kTexture1 = 0x84C1;
constexpr GLenum kFramebufferSrgb = 0x8DB9;
constexpr GLenum kFuncAdd = 0x8006;

struct LinuxGLApi {
    void* libGL = nullptr;
    void* libX11 = nullptr;

    void* (*getProc)(const unsigned char*) = nullptr;
    void* (*openDisplay)(const char*) = nullptr;
    int (*defaultScreen)(void*) = nullptr;
    int (*closeDisplay)(void*) = nullptr;
    XVisualInfoRaw* (*chooseVisual)(void*, int, int*) = nullptr;
    GLXContext (*createContext)(void*, XVisualInfoRaw*, GLXContext, int) = nullptr;
    int (*makeCurrent)(void*, XID, GLXContext) = nullptr;
    void (*swapBuffers)(void*, XID) = nullptr;
    void (*destroyContext)(void*, GLXContext) = nullptr;
    void (*xFree)(void*) = nullptr;
    void (*swapIntervalExt)(void*, XID, int) = nullptr;

    void (*viewport)(GLint, GLint, GLsizei, GLsizei) = nullptr;
    void (*clearColor)(GLfloat, GLfloat, GLfloat, GLfloat) = nullptr;
    void (*clear)(GLbitfield) = nullptr;
    void (*enable)(GLenum) = nullptr;
    void (*blendFunc)(GLenum, GLenum) = nullptr;
    void (*blendEquation)(GLenum) = nullptr;
    void (*drawArrays)(GLenum, GLint, GLsizei) = nullptr;
    void (*genTextures)(GLsizei, GLuint*) = nullptr;
    void (*deleteTextures)(GLsizei, const GLuint*) = nullptr;
    void (*bindTexture)(GLenum, GLuint) = nullptr;
    void (*texParameteri)(GLenum, GLenum, GLint) = nullptr;
    void (*texImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) = nullptr;
    void (*texSubImage2D)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*) = nullptr;
    void (*pixelStorei)(GLenum, GLint) = nullptr;
    void (*readPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*) = nullptr;

    GLuint (*createShader)(GLenum) = nullptr;
    void (*shaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*) = nullptr;
    void (*compileShader)(GLuint) = nullptr;
    void (*getShaderiv)(GLuint, GLenum, GLint*) = nullptr;
    void (*deleteShader)(GLuint) = nullptr;
    GLuint (*createProgram)() = nullptr;
    void (*attachShader)(GLuint, GLuint) = nullptr;
    void (*linkProgram)(GLuint) = nullptr;
    void (*getProgramiv)(GLuint, GLenum, GLint*) = nullptr;
    void (*useProgram)(GLuint) = nullptr;
    void (*deleteProgram)(GLuint) = nullptr;
    GLint (*getUniformLocation)(GLuint, const GLchar*) = nullptr;
    void (*uniform1i)(GLint, GLint) = nullptr;
    void (*uniform1f)(GLint, GLfloat) = nullptr;
    void (*uniform2f)(GLint, GLfloat, GLfloat) = nullptr;
    void (*uniform4f)(GLint, GLfloat, GLfloat, GLfloat, GLfloat) = nullptr;
    void (*genVertexArrays)(GLsizei, GLuint*) = nullptr;
    void (*bindVertexArray)(GLuint) = nullptr;
    void (*deleteVertexArrays)(GLsizei, const GLuint*) = nullptr;
    void (*genBuffers)(GLsizei, GLuint*) = nullptr;
    void (*bindBuffer)(GLenum, GLuint) = nullptr;
    void (*bufferData)(GLenum, GLsizeiptr, const void*, GLenum) = nullptr;
    void (*deleteBuffers)(GLsizei, const GLuint*) = nullptr;
    void (*enableVertexAttribArray)(GLuint) = nullptr;
    void (*vertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) = nullptr;
    void (*activeTexture)(GLenum) = nullptr;

    template <typename Fn>
    void loadSym(void* lib, Fn& out, const char* name) {
        void* p = dlsym(lib, name);
        if (!p && getProc) p = getProc(reinterpret_cast<const unsigned char*>(name));
        std::memcpy(&out, &p, sizeof(out));
    }

    bool loadBase() {
        libGL = dlopen("libGL.so.1", RTLD_LAZY | RTLD_GLOBAL);
        libX11 = dlopen("libX11.so.6", RTLD_LAZY | RTLD_GLOBAL);
        if (!libGL || !libX11) return false;
        loadSym(libGL, getProc, "glXGetProcAddressARB");
        if (!getProc) loadSym(libGL, getProc, "glXGetProcAddress");
        loadSym(libX11, openDisplay, "XOpenDisplay");
        loadSym(libX11, defaultScreen, "XDefaultScreen");
        loadSym(libX11, closeDisplay, "XCloseDisplay");
        loadSym(libX11, xFree, "XFree");
        loadSym(libGL, chooseVisual, "glXChooseVisual");
        loadSym(libGL, createContext, "glXCreateContext");
        loadSym(libGL, makeCurrent, "glXMakeCurrent");
        loadSym(libGL, swapBuffers, "glXSwapBuffers");
        loadSym(libGL, destroyContext, "glXDestroyContext");
        loadSym(libGL, swapIntervalExt, "glXSwapIntervalEXT");
        return openDisplay && chooseVisual && createContext && makeCurrent && swapBuffers && destroyContext;
    }

    bool loadGL() {
        loadSym(libGL, viewport, "glViewport");
        loadSym(libGL, clearColor, "glClearColor");
        loadSym(libGL, clear, "glClear");
        loadSym(libGL, enable, "glEnable");
        loadSym(libGL, blendFunc, "glBlendFunc");
        loadSym(libGL, blendEquation, "glBlendEquation");
        loadSym(libGL, drawArrays, "glDrawArrays");
        loadSym(libGL, genTextures, "glGenTextures");
        loadSym(libGL, deleteTextures, "glDeleteTextures");
        loadSym(libGL, bindTexture, "glBindTexture");
        loadSym(libGL, texParameteri, "glTexParameteri");
        loadSym(libGL, texImage2D, "glTexImage2D");
        loadSym(libGL, texSubImage2D, "glTexSubImage2D");
        loadSym(libGL, pixelStorei, "glPixelStorei");
        loadSym(libGL, readPixels, "glReadPixels");
        loadSym(libGL, createShader, "glCreateShader");
        loadSym(libGL, shaderSource, "glShaderSource");
        loadSym(libGL, compileShader, "glCompileShader");
        loadSym(libGL, getShaderiv, "glGetShaderiv");
        loadSym(libGL, deleteShader, "glDeleteShader");
        loadSym(libGL, createProgram, "glCreateProgram");
        loadSym(libGL, attachShader, "glAttachShader");
        loadSym(libGL, linkProgram, "glLinkProgram");
        loadSym(libGL, getProgramiv, "glGetProgramiv");
        loadSym(libGL, useProgram, "glUseProgram");
        loadSym(libGL, deleteProgram, "glDeleteProgram");
        loadSym(libGL, getUniformLocation, "glGetUniformLocation");
        loadSym(libGL, uniform1i, "glUniform1i");
        loadSym(libGL, uniform1f, "glUniform1f");
        loadSym(libGL, uniform2f, "glUniform2f");
        loadSym(libGL, uniform4f, "glUniform4f");
        loadSym(libGL, genVertexArrays, "glGenVertexArrays");
        loadSym(libGL, bindVertexArray, "glBindVertexArray");
        loadSym(libGL, deleteVertexArrays, "glDeleteVertexArrays");
        loadSym(libGL, genBuffers, "glGenBuffers");
        loadSym(libGL, bindBuffer, "glBindBuffer");
        loadSym(libGL, bufferData, "glBufferData");
        loadSym(libGL, deleteBuffers, "glDeleteBuffers");
        loadSym(libGL, enableVertexAttribArray, "glEnableVertexAttribArray");
        loadSym(libGL, vertexAttribPointer, "glVertexAttribPointer");
        loadSym(libGL, activeTexture, "glActiveTexture");
        return createShader && createProgram && genVertexArrays && genBuffers && drawArrays && viewport;
    }

    GLuint compileProg(const char* vsSrc, const char* fsSrc) {
        auto mk = [&](GLenum kind, const char* src) -> GLuint {
            GLuint s = createShader(kind);
            shaderSource(s, 1, &src, nullptr);
            compileShader(s);
            GLint ok = 0;
            getShaderiv(s, kCompileStatus, &ok);
            if (!ok) { deleteShader(s); return 0; }
            return s;
        };
        GLuint vs = mk(kVertexShader, vsSrc);
        GLuint fs = mk(kFragmentShader, fsSrc);
        if (!vs || !fs) { if (vs) deleteShader(vs); if (fs) deleteShader(fs); return 0; }
        GLuint p = createProgram();
        attachShader(p, vs);
        attachShader(p, fs);
        linkProgram(p);
        deleteShader(vs);
        deleteShader(fs);
        GLint ok = 0;
        getProgramiv(p, kLinkStatus, &ok);
        if (!ok) { deleteProgram(p); return 0; }
        return p;
    }

    void closeLibs() {
        if (libGL) { dlclose(libGL); libGL = nullptr; }
        if (libX11) { dlclose(libX11); libX11 = nullptr; }
    }
};

}

#endif

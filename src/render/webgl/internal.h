#pragma once

#if defined(__EMSCRIPTEN__)

#include "render/core/plan.h"
#include "render/core/shaderx.h"
#include <GLES3/gl3.h>
#include <string>
#include <vector>

namespace laque::web {

struct WebTex {
    GLuint id = 0;
    u32 w = 0;
    u32 h = 0;
    bool isFloat = false;
};

struct WebFxState {
    u32 w = 1280;
    u32 h = 800;
    GLuint fxVao = 0;
    GLuint blurProg = 0;
    GLuint sceneTex = 0;
    GLuint blurTex = 0;
    GLuint blurFbo = 0;
    u32 blurW = 0;
    u32 blurH = 0;
    bool blurValid = false;
    std::vector<GLuint> fxProgs;
    std::vector<WebTex> textures;
    std::string lastError;
};

GLuint compileWebProg(const char* vsSrc, const char* fsSrc, std::string* errOut = nullptr);
bool initWebFx(WebFxState& fx);
void releaseWebFx(WebFxState& fx);
ShaderId createWebShader(WebFxState& fx, Str src);
void destroyWebShader(WebFxState& fx, ShaderId sh);
void runWebBlur(WebFxState& fx);
void drawWebShader(WebFxState& fx, const DrawList& list, const ShaderCall& sc);
TextureId createWebTexRgba(WebFxState& fx, u32 w, u32 h, const u8* rgba);
bool updateWebTexRgba(WebFxState& fx, TextureId tex, u32 w, u32 h, const u8* rgba);
TextureId createWebTexFloat(WebFxState& fx, u32 w, u32 h, const f32* rgba);
bool updateWebTexFloat(WebFxState& fx, TextureId tex, u32 w, u32 h, const f32* rgba);
void destroyWebTex(WebFxState& fx, TextureId tex);

}

#endif

#pragma once

#include "render/gl/loader.h"
#include <draw.h>
#include <vector>

namespace laque::glapi {

struct GLTexSlot {
    GLuint id = 0;
    u32 w = 0;
    u32 h = 0;
};

struct GLFxState {
    GLProcs* gl = nullptr;
    GLuint blurProg = 0;
    GLuint fxVao = 0;
    GLuint sceneTex = 0;
    GLuint blurTex = 0;
    GLuint blurFbo = 0;
    u32 blurW = 0;
    u32 blurH = 0;
    u32 w = 1280;
    u32 h = 800;
    bool blurValid = false;
    std::vector<GLuint> fxProgs;
    std::vector<GLTexSlot> textures;
};

GLuint compileGLProgram(GLProcs& gl, const char* vsSrc, const char* fsSrc);
void runGLBlurPass(GLFxState& fx);
void drawGLFxShader(GLFxState& fx, const DrawList& list, const ShaderCall& call);
void releaseGLFx(GLFxState& fx);

}

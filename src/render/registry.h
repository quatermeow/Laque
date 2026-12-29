#pragma once

#include <backend.h>

namespace laque {

Renderer* createNullRenderer();
Renderer* createVulkanRenderer();
#if defined(_WIN32)
Renderer* createD3D11Renderer();
Renderer* createD3D12Renderer();
Renderer* createD3D9Renderer();
Renderer* createGLRenderer();
#elif defined(__EMSCRIPTEN__)
Renderer* createWebGL2Renderer();
#elif defined(__ANDROID__)
Renderer* createGLESRenderer();
#elif defined(__APPLE__)
Renderer* createMetalRenderer();
Renderer* createMacOSGLRenderer();
#elif defined(__linux__)
Renderer* createLinuxGLRenderer();
Renderer* createWaylandGLRenderer();
#endif

}

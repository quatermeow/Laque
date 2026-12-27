#pragma once

#include <backend.h>

namespace laque {

Renderer* createNullRenderer();
#if defined(_WIN32)
Renderer* createD3D11Renderer();
Renderer* createD3D12Renderer();
Renderer* createD3D9Renderer();
Renderer* createGLRenderer();
Renderer* createVulkanRenderer();
#elif defined(__linux__)
Renderer* createLinuxGLRenderer();
#endif

}

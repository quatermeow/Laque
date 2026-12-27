#pragma once

#include "backend.h"

namespace laque {

Platform* createExternalPlatform(void* nativeWindow);
bool feedExternalMessage(Platform& platform, u32 msg, u64 wParam, i64 lParam);
Renderer* createD3D11ExternalRenderer(void* device, void* deviceContext);
Renderer* createGLExternalRenderer(void* nativeWindow);
TextEngine* createSystemTextEngine();

}

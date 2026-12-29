#pragma once

#include <backend.h>

namespace laque {

#if defined(__APPLE__)
Platform* createMacOSPlatform();
void* macosContentView(void* nsWindow);
void* macosMetalLayer(void* nsWindow);
#endif

}

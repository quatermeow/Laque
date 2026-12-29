#pragma once

#include <backend.h>

namespace laque {

#if defined(__EMSCRIPTEN__)
Platform* createWebPlatform();
#endif

}

#pragma once

#include <backend.h>

namespace laque {

#if defined(__linux__) && !defined(__ANDROID__)
Platform* createLinuxPlatform();
void* linuxCurrentDisplay();
#endif

}

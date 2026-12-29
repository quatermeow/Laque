#pragma once

#include <backend.h>

namespace laque {

#if defined(__linux__) && !defined(__ANDROID__)
Platform* createLinuxPlatform();
Platform* createX11Platform();
Platform* createWaylandPlatform();
void* linuxCurrentDisplay();
void* linuxCurrentWaylandDisplay();
bool linuxIsWayland();
#endif

}

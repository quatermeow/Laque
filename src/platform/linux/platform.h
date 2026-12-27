#pragma once

#include <backend.h>

namespace laque {

#if defined(__linux__)
Platform* createLinuxPlatform();
#endif

}

#pragma once

#include <backend.h>

namespace laque {

#if defined(__ANDROID__)
Platform* createAndroidPlatform();
void androidBindActivity(void* nativeActivity);
void* androidCurrentWindow();
#endif

}

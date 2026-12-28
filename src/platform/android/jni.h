#pragma once

#if defined(__ANDROID__)

#include <types.h>
#include <string>

struct ANativeActivity;

namespace laque::ajni {

void setSoftKeyboard(ANativeActivity* activity, bool show);
bool openUrl(ANativeActivity* activity, Str url);
std::string getClipboard(ANativeActivity* activity);
void setClipboard(ANativeActivity* activity, Str text);

}

#endif

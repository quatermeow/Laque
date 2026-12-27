#if !defined(_WIN32)

#include "platform/null/platform.h"
#include "render/null/renderer.h"
#include <embed.h>

namespace laque {

Platform* createExternalPlatform(void*) {
    return createNullPlatform();
}

bool feedExternalMessage(Platform&, u32, u64, i64) {
    return false;
}

Renderer* createD3D11ExternalRenderer(void*, void*) {
    return nullptr;
}

Renderer* createGLExternalRenderer(void*) {
    return nullptr;
}

TextEngine* createSystemTextEngine() {
    return createNullTextEngine();
}

}

#endif

#include "render/registry.h"
#include <backend.h>
#include <functional>

#if defined(_WIN32)
#include "platform/win32/internal.h"
#include "text/dwrite/internal.h"
#elif defined(__EMSCRIPTEN__)
#include "platform/web/platform.h"
#include "text/ttf/font.h"
#include <emscripten.h>
#elif defined(__ANDROID__)
#include "platform/android/platform.h"
#include "text/ttf/font.h"
#elif defined(__APPLE__)
#include "platform/macos/platform.h"
#include "text/ttf/font.h"
#elif defined(__linux__)
#include "platform/linux/platform.h"
#include "platform/null/platform.h"
#include "text/ttf/font.h"
#else
#include "platform/null/platform.h"
#include "text/ttf/font.h"
#endif

namespace laque {

Platform* allocAppPlatform() {
#if defined(_WIN32)
    return createWin32Platform();
#elif defined(__EMSCRIPTEN__)
    return createWebPlatform();
#elif defined(__ANDROID__)
    return createAndroidPlatform();
#elif defined(__APPLE__)
    return createMacOSPlatform();
#elif defined(__linux__)
    return createLinuxPlatform();
#else
    return createNullPlatform();
#endif
}

TextEngine* allocAppTextEngine() {
#if defined(_WIN32)
    return createDWriteTextEngine();
#else
    return createTtfTextEngine();
#endif
}

Renderer* allocAppRenderer(Backend b) {
#if defined(_WIN32)
    switch (b) {
    case Backend::D3D11: return createD3D11Renderer();
    case Backend::D3D12: return createD3D12Renderer();
    case Backend::D3D9: return createD3D9Renderer();
    case Backend::OpenGL: return createGLRenderer();
    case Backend::Vulkan: return createVulkanRenderer();
    case Backend::Null: return createNullRenderer();
    case Backend::OpenGLES:
    case Backend::Metal:
    case Backend::WebGL2:
    case Backend::Auto: return nullptr;
    }
#elif defined(__EMSCRIPTEN__)
    if (b == Backend::WebGL2) return createWebGL2Renderer();
    if (b == Backend::Null) return createNullRenderer();
#elif defined(__ANDROID__)
    if (b == Backend::OpenGLES) return createGLESRenderer();
    if (b == Backend::Vulkan) return createVulkanRenderer();
    if (b == Backend::Null) return createNullRenderer();
#elif defined(__APPLE__)
    if (b == Backend::Metal) return createMetalRenderer();
    if (b == Backend::OpenGL) return createMacOSGLRenderer();
    if (b == Backend::Vulkan) return createVulkanRenderer();
    if (b == Backend::Null) return createNullRenderer();
#elif defined(__linux__)
    if (b == Backend::OpenGL) return linuxIsWayland() ? createWaylandGLRenderer() : createLinuxGLRenderer();
    if (b == Backend::Vulkan) return createVulkanRenderer();
    if (b == Backend::Null) return createNullRenderer();
#else
    if (b == Backend::Null || b == Backend::Auto) return createNullRenderer();
#endif
    return nullptr;
}

#if defined(__EMSCRIPTEN__)
namespace {
struct WebTickCtx {
    std::function<void()> tick;
};
void webTickThunk(void* u) {
    static_cast<WebTickCtx*>(u)->tick();
}
}
void runWebMainLoop(std::function<void()> tick) {
    static WebTickCtx ctx{};
    ctx.tick = std::move(tick);
    emscripten_set_main_loop_arg(webTickThunk, &ctx, 0, 1);
}
#endif

}

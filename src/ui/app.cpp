#include <app.h>
#include <backend.h>
#include <chrono>

#include "render/registry.h"
#if defined(_WIN32)
#include "platform/win32/internal.h"
#include "text/dwrite/internal.h"
#elif defined(__linux__)
#include "platform/linux/platform.h"
#include "platform/null/platform.h"
#else
#include "platform/null/platform.h"
#endif

namespace laque {

struct App::Impl {
    AppConfig config{};
    Backend activeBackend = Backend::Null;
    Platform* platform = nullptr;
    Renderer* renderer = nullptr;
    TextEngine* text = nullptr;
    Context* ctx = nullptr;
    f64 lastTime = 0.0;
    f32 resizeBorder = 6.0f;

    static HitZone hitTestCb(void* user, f32 x, f32 y) {
        Impl* self = static_cast<Impl*>(user);
        if (!self->ctx || !self->config.frameless) return HitZone::Client;
        f32 border = self->platform->isMaximized() ? 0.0f : self->resizeBorder;
        return self->ctx->hitTestWindow(x, y, border);
    }
};

App::App() : m_impl(new Impl()) {}
App::~App() {
    shutdown();
    delete m_impl;
    m_impl = nullptr;
}

bool App::init(const AppConfig& config) {
    Impl& s = *m_impl;
    s.config = config;
    s.resizeBorder = config.resizeBorder;

#if defined(_WIN32)
    s.platform = createWin32Platform();
    s.text = createDWriteTextEngine();
#elif defined(__linux__)
    s.platform = createLinuxPlatform();
    s.text = createNullTextEngine();
#else
    s.platform = createNullPlatform();
    s.text = createNullTextEngine();
#endif

    WindowDesc wd{};
    wd.title = config.title;
    wd.width = config.width;
    wd.height = config.height;
    wd.minWidth = config.minWidth;
    wd.minHeight = config.minHeight;
    wd.frameless = config.frameless;
    wd.darkTitlebar = config.darkTitlebar;
    wd.resizable = config.resizable && !config.overlay;
    wd.overlay = config.overlay;
    wd.alwaysOnTop = config.alwaysOnTop;
    wd.clickThrough = config.clickThrough;
    wd.startMaximized = config.startMaximized;

    if (!s.platform->create(wd)) return false;
    Vec2 sz = s.platform->clientSize();
    f32 dpi = s.platform->dpiScale();
    if (!s.text->init(dpi)) return false;
    auto tryCreate = [&](Backend b) -> bool {
        Renderer* r = nullptr;
#if defined(_WIN32)
        switch (b) {
        case Backend::D3D11: r = createD3D11Renderer(); break;
        case Backend::D3D12: r = createD3D12Renderer(); break;
        case Backend::D3D9: r = createD3D9Renderer(); break;
        case Backend::OpenGL: r = createGLRenderer(); break;
        case Backend::Vulkan: r = createVulkanRenderer(); break;
        case Backend::Null: r = createNullRenderer(); break;
        case Backend::Auto: break;
        }
#else
        if (b == Backend::Null || b == Backend::Auto) r = createNullRenderer();
#endif
        if (!r) return false;
        if (!r->init(s.platform->nativeHandle(), static_cast<u32>(sz.x), static_cast<u32>(sz.y), config.overlay)) {
            r->shutdown();
            delete r;
            return false;
        }
        s.renderer = r;
        s.activeBackend = b;
        return true;
    };

    bool renOk = false;
    if (config.backend == Backend::Auto) {
        const Backend order[] = { Backend::D3D11, Backend::OpenGL, Backend::D3D12, Backend::D3D9, Backend::Vulkan, Backend::Null };
        for (Backend b : order) {
            if (tryCreate(b)) { renOk = true; break; }
        }
    } else {
        renOk = tryCreate(config.backend);
    }
    if (!renOk) return false;

    s.ctx = new Context(*s.platform, *s.renderer, *s.text);
    s.platform->setHitTest(&Impl::hitTestCb, &s);
    s.lastTime = s.platform->timeSeconds();
    return true;
}

void App::shutdown() {
    Impl& s = *m_impl;
    if (s.ctx) {
        delete s.ctx;
        s.ctx = nullptr;
    }
    if (s.renderer) {
        s.renderer->shutdown();
        delete s.renderer;
        s.renderer = nullptr;
    }
    if (s.text) {
        s.text->shutdown();
        delete s.text;
        s.text = nullptr;
    }
    if (s.platform) {
        s.platform->destroy();
        delete s.platform;
        s.platform = nullptr;
    }
}

Context& App::context() { return *m_impl->ctx; }
Platform& App::platform() { return *m_impl->platform; }
Renderer& App::renderer() { return *m_impl->renderer; }
Backend App::activeBackend() const { return m_impl->activeBackend; }

void App::renderFrame(const std::function<void(Context&)>& build) {
    Impl& s = *m_impl;
    Event evBuf[64];
    while (u32 n = s.platform->popEvents(evBuf, 64)) {
        for (u32 i = 0; i < n; ++i) {
            if (evBuf[i].kind == EventKind::Resize) {
                s.renderer->resize(static_cast<u32>(evBuf[i].x), static_cast<u32>(evBuf[i].y));
            }
            s.ctx->pushEvent(evBuf[i]);
        }
    }

    f64 now = s.platform->timeSeconds();
    f32 dt = static_cast<f32>(now - s.lastTime);
    if (dt <= 0.0001f) dt = 1.0f / 60.0f;
    if (dt > 0.1f) dt = 0.1f;
    s.lastTime = now;

    Vec2 sz = s.platform->clientSize();
    f32 dpi = s.platform->dpiScale();
    if (sz.x < 1.0f || sz.y < 1.0f) return;

    s.ctx->beginFrame(sz.x / dpi, sz.y / dpi, dpi, dt);
    build(*s.ctx);
    s.ctx->endFrame();

    s.renderer->render(s.ctx->drawList());
    if (s.text->atlasDirty()) s.text->clearAtlasDirty();
    s.renderer->present(s.config.vsync);
}

void App::run(const std::function<void(Context&)>& build) {
    Impl& s = *m_impl;
    renderFrame(build);
    while (!s.platform->shouldClose()) {
        if (s.ctx->needsRedraw()) {
            s.platform->pollEvents();
        } else {
            s.platform->waitEvents(250);
        }
        if (s.platform->shouldClose()) break;
        renderFrame(build);
    }
}

bool App::captureFrame(const std::function<void(Context&)>& build, Str path) {
    Impl& s = *m_impl;
    Event evBuf[64];
    while (u32 n = s.platform->popEvents(evBuf, 64)) {
        for (u32 i = 0; i < n; ++i) {
            if (evBuf[i].kind == EventKind::Resize) {
                s.renderer->resize(static_cast<u32>(evBuf[i].x), static_cast<u32>(evBuf[i].y));
            }
            s.ctx->pushEvent(evBuf[i]);
        }
    }
    Vec2 sz = s.platform->clientSize();
    f32 dpi = s.platform->dpiScale();
    if (sz.x < 1.0f || sz.y < 1.0f) return false;
    s.ctx->beginFrame(sz.x / dpi, sz.y / dpi, dpi, 1.0f / 60.0f);
    build(*s.ctx);
    s.ctx->endFrame();
    s.renderer->render(s.ctx->drawList());
    if (s.text->atlasDirty()) s.text->clearAtlasDirty();
    bool ok = s.renderer->saveSnapshot(path);
    s.renderer->present(false);
    return ok;
}

bool App::saveSnapshot(Str path) {
    return m_impl->renderer ? m_impl->renderer->saveSnapshot(path) : false;
}

}

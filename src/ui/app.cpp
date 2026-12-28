#include <app.h>
#include <backend.h>
#include <algorithm>
#include <chrono>
#include <vector>

#include "render/registry.h"
#if defined(_WIN32)
#include "platform/win32/internal.h"
#include "text/dwrite/internal.h"
#elif defined(__ANDROID__)
#include "platform/android/platform.h"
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

namespace {

Platform* allocPlatform() {
#if defined(_WIN32)
    return createWin32Platform();
#elif defined(__ANDROID__)
    return createAndroidPlatform();
#elif defined(__linux__)
    return createLinuxPlatform();
#else
    return createNullPlatform();
#endif
}

TextEngine* allocTextEngine() {
#if defined(_WIN32)
    return createDWriteTextEngine();
#else
    return createTtfTextEngine();
#endif
}

Renderer* allocRenderer(Backend b) {
#if defined(_WIN32)
    switch (b) {
    case Backend::D3D11: return createD3D11Renderer();
    case Backend::D3D12: return createD3D12Renderer();
    case Backend::D3D9: return createD3D9Renderer();
    case Backend::OpenGL: return createGLRenderer();
    case Backend::Vulkan: return createVulkanRenderer();
    case Backend::Null: return createNullRenderer();
    case Backend::OpenGLES:
    case Backend::Auto: return nullptr;
    }
#elif defined(__ANDROID__)
    if (b == Backend::OpenGLES) return createGLESRenderer();
    if (b == Backend::Vulkan) return createVulkanRenderer();
    if (b == Backend::Null) return createNullRenderer();
#elif defined(__linux__)
    if (b == Backend::OpenGL) return createLinuxGLRenderer();
    if (b == Backend::Vulkan) return createVulkanRenderer();
    if (b == Backend::Null) return createNullRenderer();
#else
    if (b == Backend::Null || b == Backend::Auto) return createNullRenderer();
#endif
    return nullptr;
}

struct WindowSlot {
    WindowId id = kNoWindow;
    bool frameless = false;
    bool vsync = true;
    bool overlay = false;
    bool ownsText = true;
    bool dirty = true;
    f32 resizeBorder = 6.0f;
    f64 lastTime = 0.0;
    Platform* platform = nullptr;
    Renderer* renderer = nullptr;
    TextEngine* text = nullptr;
    Context* ctx = nullptr;
    std::function<void(Context&)> build;

    static HitZone hitTestCb(void* user, f32 x, f32 y) {
        WindowSlot* self = static_cast<WindowSlot*>(user);
        if (!self->ctx || !self->frameless) return HitZone::Client;
        f32 border = self->platform->isMaximized() ? 0.0f : self->resizeBorder;
        return self->ctx->hitTestWindow(x, y, border);
    }

    void destroyResources() {
        if (ctx) { delete ctx; ctx = nullptr; }
        if (renderer) { renderer->shutdown(); delete renderer; renderer = nullptr; }
        if (text && ownsText) { text->shutdown(); delete text; }
        text = nullptr;
        if (platform) { platform->destroy(); delete platform; platform = nullptr; }
    }

    bool pumpEvents() {
        if (!platform || !renderer || !ctx) return false;
        bool hadResize = false;
        u32 rw = 0, rh = 0;
        bool hadEvents = false;
        Event evBuf[64];
        while (u32 n = platform->popEvents(evBuf, 64)) {
            hadEvents = true;
            for (u32 i = 0; i < n; ++i) {
                if (evBuf[i].kind == EventKind::Resize) {
                    hadResize = true;
                    rw = static_cast<u32>(evBuf[i].x);
                    rh = static_cast<u32>(evBuf[i].y);
                } else if (evBuf[i].kind == EventKind::SurfaceLost) {
                    renderer->suspendSurface();
                } else if (evBuf[i].kind == EventKind::SurfaceCreated) {
                    renderer->recreateSurface(platform->nativeHandle(), static_cast<u32>(evBuf[i].x), static_cast<u32>(evBuf[i].y));
                }
                ctx->pushEvent(evBuf[i]);
            }
        }
        if (hadResize && rw > 0 && rh > 0) {
            renderer->resize(rw, rh);
        }
        if (hadEvents) dirty = true;
        return hadEvents;
    }

    void pumpAndRender(const std::function<void(Context&)>& fn) {
        if (!platform || !renderer || !text || !ctx || !fn) return;
        pumpEvents();
        f64 now = platform->timeSeconds();
        f32 dt = static_cast<f32>(now - lastTime);
        if (dt <= 0.0001f) dt = 1.0f / 60.0f;
        if (dt > 0.1f) dt = 0.1f;
        lastTime = now;

        Vec2 sz = platform->clientSize();
        f32 dpi = platform->dpiScale();
        if (sz.x < 1.0f || sz.y < 1.0f) return;

        ctx->beginFrame(sz.x / dpi, sz.y / dpi, dpi, dt);
        fn(*ctx);
        ctx->endFrame();

        renderer->render(ctx->drawList());
        if (text->atlasDirty()) text->clearAtlasDirty();
        renderer->present(vsync);
        platform->show();
        dirty = false;
    }
};

}

struct App::Impl {
    AppConfig config{};
    Backend activeBackend = Backend::Null;
    WindowSlot main{};
    std::vector<WindowSlot*> extras;
    WindowId nextWindowId = 1;

    WindowSlot* findSlot(WindowId id) {
        if (id == kMainWindow) return main.ctx ? &main : nullptr;
        for (WindowSlot* w : extras) {
            if (w && w->id == id) return w;
        }
        return nullptr;
    }

    const WindowSlot* findSlot(WindowId id) const {
        if (id == kMainWindow) return main.ctx ? &main : nullptr;
        for (const WindowSlot* w : extras) {
            if (w && w->id == id) return w;
        }
        return nullptr;
    }

    bool initSlotRenderer(WindowSlot& slot, Backend pref, bool overlay, Backend& outChosen) {
        Vec2 sz = slot.platform->clientSize();
        auto tryCreate = [&](Backend b) -> bool {
            Renderer* r = allocRenderer(b);
            if (!r) return false;
            if (!r->init(slot.platform->nativeHandle(), static_cast<u32>(sz.x), static_cast<u32>(sz.y), overlay)) {
                r->shutdown();
                delete r;
                return false;
            }
            slot.renderer = r;
            outChosen = b;
            return true;
        };
        if (pref == Backend::Auto) {
#if defined(__ANDROID__)
            const Backend order[] = { Backend::OpenGLES, Backend::Vulkan, Backend::Null };
#elif defined(__linux__)
            const Backend order[] = { Backend::OpenGL, Backend::Vulkan, Backend::Null };
#else
            const Backend order[] = { Backend::D3D11, Backend::OpenGL, Backend::D3D12, Backend::D3D9, Backend::Vulkan, Backend::Null };
#endif
            for (Backend b : order) {
                if (tryCreate(b)) return true;
            }
            return false;
        }
        return tryCreate(pref);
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
    s.main.id = kMainWindow;
    s.main.frameless = config.frameless;
    s.main.vsync = config.vsync;
    s.main.overlay = config.overlay;
    s.main.ownsText = true;
    s.main.dirty = true;
    s.main.resizeBorder = config.resizeBorder;

    s.main.platform = allocPlatform();
    s.main.text = allocTextEngine();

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
    wd.primary = true;

    if (!s.main.platform->create(wd)) return false;
    f32 dpi = s.main.platform->dpiScale();
    if (!s.main.text->init(dpi)) return false;
    if (!s.initSlotRenderer(s.main, config.backend, config.overlay, s.activeBackend)) return false;

    s.main.ctx = new Context(*s.main.platform, *s.main.renderer, *s.main.text);
    s.main.platform->setHitTest(&WindowSlot::hitTestCb, &s.main);
    s.main.lastTime = s.main.platform->timeSeconds();
    return true;
}

void App::shutdown() {
    Impl& s = *m_impl;
    for (WindowSlot* w : s.extras) {
        if (!w) continue;
        w->destroyResources();
        delete w;
    }
    s.extras.clear();
    s.main.destroyResources();
}

Context& App::context() { return *m_impl->main.ctx; }
Platform& App::platform() { return *m_impl->main.platform; }
Renderer& App::renderer() { return *m_impl->main.renderer; }
Backend App::activeBackend() const { return m_impl->activeBackend; }

WindowId App::createWindow(const WindowDesc& desc, const std::function<void(Context&)>& build) {
    Impl& s = *m_impl;
    WindowSlot* slot = new WindowSlot();
    slot->id = s.nextWindowId++;
    slot->frameless = desc.frameless;
    slot->vsync = false;
    slot->overlay = desc.overlay;
    slot->dirty = true;
    slot->resizeBorder = s.config.resizeBorder;
    slot->build = build;

    WindowDesc wd = desc;
    wd.primary = false;

    slot->platform = allocPlatform();
    if (!slot->platform->create(wd)) {
        slot->destroyResources();
        delete slot;
        return kNoWindow;
    }
    if (s.main.text) {
        slot->text = s.main.text;
        slot->ownsText = false;
    } else {
        slot->text = allocTextEngine();
        slot->ownsText = true;
        if (!slot->text->init(slot->platform->dpiScale())) {
            slot->destroyResources();
            delete slot;
            return kNoWindow;
        }
    }

    Vec2 sz = slot->platform->clientSize();
    if (s.main.renderer) {
        slot->renderer = s.main.renderer->createChild(
            slot->platform->nativeHandle(),
            static_cast<u32>(sz.x),
            static_cast<u32>(sz.y),
            desc.overlay);
    }
    if (!slot->renderer) {
        Backend chosen = s.activeBackend;
        if (!s.initSlotRenderer(*slot, s.activeBackend, desc.overlay, chosen)) {
            if (!s.initSlotRenderer(*slot, Backend::Null, desc.overlay, chosen)) {
                slot->destroyResources();
                delete slot;
                return kNoWindow;
            }
        }
    }

    slot->ctx = new Context(*slot->platform, *slot->renderer, *slot->text);
    if (s.main.ctx) {
        slot->ctx->setTheme(s.main.ctx->theme());
    }
    slot->platform->setHitTest(&WindowSlot::hitTestCb, slot);
    slot->lastTime = slot->platform->timeSeconds();
    s.extras.push_back(slot);
    return slot->id;
}

bool App::destroyWindow(WindowId id) {
    Impl& s = *m_impl;
    if (id == kMainWindow) {
        shutdown();
        return true;
    }
    for (size_t i = 0; i < s.extras.size(); ++i) {
        if (s.extras[i] && s.extras[i]->id == id) {
            s.extras[i]->destroyResources();
            delete s.extras[i];
            s.extras.erase(s.extras.begin() + static_cast<ptrdiff_t>(i));
            return true;
        }
    }
    return false;
}

bool App::hasWindow(WindowId id) const {
    return m_impl->findSlot(id) != nullptr;
}

u32 App::windowCount() const {
    u32 n = m_impl->main.ctx ? 1u : 0u;
    return n + static_cast<u32>(m_impl->extras.size());
}

WindowId App::focusedWindow() const {
    const Impl& s = *m_impl;
    for (const WindowSlot* w : s.extras) {
        if (w && w->platform && w->platform->isFocused()) return w->id;
    }
    if (s.main.platform && s.main.platform->isFocused()) return kMainWindow;
    return kNoWindow;
}

Context* App::windowContext(WindowId id) {
    WindowSlot* w = m_impl->findSlot(id);
    return w ? w->ctx : nullptr;
}

Platform* App::windowPlatform(WindowId id) {
    WindowSlot* w = m_impl->findSlot(id);
    return w ? w->platform : nullptr;
}

Renderer* App::windowRenderer(WindowId id) {
    WindowSlot* w = m_impl->findSlot(id);
    return w ? w->renderer : nullptr;
}

void App::setWindowBuild(WindowId id, const std::function<void(Context&)>& build) {
    if (WindowSlot* w = m_impl->findSlot(id)) {
        w->build = build;
        w->dirty = true;
    }
}

bool App::renderWindow(WindowId id, const std::function<void(Context&)>& build) {
    WindowSlot* w = m_impl->findSlot(id);
    if (!w) return false;
    w->pumpAndRender(build);
    return true;
}

bool App::renderWindow(WindowId id) {
    WindowSlot* w = m_impl->findSlot(id);
    if (!w || !w->build) return false;
    w->pumpAndRender(w->build);
    return true;
}

void App::renderFrame(const std::function<void(Context&)>& build) {
    m_impl->main.pumpAndRender(build);
}

void App::run(const std::function<void(Context&)>& build) {
    Impl& s = *m_impl;
    s.main.pumpAndRender(build);
    while (s.main.platform && !s.main.platform->shouldClose()) {
        bool mainNeed = s.main.dirty || (s.main.ctx && s.main.ctx->needsRedraw());
        bool anyNeed = mainNeed;
        u32 waitMs = s.main.ctx ? s.main.ctx->nextWakeMs(500u) : 500u;
        for (WindowSlot* w : s.extras) {
            if (!w || !w->ctx) continue;
            if (w->dirty || w->ctx->needsRedraw()) anyNeed = true;
            u32 wm = w->ctx->nextWakeMs(500u);
            if (wm < waitMs) waitMs = wm;
        }
        if (anyNeed) {
            s.main.platform->pollEvents();
        } else {
            s.main.platform->waitEvents(waitMs);
        }
        if (s.main.platform->shouldClose()) break;

        bool mainEv = s.main.pumpEvents();
        if (mainEv || mainNeed || (s.main.ctx && s.main.ctx->needsRedraw()) || (s.main.ctx && s.main.ctx->nextWakeMs(1u) == 0u)) {
            s.main.pumpAndRender(build);
        }

        for (size_t i = 0; i < s.extras.size();) {
            WindowSlot* w = s.extras[i];
            if (!w || !w->platform || w->platform->shouldClose()) {
                if (w) { w->destroyResources(); delete w; }
                s.extras.erase(s.extras.begin() + static_cast<ptrdiff_t>(i));
                continue;
            }
            bool ev = w->pumpEvents();
            if (w->build && (ev || w->dirty || (w->ctx && w->ctx->needsRedraw()) || (w->ctx && w->ctx->nextWakeMs(1u) == 0u))) {
                w->pumpAndRender(w->build);
            }
            ++i;
        }
    }
}

bool App::captureFrame(const std::function<void(Context&)>& build, Str path) {
    Impl& s = *m_impl;
    s.main.pumpEvents();
    Vec2 sz = s.main.platform->clientSize();
    f32 dpi = s.main.platform->dpiScale();
    if (sz.x < 1.0f || sz.y < 1.0f) return false;
    s.main.ctx->beginFrame(sz.x / dpi, sz.y / dpi, dpi, 1.0f / 60.0f);
    build(*s.main.ctx);
    s.main.ctx->endFrame();
    s.main.renderer->render(s.main.ctx->drawList());
    if (s.main.text->atlasDirty()) s.main.text->clearAtlasDirty();
    bool ok = s.main.renderer->saveSnapshot(path);
    s.main.renderer->present(false);
    return ok;
}

bool App::saveSnapshot(Str path) {
    return m_impl->main.renderer ? m_impl->main.renderer->saveSnapshot(path) : false;
}

}

#if defined(__ANDROID__)

#include "platform/android/jni.h"
#include "platform/android/platform.h"
#include <android/configuration.h>
#include <android/input.h>
#include <android/keycodes.h>
#include <android/looper.h>
#include <android/native_activity.h>
#include <android/native_window.h>
#include <jni.h>
#include <time.h>
#include <mutex>
#include <string>
#include <vector>

namespace laque {

namespace {

f64 monotonicSec() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<f64>(ts.tv_sec) + static_cast<f64>(ts.tv_nsec) * 1e-9;
}

Key mapAndroidKey(int32_t kc) {
    if (kc >= AKEYCODE_A && kc <= AKEYCODE_Z) {
        return static_cast<Key>(static_cast<u16>(Key::A) + static_cast<u16>(kc - AKEYCODE_A));
    }
    if (kc >= AKEYCODE_0 && kc <= AKEYCODE_9) {
        return static_cast<Key>(static_cast<u16>(Key::D0) + static_cast<u16>(kc - AKEYCODE_0));
    }
    switch (kc) {
    case AKEYCODE_ESCAPE: case AKEYCODE_BACK: return Key::Escape;
    case AKEYCODE_ENTER: case AKEYCODE_NUMPAD_ENTER: return Key::Enter;
    case AKEYCODE_TAB: return Key::Tab;
    case AKEYCODE_DEL: return Key::Backspace;
    case AKEYCODE_FORWARD_DEL: return Key::Delete;
    case AKEYCODE_SPACE: return Key::Space;
    case AKEYCODE_DPAD_LEFT: return Key::Left;
    case AKEYCODE_DPAD_RIGHT: return Key::Right;
    case AKEYCODE_DPAD_UP: return Key::Up;
    case AKEYCODE_DPAD_DOWN: return Key::Down;
    case AKEYCODE_MOVE_HOME: return Key::Home;
    case AKEYCODE_MOVE_END: return Key::End;
    case AKEYCODE_PAGE_UP: return Key::PageUp;
    case AKEYCODE_PAGE_DOWN: return Key::PageDown;
    case AKEYCODE_CTRL_LEFT: case AKEYCODE_CTRL_RIGHT: return Key::Ctrl;
    case AKEYCODE_SHIFT_LEFT: case AKEYCODE_SHIFT_RIGHT: return Key::Shift;
    case AKEYCODE_ALT_LEFT: case AKEYCODE_ALT_RIGHT: return Key::Alt;
    case AKEYCODE_SLASH: return Key::Slash;
    case AKEYCODE_BACKSLASH: return Key::Backslash;
    case AKEYCODE_COMMA: return Key::Comma;
    case AKEYCODE_PERIOD: return Key::Period;
    case AKEYCODE_MINUS: return Key::Minus;
    case AKEYCODE_EQUALS: return Key::Equal;
    default: return Key::None;
    }
}

u8 mapAndroidMods(int32_t meta) {
    u8 m = ModNone;
    if (meta & AMETA_CTRL_ON) m |= ModCtrl;
    if (meta & AMETA_SHIFT_ON) m |= ModShift;
    if (meta & AMETA_ALT_ON) m |= ModAlt;
    if (meta & AMETA_META_ON) m |= ModSuper;
    return m;
}

void toggleSoftKeyboardJni(ANativeActivity* activity, bool show) {
    ajni::setSoftKeyboard(activity, show);
}

struct AndroidSharedState {
    std::mutex mu;
    ANativeActivity* activity = nullptr;
    ANativeWindow* window = nullptr;
    AInputQueue* inputQueue = nullptr;
    AConfiguration* config = nullptr;
    u32 width = 1080;
    u32 height = 2400;
    f32 dpi = 2.75f;
    Pad safeArea{};
    bool closing = false;
    bool paused = false;
    bool focused = true;
    bool surfLost = false;
    std::vector<Event> queue;
};

AndroidSharedState gState;

void pushSharedEvent(const Event& ev) {
    std::lock_guard<std::mutex> lk(gState.mu);
    gState.queue.push_back(ev);
}

void updateDensity() {
    if (!gState.config) return;
    int32_t dens = AConfiguration_getDensity(gState.config);
    if (dens > 0 && dens != ACONFIGURATION_DENSITY_NONE && dens != ACONFIGURATION_DENSITY_ANY) {
        gState.dpi = static_cast<f32>(dens) / 160.0f;
        if (gState.dpi < 0.75f) gState.dpi = 1.0f;
    }
}

void cbDestroy(ANativeActivity*) {
    std::lock_guard<std::mutex> lk(gState.mu);
    gState.closing = true;
    gState.window = nullptr;
    gState.inputQueue = nullptr;
}

void cbPause(ANativeActivity*) {
    gState.paused = true;
    Event ev{}; ev.kind = EventKind::AppPaused;
    pushSharedEvent(ev);
}

void cbResume(ANativeActivity*) {
    gState.paused = false;
    Event ev{}; ev.kind = EventKind::AppResumed;
    pushSharedEvent(ev);
}

void cbFocus(ANativeActivity*, int hasFocus) {
    gState.focused = hasFocus != 0;
    Event ev{};
    ev.kind = hasFocus ? EventKind::FocusGained : EventKind::FocusLost;
    pushSharedEvent(ev);
}

void cbWindowCreated(ANativeActivity*, ANativeWindow* win) {
    std::lock_guard<std::mutex> lk(gState.mu);
    gState.window = win;
    gState.width = static_cast<u32>(ANativeWindow_getWidth(win));
    gState.height = static_cast<u32>(ANativeWindow_getHeight(win));
    gState.surfLost = false;
    Event ev{}; ev.kind = EventKind::SurfaceCreated;
    ev.x = static_cast<f32>(gState.width);
    ev.y = static_cast<f32>(gState.height);
    gState.queue.push_back(ev);
}

void cbWindowDestroyed(ANativeActivity*, ANativeWindow*) {
    std::lock_guard<std::mutex> lk(gState.mu);
    gState.window = nullptr;
    gState.surfLost = true;
    Event ev{}; ev.kind = EventKind::SurfaceLost;
    gState.queue.push_back(ev);
}

void cbWindowResized(ANativeActivity*, ANativeWindow* win) {
    std::lock_guard<std::mutex> lk(gState.mu);
    if (!win) return;
    gState.width = static_cast<u32>(ANativeWindow_getWidth(win));
    gState.height = static_cast<u32>(ANativeWindow_getHeight(win));
    Event ev{}; ev.kind = EventKind::Resize;
    ev.x = static_cast<f32>(gState.width);
    ev.y = static_cast<f32>(gState.height);
    gState.queue.push_back(ev);
}

void cbContentRect(ANativeActivity*, const ARect* rect) {
    if (!rect) return;
    std::lock_guard<std::mutex> lk(gState.mu);
    f32 d = gState.dpi > 0.25f ? gState.dpi : 1.0f;
    f32 l = static_cast<f32>(rect->left) / d;
    f32 t = static_cast<f32>(rect->top) / d;
    f32 r = static_cast<f32>(static_cast<i32>(gState.width) - rect->right) / d;
    f32 b = static_cast<f32>(static_cast<i32>(gState.height) - rect->bottom) / d;
    gState.safeArea = { t > 0.0f ? t : 0.0f, r > 0.0f ? r : 0.0f, b > 0.0f ? b : 0.0f, l > 0.0f ? l : 0.0f };
}

void cbConfigChanged(ANativeActivity* act) {
    if (!act || !gState.config) return;
    AConfiguration_fromAssetManager(gState.config, act->assetManager);
    f32 prev = gState.dpi;
    updateDensity();
    if (gState.dpi != prev) {
        Event ev{}; ev.kind = EventKind::DpiChange; ev.x = gState.dpi;
        pushSharedEvent(ev);
    }
}

void cbInputCreated(ANativeActivity*, AInputQueue* q) {
    std::lock_guard<std::mutex> lk(gState.mu);
    gState.inputQueue = q;
}

void cbInputDestroyed(ANativeActivity*, AInputQueue*) {
    std::lock_guard<std::mutex> lk(gState.mu);
    gState.inputQueue = nullptr;
}

void drainAndroidInput() {
    AInputQueue* q = nullptr;
    f32 d = 1.0f;
    {
        std::lock_guard<std::mutex> lk(gState.mu);
        q = gState.inputQueue;
        d = gState.dpi > 0.25f ? gState.dpi : 1.0f;
    }
    if (!q) return;
    AInputEvent* ae = nullptr;
    while (AInputQueue_getEvent(q, &ae) >= 0) {
        if (AInputQueue_preDispatchEvent(q, ae)) continue;
        int32_t handled = 0;
        int32_t type = AInputEvent_getType(ae);
        if (type == AINPUT_EVENT_TYPE_MOTION) {
            int32_t actionFull = AMotionEvent_getAction(ae);
            int32_t action = actionFull & AMOTION_EVENT_ACTION_MASK;
            size_t pIdx = static_cast<size_t>((actionFull & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
            size_t pCount = AMotionEvent_getPointerCount(ae);
            if (action == AMOTION_EVENT_ACTION_DOWN || action == AMOTION_EVENT_ACTION_POINTER_DOWN) {
                if (pIdx < pCount) {
                    Event ev{};
                    ev.kind = EventKind::TouchDown;
                    ev.pointerId = AMotionEvent_getPointerId(ae, pIdx);
                    ev.x = AMotionEvent_getX(ae, pIdx) / d;
                    ev.y = AMotionEvent_getY(ae, pIdx) / d;
                    ev.pressure = AMotionEvent_getPressure(ae, pIdx);
                    pushSharedEvent(ev);
                    handled = 1;
                }
            } else if (action == AMOTION_EVENT_ACTION_MOVE) {
                for (size_t i = 0; i < pCount; ++i) {
                    Event ev{};
                    ev.kind = EventKind::TouchMove;
                    ev.pointerId = AMotionEvent_getPointerId(ae, i);
                    ev.x = AMotionEvent_getX(ae, i) / d;
                    ev.y = AMotionEvent_getY(ae, i) / d;
                    ev.pressure = AMotionEvent_getPressure(ae, i);
                    pushSharedEvent(ev);
                }
                handled = 1;
            } else if (action == AMOTION_EVENT_ACTION_UP || action == AMOTION_EVENT_ACTION_POINTER_UP || action == AMOTION_EVENT_ACTION_CANCEL) {
                bool cancel = (action == AMOTION_EVENT_ACTION_CANCEL);
                if (cancel) {
                    for (size_t i = 0; i < pCount; ++i) {
                        Event ev{};
                        ev.kind = EventKind::TouchCancel;
                        ev.pointerId = AMotionEvent_getPointerId(ae, i);
                        ev.x = AMotionEvent_getX(ae, i) / d;
                        ev.y = AMotionEvent_getY(ae, i) / d;
                        pushSharedEvent(ev);
                    }
                } else if (pIdx < pCount) {
                    Event ev{};
                    ev.kind = EventKind::TouchUp;
                    ev.pointerId = AMotionEvent_getPointerId(ae, pIdx);
                    ev.x = AMotionEvent_getX(ae, pIdx) / d;
                    ev.y = AMotionEvent_getY(ae, pIdx) / d;
                    pushSharedEvent(ev);
                }
                handled = 1;
            } else if (action == AMOTION_EVENT_ACTION_SCROLL) {
                Event ev{};
                ev.kind = EventKind::MouseWheel;
                ev.dx = AMotionEvent_getAxisValue(ae, AMOTION_EVENT_AXIS_HSCROLL, 0);
                ev.dy = AMotionEvent_getAxisValue(ae, AMOTION_EVENT_AXIS_VSCROLL, 0);
                pushSharedEvent(ev);
                handled = 1;
            }
        } else if (type == AINPUT_EVENT_TYPE_KEY) {
            int32_t act = AKeyEvent_getAction(ae);
            int32_t kc = AKeyEvent_getKeyCode(ae);
            u8 mods = mapAndroidMods(AKeyEvent_getMetaState(ae));
            Key k = mapAndroidKey(kc);
            if (k != Key::None) {
                Event ev{};
                ev.kind = (act == AKEY_EVENT_ACTION_DOWN) ? EventKind::KeyDown : EventKind::KeyUp;
                ev.key = k;
                ev.mods = mods;
                ev.repeat = AKeyEvent_getRepeatCount(ae) > 0;
                pushSharedEvent(ev);
                handled = 1;
            }
        }
        AInputQueue_finishEvent(q, ae, handled);
    }
}

class AndroidPlatform final : public Platform {
public:
    AndroidPlatform() : m_start(monotonicSec()) {}

    bool create(const WindowDesc&) override { return true; }
    void destroy() override {}
    bool shouldClose() const override { return gState.closing; }
    void requestClose() override {
        gState.closing = true;
        if (gState.activity) ANativeActivity_finish(gState.activity);
    }
    void minimize() override {}
    void toggleMaximize() override {}
    bool isMaximized() const override { return true; }
    void pollEvents() override { drainAndroidInput(); }
    void waitEvents(u32 timeoutMs) override {
        drainAndroidInput();
        ALooper_pollOnce(static_cast<int>(timeoutMs), nullptr, nullptr, nullptr);
        drainAndroidInput();
    }
    u32 popEvents(Event* out, u32 capacity) override {
        std::lock_guard<std::mutex> lk(gState.mu);
        u32 n = static_cast<u32>(gState.queue.size());
        if (n > capacity) n = capacity;
        for (u32 i = 0; i < n; ++i) out[i] = gState.queue[i];
        if (n > 0) gState.queue.erase(gState.queue.begin(), gState.queue.begin() + n);
        return n;
    }
    Vec2 clientSize() const override {
        std::lock_guard<std::mutex> lk(gState.mu);
        return { static_cast<f32>(gState.width), static_cast<f32>(gState.height) };
    }
    f32 dpiScale() const override { return gState.dpi; }
    void setCursor(Cursor) override {}
    void setTitle(Str) override {}
    Str clipboard() override {
        std::string s = ajni::getClipboard(gState.activity);
        if (!s.empty()) m_clip = std::move(s);
        return m_clip;
    }
    void setClipboard(Str text) override {
        m_clip.assign(text.data(), text.size());
        ajni::setClipboard(gState.activity, text);
    }
    bool openUrl(Str url) override { return ajni::openUrl(gState.activity, url); }
    void setHitTest(HitTestFn, void*) override {}
    void setOverlayVisible(bool) override {}
    bool isFocused() const override { return gState.focused; }
    bool isMinimized() const override { return gState.paused; }
    bool isKeyDownGlobal(Key) const override { return false; }
    void* nativeHandle() const override { return gState.window; }
    f64 timeSeconds() const override { return monotonicSec() - m_start; }
    void showSoftKeyboard(bool show) override { toggleSoftKeyboardJni(gState.activity, show); }
    Pad safeAreaInsets() const override { return gState.safeArea; }
    bool isTouchDevice() const override { return true; }
    bool surfaceLost() const override { return gState.surfLost; }
    void clearSurfaceLost() override { gState.surfLost = false; }

private:
    f64 m_start = 0.0;
    std::string m_clip;
};

}

void androidBindActivity(void* nativeActivity) {
    ANativeActivity* act = static_cast<ANativeActivity*>(nativeActivity);
    if (!act) return;
    gState.activity = act;
    if (!gState.config) gState.config = AConfiguration_new();
    AConfiguration_fromAssetManager(gState.config, act->assetManager);
    updateDensity();
    act->callbacks->onDestroy = cbDestroy;
    act->callbacks->onPause = cbPause;
    act->callbacks->onResume = cbResume;
    act->callbacks->onWindowFocusChanged = cbFocus;
    act->callbacks->onNativeWindowCreated = cbWindowCreated;
    act->callbacks->onNativeWindowDestroyed = cbWindowDestroyed;
    act->callbacks->onNativeWindowResized = cbWindowResized;
    act->callbacks->onContentRectChanged = cbContentRect;
    act->callbacks->onConfigurationChanged = cbConfigChanged;
    act->callbacks->onInputQueueCreated = cbInputCreated;
    act->callbacks->onInputQueueDestroyed = cbInputDestroyed;
}

void* androidCurrentWindow() {
    std::lock_guard<std::mutex> lk(gState.mu);
    return gState.window;
}

Platform* createAndroidPlatform() {
    return new AndroidPlatform();
}

}

#endif

#if defined(__EMSCRIPTEN__)

#include "platform/web/platform.h"
#include <emscripten.h>
#include <emscripten/html5.h>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace laque {

namespace {

Key domCodeToKey(const char* code) {
    if (!code) return Key::None;
    if (std::strcmp(code, "Escape") == 0) return Key::Escape;
    if (std::strcmp(code, "Enter") == 0 || std::strcmp(code, "NumpadEnter") == 0) return Key::Enter;
    if (std::strcmp(code, "Tab") == 0) return Key::Tab;
    if (std::strcmp(code, "Backspace") == 0) return Key::Backspace;
    if (std::strcmp(code, "Delete") == 0) return Key::Delete;
    if (std::strcmp(code, "Space") == 0) return Key::Space;
    if (std::strcmp(code, "ArrowLeft") == 0) return Key::Left;
    if (std::strcmp(code, "ArrowRight") == 0) return Key::Right;
    if (std::strcmp(code, "ArrowUp") == 0) return Key::Up;
    if (std::strcmp(code, "ArrowDown") == 0) return Key::Down;
    if (std::strcmp(code, "Home") == 0) return Key::Home;
    if (std::strcmp(code, "End") == 0) return Key::End;
    if (std::strcmp(code, "PageUp") == 0) return Key::PageUp;
    if (std::strcmp(code, "PageDown") == 0) return Key::PageDown;
    if (std::strcmp(code, "Backslash") == 0) return Key::Backslash;
    if (std::strcmp(code, "Minus") == 0) return Key::Minus;
    if (std::strcmp(code, "Equal") == 0) return Key::Equal;
    if (std::strcmp(code, "Slash") == 0) return Key::Slash;
    if (std::strcmp(code, "Comma") == 0) return Key::Comma;
    if (std::strcmp(code, "Period") == 0) return Key::Period;
    if (std::strncmp(code, "Key", 3) == 0 && code[3] >= 'A' && code[3] <= 'Z' && code[4] == 0) {
        return static_cast<Key>(static_cast<u16>(Key::A) + (code[3] - 'A'));
    }
    if (std::strncmp(code, "Digit", 5) == 0 && code[5] >= '0' && code[5] <= '9' && code[6] == 0) {
        return static_cast<Key>(static_cast<u16>(Key::D0) + (code[5] - '0'));
    }
    if (code[0] == 'F' && code[1] >= '1' && code[1] <= '9') {
        if (code[2] == 0) return static_cast<Key>(static_cast<u16>(Key::F1) + (code[1] - '1'));
        if (code[1] == '1' && code[2] >= '0' && code[2] <= '2' && code[3] == 0) {
            return static_cast<Key>(static_cast<u16>(Key::F10) + (code[2] - '0'));
        }
    }
    return Key::None;
}

u32 decodeFirstUtf8(const char* s) {
    if (!s || !s[0]) return 0;
    const unsigned char c0 = static_cast<unsigned char>(s[0]);
    if (c0 < 0x80u) return s[1] == 0 ? static_cast<u32>(c0) : 0u;
    if ((c0 & 0xE0u) == 0xC0u && s[1] && s[2] == 0) {
        return ((static_cast<u32>(c0 & 0x1Fu)) << 6) | static_cast<u32>(static_cast<unsigned char>(s[1]) & 0x3Fu);
    }
    if ((c0 & 0xF0u) == 0xE0u && s[1] && s[2] && s[3] == 0) {
        return ((static_cast<u32>(c0 & 0x0Fu)) << 12) |
               ((static_cast<u32>(static_cast<unsigned char>(s[1]) & 0x3Fu)) << 6) |
               static_cast<u32>(static_cast<unsigned char>(s[2]) & 0x3Fu);
    }
    if ((c0 & 0xF8u) == 0xF0u && s[1] && s[2] && s[3] && s[4] == 0) {
        return ((static_cast<u32>(c0 & 0x07u)) << 18) |
               ((static_cast<u32>(static_cast<unsigned char>(s[1]) & 0x3Fu)) << 12) |
               ((static_cast<u32>(static_cast<unsigned char>(s[2]) & 0x3Fu)) << 6) |
               static_cast<u32>(static_cast<unsigned char>(s[3]) & 0x3Fu);
    }
    return 0;
}

u8 emMods(bool shift, bool ctrl, bool alt) {
    u8 m = ModNone;
    if (shift) m |= ModShift;
    if (ctrl) m |= ModCtrl;
    if (alt) m |= ModAlt;
    return m;
}

EM_JS(void, laqueWebOpenUrl, (const char* url), {
    window.open(UTF8ToString(url), "_blank", "noopener");
});

EM_JS(void, laqueWebSetTitle, (const char* title), {
    document.title = UTF8ToString(title);
});

EM_JS(void, laqueWebSetCursor, (const char* name), {
    var c = document.getElementById("canvas");
    if (c) c.style.cursor = UTF8ToString(name);
});

EM_JS(void, laqueWebFocusCanvas, (), {
    var c = document.getElementById("canvas");
    if (c) c.focus();
});

EM_JS(void, laqueWebWriteClip, (const char* text), {
    var s = UTF8ToString(text);
    if (navigator.clipboard && navigator.clipboard.writeText) {
        navigator.clipboard.writeText(s).catch(function() {});
    }
});

class WebPlatform final : public Platform {
public:
    bool create(const WindowDesc& desc) override {
        m_start = emscripten_get_now() * 0.001;
        laqueWebSetTitle(std::string(desc.title).c_str());
        updateSize();
        emscripten_set_mousemove_callback("#canvas", this, EM_TRUE, onMouseMove);
        emscripten_set_mousedown_callback("#canvas", this, EM_TRUE, onMouseDown);
        emscripten_set_mouseup_callback("#canvas", this, EM_TRUE, onMouseUp);
        emscripten_set_wheel_callback("#canvas", this, EM_TRUE, onWheel);
        emscripten_set_touchstart_callback("#canvas", this, EM_TRUE, onTouchStart);
        emscripten_set_touchmove_callback("#canvas", this, EM_TRUE, onTouchMove);
        emscripten_set_touchend_callback("#canvas", this, EM_TRUE, onTouchEnd);
        emscripten_set_touchcancel_callback("#canvas", this, EM_TRUE, onTouchEnd);
        emscripten_set_keydown_callback(EMSCRIPTEN_EVENT_TARGET_DOCUMENT, this, EM_TRUE, onKeyDown);
        emscripten_set_keyup_callback(EMSCRIPTEN_EVENT_TARGET_DOCUMENT, this, EM_TRUE, onKeyUp);
        emscripten_set_resize_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, this, EM_FALSE, onResize);
        return true;
    }
    void destroy() override {}
    bool shouldClose() const override { return m_closed; }
    void requestClose() override { m_closed = true; }
    void minimize() override {}
    void toggleMaximize() override {}
    bool isMaximized() const override { return false; }
    void pollEvents() override {}
    void waitEvents(u32) override {}
    u32 popEvents(Event* out, u32 capacity) override {
        u32 n = static_cast<u32>(m_events.size());
        if (n > capacity) n = capacity;
        for (u32 i = 0; i < n; ++i) out[i] = m_events[i];
        if (n > 0) m_events.erase(m_events.begin(), m_events.begin() + n);
        return n;
    }
    Vec2 clientSize() const override { return { static_cast<f32>(m_w), static_cast<f32>(m_h) }; }
    f32 dpiScale() const override { return m_dpi; }
    void setCursor(Cursor c) override {
        switch (c) {
        case Cursor::Arrow: laqueWebSetCursor("default"); break;
        case Cursor::Hand: laqueWebSetCursor("pointer"); break;
        case Cursor::IBeam: laqueWebSetCursor("text"); break;
        case Cursor::ResizeEW: laqueWebSetCursor("ew-resize"); break;
        case Cursor::ResizeNS: laqueWebSetCursor("ns-resize"); break;
        case Cursor::ResizeNWSE: laqueWebSetCursor("nwse-resize"); break;
        case Cursor::ResizeNESW: laqueWebSetCursor("nesw-resize"); break;
        }
    }
    void setTitle(Str title) override { laqueWebSetTitle(std::string(title).c_str()); }
    Str clipboard() override { return m_clip; }
    void setClipboard(Str text) override {
        m_clip.assign(text.data(), text.size());
        laqueWebWriteClip(m_clip.c_str());
    }
    void setHitTest(HitTestFn, void*) override {}
    void setOverlayVisible(bool) override {}
    bool isKeyDownGlobal(Key) const override { return false; }
    void* nativeHandle() const override { return const_cast<char*>("#canvas"); }
    f64 timeSeconds() const override { return emscripten_get_now() * 0.001 - m_start; }
    bool openUrl(Str url) override { laqueWebOpenUrl(std::string(url).c_str()); return true; }
    bool isTouchDevice() const override { return m_sawTouch; }

private:
    void updateSize() {
        double dpr = emscripten_get_device_pixel_ratio();
        m_dpi = dpr >= 0.5 && dpr <= 4.0 ? static_cast<f32>(dpr) : 1.0f;
        double cw = 1280.0, ch = 800.0;
        emscripten_get_element_css_size("#canvas", &cw, &ch);
        if (cw < 1.0) cw = 1280.0;
        if (ch < 1.0) ch = 800.0;
        m_w = static_cast<u32>(std::max(1.0, std::floor(cw * m_dpi + 0.5)));
        m_h = static_cast<u32>(std::max(1.0, std::floor(ch * m_dpi + 0.5)));
        emscripten_set_canvas_element_size("#canvas", static_cast<int>(m_w), static_cast<int>(m_h));
    }
    static EM_BOOL onMouseMove(int, const EmscriptenMouseEvent* e, void* u) {
        auto* s = static_cast<WebPlatform*>(u);
        Event ev{}; ev.kind = EventKind::MouseMove;
        ev.x = static_cast<f32>(e->targetX) * s->m_dpi;
        ev.y = static_cast<f32>(e->targetY) * s->m_dpi;
        ev.mods = emMods(e->shiftKey, e->ctrlKey || e->metaKey, e->altKey);
        s->m_events.push_back(ev);
        return EM_TRUE;
    }
    static EM_BOOL onMouseDown(int, const EmscriptenMouseEvent* e, void* u) {
        auto* s = static_cast<WebPlatform*>(u);
        laqueWebFocusCanvas();
        Event ev{}; ev.kind = EventKind::MouseDown;
        ev.x = static_cast<f32>(e->targetX) * s->m_dpi;
        ev.y = static_cast<f32>(e->targetY) * s->m_dpi;
        ev.button = e->button == 2 ? MouseBtn::Right : (e->button == 1 ? MouseBtn::Middle : MouseBtn::Left);
        ev.mods = emMods(e->shiftKey, e->ctrlKey || e->metaKey, e->altKey);
        s->m_events.push_back(ev);
        return EM_TRUE;
    }
    static EM_BOOL onMouseUp(int, const EmscriptenMouseEvent* e, void* u) {
        auto* s = static_cast<WebPlatform*>(u);
        Event ev{}; ev.kind = EventKind::MouseUp;
        ev.x = static_cast<f32>(e->targetX) * s->m_dpi;
        ev.y = static_cast<f32>(e->targetY) * s->m_dpi;
        ev.button = e->button == 2 ? MouseBtn::Right : (e->button == 1 ? MouseBtn::Middle : MouseBtn::Left);
        ev.mods = emMods(e->shiftKey, e->ctrlKey || e->metaKey, e->altKey);
        s->m_events.push_back(ev);
        return EM_TRUE;
    }
    static EM_BOOL onWheel(int, const EmscriptenWheelEvent* e, void* u) {
        auto* s = static_cast<WebPlatform*>(u);
        f32 scale = e->deltaMode == 1 ? 0.8f : (e->deltaMode == 2 ? 4.0f : 0.025f);
        Event ev{}; ev.kind = EventKind::MouseWheel;
        ev.x = static_cast<f32>(e->mouse.targetX) * s->m_dpi;
        ev.y = static_cast<f32>(e->mouse.targetY) * s->m_dpi;
        ev.dx = static_cast<f32>(-e->deltaX) * scale;
        ev.dy = static_cast<f32>(-e->deltaY) * scale;
        s->m_events.push_back(ev);
        return EM_TRUE;
    }
    static void pushTouch(WebPlatform* s, EventKind kind, const EmscriptenTouchEvent* e) {
        s->m_sawTouch = true;
        for (int i = 0; i < e->numTouches; ++i) {
            const auto& tp = e->touches[i];
            if (!tp.isChanged) continue;
            Event ev{}; ev.kind = kind;
            ev.x = static_cast<f32>(tp.targetX) * s->m_dpi;
            ev.y = static_cast<f32>(tp.targetY) * s->m_dpi;
            ev.pointerId = static_cast<i32>(tp.identifier);
            ev.pressure = 1.0f;
            s->m_events.push_back(ev);
        }
    }
    static EM_BOOL onTouchStart(int, const EmscriptenTouchEvent* e, void* u) {
        pushTouch(static_cast<WebPlatform*>(u), EventKind::TouchDown, e);
        return EM_TRUE;
    }
    static EM_BOOL onTouchMove(int, const EmscriptenTouchEvent* e, void* u) {
        pushTouch(static_cast<WebPlatform*>(u), EventKind::TouchMove, e);
        return EM_TRUE;
    }
    static EM_BOOL onTouchEnd(int type, const EmscriptenTouchEvent* e, void* u) {
        EventKind k = (type == EMSCRIPTEN_EVENT_TOUCHCANCEL) ? EventKind::TouchCancel : EventKind::TouchUp;
        pushTouch(static_cast<WebPlatform*>(u), k, e);
        return EM_TRUE;
    }
    static EM_BOOL onKeyDown(int, const EmscriptenKeyboardEvent* e, void* u) {
        auto* s = static_cast<WebPlatform*>(u);
        u8 mods = emMods(e->shiftKey, e->ctrlKey || e->metaKey, e->altKey);
        Key k = domCodeToKey(e->code);
        if (k != Key::None) {
            Event ev{}; ev.kind = EventKind::KeyDown; ev.key = k; ev.mods = mods; ev.repeat = e->repeat != 0;
            s->m_events.push_back(ev);
        }
        if ((mods & (ModCtrl | ModAlt)) == 0) {
            u32 cp = decodeFirstUtf8(e->key);
            if (cp >= 32u) {
                Event te{}; te.kind = EventKind::TextInput; te.codepoint = cp;
                s->m_events.push_back(te);
            }
        }
        if (k == Key::Tab || k == Key::Backspace || k == Key::Space ||
            k == Key::Left || k == Key::Right || k == Key::Up || k == Key::Down ||
            ((mods & ModCtrl) != 0 && (k == Key::K || k == Key::P || k == Key::S || k == Key::B || k == Key::J))) {
            return EM_TRUE;
        }
        return EM_FALSE;
    }
    static EM_BOOL onKeyUp(int, const EmscriptenKeyboardEvent* e, void* u) {
        auto* s = static_cast<WebPlatform*>(u);
        Key k = domCodeToKey(e->code);
        if (k != Key::None) {
            Event ev{}; ev.kind = EventKind::KeyUp; ev.key = k;
            ev.mods = emMods(e->shiftKey, e->ctrlKey || e->metaKey, e->altKey);
            s->m_events.push_back(ev);
        }
        return EM_FALSE;
    }
    static EM_BOOL onResize(int, const EmscriptenUiEvent*, void* u) {
        auto* s = static_cast<WebPlatform*>(u);
        s->updateSize();
        Event ev{}; ev.kind = EventKind::Resize; ev.x = static_cast<f32>(s->m_w); ev.y = static_cast<f32>(s->m_h);
        s->m_events.push_back(ev);
        return EM_TRUE;
    }

    u32 m_w = 1280, m_h = 800;
    f32 m_dpi = 1.0f;
    f64 m_start = 0.0;
    bool m_closed = false;
    bool m_sawTouch = false;
    std::string m_clip;
    std::vector<Event> m_events;
};

}

Platform* createWebPlatform() { return new WebPlatform(); }

}

#endif

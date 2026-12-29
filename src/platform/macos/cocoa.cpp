#if defined(__APPLE__)

#include "platform/macos/objc.h"
#include "platform/macos/platform.h"
#include <dlfcn.h>
#include <time.h>
#include <string>
#include <vector>

namespace laque {

namespace {

constexpr uint64_t kMaskTitled = 1ull << 0;
constexpr uint64_t kMaskClosable = 1ull << 1;
constexpr uint64_t kMaskMiniaturizable = 1ull << 2;
constexpr uint64_t kMaskResizable = 1ull << 3;
constexpr uint64_t kMaskBorderless = 0ull;
constexpr uint64_t kMaskFullSizeContent = 1ull << 15;
constexpr uint64_t kBackingBuffered = 2ull;
constexpr uint64_t kEventAnyMask = ~0ull;
constexpr int64_t kModShift = 1ll << 17;
constexpr int64_t kModControl = 1ll << 18;
constexpr int64_t kModOption = 1ll << 19;
constexpr int64_t kModCommand = 1ll << 20;

constexpr uint64_t kEvLeftDown = 1;
constexpr uint64_t kEvLeftUp = 2;
constexpr uint64_t kEvRightDown = 3;
constexpr uint64_t kEvRightUp = 4;
constexpr uint64_t kEvMouseMoved = 5;
constexpr uint64_t kEvLeftDrag = 6;
constexpr uint64_t kEvRightDrag = 7;
constexpr uint64_t kEvKeyDown = 10;
constexpr uint64_t kEvKeyUp = 11;
constexpr uint64_t kEvFlagsChanged = 12;
constexpr uint64_t kEvScrollWheel = 22;
constexpr uint64_t kEvOtherDown = 25;
constexpr uint64_t kEvOtherUp = 26;
constexpr uint64_t kEvOtherDrag = 27;

f64 macNowSec() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<f64>(ts.tv_sec) + static_cast<f64>(ts.tv_nsec) * 1e-9;
}

Key macKeyToKey(uint16_t kc) {
    switch (kc) {
    case 0: return Key::A; case 11: return Key::B; case 8: return Key::C; case 2: return Key::D;
    case 14: return Key::E; case 3: return Key::F; case 5: return Key::G; case 4: return Key::H;
    case 34: return Key::I; case 38: return Key::J; case 40: return Key::K; case 37: return Key::L;
    case 46: return Key::M; case 45: return Key::N; case 31: return Key::O; case 35: return Key::P;
    case 12: return Key::Q; case 15: return Key::R; case 1: return Key::S; case 17: return Key::T;
    case 32: return Key::U; case 9: return Key::V; case 13: return Key::W; case 7: return Key::X;
    case 16: return Key::Y; case 6: return Key::Z;
    case 29: return Key::D0; case 18: return Key::D1; case 19: return Key::D2;
    case 20: return Key::D3; case 21: return Key::D4; case 23: return Key::D5;
    case 22: return Key::D6; case 26: return Key::D7; case 28: return Key::D8;
    case 25: return Key::D9;
    case 36: return Key::Enter; case 48: return Key::Tab; case 49: return Key::Space;
    case 51: return Key::Backspace; case 53: return Key::Escape; case 117: return Key::Delete;
    case 123: return Key::Left; case 124: return Key::Right; case 125: return Key::Down;
    case 126: return Key::Up; case 115: return Key::Home; case 119: return Key::End;
    case 116: return Key::PageUp; case 121: return Key::PageDown;
    case 122: return Key::F1; case 120: return Key::F2; case 99: return Key::F3; case 118: return Key::F4;
    case 96: return Key::F5; case 97: return Key::F6; case 98: return Key::F7; case 100: return Key::F8;
    case 101: return Key::F9; case 109: return Key::F10; case 103: return Key::F11; case 111: return Key::F12;
    case 59: case 62: return Key::Ctrl;
    case 56: case 60: return Key::Shift;
    case 58: case 61: return Key::Alt;
    default: return Key::None;
    }
}

u8 macModsToMods(uint64_t f) {
    u8 m = ModNone;
    if (f & static_cast<uint64_t>(kModShift)) m |= ModShift;
    if ((f & static_cast<uint64_t>(kModControl)) || (f & static_cast<uint64_t>(kModCommand))) m |= ModCtrl;
    if (f & static_cast<uint64_t>(kModOption)) m |= ModAlt;
    return m;
}

class MacOSPlatform;
MacOSPlatform* gActiveMacPlat = nullptr;

class MacOSPlatform final : public Platform {
public:
    bool create(const WindowDesc& desc) override {
        id pool = mac::poolPush();
        dlopen("/System/Library/Frameworks/Cocoa.framework/Cocoa", RTLD_NOW | RTLD_GLOBAL);
        dlopen("/System/Library/Frameworks/QuartzCore.framework/QuartzCore", RTLD_NOW | RTLD_GLOBAL);

        m_app = mac::send<id>(mac::cls("NSApplication"), "sharedApplication");
        if (!m_app) { mac::poolPop(pool); return false; }
        mac::send<void>(m_app, "setActivationPolicy:", static_cast<int64_t>(0));

        m_w = static_cast<u32>(desc.width > 0 ? desc.width : 1280);
        m_h = static_cast<u32>(desc.height > 0 ? desc.height : 800);
        uint64_t style = desc.frameless ? (kMaskBorderless | kMaskTitled | kMaskClosable | kMaskMiniaturizable | kMaskFullSizeContent)
                                        : (kMaskTitled | kMaskClosable | kMaskMiniaturizable);
        if (desc.resizable && !desc.overlay) style |= kMaskResizable;

        mac::NSRect frame{ { 120.0, 120.0 }, { static_cast<double>(m_w), static_cast<double>(m_h) } };
        id win = mac::send<id>(mac::cls("NSWindow"), "alloc");
        m_win = mac::send<id>(win, "initWithContentRect:styleMask:backing:defer:", frame, style, kBackingBuffered, static_cast<signed char>(0));
        if (!m_win) { mac::poolPop(pool); return false; }

        std::string title(desc.title);
        mac::send<void>(m_win, "setTitle:", mac::nsString(title.c_str()));
        mac::send<void>(m_win, "setAcceptsMouseMovedEvents:", static_cast<signed char>(1));
        mac::send<void>(m_win, "setReleasedWhenClosed:", static_cast<signed char>(0));
        if (desc.frameless) {
            mac::send<void>(m_win, "setTitlebarAppearsTransparent:", static_cast<signed char>(1));
            mac::send<void>(m_win, "setTitleVisibility:", static_cast<int64_t>(1));
        }
        if (desc.darkTitlebar) {
            id appName = mac::nsString("NSAppearanceNameDarkAqua");
            id appearance = mac::send<id>(mac::cls("NSAppearance"), "appearanceNamed:", appName);
            if (appearance) mac::send<void>(m_win, "setAppearance:", appearance);
        }
        if (desc.overlay) {
            mac::send<void>(m_win, "setOpaque:", static_cast<signed char>(0));
            id clear = mac::send<id>(mac::cls("NSColor"), "clearColor");
            mac::send<void>(m_win, "setBackgroundColor:", clear);
        }
        if (desc.alwaysOnTop) {
            mac::send<void>(m_win, "setLevel:", static_cast<int64_t>(3));
        }
        if (desc.clickThrough) {
            mac::send<void>(m_win, "setIgnoresMouseEvents:", static_cast<signed char>(1));
        }
        if (desc.minWidth > 0 && desc.minHeight > 0) {
            mac::NSSize ms{ static_cast<double>(desc.minWidth), static_cast<double>(desc.minHeight) };
            mac::send<void>(m_win, "setContentMinSize:", ms);
        }
        m_view = mac::send<id>(m_win, "contentView");
        if (m_view) {
            mac::send<void>(m_view, "setWantsBestResolutionOpenGLSurface:", static_cast<signed char>(1));
            mac::send<void>(m_view, "setWantsLayer:", static_cast<signed char>(1));
        }
        registerDelegate();
        mac::send<void>(m_win, "center");
        mac::send<void>(m_win, "makeKeyAndOrderFront:", static_cast<id>(nullptr));
        mac::send<void>(m_app, "activateIgnoringOtherApps:", static_cast<signed char>(1));
        mac::send<void>(m_app, "finishLaunching");
        if (desc.startMaximized) mac::send<void>(m_win, "zoom:", static_cast<id>(nullptr));
        updateMetrics();
        m_start = macNowSec();
        gActiveMacPlat = this;
        mac::poolPop(pool);
        return true;
    }

    void destroy() override {
        id pool = mac::poolPush();
        if (gActiveMacPlat == this) gActiveMacPlat = nullptr;
        if (m_win) { mac::send<void>(m_win, "close"); mac::send<void>(m_win, "release"); m_win = nullptr; }
        m_view = nullptr;
        m_delegate = nullptr;
        mac::poolPop(pool);
    }

    bool shouldClose() const override { return m_closed; }
    void requestClose() override { m_closed = true; }
    void minimize() override { if (m_win) mac::send<void>(m_win, "miniaturize:", static_cast<id>(nullptr)); }
    void toggleMaximize() override { if (m_win) mac::send<void>(m_win, "zoom:", static_cast<id>(nullptr)); }
    bool isMaximized() const override { return m_win && mac::send<signed char>(m_win, "isZoomed") != 0; }
    bool isMinimized() const override { return m_win && mac::send<signed char>(m_win, "isMiniaturized") != 0; }
    bool isFocused() const override { return m_win && mac::send<signed char>(m_win, "isKeyWindow") != 0; }
    void focusWindow() override {
        if (m_win) mac::send<void>(m_win, "makeKeyAndOrderFront:", static_cast<id>(nullptr));
    }

    void pollEvents() override { drainEvents(0.0); }
    void waitEvents(u32 timeoutMs) override { drainEvents(static_cast<double>(timeoutMs) * 0.001); }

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
        const char* name = "arrowCursor";
        switch (c) {
        case Cursor::Arrow: name = "arrowCursor"; break;
        case Cursor::Hand: name = "pointingHandCursor"; break;
        case Cursor::IBeam: name = "IBeamCursor"; break;
        case Cursor::ResizeEW: name = "resizeLeftRightCursor"; break;
        case Cursor::ResizeNS: name = "resizeUpDownCursor"; break;
        case Cursor::ResizeNWSE:
        case Cursor::ResizeNESW: name = "crosshairCursor"; break;
        }
        id cur = mac::send<id>(mac::cls("NSCursor"), name);
        if (cur) mac::send<void>(cur, "set");
    }
    void setTitle(Str title) override {
        if (!m_win) return;
        std::string s(title);
        mac::send<void>(m_win, "setTitle:", mac::nsString(s.c_str()));
    }
    Str clipboard() override {
        id pb = mac::send<id>(mac::cls("NSPasteboard"), "generalPasteboard");
        id type = mac::nsString("public.utf8-plain-text");
        id str = pb ? mac::send<id>(pb, "stringForType:", type) : nullptr;
        m_clip = mac::utf8Of(str);
        return m_clip;
    }
    void setClipboard(Str text) override {
        id pb = mac::send<id>(mac::cls("NSPasteboard"), "generalPasteboard");
        if (!pb) return;
        mac::send<int64_t>(pb, "clearContents");
        std::string s(text);
        mac::send<signed char>(pb, "setString:forType:", mac::nsString(s.c_str()), mac::nsString("public.utf8-plain-text"));
        m_clip = std::move(s);
    }
    void setHitTest(HitTestFn, void*) override {}
    void setOverlayVisible(bool v) override {
        if (m_win) mac::send<void>(m_win, v ? "orderFront:" : "orderOut:", static_cast<id>(nullptr));
    }
    void setAlwaysOnTop(bool top) override {
        if (m_win) mac::send<void>(m_win, "setLevel:", static_cast<int64_t>(top ? 3 : 0));
    }
    void setClickThrough(bool enabled) override {
        if (m_win) mac::send<void>(m_win, "setIgnoresMouseEvents:", static_cast<signed char>(enabled ? 1 : 0));
    }
    void setWindowOpacity(f32 op) override {
        if (m_win) mac::send<void>(m_win, "setAlphaValue:", static_cast<double>(op));
    }
    void setMinSize(i32 w, i32 h) override {
        if (m_win) {
            mac::NSSize ms{ static_cast<double>(w), static_cast<double>(h) };
            mac::send<void>(m_win, "setContentMinSize:", ms);
        }
    }
    bool isKeyDownGlobal(Key) const override { return false; }
    void* nativeHandle() const override { return m_win; }
    f64 timeSeconds() const override { return macNowSec() - m_start; }
    bool openUrl(Str url) override {
        if (url.empty()) return false;
        std::string s(url);
        id ns = mac::send<id>(mac::cls("NSURL"), "URLWithString:", mac::nsString(s.c_str()));
        id ws = mac::send<id>(mac::cls("NSWorkspace"), "sharedWorkspace");
        return ns && ws && mac::send<signed char>(ws, "openURL:", ns) != 0;
    }
    bool revealPath(Str path) override {
        if (path.empty()) return false;
        std::string s(path);
        id ws = mac::send<id>(mac::cls("NSWorkspace"), "sharedWorkspace");
        return ws && mac::send<signed char>(ws, "selectFile:inFileViewerRootedAtPath:", mac::nsString(s.c_str()), mac::nsString("")) != 0;
    }

    void onWillClose() { m_closed = true; }
    void onDidResize() {
        u32 ow = m_w, oh = m_h;
        updateMetrics();
        if (m_w != ow || m_h != oh) {
            Event e{}; e.kind = EventKind::Resize; e.x = static_cast<f32>(m_w); e.y = static_cast<f32>(m_h);
            m_events.push_back(e);
        }
    }

private:
    static signed char dlgShouldClose(id, SEL, id) {
        if (gActiveMacPlat) gActiveMacPlat->onWillClose();
        return 1;
    }
    static void dlgDidResize(id, SEL, id) {
        if (gActiveMacPlat) gActiveMacPlat->onDidResize();
    }

    void registerDelegate() {
        Class cls = objc_getClass("LaqueWinDelegate");
        if (!cls) {
            cls = objc_allocateClassPair(objc_getClass("NSObject"), "LaqueWinDelegate", 0);
            if (cls) {
                class_addMethod(cls, mac::sel("windowShouldClose:"), reinterpret_cast<IMP>(dlgShouldClose), "c@:@");
                class_addMethod(cls, mac::sel("windowDidResize:"), reinterpret_cast<IMP>(dlgDidResize), "v@:@");
                objc_registerClassPair(cls);
            }
        }
        if (cls) {
            m_delegate = mac::send<id>(mac::send<id>(reinterpret_cast<id>(cls), "alloc"), "init");
            mac::send<void>(m_win, "setDelegate:", m_delegate);
        }
    }

    void updateMetrics() {
        if (!m_win || !m_view) return;
        double scale = mac::send<double>(m_win, "backingScaleFactor");
        m_dpi = (scale >= 0.5 && scale <= 4.0) ? static_cast<f32>(scale) : 1.0f;
        mac::NSRect b = mac::send<mac::NSRect>(m_view, "bounds");
        m_w = static_cast<u32>(b.size.width * m_dpi > 1.0 ? b.size.width * m_dpi : 1.0);
        m_h = static_cast<u32>(b.size.height * m_dpi > 1.0 ? b.size.height * m_dpi : 1.0);
    }

    void drainEvents(double waitSec) {
        if (!m_app) return;
        id pool = mac::poolPush();
        id mode = mac::nsString("kCFRunLoopDefaultMode");
        id until = waitSec > 0.0
            ? mac::send<id>(mac::cls("NSDate"), "dateWithTimeIntervalSinceNow:", waitSec)
            : mac::send<id>(mac::cls("NSDate"), "distantPast");
        for (int i = 0; i < 128; ++i) {
            id ev = mac::send<id>(m_app, "nextEventMatchingMask:untilDate:inMode:dequeue:",
                kEventAnyMask, i == 0 ? until : mac::send<id>(mac::cls("NSDate"), "distantPast"), mode, static_cast<signed char>(1));
            if (!ev) break;
            translateEvent(ev);
            mac::send<void>(m_app, "sendEvent:", ev);
        }
        mac::send<void>(m_app, "updateWindows");
        mac::poolPop(pool);
    }

    void translateEvent(id ev) {
        uint64_t type = mac::send<uint64_t>(ev, "type");
        uint64_t flags = mac::send<uint64_t>(ev, "modifierFlags");
        u8 mods = macModsToMods(flags);
        mac::NSPoint pt = mac::send<mac::NSPoint>(ev, "locationInWindow");
        mac::NSRect b = m_view ? mac::send<mac::NSRect>(m_view, "bounds") : mac::NSRect{};
        f32 mx = static_cast<f32>(pt.x) * m_dpi;
        f32 my = static_cast<f32>(b.size.height - pt.y) * m_dpi;

        Event e{}; e.x = mx; e.y = my; e.mods = mods;
        switch (type) {
        case kEvMouseMoved: case kEvLeftDrag: case kEvRightDrag: case kEvOtherDrag:
            e.kind = EventKind::MouseMove; m_events.push_back(e); break;
        case kEvLeftDown:
            e.kind = EventKind::MouseDown; e.button = MouseBtn::Left; m_events.push_back(e); break;
        case kEvLeftUp:
            e.kind = EventKind::MouseUp; e.button = MouseBtn::Left; m_events.push_back(e); break;
        case kEvRightDown:
            e.kind = EventKind::MouseDown; e.button = MouseBtn::Right; m_events.push_back(e); break;
        case kEvRightUp:
            e.kind = EventKind::MouseUp; e.button = MouseBtn::Right; m_events.push_back(e); break;
        case kEvOtherDown:
            e.kind = EventKind::MouseDown; e.button = MouseBtn::Middle; m_events.push_back(e); break;
        case kEvOtherUp:
            e.kind = EventKind::MouseUp; e.button = MouseBtn::Middle; m_events.push_back(e); break;
        case kEvScrollWheel:
            e.kind = EventKind::MouseWheel;
            e.dx = static_cast<f32>(mac::send<double>(ev, "scrollingDeltaX")) * 0.25f;
            e.dy = static_cast<f32>(mac::send<double>(ev, "scrollingDeltaY")) * 0.25f;
            m_events.push_back(e);
            break;
        case kEvKeyDown:
        case kEvKeyUp: {
            uint16_t kc = mac::send<uint16_t>(ev, "keyCode");
            Key k = macKeyToKey(kc);
            if (k != Key::None) {
                e.kind = (type == kEvKeyDown) ? EventKind::KeyDown : EventKind::KeyUp;
                e.key = k;
                e.repeat = (type == kEvKeyDown) && mac::send<signed char>(ev, "isARepeat") != 0;
                m_events.push_back(e);
            }
            if (type == kEvKeyDown && (mods & (ModCtrl | ModAlt)) == 0) {
                id chars = mac::send<id>(ev, "characters");
                const char* utf8 = mac::utf8Of(chars);
                if (utf8 && static_cast<unsigned char>(utf8[0]) >= 32) {
                    const char* p = utf8;
                    unsigned char b0 = static_cast<unsigned char>(*p++);
                    u32 cp = b0;
                    if ((b0 & 0xE0) == 0xC0 && p[0]) cp = ((b0 & 0x1Fu) << 6) | (static_cast<unsigned char>(p[0]) & 0x3Fu);
                    else if ((b0 & 0xF0) == 0xE0 && p[0] && p[1]) cp = ((b0 & 0x0Fu) << 12) | ((static_cast<unsigned char>(p[0]) & 0x3Fu) << 6) | (static_cast<unsigned char>(p[1]) & 0x3Fu);
                    else if ((b0 & 0xF8) == 0xF0 && p[0] && p[1] && p[2]) cp = ((b0 & 0x07u) << 18) | ((static_cast<unsigned char>(p[0]) & 0x3Fu) << 12) | ((static_cast<unsigned char>(p[1]) & 0x3Fu) << 6) | (static_cast<unsigned char>(p[2]) & 0x3Fu);
                    Event te{}; te.kind = EventKind::TextInput; te.codepoint = cp;
                    m_events.push_back(te);
                }
            }
            break;
        }
        case kEvFlagsChanged:
        default: break;
        }
    }

    id m_app = nullptr;
    id m_win = nullptr;
    id m_view = nullptr;
    id m_delegate = nullptr;
    u32 m_w = 1280, m_h = 800;
    f32 m_dpi = 1.0f;
    f64 m_start = 0.0;
    bool m_closed = false;
    std::string m_clip;
    std::vector<Event> m_events;
};

}

Platform* createMacOSPlatform() { return new MacOSPlatform(); }

void* macosContentView(void* nsWindow) {
    if (!nsWindow) return nullptr;
    return mac::send<id>(static_cast<id>(nsWindow), "contentView");
}

void* macosMetalLayer(void* nsWindow) {
    if (!nsWindow) return nullptr;
    id view = mac::send<id>(static_cast<id>(nsWindow), "contentView");
    if (!view) return nullptr;
    mac::send<void>(view, "setWantsLayer:", static_cast<signed char>(1));
    id layer = mac::send<id>(view, "layer");
    id metalCls = mac::cls("CAMetalLayer");
    if (metalCls && (!layer || !mac::send<signed char>(layer, "isKindOfClass:", metalCls))) {
        layer = mac::send<id>(metalCls, "layer");
        mac::send<void>(view, "setLayer:", layer);
    }
    return layer;
}

}

#endif

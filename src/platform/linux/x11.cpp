#if defined(__linux__) && !defined(__ANDROID__)

#include "platform/linux/platform.h"
#include "platform/linux/x11abi.h"
#include <poll.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <string>
#include <vector>

namespace laque {

namespace {

void* gCurrentLinuxDpy = nullptr;

f64 monotonicSeconds() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<f64>(ts.tv_sec) + static_cast<f64>(ts.tv_nsec) * 1e-9;
}

class X11Platform final : public Platform {
public:
    bool create(const WindowDesc& desc) override {
        if (!m_x.init()) return false;
        m_dpy = m_x.openDisplay(nullptr);
        if (!m_dpy) return false;
        gCurrentLinuxDpy = m_dpy;
        m_screen = m_x.defaultScreen(m_dpy);
        XID root = m_x.rootWindow(m_dpy, m_screen);
        m_w = static_cast<u32>(desc.width > 0 ? desc.width : 1280);
        m_h = static_cast<u32>(desc.height > 0 ? desc.height : 800);
        m_screenW = static_cast<f32>(m_x.displayWidth ? m_x.displayWidth(m_dpy, m_screen) : static_cast<int>(m_w));
        m_screenH = static_cast<f32>(m_x.displayHeight ? m_x.displayHeight(m_dpy, m_screen) : static_cast<int>(m_h));
        int mmW = m_x.displayWidthMM ? m_x.displayWidthMM(m_dpy, m_screen) : 0;
        if (mmW > 0 && m_screenW > 0.0f) {
            f32 dpi = m_screenW / (static_cast<f32>(mmW) / 25.4f);
            m_dpi = dpi >= 72.0f && dpi <= 384.0f ? dpi / 96.0f : 1.0f;
        }
        m_win = m_x.createSimpleWindow(m_dpy, root, 100, 100, m_w, m_h, 0, 0, 0);
        if (!m_win) return false;
        if (m_x.storeName) {
            std::string title(desc.title);
            m_x.storeName(m_dpy, m_win, title.c_str());
        }
        if (m_x.selectInput) {
            m_x.selectInput(m_dpy, m_win,
                kExposureMask | kKeyPressMask | kKeyReleaseMask |
                kButtonPressMask | kButtonReleaseMask | kPointerMotionMask |
                kEnterWindowMask | kLeaveWindowMask | kStructureNotifyMask | kFocusChangeMask);
        }
        if (m_x.internAtom && m_x.setWmProtocols) {
            m_wmDelete = m_x.internAtom(m_dpy, "WM_DELETE_WINDOW", 0);
            m_wmState = m_x.internAtom(m_dpy, "_NET_WM_STATE", 0);
            m_wmMaxH = m_x.internAtom(m_dpy, "_NET_WM_STATE_MAXIMIZED_HORZ", 0);
            m_wmMaxV = m_x.internAtom(m_dpy, "_NET_WM_STATE_MAXIMIZED_VERT", 0);
            m_atomClip = m_x.internAtom(m_dpy, "CLIPBOARD", 0);
            m_atomUtf8 = m_x.internAtom(m_dpy, "UTF8_STRING", 0);
            m_atomTargets = m_x.internAtom(m_dpy, "TARGETS", 0);
            m_atomProp = m_x.internAtom(m_dpy, "LAQUE_CLIP", 0);
            m_x.setWmProtocols(m_dpy, m_win, &m_wmDelete, 1);
        }
        if (m_x.mapWindow) m_x.mapWindow(m_dpy, m_win);
        if (m_x.flush) m_x.flush(m_dpy);
        m_start = monotonicSeconds();
        return true;
    }

    void destroy() override {
        if (m_dpy) {
            if (m_win && m_x.destroyWindow) m_x.destroyWindow(m_dpy, m_win);
            if (m_x.closeDisplay) m_x.closeDisplay(m_dpy);
            if (gCurrentLinuxDpy == m_dpy) gCurrentLinuxDpy = nullptr;
        }
        m_win = 0;
        m_dpy = nullptr;
        m_x.shutdown();
    }

    bool shouldClose() const override { return m_closed; }
    void requestClose() override { m_closed = true; }
    void minimize() override {
        if (m_dpy && m_win && m_x.iconifyWindow) m_x.iconifyWindow(m_dpy, m_win, m_screen);
    }
    void toggleMaximize() override {
        if (!m_dpy || !m_win || !m_x.sendEvent || !m_wmState) return;
        XEventRaw ev{};
        auto* cm = reinterpret_cast<XClientMessageEventRaw*>(&ev);
        cm->type = kClientMessage;
        cm->window = m_win;
        cm->messageType = m_wmState;
        cm->format = 32;
        cm->l[0] = 2;
        cm->l[1] = static_cast<long>(m_wmMaxH);
        cm->l[2] = static_cast<long>(m_wmMaxV);
        m_x.sendEvent(m_dpy, m_x.rootWindow(m_dpy, m_screen), 0, (1L << 19) | (1L << 20), &ev);
        if (m_x.flush) m_x.flush(m_dpy);
        m_max = !m_max;
    }
    bool isMaximized() const override { return m_max; }
    bool isFocused() const override { return m_focused; }
    void focusWindow() override {
        if (m_dpy && m_win && m_x.raiseWindow) m_x.raiseWindow(m_dpy, m_win);
    }

    void pollEvents() override {
        if (!m_dpy) return;
        while (m_x.pending(m_dpy) > 0) {
            XEventRaw ev{};
            m_x.nextEvent(m_dpy, &ev);
            dispatch(ev);
        }
    }

    void waitEvents(u32 timeoutMs) override {
        if (!m_dpy || !m_x.connectionNumber) return;
        if (m_x.pending(m_dpy) == 0) {
            struct pollfd pfd{};
            pfd.fd = m_x.connectionNumber(m_dpy);
            pfd.events = POLLIN;
            poll(&pfd, 1, static_cast<int>(timeoutMs));
        }
        pollEvents();
    }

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
        if (!m_dpy || !m_win || !m_x.createFontCursor || !m_x.defineCursor) return;
        unsigned int shape = 68;
        switch (c) {
        case Cursor::Arrow: shape = 68; break;
        case Cursor::Hand: shape = 60; break;
        case Cursor::IBeam: shape = 152; break;
        case Cursor::ResizeEW: shape = 108; break;
        case Cursor::ResizeNS: shape = 116; break;
        case Cursor::ResizeNWSE: shape = 134; break;
        case Cursor::ResizeNESW: shape = 136; break;
        }
        XCursor cur = m_x.createFontCursor(m_dpy, shape);
        m_x.defineCursor(m_dpy, m_win, cur);
        if (m_x.freeCursor) m_x.freeCursor(m_dpy, cur);
    }
    void setTitle(Str title) override {
        if (m_dpy && m_win && m_x.storeName) {
            std::string s(title);
            m_x.storeName(m_dpy, m_win, s.c_str());
        }
    }
    bool hasClipboardText() override {
        if (!m_clip.empty()) return true;
        if (m_dpy && m_x.getSelectionOwner && m_atomClip) return m_x.getSelectionOwner(m_dpy, m_atomClip) != 0;
        return false;
    }
    Str clipboard() override {
        if (!m_dpy || !m_win || !m_x.getSelectionOwner || !m_x.convertSelection || !m_x.getWindowProperty || !m_atomClip) {
            return m_clip;
        }
        XID owner = m_x.getSelectionOwner(m_dpy, m_atomClip);
        if (owner == 0 || owner == m_win) return m_clip;
        m_clipPending = true;
        m_x.convertSelection(m_dpy, m_atomClip, m_atomUtf8, m_atomProp, m_win, kCurrentTime);
        if (m_x.flush) m_x.flush(m_dpy);
        f64 deadline = monotonicSeconds() + 0.15;
        while (m_clipPending && monotonicSeconds() < deadline) {
            if (m_x.pending(m_dpy) > 0) {
                XEventRaw ev{};
                m_x.nextEvent(m_dpy, &ev);
                dispatch(ev);
            } else if (m_x.connectionNumber) {
                struct pollfd pfd{}; pfd.fd = m_x.connectionNumber(m_dpy); pfd.events = POLLIN;
                poll(&pfd, 1, 10);
            }
        }
        return m_clip;
    }
    void setClipboard(Str text) override {
        m_clip.assign(text.data(), text.size());
        if (m_dpy && m_win && m_x.setSelectionOwner && m_atomClip) {
            m_x.setSelectionOwner(m_dpy, m_atomClip, m_win, kCurrentTime);
            if (m_x.flush) m_x.flush(m_dpy);
        }
    }
    void setHitTest(HitTestFn, void*) override {}
    void setOverlayVisible(bool) override {}
    void setWindowPos(i32 x, i32 y) override {
        m_posX = x; m_posY = y;
        if (m_dpy && m_win && m_x.moveWindow) m_x.moveWindow(m_dpy, m_win, x, y);
    }
    Vec2 windowPos() const override { return { static_cast<f32>(m_posX), static_cast<f32>(m_posY) }; }
    Vec2 screenSize() const override { return { m_screenW, m_screenH }; }
    Rect workArea() const override { return { 0.0f, 0.0f, m_screenW, m_screenH }; }
    bool isKeyDownGlobal(Key) const override { return false; }
    bool openUrl(Str url) override {
        if (url.empty()) return false;
        std::string s(url);
        pid_t pid = fork();
        if (pid == 0) {
            execlp("xdg-open", "xdg-open", s.c_str(), static_cast<char*>(nullptr));
            _exit(127);
        }
        return pid > 0;
    }
    bool revealPath(Str path) override { return openUrl(path); }
    void* nativeHandle() const override { return reinterpret_cast<void*>(m_win); }
    f64 timeSeconds() const override { return monotonicSeconds() - m_start; }

private:
    void dispatch(const XEventRaw& ev) {
        if (ev.type == kSelectionRequest) {
            const auto* req = reinterpret_cast<const XSelectionRequestEventRaw*>(&ev);
            XEventRaw reply{};
            auto* sel = reinterpret_cast<XSelectionEventRaw*>(&reply);
            sel->type = kSelectionNotify; sel->requestor = req->requestor;
            sel->selection = req->selection; sel->target = req->target;
            sel->property = 0; sel->time = req->time;
            if (req->target == m_atomTargets && m_x.changeProperty) {
                XAtom ts[2] = { m_atomTargets, m_atomUtf8 };
                m_x.changeProperty(m_dpy, req->requestor, req->property, kXA_ATOM, 32, 0, reinterpret_cast<const unsigned char*>(ts), 2);
                sel->property = req->property;
            } else if (req->target == m_atomUtf8 && m_x.changeProperty) {
                m_x.changeProperty(m_dpy, req->requestor, req->property, m_atomUtf8, 8, 0, reinterpret_cast<const unsigned char*>(m_clip.data()), static_cast<int>(m_clip.size()));
                sel->property = req->property;
            }
            if (m_x.sendEvent) m_x.sendEvent(m_dpy, req->requestor, 0, 0, &reply);
            if (m_x.flush) m_x.flush(m_dpy);
            return;
        }
        if (ev.type == kSelectionNotify) {
            const auto* sn = reinterpret_cast<const XSelectionEventRaw*>(&ev);
            m_clipPending = false;
            if (sn->property != 0 && m_x.getWindowProperty) {
                XAtom type = 0; int fmt = 0; unsigned long count = 0, after = 0; unsigned char* data = nullptr;
                if (m_x.getWindowProperty(m_dpy, m_win, sn->property, 0, 65536, 1, 0, &type, &fmt, &count, &after, &data) == 0 && data) {
                    if (fmt == 8 && count > 0) m_clip.assign(reinterpret_cast<const char*>(data), count);
                    if (m_x.xFree) m_x.xFree(data);
                }
            }
            return;
        }
        if (ev.type == kClientMessage) {
            const auto* cm = reinterpret_cast<const XClientMessageEventRaw*>(&ev);
            if (static_cast<XAtom>(cm->l[0]) == m_wmDelete) m_closed = true;
            return;
        }
        if (ev.type == kConfigureNotify) {
            const auto* cfg = reinterpret_cast<const XConfigureEventRaw*>(&ev);
            m_posX = cfg->x; m_posY = cfg->y;
            u32 nw = static_cast<u32>(cfg->width > 1 ? cfg->width : 1);
            u32 nh = static_cast<u32>(cfg->height > 1 ? cfg->height : 1);
            if (nw != m_w || nh != m_h) {
                m_w = nw; m_h = nh;
                Event out{};
                out.kind = EventKind::Resize;
                out.x = static_cast<f32>(m_w);
                out.y = static_cast<f32>(m_h);
                m_events.push_back(out);
            }
            return;
        }
        if (ev.type == kMotionNotify) {
            const auto* m = reinterpret_cast<const XMotionEventRaw*>(&ev);
            Event out{};
            out.kind = EventKind::MouseMove;
            out.x = static_cast<f32>(m->x) / m_dpi;
            out.y = static_cast<f32>(m->y) / m_dpi;
            out.mods = translateX11Mods(m->state);
            m_events.push_back(out);
            return;
        }
        if (ev.type == kLeaveNotify) {
            Event out{}; out.kind = EventKind::MouseLeave; m_events.push_back(out);
            return;
        }
        if (ev.type == kButtonPress || ev.type == kButtonRelease) {
            const auto* b = reinterpret_cast<const XButtonEventRaw*>(&ev);
            if (ev.type == kButtonPress && b->button >= 4 && b->button <= 7) {
                Event out{}; out.kind = EventKind::MouseWheel;
                if (b->button == 4) out.dy = 1.0f;
                else if (b->button == 5) out.dy = -1.0f;
                else if (b->button == 6) out.dx = -1.0f;
                else out.dx = 1.0f;
                out.mods = translateX11Mods(b->state);
                m_events.push_back(out);
                return;
            }
            Event out{};
            out.kind = ev.type == kButtonPress ? EventKind::MouseDown : EventKind::MouseUp;
            out.button = b->button == 3 ? MouseBtn::Right : (b->button == 2 ? MouseBtn::Middle : MouseBtn::Left);
            out.x = static_cast<f32>(b->x) / m_dpi;
            out.y = static_cast<f32>(b->y) / m_dpi;
            out.mods = translateX11Mods(b->state);
            m_events.push_back(out);
            return;
        }
        if (ev.type == kKeyPress || ev.type == kKeyRelease) {
            XKeyEventRaw ke = *reinterpret_cast<const XKeyEventRaw*>(&ev);
            char buf[8] = {}; unsigned long ks = 0;
            int len = m_x.lookupString ? m_x.lookupString(&ke, buf, 8, &ks, nullptr) : 0;
            Key k = translateX11Keysym(ks);
            if (k != Key::None) {
                Event out{};
                out.kind = ev.type == kKeyPress ? EventKind::KeyDown : EventKind::KeyUp;
                out.key = k; out.mods = translateX11Mods(ke.state);
                m_events.push_back(out);
            }
            if (ev.type == kKeyPress && len > 0 && static_cast<unsigned char>(buf[0]) >= 32) {
                Event out{}; out.kind = EventKind::TextInput;
                out.codepoint = static_cast<u32>(static_cast<unsigned char>(buf[0]));
                m_events.push_back(out);
            }
            return;
        }
        if (ev.type == kFocusIn || ev.type == kFocusOut) {
            m_focused = (ev.type == kFocusIn);
            Event out{};
            out.kind = m_focused ? EventKind::FocusGained : EventKind::FocusLost;
            m_events.push_back(out);
        }
    }

    X11Api m_x{};
    XDisplay* m_dpy = nullptr;
    int m_screen = 0;
    XID m_win = 0;
    XAtom m_wmDelete = 0;
    XAtom m_wmState = 0;
    XAtom m_wmMaxH = 0;
    XAtom m_wmMaxV = 0;
    XAtom m_atomClip = 0;
    XAtom m_atomUtf8 = 0;
    XAtom m_atomTargets = 0;
    XAtom m_atomProp = 0;
    bool m_clipPending = false;
    u32 m_w = 1280;
    u32 m_h = 800;
    i32 m_posX = 0;
    i32 m_posY = 0;
    f32 m_screenW = 1280.0f;
    f32 m_screenH = 800.0f;
    f32 m_dpi = 1.0f;
    f64 m_start = 0.0;
    bool m_closed = false;
    bool m_max = false;
    bool m_focused = true;
    std::string m_clip;
    std::vector<Event> m_events;
};

}

Platform* createLinuxPlatform() { return new X11Platform(); }
void* linuxCurrentDisplay() { return gCurrentLinuxDpy; }

}

#endif

#if defined(__linux__) && !defined(__ANDROID__)

#include "platform/linux/platform.h"
#include "platform/linux/wlabi.h"
#include "platform/linux/wldata.h"
#include "platform/linux/wlkey.h"
#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <cstdlib>
#include <string>
#include <type_traits>
#include <vector>

namespace laque {

namespace {

void* gCurrentWlDisplay = nullptr;

f64 wlNowSec() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<f64>(ts.tv_sec) + static_cast<f64>(ts.tv_nsec) * 1e-9;
}

class WaylandPlatform final : public Platform {
public:
    bool create(const WindowDesc& desc) override {
        if (!m_wl.init()) return false;
        m_dpy = m_wl.connect(nullptr);
        if (!m_dpy) { m_wl.shutdown(); return false; }
        gCurrentWlDisplay = m_dpy;
        m_w = static_cast<u32>(desc.width > 0 ? desc.width : 1280);
        m_h = static_cast<u32>(desc.height > 0 ? desc.height : 800);

        m_reg = reinterpret_cast<wl::WlRegistry*>(
            m_wl.marshalConstructor(reinterpret_cast<wl::WlProxy*>(m_dpy), 1, m_wl.registryIface, nullptr));
        if (!m_reg) { destroy(); return false; }
        static const wl::WlRegistryListener kRegList = { onGlobal, onGlobalRemove };
        m_wl.addListener(reinterpret_cast<wl::WlProxy*>(m_reg),
            reinterpret_cast<void (**)(void)>(const_cast<wl::WlRegistryListener*>(&kRegList)), this);
        m_wl.roundtrip(m_dpy);

        if (!m_comp || !m_wmBase) { destroy(); return false; }

        static const wl::XdgWmBaseListener kWmList = { onPing };
        m_wl.addListener(reinterpret_cast<wl::WlProxy*>(m_wmBase),
            reinterpret_cast<void (**)(void)>(const_cast<wl::XdgWmBaseListener*>(&kWmList)), this);

        m_surf = reinterpret_cast<wl::WlSurface*>(
            m_wl.marshalConstructor(reinterpret_cast<wl::WlProxy*>(m_comp), 0, m_wl.surfaceIface, nullptr));
        if (!m_surf) { destroy(); return false; }

        m_xdgSurf = reinterpret_cast<wl::XdgSurface*>(
            m_wl.marshalConstructor(reinterpret_cast<wl::WlProxy*>(m_wmBase), 2, &wl::xdgSurfaceIface(), nullptr, m_surf));
        if (!m_xdgSurf) { destroy(); return false; }
        static const wl::XdgSurfaceListener kXdgSurfList = { onXdgSurfConfigure };
        m_wl.addListener(reinterpret_cast<wl::WlProxy*>(m_xdgSurf),
            reinterpret_cast<void (**)(void)>(const_cast<wl::XdgSurfaceListener*>(&kXdgSurfList)), this);

        m_toplevel = reinterpret_cast<wl::XdgToplevel*>(
            m_wl.marshalConstructor(reinterpret_cast<wl::WlProxy*>(m_xdgSurf), 1, &wl::xdgToplevelIface(), nullptr));
        if (!m_toplevel) { destroy(); return false; }
        static const wl::XdgToplevelListener kTlList = { onToplevelConfigure, onToplevelClose };
        m_wl.addListener(reinterpret_cast<wl::WlProxy*>(m_toplevel),
            reinterpret_cast<void (**)(void)>(const_cast<wl::XdgToplevelListener*>(&kTlList)), this);

        std::string title(desc.title);
        m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_toplevel), 2, title.c_str());
        m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_toplevel), 3, "laque");
        if (desc.minWidth > 0 && desc.minHeight > 0) {
            m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_toplevel), 8, desc.minWidth, desc.minHeight);
        }
        if (desc.startMaximized) {
            m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_toplevel), 9);
            m_max = true;
        }
        if (m_comp && m_shm && m_curApi.init()) {
            m_curTheme = m_curApi.themeLoad(nullptr, 24, m_shm);
            m_curSurf = reinterpret_cast<wl::WlSurface*>(
                m_wl.marshalConstructor(reinterpret_cast<wl::WlProxy*>(m_comp), 0, m_wl.surfaceIface, nullptr));
        }
        if (m_dataMgr && m_seat && m_wl.dataDeviceIface && m_wl.dataDeviceMgrIface) {
            m_dataDev = reinterpret_cast<wl::WlDataDevice*>(
                m_wl.marshalConstructor(reinterpret_cast<wl::WlProxy*>(m_dataMgr), 1, m_wl.dataDeviceIface, nullptr, m_seat));
            if (m_dataDev) {
                static const wl::WlDataDeviceListener kDdList = {
                    onDataOffer, onDataEnter, onDataLeave, onDataMotion, onDataDrop, onDataSelection
                };
                m_wl.addListener(reinterpret_cast<wl::WlProxy*>(m_dataDev),
                    reinterpret_cast<void (**)(void)>(const_cast<wl::WlDataDeviceListener*>(&kDdList)), this);
            }
        }
        m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_surf), 6);
        m_wl.roundtrip(m_dpy);
        m_start = wlNowSec();
        return true;
    }

    void destroy() override {
        if (m_dataSrc) { m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(m_dataSrc)); m_dataSrc = nullptr; }
        if (m_selOffer) { m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(m_selOffer)); m_selOffer = nullptr; }
        if (m_dataDev) { m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(m_dataDev)); m_dataDev = nullptr; }
        if (m_dataMgr) { m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(m_dataMgr)); m_dataMgr = nullptr; }
        if (m_curSurf) { m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(m_curSurf)); m_curSurf = nullptr; }
        if (m_curTheme) { m_curApi.themeDestroy(m_curTheme); m_curTheme = nullptr; }
        m_curApi.shutdown();
        if (m_shm) { m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(m_shm)); m_shm = nullptr; }
        if (m_kb) { m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(m_kb)); m_kb = nullptr; }
        if (m_ptr) { m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(m_ptr)); m_ptr = nullptr; }
        if (m_seat) { m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(m_seat)); m_seat = nullptr; }
        if (m_toplevel) { m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_toplevel), 0); m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(m_toplevel)); m_toplevel = nullptr; }
        if (m_xdgSurf) { m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_xdgSurf), 0); m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(m_xdgSurf)); m_xdgSurf = nullptr; }
        if (m_surf) { m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(m_surf)); m_surf = nullptr; }
        if (m_wmBase) { m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_wmBase), 0); m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(m_wmBase)); m_wmBase = nullptr; }
        if (m_comp) { m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(m_comp)); m_comp = nullptr; }
        if (m_reg) { m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(m_reg)); m_reg = nullptr; }
        if (m_dpy) {
            if (gCurrentWlDisplay == m_dpy) gCurrentWlDisplay = nullptr;
            m_wl.disconnect(m_dpy);
            m_dpy = nullptr;
        }
        m_wl.shutdown();
    }

    bool shouldClose() const override { return m_closed; }
    void requestClose() override { m_closed = true; }
    void minimize() override {
        if (m_toplevel) { m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_toplevel), 13); m_wl.flush(m_dpy); }
    }
    void toggleMaximize() override {
        if (!m_toplevel) return;
        m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_toplevel), m_max ? 10 : 9);
        m_wl.flush(m_dpy);
        m_max = !m_max;
    }
    bool isMaximized() const override { return m_max; }
    bool isFocused() const override { return m_focused; }
    void pollEvents() override {
        if (!m_dpy) return;
        m_wl.dispatchPending(m_dpy);
        m_wl.flush(m_dpy);
        if (m_wl.prepareRead && m_wl.readEvents && m_wl.cancelRead) {
            while (m_wl.prepareRead(m_dpy) != 0) m_wl.dispatchPending(m_dpy);
            struct pollfd pfd{ m_wl.getFd(m_dpy), POLLIN, 0 };
            if (poll(&pfd, 1, 0) > 0 && (pfd.revents & POLLIN)) m_wl.readEvents(m_dpy);
            else m_wl.cancelRead(m_dpy);
            m_wl.dispatchPending(m_dpy);
        }
    }
    void waitEvents(u32 timeoutMs) override {
        if (!m_dpy) return;
        m_wl.flush(m_dpy);
        if (m_wl.prepareRead && m_wl.readEvents && m_wl.cancelRead) {
            while (m_wl.prepareRead(m_dpy) != 0) m_wl.dispatchPending(m_dpy);
            struct pollfd pfd{ m_wl.getFd(m_dpy), POLLIN, 0 };
            if (poll(&pfd, 1, static_cast<int>(timeoutMs)) > 0 && (pfd.revents & POLLIN)) m_wl.readEvents(m_dpy);
            else m_wl.cancelRead(m_dpy);
            m_wl.dispatchPending(m_dpy);
        } else {
            struct pollfd pfd{ m_wl.getFd(m_dpy), POLLIN, 0 };
            if (poll(&pfd, 1, static_cast<int>(timeoutMs)) > 0) m_wl.dispatch(m_dpy);
        }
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
        if (!m_ptr || !m_curTheme || !m_curSurf || !m_ptrSerial) return;
        const char* name = "left_ptr";
        switch (c) {
        case Cursor::Arrow: name = "left_ptr"; break;
        case Cursor::Hand: name = "hand2"; break;
        case Cursor::IBeam: name = "xterm"; break;
        case Cursor::ResizeEW: name = "sb_h_double_arrow"; break;
        case Cursor::ResizeNS: name = "sb_v_double_arrow"; break;
        case Cursor::ResizeNWSE: name = "nwse-resize"; break;
        case Cursor::ResizeNESW: name = "nesw-resize"; break;
        }
        wl::WlCursor* cur = m_curApi.themeGetCursor(m_curTheme, name);
        if (!cur || cur->imageCount == 0 || !cur->images[0]) return;
        wl::WlCursorImage* img = cur->images[0];
        wl::WlBuffer* buf = m_curApi.imageGetBuffer(img);
        if (!buf) return;
        m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_curSurf), 1, buf, 0, 0);
        m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_curSurf), 2, 0, 0, static_cast<int32_t>(img->width), static_cast<int32_t>(img->height));
        m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_curSurf), 6);
        m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_ptr), 0, m_ptrSerial, m_curSurf, static_cast<int32_t>(img->hotspotX), static_cast<int32_t>(img->hotspotY));
        m_wl.flush(m_dpy);
    }
    void setTitle(Str title) override {
        if (m_toplevel) {
            std::string s(title);
            m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_toplevel), 2, s.c_str());
            m_wl.flush(m_dpy);
        }
    }
    void setMinSize(i32 w, i32 h) override {
        if (m_toplevel) {
            m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_toplevel), 8, w, h);
            m_wl.flush(m_dpy);
        }
    }
    Str clipboard() override {
        if (m_selOffer && m_dpy) {
            int fds[2] = { -1, -1 };
            if (pipe(fds) == 0) {
                m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_selOffer), 1, "text/plain;charset=utf-8", fds[1]);
                close(fds[1]);
                m_wl.flush(m_dpy);
                std::string data;
                char buf[4096];
                struct pollfd pfd{ fds[0], POLLIN, 0 };
                for (int tries = 0; tries < 20; ++tries) {
                    if (poll(&pfd, 1, 10) <= 0) break;
                    ssize_t r = read(fds[0], buf, sizeof(buf));
                    if (r <= 0) break;
                    data.append(buf, static_cast<size_t>(r));
                }
                close(fds[0]);
                if (!data.empty()) m_clip = std::move(data);
            }
        }
        return m_clip;
    }
    void setClipboard(Str text) override {
        m_clip.assign(text.data(), text.size());
        if (m_dataMgr && m_dataDev && m_wl.dataSourceIface) {
            if (m_dataSrc) { m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(m_dataSrc)); m_dataSrc = nullptr; }
            m_dataSrc = reinterpret_cast<wl::WlDataSource*>(
                m_wl.marshalConstructor(reinterpret_cast<wl::WlProxy*>(m_dataMgr), 0, m_wl.dataSourceIface, nullptr));
            if (m_dataSrc) {
                static const wl::WlDataSourceListener kDsList = { onDsTarget, onDsSend, onDsCancel };
                m_wl.addListener(reinterpret_cast<wl::WlProxy*>(m_dataSrc),
                    reinterpret_cast<void (**)(void)>(const_cast<wl::WlDataSourceListener*>(&kDsList)), this);
                m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_dataSrc), 0, "text/plain;charset=utf-8");
                m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_dataSrc), 0, "text/plain");
                m_wl.marshal(reinterpret_cast<wl::WlProxy*>(m_dataDev), 1, m_dataSrc, m_inputSerial);
                m_wl.flush(m_dpy);
            }
        }
    }
    void setHitTest(HitTestFn, void*) override {}
    void setOverlayVisible(bool) override {}
    bool isKeyDownGlobal(Key) const override { return false; }
    void* nativeHandle() const override { return m_surf; }
    f64 timeSeconds() const override { return wlNowSec() - m_start; }
    bool openUrl(Str url) override {
        if (url.empty()) return false;
        std::string u(url);
        pid_t pid = fork();
        if (pid == 0) { execlp("xdg-open", "xdg-open", u.c_str(), nullptr); _exit(127); }
        return pid > 0;
    }
    bool revealPath(Str path) override { return openUrl(path); }

private:
    static void onGlobal(void* data, wl::WlRegistry* reg, uint32_t name, const char* iface, uint32_t ver) {
        auto* self = static_cast<WaylandPlatform*>(data);
        if (strcmp(iface, "wl_compositor") == 0) {
            uint32_t v = ver < 4 ? ver : 4;
            self->m_comp = reinterpret_cast<wl::WlCompositor*>(
                self->m_wl.marshalConstructorVersioned(reinterpret_cast<wl::WlProxy*>(reg), 0, self->m_wl.compositorIface, v, name, iface, v, nullptr));
        } else if (strcmp(iface, "xdg_wm_base") == 0) {
            self->m_wmBase = reinterpret_cast<wl::XdgWmBase*>(
                self->m_wl.marshalConstructorVersioned(reinterpret_cast<wl::WlProxy*>(reg), 0, &wl::xdgWmBaseIface(self->m_wl.surfaceIface), 1, name, iface, 1, nullptr));
        } else if (strcmp(iface, "wl_shm") == 0 && !self->m_shm && self->m_wl.shmIface) {
            self->m_shm = reinterpret_cast<wl::WlShm*>(
                self->m_wl.marshalConstructorVersioned(reinterpret_cast<wl::WlProxy*>(reg), 0, self->m_wl.shmIface, 1, name, iface, 1, nullptr));
        } else if (strcmp(iface, "wl_data_device_manager") == 0 && !self->m_dataMgr && self->m_wl.dataDeviceMgrIface) {
            uint32_t v = ver < 3 ? ver : 3;
            self->m_dataMgr = reinterpret_cast<wl::WlDataDeviceManager*>(
                self->m_wl.marshalConstructorVersioned(reinterpret_cast<wl::WlProxy*>(reg), 0, self->m_wl.dataDeviceMgrIface, v, name, iface, v, nullptr));
        } else if (strcmp(iface, "wl_seat") == 0 && !self->m_seat) {
            uint32_t v = ver < 5 ? ver : 5;
            self->m_seat = reinterpret_cast<wl::WlSeat*>(
                self->m_wl.marshalConstructorVersioned(reinterpret_cast<wl::WlProxy*>(reg), 0, self->m_wl.seatIface, v, name, iface, v, nullptr));
            static const wl::WlSeatListener kSeatList = { onSeatCaps, onSeatName };
            self->m_wl.addListener(reinterpret_cast<wl::WlProxy*>(self->m_seat),
                reinterpret_cast<void (**)(void)>(const_cast<wl::WlSeatListener*>(&kSeatList)), self);
        }
    }
    static void onGlobalRemove(void*, wl::WlRegistry*, uint32_t) {}
    static void onPing(void* data, wl::XdgWmBase* base, uint32_t serial) {
        auto* self = static_cast<WaylandPlatform*>(data);
        self->m_wl.marshal(reinterpret_cast<wl::WlProxy*>(base), 3, serial);
        self->m_wl.flush(self->m_dpy);
    }
    static void onXdgSurfConfigure(void* data, wl::XdgSurface* surf, uint32_t serial) {
        auto* self = static_cast<WaylandPlatform*>(data);
        self->m_wl.marshal(reinterpret_cast<wl::WlProxy*>(surf), 4, serial);
        self->m_wl.marshal(reinterpret_cast<wl::WlProxy*>(self->m_surf), 6);
        self->m_wl.flush(self->m_dpy);
    }
    static void onToplevelConfigure(void* data, wl::XdgToplevel*, int32_t w, int32_t h, void*) {
        auto* self = static_cast<WaylandPlatform*>(data);
        if (w > 0 && h > 0 && (static_cast<u32>(w) != self->m_w || static_cast<u32>(h) != self->m_h)) {
            self->m_w = static_cast<u32>(w);
            self->m_h = static_cast<u32>(h);
            Event e{}; e.kind = EventKind::Resize; e.x = static_cast<f32>(w); e.y = static_cast<f32>(h);
            self->m_events.push_back(e);
        }
    }
    static void onToplevelClose(void* data, wl::XdgToplevel*) {
        static_cast<WaylandPlatform*>(data)->m_closed = true;
    }
    static void onSeatCaps(void* data, wl::WlSeat* seat, uint32_t caps) {
        auto* self = static_cast<WaylandPlatform*>(data);
        if ((caps & wl::kSeatCapPointer) && !self->m_ptr) {
            self->m_ptr = reinterpret_cast<wl::WlPointer*>(
                self->m_wl.marshalConstructor(reinterpret_cast<wl::WlProxy*>(seat), 0, self->m_wl.pointerIface, nullptr));
            static const wl::WlPointerListener kPtrList = {
                onPtrEnter, onPtrLeave, onPtrMotion, onPtrButton, onPtrAxis,
                onPtrFrame, onPtrAxisSrc, onPtrAxisStop, onPtrAxisDiscrete
            };
            self->m_wl.addListener(reinterpret_cast<wl::WlProxy*>(self->m_ptr),
                reinterpret_cast<void (**)(void)>(const_cast<wl::WlPointerListener*>(&kPtrList)), self);
        }
        if ((caps & wl::kSeatCapKeyboard) && !self->m_kb) {
            self->m_kb = reinterpret_cast<wl::WlKeyboard*>(
                self->m_wl.marshalConstructor(reinterpret_cast<wl::WlProxy*>(seat), 1, self->m_wl.keyboardIface, nullptr));
            static const wl::WlKeyboardListener kKbList = {
                onKbKeymap, onKbEnter, onKbLeave, onKbKey, onKbMods, onKbRepeat
            };
            self->m_wl.addListener(reinterpret_cast<wl::WlProxy*>(self->m_kb),
                reinterpret_cast<void (**)(void)>(const_cast<wl::WlKeyboardListener*>(&kKbList)), self);
        }
    }
    static void onSeatName(void*, wl::WlSeat*, const char*) {}
    static void onPtrEnter(void* d, wl::WlPointer*, uint32_t serial, wl::WlSurface*, int32_t sx, int32_t sy) {
        auto* s = static_cast<WaylandPlatform*>(d);
        s->m_ptrSerial = serial;
        s->m_mx = static_cast<f32>(sx) / 256.0f; s->m_my = static_cast<f32>(sy) / 256.0f;
    }
    static void onPtrLeave(void*, wl::WlPointer*, uint32_t, wl::WlSurface*) {}
    static void onPtrMotion(void* d, wl::WlPointer*, uint32_t, int32_t sx, int32_t sy) {
        auto* s = static_cast<WaylandPlatform*>(d);
        s->m_mx = static_cast<f32>(sx) / 256.0f; s->m_my = static_cast<f32>(sy) / 256.0f;
        Event e{}; e.kind = EventKind::MouseMove; e.x = s->m_mx; e.y = s->m_my; e.mods = s->m_mods;
        s->m_events.push_back(e);
    }
    static void onPtrButton(void* d, wl::WlPointer*, uint32_t serial, uint32_t, uint32_t btn, uint32_t state) {
        auto* s = static_cast<WaylandPlatform*>(d);
        s->m_inputSerial = serial;
        MouseBtn mb = MouseBtn::Left;
        if (btn == 273) mb = MouseBtn::Right;
        else if (btn == 274) mb = MouseBtn::Middle;
        Event e{};
        e.kind = state ? EventKind::MouseDown : EventKind::MouseUp;
        e.x = s->m_mx; e.y = s->m_my; e.button = mb; e.mods = s->m_mods;
        s->m_events.push_back(e);
    }
    static void onPtrAxis(void* d, wl::WlPointer*, uint32_t, uint32_t axis, int32_t val) {
        auto* s = static_cast<WaylandPlatform*>(d);
        Event e{}; e.kind = EventKind::MouseWheel; e.x = s->m_mx; e.y = s->m_my; e.mods = s->m_mods;
        f32 delta = -static_cast<f32>(val) / (256.0f * 15.0f);
        if (axis == 0) e.dy = delta; else e.dx = delta;
        s->m_events.push_back(e);
    }
    static void onPtrFrame(void*, wl::WlPointer*) {}
    static void onPtrAxisSrc(void*, wl::WlPointer*, uint32_t) {}
    static void onPtrAxisStop(void*, wl::WlPointer*, uint32_t, uint32_t) {}
    static void onPtrAxisDiscrete(void*, wl::WlPointer*, uint32_t, int32_t) {}
    static void onKbKeymap(void*, wl::WlKeyboard*, uint32_t, int32_t fd, uint32_t) { if (fd >= 0) close(fd); }
    static void onKbEnter(void* d, wl::WlKeyboard*, uint32_t, wl::WlSurface*, void*) {
        auto* s = static_cast<WaylandPlatform*>(d); s->m_focused = true;
        Event e{}; e.kind = EventKind::FocusGained; s->m_events.push_back(e);
    }
    static void onKbLeave(void* d, wl::WlKeyboard*, uint32_t, wl::WlSurface*) {
        auto* s = static_cast<WaylandPlatform*>(d); s->m_focused = false;
        Event e{}; e.kind = EventKind::FocusLost; s->m_events.push_back(e);
    }
    static void onKbKey(void* d, wl::WlKeyboard*, uint32_t serial, uint32_t, uint32_t key, uint32_t state) {
        auto* s = static_cast<WaylandPlatform*>(d);
        s->m_inputSerial = serial;
        if (key == 42 || key == 54) { if (state) s->m_mods |= ModShift; else s->m_mods &= ~ModShift; }
        if (key == 29 || key == 97) { if (state) s->m_mods |= ModCtrl; else s->m_mods &= ~ModCtrl; }
        if (key == 56 || key == 100) { if (state) s->m_mods |= ModAlt; else s->m_mods &= ~ModAlt; }
        Key k = wl::evdevToKey(key);
        if (k != Key::None) {
            Event e{}; e.kind = state ? EventKind::KeyDown : EventKind::KeyUp; e.key = k; e.mods = s->m_mods;
            s->m_events.push_back(e);
        }
        if (state && (s->m_mods & (ModCtrl | ModAlt)) == 0) {
            u32 cp = wl::evdevToAscii(key, (s->m_mods & ModShift) != 0);
            if (cp >= 32) {
                Event te{}; te.kind = EventKind::TextInput; te.codepoint = cp;
                s->m_events.push_back(te);
            }
        }
    }
    static void onKbMods(void* d, wl::WlKeyboard*, uint32_t, uint32_t dep, uint32_t, uint32_t, uint32_t) {
        auto* s = static_cast<WaylandPlatform*>(d);
        u8 m = ModNone;
        if (dep & 1u) m |= ModShift;
        if (dep & 4u) m |= ModCtrl;
        if (dep & 8u) m |= ModAlt;
        s->m_mods = m;
    }
    static void onKbRepeat(void*, wl::WlKeyboard*, int32_t, int32_t) {}
    static void onDsTarget(void*, wl::WlDataSource*, const char*) {}
    static void onDsSend(void* d, wl::WlDataSource*, const char*, int32_t fd) {
        auto* s = static_cast<WaylandPlatform*>(d);
        if (fd >= 0) {
            if (!s->m_clip.empty()) {
                ssize_t wr = write(fd, s->m_clip.data(), s->m_clip.size());
                (void)wr;
            }
            close(fd);
        }
    }
    static void onDsCancel(void* d, wl::WlDataSource* src) {
        auto* s = static_cast<WaylandPlatform*>(d);
        if (s->m_dataSrc == src) {
            s->m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(src));
            s->m_dataSrc = nullptr;
        }
    }
    static void onDataOffer(void*, wl::WlDataDevice*, wl::WlDataOffer*) {}
    static void onDataEnter(void*, wl::WlDataDevice*, uint32_t, wl::WlSurface*, int32_t, int32_t, wl::WlDataOffer*) {}
    static void onDataLeave(void*, wl::WlDataDevice*) {}
    static void onDataMotion(void*, wl::WlDataDevice*, uint32_t, int32_t, int32_t) {}
    static void onDataDrop(void*, wl::WlDataDevice*) {}
    static void onDataSelection(void* d, wl::WlDataDevice*, wl::WlDataOffer* offer) {
        auto* s = static_cast<WaylandPlatform*>(d);
        if (s->m_selOffer && s->m_selOffer != offer) {
            s->m_wl.proxyDestroy(reinterpret_cast<wl::WlProxy*>(s->m_selOffer));
        }
        s->m_selOffer = offer;
    }

    wl::WlApi m_wl{};
    wl::WlCursorApi m_curApi{};
    wl::WlCursorTheme* m_curTheme = nullptr;
    wl::WlSurface* m_curSurf = nullptr;
    wl::WlShm* m_shm = nullptr;
    wl::WlDataDeviceManager* m_dataMgr = nullptr;
    wl::WlDataDevice* m_dataDev = nullptr;
    wl::WlDataSource* m_dataSrc = nullptr;
    wl::WlDataOffer* m_selOffer = nullptr;
    uint32_t m_ptrSerial = 0;
    uint32_t m_inputSerial = 0;
    wl::WlDisplay* m_dpy = nullptr;
    wl::WlRegistry* m_reg = nullptr;
    wl::WlCompositor* m_comp = nullptr;
    wl::XdgWmBase* m_wmBase = nullptr;
    wl::WlSurface* m_surf = nullptr;
    wl::XdgSurface* m_xdgSurf = nullptr;
    wl::XdgToplevel* m_toplevel = nullptr;
    wl::WlSeat* m_seat = nullptr;
    wl::WlPointer* m_ptr = nullptr;
    wl::WlKeyboard* m_kb = nullptr;
    u32 m_w = 1280, m_h = 800;
    f32 m_dpi = 1.0f;
    f32 m_mx = 0.0f, m_my = 0.0f;
    u8 m_mods = ModNone;
    f64 m_start = 0.0;
    bool m_closed = false, m_max = false, m_focused = true;
    std::string m_clip;
    std::vector<Event> m_events;
};

}

Platform* createWaylandPlatform() { return new WaylandPlatform(); }
void* linuxCurrentWaylandDisplay() { return gCurrentWlDisplay; }
bool linuxIsWayland() { return gCurrentWlDisplay != nullptr; }

Platform* createLinuxPlatform() {
    const char* pref = std::getenv("LAQUE_PLATFORM");
    if (pref && strcmp(pref, "x11") == 0) return createX11Platform();
    if (pref && strcmp(pref, "wayland") == 0) return createWaylandPlatform();
    if (std::getenv("WAYLAND_DISPLAY")) {
        void* probe = dlopen("libwayland-client.so.0", RTLD_NOW | RTLD_LOCAL);
        if (probe) { dlclose(probe); return createWaylandPlatform(); }
    }
    return createX11Platform();
}

}

#endif

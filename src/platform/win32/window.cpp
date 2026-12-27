#include "platform/win32/internal.h"
#include "core/str.h"

#include <dwmapi.h>
#include <algorithm>

namespace laque {

namespace {

constexpr const wchar_t* kWindowClass = L"LaqueWindowClass";

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto* st = reinterpret_cast<Win32State*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (st) return handleWin32Message(*st, hwnd, msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

class Win32Platform final : public Platform {
public:
    bool create(const WindowDesc& desc) override {
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        QueryPerformanceFrequency(&m_st.freq);
        QueryPerformanceCounter(&m_st.start);

        m_st.hinst = GetModuleHandleW(nullptr);
        m_st.frameless = desc.frameless;
        m_st.overlay = desc.overlay;
        m_st.minW = desc.minWidth;
        m_st.minH = desc.minHeight;
        m_st.closed = false;

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
        wc.lpfnWndProc = wndProc;
        wc.hInstance = m_st.hinst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kWindowClass;
        RegisterClassExW(&wc);

        DWORD exStyle = 0;
        DWORD style = WS_OVERLAPPEDWINDOW;
        int sx = 0;
        int sy = 0;
        int ww = desc.width;
        int wh = desc.height;

        if (desc.overlay) {
            exStyle = WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP;
            style = WS_POPUP;
            ww = GetSystemMetrics(SM_CXSCREEN);
            wh = GetSystemMetrics(SM_CYSCREEN);
            m_st.frameless = false;
        } else {
            if (!desc.resizable) style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
            RECT wr{ 0, 0, desc.width, desc.height };
            if (!desc.frameless) {
                AdjustWindowRectEx(&wr, style, FALSE, 0);
            }
            ww = wr.right - wr.left;
            wh = wr.bottom - wr.top;
            sx = (GetSystemMetrics(SM_CXSCREEN) - ww) / 2;
            sy = (GetSystemMetrics(SM_CYSCREEN) - wh) / 2;
            if (sx < 0) sx = CW_USEDEFAULT;
            if (sy < 0) sy = CW_USEDEFAULT;
        }

        std::wstring title = utf8ToWide(desc.title);
        m_st.hwnd = CreateWindowExW(
            exStyle, kWindowClass, title.c_str(), style,
            sx, sy, ww, wh, nullptr, nullptr, m_st.hinst, &m_st);
        if (!m_st.hwnd) return false;

        UINT dpiVal = GetDpiForWindow(m_st.hwnd);
        m_st.dpi = dpiVal > 0 ? static_cast<f32>(dpiVal) / 96.0f : 1.0f;

        if (!desc.overlay) {
            BOOL dark = desc.darkTitlebar ? TRUE : FALSE;
            DwmSetWindowAttribute(m_st.hwnd, 20, &dark, sizeof(dark));
            if (desc.frameless) {
                MARGINS m{ 0, 0, 0, 1 };
                DwmExtendFrameIntoClientArea(m_st.hwnd, &m);
                DWORD corner = 2;
                DwmSetWindowAttribute(m_st.hwnd, 33, &corner, sizeof(corner));
                SetWindowPos(m_st.hwnd, nullptr, 0, 0, 0, 0,
                    SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);
            }
        }

        RECT cr{};
        GetClientRect(m_st.hwnd, &cr);
        m_st.width = static_cast<u32>(std::max<LONG>(1, cr.right - cr.left));
        m_st.height = static_cast<u32>(std::max<LONG>(1, cr.bottom - cr.top));

        ShowWindow(m_st.hwnd, SW_SHOW);
        UpdateWindow(m_st.hwnd);
        return true;
    }

    void destroy() override {
        if (m_st.hwnd) {
            DestroyWindow(m_st.hwnd);
            m_st.hwnd = nullptr;
        }
    }

    bool shouldClose() const override { return m_st.closed; }
    void requestClose() override {
        m_st.closed = true;
        if (m_st.hwnd) PostMessageW(m_st.hwnd, WM_CLOSE, 0, 0);
    }
    void minimize() override {
        if (m_st.hwnd) ShowWindow(m_st.hwnd, SW_MINIMIZE);
    }
    void toggleMaximize() override {
        if (!m_st.hwnd) return;
        ShowWindow(m_st.hwnd, IsZoomed(m_st.hwnd) ? SW_RESTORE : SW_MAXIMIZE);
    }
    bool isMaximized() const override {
        return m_st.hwnd && IsZoomed(m_st.hwnd) != FALSE;
    }

    void pollEvents() override {
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                m_st.closed = true;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    void waitEvents(u32 timeoutMs) override {
        MsgWaitForMultipleObjects(0, nullptr, FALSE, timeoutMs, QS_ALLINPUT);
        pollEvents();
    }

    u32 popEvents(Event* out, u32 capacity) override {
        u32 n = static_cast<u32>(m_st.events.size());
        if (n > capacity) n = capacity;
        for (u32 i = 0; i < n; ++i) out[i] = m_st.events[i];
        if (n > 0) m_st.events.erase(m_st.events.begin(), m_st.events.begin() + n);
        return n;
    }

    Vec2 clientSize() const override {
        return { static_cast<f32>(m_st.width), static_cast<f32>(m_st.height) };
    }
    f32 dpiScale() const override { return m_st.dpi; }
    void setCursor(Cursor c) override {
        m_st.cursor = c;
        setWin32Cursor(c);
    }
    void setTitle(Str title) override {
        if (m_st.hwnd) {
            std::wstring w = utf8ToWide(title);
            SetWindowTextW(m_st.hwnd, w.c_str());
        }
    }
    Str clipboard() override {
        m_st.clipBuf = getWin32Clipboard(m_st.hwnd);
        return m_st.clipBuf;
    }
    void setClipboard(Str text) override { setWin32Clipboard(m_st.hwnd, text); }
    void setHitTest(HitTestFn fn, void* user) override {
        m_st.hitTest = fn;
        m_st.hitUser = user;
    }
    void setOverlayVisible(bool visible) override {
        if (!m_st.hwnd || !m_st.overlay) return;
        LONG_PTR ex = GetWindowLongPtrW(m_st.hwnd, GWL_EXSTYLE);
        if (visible) {
            ex &= ~(WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
            SetWindowLongPtrW(m_st.hwnd, GWL_EXSTYLE, ex);
            ShowWindow(m_st.hwnd, SW_SHOW);
            SetWindowPos(m_st.hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
            SetForegroundWindow(m_st.hwnd);
        } else {
            ex |= WS_EX_TRANSPARENT | WS_EX_NOACTIVATE;
            SetWindowLongPtrW(m_st.hwnd, GWL_EXSTYLE, ex);
            ShowWindow(m_st.hwnd, SW_HIDE);
        }
    }
    bool isKeyDownGlobal(Key key) const override {
        int vk = 0;
        if (key == Key::Insert) vk = VK_INSERT;
        else if (key == Key::Ctrl) vk = VK_CONTROL;
        else if (key == Key::Escape) vk = VK_ESCAPE;
        else if (key >= Key::A && key <= Key::Z) vk = 'A' + (static_cast<int>(key) - static_cast<int>(Key::A));
        else if (key >= Key::D0 && key <= Key::D9) vk = '0' + (static_cast<int>(key) - static_cast<int>(Key::D0));
        else if (key >= Key::F1 && key <= Key::F12) vk = VK_F1 + (static_cast<int>(key) - static_cast<int>(Key::F1));
        if (vk == 0) return false;
        return (GetAsyncKeyState(vk) & 0x8000) != 0;
    }
    void* nativeHandle() const override { return m_st.hwnd; }
    f64 timeSeconds() const override {
        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        return static_cast<f64>(now.QuadPart - m_st.start.QuadPart) / static_cast<f64>(m_st.freq.QuadPart);
    }

private:
    Win32State m_st{};
};

}

Platform* createWin32Platform() {
    return new Win32Platform();
}

}

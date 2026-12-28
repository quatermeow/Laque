#include "platform/win32/internal.h"
#include "core/str.h"

#include <dwmapi.h>
#include <shellapi.h>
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
        m_st.startMaximized = desc.startMaximized && !desc.overlay;
        m_st.shown = false;
        m_st.minW = desc.minWidth;
            m_st.minH = desc.minHeight;
        m_st.isPrimary = desc.primary;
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
            exStyle = WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP | WS_EX_NOACTIVATE;
            style = WS_POPUP;
            ww = GetSystemMetrics(SM_CXSCREEN);
            wh = GetSystemMetrics(SM_CYSCREEN);
            m_st.frameless = false;
        } else {
            if (!desc.resizable) style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
            if (desc.alwaysOnTop) exStyle |= WS_EX_TOPMOST;
            RECT wr{ 0, 0, desc.width, desc.height };
            if (!desc.frameless) AdjustWindowRectEx(&wr, style, FALSE, 0);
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

        if (desc.overlay) {
            DWORD corner = 1;
            DwmSetWindowAttribute(m_st.hwnd, 33, &corner, sizeof(corner));
            COLORREF noBorder = 0xFFFFFFFEu;
            DwmSetWindowAttribute(m_st.hwnd, 34, &noBorder, sizeof(noBorder));
        } else {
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
        if (desc.clickThrough) setWin32ClickThrough(m_st.hwnd, true);
        if (desc.alwaysOnTop) setWin32AlwaysOnTop(m_st.hwnd, true);

        RECT cr{};
        GetClientRect(m_st.hwnd, &cr);
        m_st.width = static_cast<u32>(std::max<LONG>(1, cr.right - cr.left));
        m_st.height = static_cast<u32>(std::max<LONG>(1, cr.bottom - cr.top));

        if (!desc.overlay) DragAcceptFiles(m_st.hwnd, TRUE);
        return true;
    }

    void show() override {
        if (!m_st.hwnd || m_st.shown) return;
        m_st.shown = true;
        if (m_st.overlay) return;
        ShowWindow(m_st.hwnd, m_st.startMaximized ? SW_SHOWMAXIMIZED : SW_SHOW);
        UpdateWindow(m_st.hwnd);
    }

    void destroy() override {
        releaseWin32Accessibility(m_st);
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
    void minimize() override { if (m_st.hwnd) ShowWindow(m_st.hwnd, SW_MINIMIZE); }
    void toggleMaximize() override {
        if (!m_st.hwnd) return;
        ShowWindow(m_st.hwnd, IsZoomed(m_st.hwnd) ? SW_RESTORE : SW_MAXIMIZE);
    }
    bool isMaximized() const override { return m_st.hwnd && IsZoomed(m_st.hwnd) != FALSE; }
    bool isMinimized() const override { return m_st.hwnd && IsIconic(m_st.hwnd) != FALSE; }
    bool isFocused() const override { return m_st.focused; }
    void focusWindow() override {
        if (!m_st.hwnd) return;
        ShowWindow(m_st.hwnd, IsIconic(m_st.hwnd) ? SW_RESTORE : SW_SHOW);
        SetForegroundWindow(m_st.hwnd);
        SetFocus(m_st.hwnd);
    }
    void setMinSize(i32 w, i32 h) override { m_st.minW = w; m_st.minH = h; }

    void pollEvents() override {
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { m_st.closed = true; break; }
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

    Vec2 clientSize() const override { return { static_cast<f32>(m_st.width), static_cast<f32>(m_st.height) }; }
    f32 dpiScale() const override { return m_st.dpi; }
    void setCursor(Cursor c) override { m_st.cursor = c; setWin32Cursor(c); }
    void setTitle(Str title) override {
        if (m_st.hwnd) {
            std::wstring w = utf8ToWide(title);
            SetWindowTextW(m_st.hwnd, w.c_str());
        }
    }
    bool hasClipboardText() override { return hasWin32ClipboardText(); }
    Str clipboard() override { m_st.clipBuf = getWin32Clipboard(m_st.hwnd); return m_st.clipBuf; }
    void setClipboard(Str text) override { setWin32Clipboard(m_st.hwnd, text); }
    void setHitTest(HitTestFn fn, void* user) override { m_st.hitTest = fn; m_st.hitUser = user; }
    void setOverlayVisible(bool visible) override {
        if (!m_st.hwnd || !m_st.overlay) return;
        LONG_PTR ex = GetWindowLongPtrW(m_st.hwnd, GWL_EXSTYLE);
        if (visible) {
            ex &= ~(WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
            SetWindowLongPtrW(m_st.hwnd, GWL_EXSTYLE, ex);
            ShowWindow(m_st.hwnd, SW_SHOW);
            SetWindowPos(m_st.hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
            SetForegroundWindow(m_st.hwnd);
        } else {
            ex |= (WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
            SetWindowLongPtrW(m_st.hwnd, GWL_EXSTYLE, ex);
            SetWindowPos(m_st.hwnd, nullptr, 0, 0, 0, 0,
                SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_HIDEWINDOW);
            ShowWindow(m_st.hwnd, SW_HIDE);
        }
    }
    void setAlwaysOnTop(bool top) override { setWin32AlwaysOnTop(m_st.hwnd, top); }
    void setClickThrough(bool enabled) override { setWin32ClickThrough(m_st.hwnd, enabled); }
    void setWindowOpacity(f32 opacity) override { setWin32WindowOpacity(m_st.hwnd, opacity); }
    void setWindowPos(i32 x, i32 y) override {
        if (m_st.hwnd) SetWindowPos(m_st.hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    Vec2 windowPos() const override {
        if (!m_st.hwnd) return {};
        RECT r{};
        if (GetWindowRect(m_st.hwnd, &r)) return { static_cast<f32>(r.left), static_cast<f32>(r.top) };
        return {};
    }
    Vec2 screenSize() const override { return getWin32ScreenSize(); }
    Rect workArea() const override { return getWin32WorkArea(m_st.hwnd); }
    bool isKeyDownGlobal(Key key) const override { return isWin32KeyDownGlobal(key); }
    void* nativeHandle() const override { return m_st.hwnd; }
    f64 timeSeconds() const override {
        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        return static_cast<f64>(now.QuadPart - m_st.start.QuadPart) / static_cast<f64>(m_st.freq.QuadPart);
    }
    Span<const Str> droppedFiles() const override {
        return { m_st.dropSpans.data(), static_cast<u32>(m_st.dropSpans.size()) };
    }
    void clearDroppedFiles() override { m_st.dropSpans.clear(); m_st.dropStorage.clear(); }
    Str imeText() const override { return m_st.imeBuf; }
    u32 imeCursor() const override { return m_st.imeCursorPos; }
    void setImeRect(Rect r) override { setWin32ImeRect(m_st.hwnd, m_st.dpi, r); }
    Str openFileDialog(Str title, Str filter) override {
        m_st.dialogBuf = runWin32FileDialog(m_st.hwnd, false, title, {}, filter);
        return m_st.dialogBuf;
    }
    Str saveFileDialog(Str title, Str defaultName, Str filter) override {
        m_st.dialogBuf = runWin32FileDialog(m_st.hwnd, true, title, defaultName, filter);
        return m_st.dialogBuf;
    }
    Str pickFolderDialog(Str title) override {
        m_st.dialogBuf = runWin32FolderDialog(m_st.hwnd, title);
        return m_st.dialogBuf;
    }
    bool openUrl(Str url) override { return openWin32Url(m_st.hwnd, url); }
    bool revealPath(Str path) override { return revealWin32Path(path); }
    void updateAccessibility(Span<const A11yNode> nodes) override { updateWin32Accessibility(m_st, nodes); }
    bool accessibilityRequested() const override { return m_st.a11yRequested; }

private:
    Win32State m_st{};
};

}

Platform* createWin32Platform() {
    return new Win32Platform();
}

}

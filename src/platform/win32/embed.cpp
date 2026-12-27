#include "platform/win32/internal.h"
#include "text/dwrite/internal.h"
#include <embed.h>
#include <algorithm>

namespace laque {

namespace {

class ExternalWin32Platform final : public Platform {
public:
    explicit ExternalWin32Platform(HWND hwnd) {
        QueryPerformanceFrequency(&m_st.freq);
        QueryPerformanceCounter(&m_st.start);
        m_st.hwnd = hwnd;
        if (hwnd) {
            UINT dpiVal = GetDpiForWindow(hwnd);
            m_st.dpi = dpiVal > 0 ? static_cast<f32>(dpiVal) / 96.0f : 1.0f;
            RECT cr{};
            GetClientRect(hwnd, &cr);
            m_st.width = static_cast<u32>(std::max<LONG>(1, cr.right - cr.left));
            m_st.height = static_cast<u32>(std::max<LONG>(1, cr.bottom - cr.top));
        }
    }

    bool create(const WindowDesc&) override { return m_st.hwnd != nullptr; }
    void destroy() override { m_st.hwnd = nullptr; }
    bool shouldClose() const override { return m_st.closed; }
    void requestClose() override { m_st.closed = true; }
    void minimize() override {}
    void toggleMaximize() override {}
    bool isMaximized() const override { return m_st.hwnd && IsZoomed(m_st.hwnd) != FALSE; }
    bool isMinimized() const override { return m_st.hwnd && IsIconic(m_st.hwnd) != FALSE; }
    bool isFocused() const override { return m_st.focused; }
    void pollEvents() override {}
    void waitEvents(u32) override {}
    u32 popEvents(Event* out, u32 capacity) override {
        u32 n = static_cast<u32>(m_st.events.size());
        if (n > capacity) n = capacity;
        for (u32 i = 0; i < n; ++i) out[i] = m_st.events[i];
        if (n > 0) m_st.events.erase(m_st.events.begin(), m_st.events.begin() + n);
        return n;
    }
    Vec2 clientSize() const override {
        if (m_st.hwnd) {
            RECT cr{};
            if (GetClientRect(m_st.hwnd, &cr)) {
                return {
                    static_cast<f32>(std::max<LONG>(1, cr.right - cr.left)),
                    static_cast<f32>(std::max<LONG>(1, cr.bottom - cr.top))
                };
            }
        }
        return { static_cast<f32>(m_st.width), static_cast<f32>(m_st.height) };
    }
    f32 dpiScale() const override { return m_st.dpi; }
    void setCursor(Cursor c) override { m_st.cursor = c; setWin32Cursor(c); }
    void setTitle(Str) override {}
    bool hasClipboardText() override { return hasWin32ClipboardText(); }
    Str clipboard() override { m_st.clipBuf = getWin32Clipboard(m_st.hwnd); return m_st.clipBuf; }
    void setClipboard(Str text) override { setWin32Clipboard(m_st.hwnd, text); }
    void setHitTest(HitTestFn fn, void* user) override { m_st.hitTest = fn; m_st.hitUser = user; }
    void setOverlayVisible(bool) override {}
    void setAlwaysOnTop(bool top) override { setWin32AlwaysOnTop(m_st.hwnd, top); }
    void setClickThrough(bool enabled) override { setWin32ClickThrough(m_st.hwnd, enabled); }
    void setWindowOpacity(f32 opacity) override { setWin32WindowOpacity(m_st.hwnd, opacity); }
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

    Win32State m_st{};
};

}

Platform* createExternalPlatform(void* nativeWindow) {
    return new ExternalWin32Platform(static_cast<HWND>(nativeWindow));
}

bool feedExternalMessage(Platform& platform, u32 msg, u64 wParam, i64 lParam) {
    auto* ext = dynamic_cast<ExternalWin32Platform*>(&platform);
    if (!ext) return false;
    if (msg == WM_CLOSE || msg == WM_DESTROY) {
        ext->m_st.closed = true;
        return false;
    }
    size_t before = ext->m_st.events.size();
    handleWin32Message(ext->m_st, ext->m_st.hwnd, msg, static_cast<WPARAM>(wParam), static_cast<LPARAM>(lParam));
    return ext->m_st.events.size() > before;
}

TextEngine* createSystemTextEngine() {
    return createDWriteTextEngine();
}

}

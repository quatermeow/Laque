#include "platform/win32/internal.h"
#include "core/str.h"
#include <imm.h>
#include <shellapi.h>
#include <windowsx.h>
#include <algorithm>

namespace laque {

Key translateWinKey(WPARAM vk) {
    if (vk >= 'A' && vk <= 'Z') return static_cast<Key>(static_cast<u16>(Key::A) + (vk - 'A'));
    if (vk >= '0' && vk <= '9') return static_cast<Key>(static_cast<u16>(Key::D0) + (vk - '0'));
    if (vk >= VK_F1 && vk <= VK_F12) return static_cast<Key>(static_cast<u16>(Key::F1) + (vk - VK_F1));
    switch (vk) {
    case VK_ESCAPE: return Key::Escape;
    case VK_RETURN: return Key::Enter;
    case VK_TAB: return Key::Tab;
    case VK_BACK: return Key::Backspace;
    case VK_DELETE: return Key::Delete;
    case VK_SPACE: return Key::Space;
    case VK_LEFT: return Key::Left;
    case VK_RIGHT: return Key::Right;
    case VK_UP: return Key::Up;
    case VK_DOWN: return Key::Down;
    case VK_HOME: return Key::Home;
    case VK_END: return Key::End;
    case VK_PRIOR: return Key::PageUp;
    case VK_NEXT: return Key::PageDown;
    case VK_INSERT: return Key::Insert;
    case VK_CONTROL:
    case VK_LCONTROL:
    case VK_RCONTROL: return Key::Ctrl;
    case VK_SHIFT:
    case VK_LSHIFT:
    case VK_RSHIFT: return Key::Shift;
    case VK_MENU:
    case VK_LMENU:
    case VK_RMENU: return Key::Alt;
    case VK_LWIN:
    case VK_RWIN: return Key::Super;
    case VK_OEM_5: return Key::Backslash;
    case VK_OEM_2: return Key::Slash;
    case VK_OEM_COMMA: return Key::Comma;
    case VK_OEM_PERIOD: return Key::Period;
    case VK_OEM_MINUS: return Key::Minus;
    case VK_OEM_PLUS: return Key::Equal;
    default: return Key::None;
    }
}

u8 queryWinMods() {
    u8 m = ModNone;
    if (GetKeyState(VK_CONTROL) & 0x8000) m |= ModCtrl;
    if (GetKeyState(VK_SHIFT) & 0x8000) m |= ModShift;
    if (GetKeyState(VK_MENU) & 0x8000) m |= ModAlt;
    if ((GetKeyState(VK_LWIN) & 0x8000) || (GetKeyState(VK_RWIN) & 0x8000)) m |= ModSuper;
    return m;
}

LRESULT handleWin32Message(Win32State& st, HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto toLogical = [&](int px) -> f32 { return static_cast<f32>(px) / st.dpi; };

    switch (msg) {
    case WM_CLOSE:
        st.closed = true;
        return 0;
    case WM_DESTROY:
        if (st.isPrimary) PostQuitMessage(0);
        return 0;
    case WM_GETOBJECT:
        if (static_cast<long>(lp) == static_cast<long>(0xFFFFFFFC)) {
            return handleWin32GetObject(st, hwnd, wp, lp);
        }
        break;
    case WM_NCCALCSIZE:
        if (st.frameless && wp == TRUE) {
            if (IsZoomed(hwnd)) {
                auto* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(lp);
                HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
                MONITORINFO mi{};
                mi.cbSize = sizeof(mi);
                if (GetMonitorInfoW(mon, &mi)) {
                    params->rgrc[0] = mi.rcWork;
                }
            }
            return 0;
        }
        break;
    case WM_NCHITTEST:
        if (st.frameless && st.hitTest) {
            POINT pt{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            ScreenToClient(hwnd, &pt);
            HitZone hz = st.hitTest(st.hitUser, toLogical(pt.x), toLogical(pt.y));
            switch (hz) {
            case HitZone::Caption: return HTCAPTION;
            case HitZone::Left: return HTLEFT;
            case HitZone::Right: return HTRIGHT;
            case HitZone::Top: return HTTOP;
            case HitZone::Bottom: return HTBOTTOM;
            case HitZone::TopLeft: return HTTOPLEFT;
            case HitZone::TopRight: return HTTOPRIGHT;
            case HitZone::BottomLeft: return HTBOTTOMLEFT;
            case HitZone::BottomRight: return HTBOTTOMRIGHT;
            case HitZone::Client: return HTCLIENT;
            }
        }
        break;
    case WM_GETMINMAXINFO: {
        auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
        mmi->ptMinTrackSize.x = static_cast<LONG>(st.minW * st.dpi);
        mmi->ptMinTrackSize.y = static_cast<LONG>(st.minH * st.dpi);
        return 0;
    }
    case WM_SIZE: {
        st.width = static_cast<u32>(std::max<LONG>(1, LOWORD(lp)));
        st.height = static_cast<u32>(std::max<LONG>(1, HIWORD(lp)));
        Event ev{};
        ev.kind = EventKind::Resize;
        ev.x = static_cast<f32>(st.width);
        ev.y = static_cast<f32>(st.height);
        st.events.push_back(ev);
        return 0;
    }
    case WM_DPICHANGED: {
        UINT nd = HIWORD(wp);
        st.dpi = nd > 0 ? static_cast<f32>(nd) / 96.0f : 1.0f;
        const RECT* nr = reinterpret_cast<const RECT*>(lp);
        SetWindowPos(hwnd, nullptr, nr->left, nr->top, nr->right - nr->left, nr->bottom - nr->top,
            SWP_NOZORDER | SWP_NOACTIVATE);
        Event ev{};
        ev.kind = EventKind::DpiChange;
        ev.x = st.dpi;
        st.events.push_back(ev);
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            setWin32Cursor(st.cursor);
            return TRUE;
        }
        break;
    case WM_MOUSEMOVE: {
        if (!st.trackingMouse) {
            TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
            st.trackingMouse = true;
        }
        Event ev{};
        ev.kind = EventKind::MouseMove;
        ev.x = toLogical(GET_X_LPARAM(lp));
        ev.y = toLogical(GET_Y_LPARAM(lp));
        ev.mods = queryWinMods();
        st.events.push_back(ev);
        return 0;
    }
    case WM_MOUSELEAVE: {
        st.trackingMouse = false;
        Event ev{};
        ev.kind = EventKind::MouseLeave;
        st.events.push_back(ev);
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN: {
        SetCapture(hwnd);
        Event ev{};
        ev.kind = EventKind::MouseDown;
        ev.button = (msg == WM_RBUTTONDOWN) ? MouseBtn::Right :
                    (msg == WM_MBUTTONDOWN) ? MouseBtn::Middle : MouseBtn::Left;
        ev.x = toLogical(GET_X_LPARAM(lp));
        ev.y = toLogical(GET_Y_LPARAM(lp));
        ev.mods = queryWinMods();
        st.events.push_back(ev);
        return 0;
    }
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
    case WM_MBUTTONUP: {
        ReleaseCapture();
        Event ev{};
        ev.kind = EventKind::MouseUp;
        ev.button = (msg == WM_RBUTTONUP) ? MouseBtn::Right :
                    (msg == WM_MBUTTONUP) ? MouseBtn::Middle : MouseBtn::Left;
        ev.x = toLogical(GET_X_LPARAM(lp));
        ev.y = toLogical(GET_Y_LPARAM(lp));
        ev.mods = queryWinMods();
        st.events.push_back(ev);
        return 0;
    }
    case WM_MOUSEWHEEL: {
        Event ev{};
        ev.kind = EventKind::MouseWheel;
        ev.dy = static_cast<f32>(GET_WHEEL_DELTA_WPARAM(wp)) / static_cast<f32>(WHEEL_DELTA);
        ev.mods = queryWinMods();
        st.events.push_back(ev);
        return 0;
    }
    case WM_MOUSEHWHEEL: {
        Event ev{};
        ev.kind = EventKind::MouseWheel;
        ev.dx = static_cast<f32>(GET_WHEEL_DELTA_WPARAM(wp)) / static_cast<f32>(WHEEL_DELTA);
        ev.mods = queryWinMods();
        st.events.push_back(ev);
        return 0;
    }
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN: {
        Key k = translateWinKey(wp);
        if (k != Key::None) {
            Event ev{};
            ev.kind = EventKind::KeyDown;
            ev.key = k;
            ev.mods = queryWinMods();
            ev.repeat = (lp & (1 << 30)) != 0;
            st.events.push_back(ev);
        }
        if (msg == WM_KEYDOWN) return 0;
        break;
    }
    case WM_KEYUP:
    case WM_SYSKEYUP: {
        Key k = translateWinKey(wp);
        if (k != Key::None) {
            Event ev{};
            ev.kind = EventKind::KeyUp;
            ev.key = k;
            ev.mods = queryWinMods();
            st.events.push_back(ev);
        }
        break;
    }
    case WM_CHAR: {
        u32 cp = static_cast<u32>(wp);
        if (cp >= 32 && cp != 127) {
            Event ev{};
            ev.kind = EventKind::TextInput;
            ev.codepoint = cp;
            st.events.push_back(ev);
        }
        return 0;
    }
    case WM_DROPFILES: {
        HDROP drop = reinterpret_cast<HDROP>(wp);
        POINT pt{};
        DragQueryPoint(drop, &pt);
        UINT count = DragQueryFileW(drop, 0xFFFFFFFFu, nullptr, 0);
        st.dropStorage.clear();
        st.dropSpans.clear();
        st.dropStorage.reserve(count);
        for (UINT i = 0; i < count; ++i) {
            UINT len = DragQueryFileW(drop, i, nullptr, 0);
            if (len == 0) continue;
            std::wstring buf(len + 1, L'\0');
            DragQueryFileW(drop, i, buf.data(), len + 1);
            st.dropStorage.push_back(wideToUtf8(buf.c_str(), len));
        }
        DragFinish(drop);
        for (const auto& s : st.dropStorage) st.dropSpans.push_back(s);
        Event ev{};
        ev.kind = EventKind::FileDrop;
        ev.x = toLogical(pt.x);
        ev.y = toLogical(pt.y);
        st.events.push_back(ev);
        return 0;
    }
    case WM_IME_STARTCOMPOSITION:
        st.imeBuf.clear();
        st.imeCursorPos = 0;
        break;
    case WM_IME_COMPOSITION: {
        HIMC himc = ImmGetContext(hwnd);
        if (himc) {
            if (lp & GCS_COMPSTR) {
                LONG bytes = ImmGetCompositionStringW(himc, GCS_COMPSTR, nullptr, 0);
                if (bytes > 0) {
                    std::wstring buf(static_cast<size_t>(bytes) / sizeof(wchar_t), L'\0');
                    ImmGetCompositionStringW(himc, GCS_COMPSTR, buf.data(), static_cast<DWORD>(bytes));
                    st.imeBuf = wideToUtf8(buf.data(), buf.size());
                } else {
                    st.imeBuf.clear();
                }
                if (lp & GCS_CURSORPOS) {
                    LONG cpos = ImmGetCompositionStringW(himc, GCS_CURSORPOS, nullptr, 0);
                    st.imeCursorPos = cpos > 0 ? static_cast<u32>(cpos) : 0u;
                }
                Event ev{};
                ev.kind = EventKind::ImeComposition;
                st.events.push_back(ev);
            }
            ImmReleaseContext(hwnd, himc);
        }
        break;
    }
    case WM_IME_ENDCOMPOSITION: {
        st.imeBuf.clear();
        st.imeCursorPos = 0;
        Event ev{};
        ev.kind = EventKind::ImeComposition;
        st.events.push_back(ev);
        break;
    }
    case WM_KILLFOCUS: {
        st.focused = false;
        Event ev{};
        ev.kind = EventKind::FocusLost;
        st.events.push_back(ev);
        return 0;
    }
    case WM_SETFOCUS: {
        st.focused = true;
        Event ev{};
        ev.kind = EventKind::FocusGained;
        st.events.push_back(ev);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}

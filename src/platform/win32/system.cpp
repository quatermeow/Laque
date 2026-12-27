#include "platform/win32/internal.h"
#include "core/str.h"
#include <commdlg.h>
#include <imm.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <algorithm>
#include <cstring>

namespace laque {

void setWin32Cursor(Cursor c) {
    LPCWSTR id = IDC_ARROW;
    switch (c) {
    case Cursor::Arrow: id = IDC_ARROW; break;
    case Cursor::Hand: id = IDC_HAND; break;
    case Cursor::IBeam: id = IDC_IBEAM; break;
    case Cursor::ResizeEW: id = IDC_SIZEWE; break;
    case Cursor::ResizeNS: id = IDC_SIZENS; break;
    case Cursor::ResizeNWSE: id = IDC_SIZENWSE; break;
    case Cursor::ResizeNESW: id = IDC_SIZENESW; break;
    }
    SetCursor(LoadCursorW(nullptr, id));
}

bool isWin32KeyDownGlobal(Key key) {
    int vk = 0;
    if (key >= Key::A && key <= Key::Z) vk = 'A' + (static_cast<int>(key) - static_cast<int>(Key::A));
    else if (key >= Key::D0 && key <= Key::D9) vk = '0' + (static_cast<int>(key) - static_cast<int>(Key::D0));
    else if (key >= Key::F1 && key <= Key::F12) vk = VK_F1 + (static_cast<int>(key) - static_cast<int>(Key::F1));
    else {
        switch (key) {
        case Key::Escape: vk = VK_ESCAPE; break;
        case Key::Enter: vk = VK_RETURN; break;
        case Key::Tab: vk = VK_TAB; break;
        case Key::Backspace: vk = VK_BACK; break;
        case Key::Delete: vk = VK_DELETE; break;
        case Key::Space: vk = VK_SPACE; break;
        case Key::Left: vk = VK_LEFT; break;
        case Key::Right: vk = VK_RIGHT; break;
        case Key::Up: vk = VK_UP; break;
        case Key::Down: vk = VK_DOWN; break;
        case Key::Home: vk = VK_HOME; break;
        case Key::End: vk = VK_END; break;
        case Key::PageUp: vk = VK_PRIOR; break;
        case Key::PageDown: vk = VK_NEXT; break;
        case Key::Insert: vk = VK_INSERT; break;
        case Key::Ctrl: vk = VK_CONTROL; break;
        case Key::Shift: vk = VK_SHIFT; break;
        case Key::Alt: vk = VK_MENU; break;
        case Key::Super:
            return (GetAsyncKeyState(VK_LWIN) & 0x8000) != 0 || (GetAsyncKeyState(VK_RWIN) & 0x8000) != 0;
        case Key::Backslash: vk = VK_OEM_5; break;
        case Key::Slash: vk = VK_OEM_2; break;
        case Key::Comma: vk = VK_OEM_COMMA; break;
        case Key::Period: vk = VK_OEM_PERIOD; break;
        case Key::Minus: vk = VK_OEM_MINUS; break;
        case Key::Equal: vk = VK_OEM_PLUS; break;
        default: break;
        }
    }
    return vk != 0 && (GetAsyncKeyState(vk) & 0x8000) != 0;
}

bool hasWin32ClipboardText() {
    return IsClipboardFormatAvailable(CF_UNICODETEXT) != FALSE;
}

std::string getWin32Clipboard(HWND hwnd) {
    if (!OpenClipboard(hwnd)) return {};
    std::string out;
    HANDLE data = GetClipboardData(CF_UNICODETEXT);
    if (data) {
        const wchar_t* text = static_cast<const wchar_t*>(GlobalLock(data));
        if (text) {
            out = wideToUtf8(text, std::wcslen(text));
            GlobalUnlock(data);
        }
    }
    CloseClipboard();
    return out;
}

void setWin32Clipboard(HWND hwnd, Str text) {
    if (!OpenClipboard(hwnd)) return;
    EmptyClipboard();
    std::wstring w = utf8ToWide(text);
    size_t bytes = (w.size() + 1) * sizeof(wchar_t);
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (mem) {
        void* dst = GlobalLock(mem);
        if (dst) {
            std::memcpy(dst, w.c_str(), bytes);
            GlobalUnlock(mem);
            SetClipboardData(CF_UNICODETEXT, mem);
        } else {
            GlobalFree(mem);
        }
    }
    CloseClipboard();
}

void setWin32ImeRect(HWND hwnd, f32 dpi, Rect r) {
    if (!hwnd) return;
    HIMC himc = ImmGetContext(hwnd);
    if (!himc) return;
    COMPOSITIONFORM cf{};
    cf.dwStyle = CFS_POINT;
    cf.ptCurrentPos.x = static_cast<LONG>(r.x * dpi);
    cf.ptCurrentPos.y = static_cast<LONG>(r.y * dpi);
    ImmSetCompositionWindow(himc, &cf);
    ImmReleaseContext(hwnd, himc);
}

void setWin32AlwaysOnTop(HWND hwnd, bool top) {
    if (!hwnd) return;
    SetWindowPos(hwnd, top ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void setWin32ClickThrough(HWND hwnd, bool enabled) {
    if (!hwnd) return;
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    bool isDComp = (ex & WS_EX_NOREDIRECTIONBITMAP) != 0;
    if (enabled) {
        ex |= WS_EX_TRANSPARENT;
        if (!isDComp) ex |= WS_EX_LAYERED;
    } else {
        ex &= ~WS_EX_TRANSPARENT;
    }
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
        SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void setWin32WindowOpacity(HWND hwnd, f32 opacity) {
    if (!hwnd) return;
    f32 clamped = opacity < 0.0f ? 0.0f : (opacity > 1.0f ? 1.0f : opacity);
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (clamped < 0.999f) {
        if (!(ex & WS_EX_LAYERED)) {
            SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex | WS_EX_LAYERED);
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        SetLayeredWindowAttributes(hwnd, 0, static_cast<BYTE>(clamped * 255.0f + 0.5f), LWA_ALPHA);
    } else if (ex & WS_EX_LAYERED) {
        SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);
    }
}

Vec2 getWin32ScreenSize() {
    return {
        static_cast<f32>(std::max(1, GetSystemMetrics(SM_CXSCREEN))),
        static_cast<f32>(std::max(1, GetSystemMetrics(SM_CYSCREEN))),
    };
}

Rect getWin32WorkArea(HWND hwnd) {
    HMONITOR mon = hwnd ? MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST)
                        : MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(mon, &mi)) {
        return {
            static_cast<f32>(mi.rcWork.left),
            static_cast<f32>(mi.rcWork.top),
            static_cast<f32>(mi.rcWork.right - mi.rcWork.left),
            static_cast<f32>(mi.rcWork.bottom - mi.rcWork.top),
        };
    }
    Vec2 s = getWin32ScreenSize();
    return { 0.0f, 0.0f, s.x, s.y };
}

std::string runWin32FileDialog(HWND hwnd, bool save, Str title, Str defaultName, Str filter) {
    std::wstring wTitle = utf8ToWide(title);
    std::wstring wFile = utf8ToWide(defaultName);
    wchar_t fileBuf[1024] = {};
    if (!wFile.empty()) {
        size_t n = wFile.size() < 1020 ? wFile.size() : 1020;
        std::memcpy(fileBuf, wFile.data(), n * sizeof(wchar_t));
    }
    std::wstring wFilter;
    if (!filter.empty()) {
        std::wstring raw = utf8ToWide(filter);
        wFilter.reserve(raw.size() + 2);
        for (wchar_t ch : raw) wFilter.push_back(ch == L'|' ? L'\0' : ch);
        wFilter.push_back(L'\0');
        wFilter.push_back(L'\0');
    } else {
        const wchar_t defF[] = L"All Files\0*.*\0\0";
        wFilter.assign(defF, (sizeof(defF) / sizeof(wchar_t)) - 1);
    }
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = wFilter.c_str();
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = 1024;
    ofn.lpstrTitle = wTitle.empty() ? nullptr : wTitle.c_str();
    ofn.Flags = OFN_NOCHANGEDIR | (save ? OFN_OVERWRITEPROMPT : (OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST));
    BOOL ok = save ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn);
    if (!ok) return {};
    return wideToUtf8(fileBuf, std::wcslen(fileBuf));
}

std::string runWin32FolderDialog(HWND hwnd, Str title) {
    HRESULT coHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    bool needUninit = SUCCEEDED(coHr);
    IFileOpenDialog* dlg = nullptr;
    std::string out;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))) && dlg) {
        DWORD opts = 0;
        if (SUCCEEDED(dlg->GetOptions(&opts))) {
            dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR);
        }
        if (!title.empty()) {
            std::wstring wt = utf8ToWide(title);
            dlg->SetTitle(wt.c_str());
        }
        if (SUCCEEDED(dlg->Show(hwnd))) {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dlg->GetResult(&item)) && item) {
                PWSTR path = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
                    out = wideToUtf8(path, std::wcslen(path));
                    CoTaskMemFree(path);
                }
                item->Release();
            }
        }
        dlg->Release();
    }
    if (needUninit) CoUninitialize();
    return out;
}

bool openWin32Url(HWND hwnd, Str url) {
    if (url.empty()) return false;
    std::wstring w = utf8ToWide(url);
    HINSTANCE res = ShellExecuteW(hwnd, L"open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<intptr_t>(res) > 32;
}

bool revealWin32Path(Str path) {
    if (path.empty()) return false;
    std::wstring w = utf8ToWide(path);
    std::wstring args = L"/select,\"" + w + L"\"";
    HINSTANCE res = ShellExecuteW(nullptr, L"open", L"explorer.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<intptr_t>(res) > 32;
}

}

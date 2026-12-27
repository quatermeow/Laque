#include "platform/win32/internal.h"
#include "core/str.h"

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

}

#pragma once

#include <backend.h>
#include <windows.h>
#include <string>
#include <vector>

namespace laque {

struct Win32State {
    HWND hwnd = nullptr;
    HINSTANCE hinst = nullptr;
    bool closed = false;
    bool frameless = false;
    bool overlay = false;
    i32 minW = 640;
    i32 minH = 420;
    f32 dpi = 1.0f;
    u32 width = 1280;
    u32 height = 800;
    bool trackingMouse = false;
    Cursor cursor = Cursor::Arrow;
    HitTestFn hitTest = nullptr;
    void* hitUser = nullptr;
    std::vector<Event> events;
    std::string clipBuf;
    LARGE_INTEGER freq = {};
    LARGE_INTEGER start = {};
};

Key translateWinKey(WPARAM vk);
u8 queryWinMods();
LRESULT handleWin32Message(Win32State& st, HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
void setWin32Cursor(Cursor c);
std::string getWin32Clipboard(HWND hwnd);
void setWin32Clipboard(HWND hwnd, Str text);

Platform* createWin32Platform();

}

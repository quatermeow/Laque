#pragma once

#include <backend.h>
#include <windows.h>
#include <string>
#include <vector>

namespace laque {

struct Win32A11yNode {
    Id id = kNoId;
    Id parent = kNoId;
    Rect rect = {};
    A11yRole role = A11yRole::None;
    std::string name;
    std::string value;
    bool focused = false;
    bool checked = false;
    bool hasChecked = false;
    bool disabled = false;
};

struct Win32State {
    HWND hwnd = nullptr;
    HINSTANCE hinst = nullptr;
    bool closed = false;
    bool isPrimary = true;
    bool frameless = false;
    bool overlay = false;
    bool startMaximized = false;
    bool shown = false;
    bool focused = true;
    bool a11yRequested = false;
    void* accessible = nullptr;
    std::vector<Win32A11yNode> a11yNodes;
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
    std::vector<std::string> dropStorage;
    std::vector<Str> dropSpans;
    std::string imeBuf;
    u32 imeCursorPos = 0;
    std::string dialogBuf;
    LARGE_INTEGER freq = {};
    LARGE_INTEGER start = {};
};

Key translateWinKey(WPARAM vk);
u8 queryWinMods();
LRESULT handleWin32Message(Win32State& st, HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
void setWin32Cursor(Cursor c);
bool isWin32KeyDownGlobal(Key key);
bool hasWin32ClipboardText();
std::string getWin32Clipboard(HWND hwnd);
void setWin32Clipboard(HWND hwnd, Str text);
void setWin32ImeRect(HWND hwnd, f32 dpi, Rect r);
void setWin32AlwaysOnTop(HWND hwnd, bool top);
void setWin32ClickThrough(HWND hwnd, bool enabled);
void setWin32WindowOpacity(HWND hwnd, f32 opacity);
Vec2 getWin32ScreenSize();
Rect getWin32WorkArea(HWND hwnd);
std::string runWin32FileDialog(HWND hwnd, bool save, Str title, Str defaultName, Str filter);
std::string runWin32FolderDialog(HWND hwnd, Str title);
bool openWin32Url(HWND hwnd, Str url);
bool revealWin32Path(Str path);
void updateWin32Accessibility(Win32State& st, Span<const A11yNode> nodes);
void releaseWin32Accessibility(Win32State& st);
LRESULT handleWin32GetObject(Win32State& st, HWND hwnd, WPARAM wp, LPARAM lp);

Platform* createWin32Platform();
Win32State* getExternalWin32State(Platform& p);

}

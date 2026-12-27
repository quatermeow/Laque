#pragma once

#if defined(__linux__)

#include <backend.h>
#include <dlfcn.h>

namespace laque {

using XDisplay = void;
using XID = unsigned long;
using XAtom = unsigned long;
using XCursor = XID;

constexpr long kExposureMask = 1L << 15;
constexpr long kKeyPressMask = 1L << 0;
constexpr long kKeyReleaseMask = 1L << 1;
constexpr long kButtonPressMask = 1L << 2;
constexpr long kButtonReleaseMask = 1L << 3;
constexpr long kEnterWindowMask = 1L << 4;
constexpr long kLeaveWindowMask = 1L << 5;
constexpr long kPointerMotionMask = 1L << 6;
constexpr long kStructureNotifyMask = 1L << 17;
constexpr long kFocusChangeMask = 1L << 21;

constexpr int kKeyPress = 2;
constexpr int kKeyRelease = 3;
constexpr int kButtonPress = 4;
constexpr int kButtonRelease = 5;
constexpr int kMotionNotify = 6;
constexpr int kLeaveNotify = 8;
constexpr int kFocusIn = 9;
constexpr int kFocusOut = 10;
constexpr int kConfigureNotify = 22;
constexpr int kSelectionRequest = 30;
constexpr int kSelectionNotify = 31;
constexpr int kClientMessage = 33;
constexpr XAtom kXA_ATOM = 4;
constexpr unsigned long kCurrentTime = 0;

constexpr unsigned int kShiftMask = 1u << 0;
constexpr unsigned int kControlMask = 1u << 2;
constexpr unsigned int kMod1Mask = 1u << 3;
constexpr unsigned int kMod4Mask = 1u << 6;

struct XEventRaw { int type; long pad[24]; };

struct XKeyEventRaw {
    int type; unsigned long serial; int sendEvent; XDisplay* display;
    XID window; XID root; XID subwindow; unsigned long time;
    int x; int y; int xRoot; int yRoot; unsigned int state;
    unsigned int keycode; int sameScreen;
};

struct XButtonEventRaw {
    int type; unsigned long serial; int sendEvent; XDisplay* display;
    XID window; XID root; XID subwindow; unsigned long time;
    int x; int y; int xRoot; int yRoot; unsigned int state;
    unsigned int button; int sameScreen;
};

struct XMotionEventRaw {
    int type; unsigned long serial; int sendEvent; XDisplay* display;
    XID window; XID root; XID subwindow; unsigned long time;
    int x; int y; int xRoot; int yRoot; unsigned int state;
    char isHint; int sameScreen;
};

struct XConfigureEventRaw {
    int type; unsigned long serial; int sendEvent; XDisplay* display;
    XID event; XID window; int x; int y; int width; int height;
    int borderWidth; XID above; int overrideRedirect;
};

struct XClientMessageEventRaw {
    int type; unsigned long serial; int sendEvent; XDisplay* display;
    XID window; XAtom messageType; int format; long l[5];
};

struct XSelectionRequestEventRaw {
    int type; unsigned long serial; int sendEvent; XDisplay* display;
    XID owner; XID requestor; XAtom selection; XAtom target;
    XAtom property; unsigned long time;
};

struct XSelectionEventRaw {
    int type; unsigned long serial; int sendEvent; XDisplay* display;
    XID requestor; XAtom selection; XAtom target;
    XAtom property; unsigned long time;
};

struct X11Api {
    void* lib = nullptr;
    XDisplay* (*openDisplay)(const char*) = nullptr;
    int (*closeDisplay)(XDisplay*) = nullptr;
    int (*defaultScreen)(XDisplay*) = nullptr;
    XID (*rootWindow)(XDisplay*, int) = nullptr;
    int (*displayWidth)(XDisplay*, int) = nullptr;
    int (*displayHeight)(XDisplay*, int) = nullptr;
    int (*displayWidthMM)(XDisplay*, int) = nullptr;
    XID (*createSimpleWindow)(XDisplay*, XID, int, int, unsigned int, unsigned int, unsigned int, unsigned long, unsigned long) = nullptr;
    int (*destroyWindow)(XDisplay*, XID) = nullptr;
    int (*mapWindow)(XDisplay*, XID) = nullptr;
    int (*storeName)(XDisplay*, XID, const char*) = nullptr;
    int (*selectInput)(XDisplay*, XID, long) = nullptr;
    int (*pending)(XDisplay*) = nullptr;
    int (*nextEvent)(XDisplay*, XEventRaw*) = nullptr;
    int (*connectionNumber)(XDisplay*) = nullptr;
    int (*flush)(XDisplay*) = nullptr;
    int (*iconifyWindow)(XDisplay*, XID, int) = nullptr;
    int (*raiseWindow)(XDisplay*, XID) = nullptr;
    int (*moveWindow)(XDisplay*, XID, int, int) = nullptr;
    XAtom (*internAtom)(XDisplay*, const char*, int) = nullptr;
    int (*setWmProtocols)(XDisplay*, XID, XAtom*, int) = nullptr;
    int (*lookupString)(XKeyEventRaw*, char*, int, unsigned long*, void*) = nullptr;
    XCursor (*createFontCursor)(XDisplay*, unsigned int) = nullptr;
    int (*defineCursor)(XDisplay*, XID, XCursor) = nullptr;
    int (*freeCursor)(XDisplay*, XCursor) = nullptr;
    int (*sendEvent)(XDisplay*, XID, int, long, XEventRaw*) = nullptr;
    int (*setSelectionOwner)(XDisplay*, XAtom, XID, unsigned long) = nullptr;
    XID (*getSelectionOwner)(XDisplay*, XAtom) = nullptr;
    int (*convertSelection)(XDisplay*, XAtom, XAtom, XAtom, XID, unsigned long) = nullptr;
    int (*changeProperty)(XDisplay*, XID, XAtom, XAtom, int, int, const unsigned char*, int) = nullptr;
    int (*getWindowProperty)(XDisplay*, XID, XAtom, long, long, int, XAtom, XAtom*, int*, unsigned long*, unsigned long*, unsigned char**) = nullptr;
    int (*xFree)(void*) = nullptr;

    template <typename T>
    void load(T& fn, const char* name) { fn = reinterpret_cast<T>(dlsym(lib, name)); }

    bool init() {
        lib = dlopen("libX11.so.6", RTLD_LAZY);
        if (!lib) lib = dlopen("libX11.so", RTLD_LAZY);
        if (!lib) return false;
        load(openDisplay, "XOpenDisplay");
        load(closeDisplay, "XCloseDisplay");
        load(defaultScreen, "XDefaultScreen");
        load(rootWindow, "XRootWindow");
        load(displayWidth, "XDisplayWidth");
        load(displayHeight, "XDisplayHeight");
        load(displayWidthMM, "XDisplayWidthMM");
        load(createSimpleWindow, "XCreateSimpleWindow");
        load(destroyWindow, "XDestroyWindow");
        load(mapWindow, "XMapWindow");
        load(storeName, "XStoreName");
        load(selectInput, "XSelectInput");
        load(pending, "XPending");
        load(nextEvent, "XNextEvent");
        load(connectionNumber, "XConnectionNumber");
        load(flush, "XFlush");
        load(iconifyWindow, "XIconifyWindow");
        load(raiseWindow, "XRaiseWindow");
        load(moveWindow, "XMoveWindow");
        load(internAtom, "XInternAtom");
        load(setWmProtocols, "XSetWMProtocols");
        load(lookupString, "XLookupString");
        load(createFontCursor, "XCreateFontCursor");
        load(defineCursor, "XDefineCursor");
        load(freeCursor, "XFreeCursor");
        load(sendEvent, "XSendEvent");
        load(setSelectionOwner, "XSetSelectionOwner");
        load(getSelectionOwner, "XGetSelectionOwner");
        load(convertSelection, "XConvertSelection");
        load(changeProperty, "XChangeProperty");
        load(getWindowProperty, "XGetWindowProperty");
        load(xFree, "XFree");
        return openDisplay && closeDisplay && createSimpleWindow && nextEvent && pending;
    }

    void shutdown() {
        if (lib) { dlclose(lib); lib = nullptr; }
    }
};

inline Key translateX11Keysym(unsigned long ks) {
    if (ks >= 'a' && ks <= 'z') return static_cast<Key>(static_cast<u16>(Key::A) + (ks - 'a'));
    if (ks >= 'A' && ks <= 'Z') return static_cast<Key>(static_cast<u16>(Key::A) + (ks - 'A'));
    if (ks >= '0' && ks <= '9') return static_cast<Key>(static_cast<u16>(Key::D0) + (ks - '0'));
    if (ks >= 0xFFBE && ks <= 0xFFC9) return static_cast<Key>(static_cast<u16>(Key::F1) + (ks - 0xFFBE));
    switch (ks) {
    case 0xFF1B: return Key::Escape;
    case 0xFF0D: return Key::Enter;
    case 0xFF09: return Key::Tab;
    case 0xFF08: return Key::Backspace;
    case 0xFFFF: return Key::Delete;
    case ' ': return Key::Space;
    case 0xFF51: return Key::Left;
    case 0xFF53: return Key::Right;
    case 0xFF52: return Key::Up;
    case 0xFF54: return Key::Down;
    case 0xFF50: return Key::Home;
    case 0xFF57: return Key::End;
    case 0xFF55: return Key::PageUp;
    case 0xFF56: return Key::PageDown;
    case 0xFF63: return Key::Insert;
    case 0xFFE3: case 0xFFE4: return Key::Ctrl;
    case 0xFFE1: case 0xFFE2: return Key::Shift;
    case 0xFFE9: case 0xFFEA: return Key::Alt;
    case 0xFFEB: case 0xFFEC: return Key::Super;
    case '\\': return Key::Backslash;
    case '/': return Key::Slash;
    case ',': return Key::Comma;
    case '.': return Key::Period;
    case '-': return Key::Minus;
    case '=': return Key::Equal;
    default: return Key::None;
    }
}

inline u8 translateX11Mods(unsigned int state) {
    u8 m = ModNone;
    if (state & kControlMask) m |= ModCtrl;
    if (state & kShiftMask) m |= ModShift;
    if (state & kMod1Mask) m |= ModAlt;
    if (state & kMod4Mask) m |= ModSuper;
    return m;
}

}

#endif

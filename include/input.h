#pragma once

#include "types.h"

namespace laque {

enum class MouseBtn : u8 {
    Left,
    Right,
    Middle,
};

enum class Key : u16 {
    None,
    Escape,
    Enter,
    Tab,
    Backspace,
    Delete,
    Space,
    Left,
    Right,
    Up,
    Down,
    Home,
    End,
    PageUp,
    PageDown,
    Insert,
    Ctrl,
    A, B, C, D, E, F, G, H, I, J, K, L, M,
    N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    D0, D1, D2, D3, D4, D5, D6, D7, D8, D9,
    Backslash,
    Slash,
    Comma,
    Period,
    Minus,
    Equal,
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    Shift,
    Alt,
    Super,
};

enum Mod : u8 {
    ModNone = 0,
    ModCtrl = 1 << 0,
    ModShift = 1 << 1,
    ModAlt = 1 << 2,
    ModSuper = 1 << 3,
};

inline bool hasMod(u8 mods, Mod m) {
    return (mods & static_cast<u8>(m)) != 0;
}

enum class HitZone : u8 {
    Client,
    Caption,
    Left,
    Right,
    Top,
    Bottom,
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight,
};

enum class EventKind : u8 {
    MouseMove,
    MouseDown,
    MouseUp,
    MouseWheel,
    MouseLeave,
    KeyDown,
    KeyUp,
    TextInput,
    Resize,
    DpiChange,
    FocusLost,
    FocusGained,
    ImeComposition,
    FileDrop,
    TouchDown,
    TouchMove,
    TouchUp,
    TouchCancel,
    SurfaceLost,
    SurfaceCreated,
    AppPaused,
    AppResumed,
};

struct Event {
    EventKind kind = EventKind::MouseMove;
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 dx = 0.0f;
    f32 dy = 0.0f;
    MouseBtn button = MouseBtn::Left;
    Key key = Key::None;
    u8 mods = 0;
    u32 codepoint = 0;
    bool repeat = false;
    i32 pointerId = 0;
    f32 pressure = 1.0f;
};

}

#pragma once

#if defined(__linux__) && !defined(__ANDROID__)

#include <input.h>
#include <stdint.h>

namespace laque::wl {

inline Key evdevToKey(uint32_t code) {
    switch (code) {
    case 1: return Key::Escape;
    case 14: return Key::Backspace;
    case 15: return Key::Tab;
    case 28: return Key::Enter;
    case 57: return Key::Space;
    case 103: return Key::Up;
    case 108: return Key::Down;
    case 105: return Key::Left;
    case 106: return Key::Right;
    case 102: return Key::Home;
    case 107: return Key::End;
    case 104: return Key::PageUp;
    case 109: return Key::PageDown;
    case 111: return Key::Delete;
    case 29: case 97: return Key::Ctrl;
    case 42: case 54: return Key::Shift;
    case 56: case 100: return Key::Alt;
    case 30: return Key::A; case 48: return Key::B; case 46: return Key::C; case 32: return Key::D;
    case 18: return Key::E; case 33: return Key::F; case 34: return Key::G; case 35: return Key::H;
    case 23: return Key::I; case 36: return Key::J; case 37: return Key::K; case 38: return Key::L;
    case 50: return Key::M; case 49: return Key::N; case 24: return Key::O; case 25: return Key::P;
    case 16: return Key::Q; case 19: return Key::R; case 31: return Key::S; case 20: return Key::T;
    case 22: return Key::U; case 47: return Key::V; case 17: return Key::W; case 45: return Key::X;
    case 21: return Key::Y; case 44: return Key::Z;
    case 11: return Key::D0; case 2: return Key::D1; case 3: return Key::D2;
    case 4: return Key::D3; case 5: return Key::D4; case 6: return Key::D5;
    case 7: return Key::D6; case 8: return Key::D7; case 9: return Key::D8;
    case 10: return Key::D9;
    case 59: return Key::F1; case 60: return Key::F2; case 61: return Key::F3; case 62: return Key::F4;
    case 63: return Key::F5; case 64: return Key::F6; case 65: return Key::F7; case 66: return Key::F8;
    case 67: return Key::F9; case 68: return Key::F10; case 87: return Key::F11; case 88: return Key::F12;
    default: return Key::None;
    }
}

inline u32 evdevToAscii(uint32_t code, bool shift) {
    static const char kMapLow[] = "1234567890-=";
    static const char kMapUp[] = "!@#$%^&*()_+";
    if (code >= 2 && code <= 13) return static_cast<u32>(shift ? kMapUp[code - 2] : kMapLow[code - 2]);
    if (code == 57) return ' ';
    auto ch = [&](char l, char u) { return static_cast<u32>(shift ? u : l); };
    switch (code) {
    case 16: return ch('q', 'Q'); case 17: return ch('w', 'W'); case 18: return ch('e', 'E');
    case 19: return ch('r', 'R'); case 20: return ch('t', 'T'); case 21: return ch('y', 'Y');
    case 22: return ch('u', 'U'); case 23: return ch('i', 'I'); case 24: return ch('o', 'O');
    case 25: return ch('p', 'P'); case 30: return ch('a', 'A'); case 31: return ch('s', 'S');
    case 32: return ch('d', 'D'); case 33: return ch('f', 'F'); case 34: return ch('g', 'G');
    case 35: return ch('h', 'H'); case 36: return ch('j', 'J'); case 37: return ch('k', 'K');
    case 38: return ch('l', 'L'); case 44: return ch('z', 'Z'); case 45: return ch('x', 'X');
    case 46: return ch('c', 'C'); case 47: return ch('v', 'V'); case 48: return ch('b', 'B');
    case 49: return ch('n', 'N'); case 50: return ch('m', 'M');
    case 51: return ch(',', '<'); case 52: return ch('.', '>'); case 53: return ch('/', '?');
    case 39: return ch(';', ':'); case 40: return ch('\'', '"'); case 26: return ch('[', '{');
    case 27: return ch(']', '}'); case 43: return ch('\\', '|'); case 41: return ch('`', '~');
    default: return 0;
    }
}

}

#endif

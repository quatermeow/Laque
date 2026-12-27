#pragma once

#include <types.h>
#include <string>

namespace laque {

u32 utf8Decode(Str s, size_t& pos);
u32 utf8Encode(u32 cp, char out[4]);
size_t utf8Prev(Str s, size_t pos);
size_t utf8Next(Str s, size_t pos);
bool isWordChar(u32 cp);
size_t utf8WordLeft(Str s, size_t pos);
size_t utf8WordRight(Str s, size_t pos);
std::wstring utf8ToWide(Str s);
std::string wideToUtf8(const wchar_t* s, size_t len);

}

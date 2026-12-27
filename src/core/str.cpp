#include "core/str.h"

namespace laque {

u32 utf8Decode(Str s, size_t& pos) {
    if (pos >= s.size()) return 0;
    u8 c0 = static_cast<u8>(s[pos]);
    if (c0 < 0x80) {
        ++pos;
        return c0;
    }
    if ((c0 & 0xE0) == 0xC0 && pos + 1 < s.size()) {
        u8 c1 = static_cast<u8>(s[pos + 1]);
        if ((c1 & 0xC0) == 0x80) {
            pos += 2;
            return ((c0 & 0x1Fu) << 6) | (c1 & 0x3Fu);
        }
    }
    if ((c0 & 0xF0) == 0xE0 && pos + 2 < s.size()) {
        u8 c1 = static_cast<u8>(s[pos + 1]);
        u8 c2 = static_cast<u8>(s[pos + 2]);
        if ((c1 & 0xC0) == 0x80 && (c2 & 0xC0) == 0x80) {
            pos += 3;
            return ((c0 & 0x0Fu) << 12) | ((c1 & 0x3Fu) << 6) | (c2 & 0x3Fu);
        }
    }
    if ((c0 & 0xF8) == 0xF0 && pos + 3 < s.size()) {
        u8 c1 = static_cast<u8>(s[pos + 1]);
        u8 c2 = static_cast<u8>(s[pos + 2]);
        u8 c3 = static_cast<u8>(s[pos + 3]);
        if ((c1 & 0xC0) == 0x80 && (c2 & 0xC0) == 0x80 && (c3 & 0xC0) == 0x80) {
            pos += 4;
            return ((c0 & 0x07u) << 18) | ((c1 & 0x3Fu) << 12) | ((c2 & 0x3Fu) << 6) | (c3 & 0x3Fu);
        }
    }
    ++pos;
    return 0xFFFDu;
}

u32 utf8Encode(u32 cp, char out[4]) {
    if (cp < 0x80) {
        out[0] = static_cast<char>(cp);
        return 1;
    }
    if (cp < 0x800) {
        out[0] = static_cast<char>(0xC0 | (cp >> 6));
        out[1] = static_cast<char>(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = static_cast<char>(0xE0 | (cp >> 12));
        out[1] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out[2] = static_cast<char>(0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = static_cast<char>(0xF0 | (cp >> 18));
    out[1] = static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
    out[2] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    out[3] = static_cast<char>(0x80 | (cp & 0x3F));
    return 4;
}

size_t utf8Prev(Str s, size_t pos) {
    if (pos == 0) return 0;
    if (pos > s.size()) pos = s.size();
    --pos;
    while (pos > 0 && (static_cast<u8>(s[pos]) & 0xC0) == 0x80) {
        --pos;
    }
    return pos;
}

size_t utf8Next(Str s, size_t pos) {
    if (pos >= s.size()) return s.size();
    ++pos;
    while (pos < s.size() && (static_cast<u8>(s[pos]) & 0xC0) == 0x80) {
        ++pos;
    }
    return pos;
}

bool isWordChar(u32 cp) {
    return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') ||
           (cp >= '0' && cp <= '9') || cp == '_' || cp >= 0xC0;
}

size_t utf8WordLeft(Str s, size_t pos) {
    if (pos > s.size()) pos = s.size();
    while (pos > 0) {
        size_t p = utf8Prev(s, pos);
        size_t tmp = p;
        u32 cp = utf8Decode(s, tmp);
        if (cp != ' ' && cp != '\t') break;
        pos = p;
    }
    if (pos == 0) return 0;
    size_t p = utf8Prev(s, pos);
    size_t tmp = p;
    bool word = isWordChar(utf8Decode(s, tmp));
    while (pos > 0) {
        size_t np = utf8Prev(s, pos);
        size_t t2 = np;
        u32 cp = utf8Decode(s, t2);
        if (isWordChar(cp) != word) break;
        pos = np;
    }
    return pos;
}

size_t utf8WordRight(Str s, size_t pos) {
    if (pos >= s.size()) return s.size();
    size_t tmp = pos;
    bool word = isWordChar(utf8Decode(s, tmp));
    while (pos < s.size()) {
        size_t t2 = pos;
        u32 cp = utf8Decode(s, t2);
        if (isWordChar(cp) != word) break;
        pos = t2;
    }
    while (pos < s.size()) {
        size_t t2 = pos;
        u32 cp = utf8Decode(s, t2);
        if (cp != ' ' && cp != '\t') break;
        pos = t2;
    }
    return pos;
}

std::wstring utf8ToWide(Str s) {
    std::wstring out;
    out.reserve(s.size());
    size_t pos = 0;
    while (pos < s.size()) {
        u32 cp = utf8Decode(s, pos);
        if (cp < 0x10000) {
            out.push_back(static_cast<wchar_t>(cp));
        } else {
            cp -= 0x10000;
            out.push_back(static_cast<wchar_t>(0xD800 + (cp >> 10)));
            out.push_back(static_cast<wchar_t>(0xDC00 + (cp & 0x3FF)));
        }
    }
    return out;
}

std::string wideToUtf8(const wchar_t* s, size_t len) {
    std::string out;
    out.reserve(len);
    for (size_t i = 0; i < len; ++i) {
        u32 cp = static_cast<u16>(s[i]);
        if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < len) {
            u32 lo = static_cast<u16>(s[i + 1]);
            if (lo >= 0xDC00 && lo <= 0xDFFF) {
                cp = 0x10000 + (((cp - 0xD800) << 10) | (lo - 0xDC00));
                ++i;
            }
        }
        char buf[4];
        u32 n = utf8Encode(cp, buf);
        out.append(buf, n);
    }
    return out;
}

}

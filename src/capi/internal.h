#pragma once

#include <laque.h>
#include <laquec.h>
#include <string>

namespace laque::capi {

inline Color toCol(LqColor c) { return { c.r, c.g, c.b, c.a }; }
inline Rect toRect(LqRect r) { return { r.x, r.y, r.w, r.h }; }
inline LqRect fromRect(Rect r) { return { r.x, r.y, r.w, r.h }; }
inline Str cstr(const char* s) { return strFromCStr(s); }

inline LqResponse fromResp(const Response& r) {
    return { r.id, fromRect(r.rect), r.hovered ? 1 : 0, r.pressed ? 1 : 0,
             r.clicked ? 1 : 0, r.rightClicked ? 1 : 0, r.focused ? 1 : 0, r.changed ? 1 : 0 };
}

inline Shadow toShadow(LqShadow s) {
    return { s.ox, s.oy, s.blur, s.spread, toCol(s.color) };
}

Style toStyle(const LqStyle* s);
TextStyle toTextStyle(const LqTextStyle* s);

}

#pragma once

#if defined(__APPLE__)

#include <objc/message.h>
#include <objc/objc.h>
#include <objc/runtime.h>
#include <stdint.h>

namespace laque::mac {

struct NSPoint { double x; double y; };
struct NSSize { double width; double height; };
struct NSRect { NSPoint origin; NSSize size; };

inline id cls(const char* name) { return reinterpret_cast<id>(objc_getClass(name)); }
inline SEL sel(const char* name) { return sel_registerName(name); }

template <typename Ret, typename... Args>
inline Ret send(id obj, SEL s, Args... args) {
    return reinterpret_cast<Ret (*)(id, SEL, Args...)>(objc_msgSend)(obj, s, args...);
}

template <typename Ret, typename... Args>
inline Ret send(id obj, const char* s, Args... args) {
    return send<Ret>(obj, sel(s), args...);
}

inline id nsString(const char* utf8) {
    return send<id>(cls("NSString"), "stringWithUTF8String:", utf8 ? utf8 : "");
}

inline const char* utf8Of(id nsStr) {
    if (!nsStr) return "";
    const char* s = send<const char*>(nsStr, "UTF8String");
    return s ? s : "";
}

inline id poolPush() {
    return send<id>(send<id>(cls("NSAutoreleasePool"), "alloc"), "init");
}

inline void poolPop(id pool) {
    if (pool) send<void>(pool, "drain");
}

}

#endif

#pragma once

#include "types.h"
#include <algorithm>
#include <cmath>

namespace laque {

struct Vec2 {
    f32 x = 0.0f;
    f32 y = 0.0f;

    constexpr Vec2 operator+(Vec2 b) const { return { x + b.x, y + b.y }; }
    constexpr Vec2 operator-(Vec2 b) const { return { x - b.x, y - b.y }; }
    constexpr Vec2 operator*(f32 s) const { return { x * s, y * s }; }
};

struct Vec3 {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 z = 0.0f;

    constexpr Vec3 operator+(Vec3 b) const { return { x + b.x, y + b.y, z + b.z }; }
    constexpr Vec3 operator-(Vec3 b) const { return { x - b.x, y - b.y, z - b.z }; }
    constexpr Vec3 operator*(f32 s) const { return { x * s, y * s, z * s }; }
};

struct Vec4 {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 z = 0.0f;
    f32 w = 0.0f;
};

struct Rect {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 w = 0.0f;
    f32 h = 0.0f;

    constexpr f32 right() const { return x + w; }
    constexpr f32 bottom() const { return y + h; }
    constexpr f32 cx() const { return x + w * 0.5f; }
    constexpr f32 cy() const { return y + h * 0.5f; }
    constexpr bool empty() const { return w <= 0.0f || h <= 0.0f; }

    constexpr bool contains(Vec2 p) const {
        return p.x >= x && p.y >= y && p.x < x + w && p.y < y + h;
    }

    constexpr Rect inset(f32 d) const {
        return { x + d, y + d, w - d * 2.0f > 0.0f ? w - d * 2.0f : 0.0f, h - d * 2.0f > 0.0f ? h - d * 2.0f : 0.0f };
    }

    constexpr Rect outset(f32 d) const {
        return { x - d, y - d, w + d * 2.0f, h + d * 2.0f };
    }
};

inline Rect intersectRect(Rect a, Rect b) {
    f32 x0 = a.x > b.x ? a.x : b.x;
    f32 y0 = a.y > b.y ? a.y : b.y;
    f32 x1 = a.right() < b.right() ? a.right() : b.right();
    f32 y1 = a.bottom() < b.bottom() ? a.bottom() : b.bottom();
    return { x0, y0, x1 > x0 ? x1 - x0 : 0.0f, y1 > y0 ? y1 - y0 : 0.0f };
}

struct Color {
    f32 r = 0.0f;
    f32 g = 0.0f;
    f32 b = 0.0f;
    f32 a = 0.0f;

    static constexpr Color rgba(u8 rr, u8 gg, u8 bb, u8 aa = 255) {
        return {
            static_cast<f32>(rr) / 255.0f,
            static_cast<f32>(gg) / 255.0f,
            static_cast<f32>(bb) / 255.0f,
            static_cast<f32>(aa) / 255.0f,
        };
    }

    static constexpr Color hex(u32 rgb, f32 alpha = 1.0f) {
        return {
            static_cast<f32>((rgb >> 16) & 0xFFu) / 255.0f,
            static_cast<f32>((rgb >> 8) & 0xFFu) / 255.0f,
            static_cast<f32>(rgb & 0xFFu) / 255.0f,
            alpha,
        };
    }

    static constexpr Color transparent() { return { 0.0f, 0.0f, 0.0f, 0.0f }; }
    static constexpr Color white(f32 alpha = 1.0f) { return { 1.0f, 1.0f, 1.0f, alpha }; }
    static constexpr Color black(f32 alpha = 1.0f) { return { 0.0f, 0.0f, 0.0f, alpha }; }

    constexpr Color withAlpha(f32 alpha) const { return { r, g, b, alpha }; }
    constexpr Color mulAlpha(f32 factor) const { return { r, g, b, a * factor }; }

    constexpr Color lighten(f32 amount) const {
        return {
            r + (1.0f - r) * amount,
            g + (1.0f - g) * amount,
            b + (1.0f - b) * amount,
            a,
        };
    }

    constexpr Color darken(f32 amount) const {
        f32 k = 1.0f - amount;
        return { r * k, g * k, b * k, a };
    }

    constexpr bool visible() const { return a > 0.001f; }

    u32 pack() const {
        auto cl = [](f32 v) -> u32 {
            if (v <= 0.0f) return 0u;
            if (v >= 1.0f) return 255u;
            return static_cast<u32>(v * 255.0f + 0.5f);
        };
        return cl(r) | (cl(g) << 8) | (cl(b) << 16) | (cl(a) << 24);
    }

    static Color lerp(Color x, Color y, f32 t);
    static Color lerpOklab(Color x, Color y, f32 t);
    static Color fromHsv(f32 hDeg, f32 s, f32 v, f32 a = 1.0f);
    void toHsv(f32& hDeg, f32& s, f32& v) const;
};

enum class Ease : u8 {
    Linear,
    OutCubic,
    OutExpo,
    InOutCubic,
    OutBack,
};

struct AnimSpec {
    f32 duration = 0.16f;
    f32 stiffness = 0.0f;
    f32 damping = 0.0f;
    Ease ease = Ease::OutCubic;
    bool isSpring = false;

    static constexpr AnimSpec timed(f32 sec, Ease e = Ease::OutCubic) {
        return { sec, 0.0f, 0.0f, e, false };
    }

    static constexpr AnimSpec spring(f32 k = 280.0f, f32 d = 28.0f) {
        return { 0.0f, k, d, Ease::Linear, true };
    }

    static constexpr AnimSpec snappy() { return spring(420.0f, 34.0f); }
    static constexpr AnimSpec smooth() { return spring(220.0f, 26.0f); }
};

f32 clampf(f32 v, f32 lo, f32 hi);
f32 lerpf(f32 a, f32 b, f32 t);
f32 evalEase(Ease e, f32 t);
bool pointInRoundedRect(Vec2 p, Rect r, Vec4 radii);

}

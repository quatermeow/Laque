#pragma once

#include "geom.h"

namespace laque {

enum class IconAnim : u8 {
    None,
    Spin,
    Pulse,
    Bounce,
    Shake,
    Tilt,
    Pop,
    FlipX,
    FlipY,
    Breathe,
};

struct Motion {
    Vec2 offset = {};
    f32 scaleX = 1.0f;
    f32 scaleY = 1.0f;
    f32 rotDeg = 0.0f;
    f32 strokeMul = 1.0f;
    f32 opacity = 1.0f;
    f32 glow = 0.0f;
    Color tint = Color::transparent();
    AnimSpec spec = AnimSpec::snappy();
    IconAnim preset = IconAnim::None;
    f32 speed = 1.0f;

    static constexpr Motion pop(f32 s = 1.14f) {
        Motion m{}; m.scaleX = s; m.scaleY = s; m.preset = IconAnim::Pop; return m;
    }
    static constexpr Motion lift(f32 dy = -3.0f, f32 s = 1.04f) {
        Motion m{}; m.offset = { 0.0f, dy }; m.scaleX = s; m.scaleY = s; return m;
    }
    static constexpr Motion spin(f32 spd = 1.0f) {
        Motion m{}; m.preset = IconAnim::Spin; m.speed = spd; return m;
    }
    static constexpr Motion pulse(f32 spd = 1.0f) {
        Motion m{}; m.preset = IconAnim::Pulse; m.speed = spd; return m;
    }
    static constexpr Motion tilt(f32 deg = 12.0f) {
        Motion m{}; m.rotDeg = deg; m.preset = IconAnim::Tilt; return m;
    }
    static constexpr Motion bounce(f32 spd = 1.0f) {
        Motion m{}; m.preset = IconAnim::Bounce; m.speed = spd; return m;
    }
    static constexpr Motion shake(f32 spd = 1.0f) {
        Motion m{}; m.preset = IconAnim::Shake; m.speed = spd; return m;
    }
    static constexpr Motion breathe(f32 spd = 1.0f) {
        Motion m{}; m.preset = IconAnim::Breathe; m.speed = spd; return m;
    }
};

struct MotionState {
    Vec2 offset = {};
    f32 scaleX = 1.0f;
    f32 scaleY = 1.0f;
    f32 rotDeg = 0.0f;
    f32 strokeMul = 1.0f;
    f32 opacity = 1.0f;
    f32 glow = 0.0f;
    Color tint = Color::transparent();
};

struct BlurStyle {
    f32 radius = 18.0f;
    f32 saturation = 1.15f;
    f32 brightness = 1.0f;
    f32 contrast = 1.0f;
    f32 vibrancy = 0.0f;
    f32 grain = 0.012f;
    Color tint = Color::transparent();
    f32 tintMix = 1.0f;
    f32 opacity = 1.0f;
    bool perElement = false;

    static constexpr BlurStyle frosted(f32 r = 20.0f) {
        return { r, 1.2f, 1.05f, 1.02f, 0.15f, 0.014f, Color::rgba(255, 255, 255, 24), 1.0f, 1.0f, false };
    }
    static constexpr BlurStyle darkGlass(f32 r = 20.0f, f32 tintAlpha = 0.48f) {
        return { r, 1.15f, 0.92f, 1.06f, 0.10f, 0.012f, Color::hex(0x12131A, tintAlpha), 1.0f, 1.0f, false };
    }
    static constexpr BlurStyle clearGlass(f32 r = 10.0f) {
        return { r, 1.05f, 1.0f, 1.0f, 0.0f, 0.006f, Color::transparent(), 1.0f, 1.0f, false };
    }
    constexpr BlurStyle& rad(f32 v) { radius = v; return *this; }
    constexpr BlurStyle& sat(f32 v) { saturation = v; return *this; }
    constexpr BlurStyle& bright(f32 v) { brightness = v; return *this; }
    constexpr BlurStyle& cont(f32 v) { contrast = v; return *this; }
    constexpr BlurStyle& vib(f32 v) { vibrancy = v; return *this; }
    constexpr BlurStyle& noise(f32 v) { grain = v; return *this; }
    constexpr BlurStyle& tintColor(Color c, f32 mix = 1.0f) { tint = c; tintMix = mix; return *this; }
    constexpr BlurStyle& alpha(f32 a) { opacity = a; return *this; }
    constexpr BlurStyle& live(bool v = true) { perElement = v; return *this; }
};

struct GlowStyle {
    Color color = Color::hex(0x5E9EFF);
    f32 radius = 20.0f;
    f32 intensity = 0.65f;
    f32 spread = 0.0f;
    f32 emissive = 0.75f;
    Vec2 offset = {};

    static constexpr GlowStyle soft(Color c, f32 r = 18.0f, f32 a = 0.45f) {
        return { c, r, a, 0.0f, a * 0.6f, {} };
    }
    static constexpr GlowStyle neon(Color c, f32 r = 26.0f, f32 a = 0.85f) {
        return { c, r, a, 1.5f, 1.25f, {} };
    }
    static constexpr GlowStyle accent(Color c) {
        return { c, 22.0f, 0.6f, 0.0f, 0.8f, {} };
    }
};

}

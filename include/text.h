#pragma once

#include "geom.h"
#include "types.h"

namespace laque {

enum class TextFamily : u8 {
    Sans,
    Mono,
};

enum class Weight : u8 {
    Regular,
    Medium,
    SemiBold,
    Bold,
};

enum class TextAlign : u8 {
    Left,
    Center,
    Right,
};

enum class VAlign : u8 {
    Top,
    Middle,
    Bottom,
};

enum class FontRenderMode : u8 {
    Auto,
    Smooth,
    Crisp,
};

struct FontFaceMetrics {
    f32 ascent = 0.0f;
    f32 descent = 0.0f;
    f32 lineGap = 0.0f;
    f32 capHeight = 0.0f;
    f32 xHeight = 0.0f;
    f32 underlinePos = 2.0f;
    f32 underlineThick = 1.0f;
    f32 strikePos = 0.0f;
    f32 strikeThick = 1.0f;
    bool valid = false;
};

struct TextStyle {
    TextFamily family = TextFamily::Sans;
    f32 size = 13.0f;
    Weight weight = Weight::Regular;
    Color color = Color::white();
    TextAlign align = TextAlign::Left;
    f32 lineHeight = 1.38f;
    f32 tracking = 0.0f;
    f32 emissive = 0.0f;
    Color shadowColor = Color::transparent();
    f32 shadowOx = 0.0f;
    f32 shadowOy = 0.0f;
    bool wrap = false;
    bool ellipsis = false;
    bool italic = false;
    bool underline = false;
    bool strikethrough = false;

    constexpr TextStyle& mono() { family = TextFamily::Mono; return *this; }
    constexpr TextStyle& sz(f32 v) { size = v; return *this; }
    constexpr TextStyle& wt(Weight w) { weight = w; return *this; }
    constexpr TextStyle& col(Color c) { color = c; return *this; }
    constexpr TextStyle& mid() { align = TextAlign::Center; return *this; }
    constexpr TextStyle& right() { align = TextAlign::Right; return *this; }
    constexpr TextStyle& track(f32 t) { tracking = t; return *this; }
    constexpr TextStyle& glow(f32 e) { emissive = e; return *this; }
    constexpr TextStyle& neonGlow(Color c, f32 e = 0.95f) { color = c; emissive = e; return *this; }
    constexpr TextStyle& shadow(f32 ox, f32 oy, Color c) { shadowOx = ox; shadowOy = oy; shadowColor = c; return *this; }
    constexpr TextStyle& textShadow(f32 ox, f32 oy, Color c) { return shadow(ox, oy, c); }
    constexpr TextStyle& wrapped(bool v = true) { wrap = v; return *this; }
    constexpr TextStyle& trim(bool v = true) { ellipsis = v; return *this; }
    constexpr TextStyle& ital(bool v = true) { italic = v; return *this; }
    constexpr TextStyle& ul(bool v = true) { underline = v; return *this; }
    constexpr TextStyle& strike(bool v = true) { strikethrough = v; return *this; }
};

struct TextSpan {
    Str text = {};
    Color color = Color::white();
    Weight weight = Weight::Regular;
};

}

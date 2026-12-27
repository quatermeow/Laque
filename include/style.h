#pragma once

#include "draw.h"
#include "geom.h"

namespace laque {

enum class Dir : u8 {
    Col,
    Row,
};

enum class Justify : u8 {
    Start,
    Center,
    End,
    Between,
    Around,
    Evenly,
};

enum class Align : u8 {
    Start,
    Center,
    End,
    Stretch,
};

enum class Position : u8 {
    Flow,
    Absolute,
};

enum class SizeKind : u8 {
    Fit,
    Px,
    Pct,
    Grow,
};

enum class Cursor : u8 {
    Arrow,
    Hand,
    IBeam,
    ResizeEW,
    ResizeNS,
    ResizeNWSE,
    ResizeNESW,
};

enum class GradKind : u8 {
    None,
    Linear,
    Radial,
};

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

struct Size {
    SizeKind kind = SizeKind::Fit;
    f32 value = 0.0f;

    static constexpr Size fit() { return { SizeKind::Fit, 0.0f }; }
    static constexpr Size px(f32 v) { return { SizeKind::Px, v }; }
    static constexpr Size pct(f32 f) { return { SizeKind::Pct, f }; }
    static constexpr Size grow(f32 weight = 1.0f) { return { SizeKind::Grow, weight }; }
};

struct Pad {
    f32 t = 0.0f;
    f32 r = 0.0f;
    f32 b = 0.0f;
    f32 l = 0.0f;

    static constexpr Pad all(f32 v) { return { v, v, v, v }; }
    static constexpr Pad xy(f32 x, f32 y) { return { y, x, y, x }; }
    static constexpr Pad trbl(f32 tt, f32 rr, f32 bb, f32 ll) { return { tt, rr, bb, ll }; }
    constexpr f32 horiz() const { return l + r; }
    constexpr f32 vert() const { return t + b; }
};

struct Radius {
    f32 tl = 0.0f;
    f32 tr = 0.0f;
    f32 br = 0.0f;
    f32 bl = 0.0f;

    static constexpr Radius all(f32 r) { return { r, r, r, r }; }
    static constexpr Radius top(f32 r) { return { r, r, 0.0f, 0.0f }; }
    static constexpr Radius bottom(f32 r) { return { 0.0f, 0.0f, r, r }; }
    static constexpr Radius left(f32 r) { return { r, 0.0f, 0.0f, r }; }
    static constexpr Radius right(f32 r) { return { 0.0f, r, r, 0.0f }; }
    static constexpr Radius pill() { return { 9999.0f, 9999.0f, 9999.0f, 9999.0f }; }
    constexpr Vec4 vec4() const { return { tl, tr, br, bl }; }
    constexpr bool any() const { return tl > 0.0f || tr > 0.0f || br > 0.0f || bl > 0.0f; }
};

struct Border {
    f32 t = 0.0f;
    f32 r = 0.0f;
    f32 b = 0.0f;
    f32 l = 0.0f;
    Color color = Color::transparent();

    static constexpr Border all(f32 w, Color c) { return { w, w, w, w, c }; }
    static constexpr Border top(f32 w, Color c) { return { w, 0.0f, 0.0f, 0.0f, c }; }
    static constexpr Border right(f32 w, Color c) { return { 0.0f, w, 0.0f, 0.0f, c }; }
    static constexpr Border bottom(f32 w, Color c) { return { 0.0f, 0.0f, w, 0.0f, c }; }
    static constexpr Border left(f32 w, Color c) { return { 0.0f, 0.0f, 0.0f, w, c }; }
    static constexpr Border xy(f32 x, f32 y, Color c) { return { y, x, y, x, c }; }
    static constexpr Border trbl(f32 tt, f32 rr, f32 bb, f32 ll, Color c) { return { tt, rr, bb, ll, c }; }
    constexpr bool any() const {
        return color.a > 0.001f && (t > 0.0f || r > 0.0f || b > 0.0f || l > 0.0f);
    }
};

struct Shadow {
    f32 ox = 0.0f;
    f32 oy = 0.0f;
    f32 blur = 0.0f;
    f32 spread = 0.0f;
    Color color = Color::transparent();

    static constexpr Shadow drop(f32 x, f32 y, f32 b, f32 s, Color c) {
        return { x, y, b, s, c };
    }
    static constexpr Shadow soft(f32 b, f32 alpha = 0.42f) {
        return { 0.0f, b * 0.35f, b, 0.0f, Color::black(alpha) };
    }
    static constexpr Shadow glow(f32 b, Color c) {
        return { 0.0f, 2.0f, b, 0.0f, c };
    }
    static constexpr Shadow inset(f32 x, f32 y, f32 b, f32 s, Color c) {
        return { x, y, b, s, c };
    }
    constexpr bool visible() const { return color.a > 0.001f; }
};

struct Gradient {
    GradKind kind = GradKind::None;
    Color from = Color::transparent();
    Color to = Color::transparent();
    f32 angleDeg = 90.0f;

    static constexpr Gradient linear(f32 deg, Color a, Color b) {
        return { GradKind::Linear, a, b, deg };
    }
    static constexpr Gradient radial(Color inner, Color outer) {
        return { GradKind::Radial, inner, outer, 0.0f };
    }
};

struct Style {
    Dir dir = Dir::Col;
    bool wrap = false;
    Size w = Size::fit();
    Size h = Size::fit();
    f32 minW = 0.0f;
    f32 minH = 0.0f;
    f32 maxW = 0.0f;
    f32 maxH = 0.0f;
    f32 shrink = 1.0f;
    Pad pad = {};
    f32 gap = 0.0f;
    Justify justify = Justify::Start;
    Align align = Align::Start;
    Position pos = Position::Flow;
    f32 x = 0.0f;
    f32 y = 0.0f;
    u8 layer = 0;
    Color bg = Color::transparent();
    Gradient grad = {};
    Radius radius = {};
    Border border = {};
    Shadow shadow = {};
    Shadow insetShadow = {};
    f32 blur = 0.0f;
    f32 blurSat = 1.0f;
    f32 blurGrain = 0.012f;
    f32 emissive = 0.0f;
    f32 scaleX = 1.0f;
    f32 scaleY = 1.0f;
    f32 rotDeg = 0.0f;
    TextureId imageTex = kNoTexture;
    ImageFit imageFit = ImageFit::Cover;
    Color imageTint = Color::white();
    bool clip = false;
    bool scrollX = false;
    bool scrollY = false;
    bool interactive = false;
    bool focusable = false;
    bool caption = false;
    f32 opacity = 1.0f;
    Cursor cursor = Cursor::Arrow;

    constexpr Style& row() { dir = Dir::Row; return *this; }
    constexpr Style& col() { dir = Dir::Col; return *this; }
    constexpr Style& wrapItems(bool v = true) { wrap = v; return *this; }
    constexpr Style& size(f32 ww, f32 hh) { w = Size::px(ww); h = Size::px(hh); return *this; }
    constexpr Style& width(f32 v) { w = Size::px(v); return *this; }
    constexpr Style& height(f32 v) { h = Size::px(v); return *this; }
    constexpr Style& wPct(f32 f) { w = Size::pct(f); return *this; }
    constexpr Style& hPct(f32 f) { h = Size::pct(f); return *this; }
    constexpr Style& grow(f32 weight = 1.0f) { w = Size::grow(weight); h = Size::grow(weight); return *this; }
    constexpr Style& growW(f32 weight = 1.0f) { w = Size::grow(weight); return *this; }
    constexpr Style& growH(f32 weight = 1.0f) { h = Size::grow(weight); return *this; }
    constexpr Style& fixed() { shrink = 0.0f; return *this; }
    constexpr Style& minSize(f32 mw, f32 mh) { minW = mw; minH = mh; return *this; }
    constexpr Style& maxSize(f32 mw, f32 mh) { maxW = mw; maxH = mh; return *this; }
    constexpr Style& padAll(f32 v) { pad = Pad::all(v); return *this; }
    constexpr Style& padXY(f32 px, f32 py) { pad = Pad::xy(px, py); return *this; }
    constexpr Style& padTRBL(f32 t, f32 r, f32 b, f32 l) { pad = Pad::trbl(t, r, b, l); return *this; }
    constexpr Style& spaced(f32 g) { gap = g; return *this; }
    constexpr Style& center() { justify = Justify::Center; align = Align::Center; return *this; }
    constexpr Style& between() { justify = Justify::Between; return *this; }
    constexpr Style& alignMid() { align = Align::Center; return *this; }
    constexpr Style& alignEnd() { align = Align::End; return *this; }
    constexpr Style& stretch() { align = Align::Stretch; return *this; }
    constexpr Style& absolute(f32 px, f32 py, u8 z = 0) { pos = Position::Absolute; x = px; y = py; layer = z; return *this; }
    constexpr Style& z(u8 l) { layer = l; return *this; }
    constexpr Style& fill(Color c) { bg = c; return *this; }
    constexpr Style& fillV(Color top, Color bottom) { grad = Gradient::linear(90.0f, top, bottom); return *this; }
    constexpr Style& fillH(Color left, Color right) { grad = Gradient::linear(0.0f, left, right); return *this; }
    constexpr Style& gradient(Gradient g) { grad = g; return *this; }
    constexpr Style& round(f32 r) { radius = Radius::all(r); return *this; }
    constexpr Style& round(Radius r) { radius = r; return *this; }
    constexpr Style& pill() { radius = Radius::pill(); return *this; }
    constexpr Style& bdr(f32 wt, Color c) { border = Border::all(wt, c); return *this; }
    constexpr Style& bdr(Border b) { border = b; return *this; }
    constexpr Style& shd(Shadow s) { shadow = s; return *this; }
    constexpr Style& rim(Color c) { insetShadow = Shadow::inset(0.0f, 1.0f, 0.0f, 0.0f, c); return *this; }
    constexpr Style& glassBlur(f32 r, f32 sat = 1.15f, f32 grain = 0.012f) {
        blur = r;
        blurSat = sat;
        blurGrain = grain;
        return *this;
    }
    constexpr Style& glow(f32 intensity) { emissive = intensity; return *this; }
    constexpr Style& scaled(f32 s) { scaleX = s; scaleY = s; return *this; }
    constexpr Style& scaled(f32 sx, f32 sy) { scaleX = sx; scaleY = sy; return *this; }
    constexpr Style& rotate(f32 deg) { rotDeg = deg; return *this; }
    constexpr Style& image(TextureId tex, ImageFit fit = ImageFit::Cover, Color tint = Color::white()) {
        imageTex = tex;
        imageFit = fit;
        imageTint = tint;
        return *this;
    }
    constexpr Style& clipped(bool v = true) { clip = v; return *this; }
    constexpr Style& scrollBoth() { scrollX = true; scrollY = true; clip = true; return *this; }
    constexpr Style& alpha(f32 a) { opacity = a; return *this; }
    constexpr Style& clickable(Cursor c = Cursor::Hand) { interactive = true; cursor = c; return *this; }
    constexpr Style& dragCaption() { caption = true; return *this; }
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
    bool wrap = false;
    bool ellipsis = false;

    constexpr TextStyle& mono() { family = TextFamily::Mono; return *this; }
    constexpr TextStyle& sz(f32 v) { size = v; return *this; }
    constexpr TextStyle& wt(Weight w) { weight = w; return *this; }
    constexpr TextStyle& col(Color c) { color = c; return *this; }
    constexpr TextStyle& mid() { align = TextAlign::Center; return *this; }
    constexpr TextStyle& right() { align = TextAlign::Right; return *this; }
    constexpr TextStyle& track(f32 t) { tracking = t; return *this; }
    constexpr TextStyle& glow(f32 e) { emissive = e; return *this; }
    constexpr TextStyle& wrapped(bool v = true) { wrap = v; return *this; }
    constexpr TextStyle& trim(bool v = true) { ellipsis = v; return *this; }
};

struct TextSpan {
    Str text = {};
    Color color = Color::white();
    Weight weight = Weight::Regular;
};

}

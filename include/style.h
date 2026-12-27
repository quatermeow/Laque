#pragma once

#include "draw.h"
#include "effects.h"
#include "geom.h"
#include "grid.h"
#include "text.h"

namespace laque {

enum class Dir : u8 {
    Col,
    Row,
    ColReverse,
    RowReverse,
};

enum class WrapMode : u8 {
    NoWrap,
    Wrap,
    WrapReverse,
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
    Baseline,
};

enum class AlignSelf : u8 {
    Auto,
    Start,
    Center,
    End,
    Stretch,
    Baseline,
};

enum class AlignContent : u8 {
    Start,
    Center,
    End,
    Between,
    Around,
    Evenly,
    Stretch,
};

enum class Position : u8 {
    Flow,
    Absolute,
    Sticky,
};

enum class Display : u8 {
    Auto,
    None,
};

enum class Visibility : u8 {
    Visible,
    Hidden,
};

enum class PointerEvents : u8 {
    Auto,
    None,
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

struct Margin {
    f32 t = 0.0f;
    f32 r = 0.0f;
    f32 b = 0.0f;
    f32 l = 0.0f;
    bool autoT = false;
    bool autoR = false;
    bool autoB = false;
    bool autoL = false;

    static constexpr Margin all(f32 v) { return { v, v, v, v, false, false, false, false }; }
    static constexpr Margin xy(f32 x, f32 y) { return { y, x, y, x, false, false, false, false }; }
    static constexpr Margin trbl(f32 tt, f32 rr, f32 bb, f32 ll) { return { tt, rr, bb, ll, false, false, false, false }; }
    static constexpr Margin autoAll() { return { 0, 0, 0, 0, true, true, true, true }; }
    static constexpr Margin autoX() { return { 0, 0, 0, 0, false, true, false, true }; }
    static constexpr Margin autoY() { return { 0, 0, 0, 0, true, false, true, false }; }
    static constexpr Margin autoLeft() { return { 0, 0, 0, 0, false, false, false, true }; }
    static constexpr Margin autoRight() { return { 0, 0, 0, 0, false, true, false, false }; }
    static constexpr Margin autoTop() { return { 0, 0, 0, 0, true, false, false, false }; }
    static constexpr Margin autoBottom() { return { 0, 0, 0, 0, false, false, true, false }; }
    constexpr f32 horiz() const { return (autoL ? 0.0f : l) + (autoR ? 0.0f : r); }
    constexpr f32 vert() const { return (autoT ? 0.0f : t) + (autoB ? 0.0f : b); }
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
    static constexpr Radius trbl(f32 tl_, f32 tr_, f32 br_, f32 bl_) { return { tl_, tr_, br_, bl_ }; }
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

    static constexpr Shadow drop(f32 x, f32 y, f32 b, f32 s, Color c) { return { x, y, b, s, c }; }
    static constexpr Shadow soft(f32 b, f32 alpha = 0.42f) { return { 0.0f, b * 0.35f, b, 0.0f, Color::black(alpha) }; }
    static constexpr Shadow glow(f32 b, Color c) { return { 0.0f, 2.0f, b, 0.0f, c }; }
    static constexpr Shadow inset(f32 x, f32 y, f32 b, f32 s, Color c) { return { x, y, b, s, c }; }
    constexpr bool visible() const { return color.a > 0.001f; }
};

struct Gradient {
    GradKind kind = GradKind::None;
    Color from = Color::transparent();
    Color to = Color::transparent();
    f32 angleDeg = 90.0f;

    static constexpr Gradient linear(f32 deg, Color a, Color b) { return { GradKind::Linear, a, b, deg }; }
    static constexpr Gradient radial(Color inner, Color outer) { return { GradKind::Radial, inner, outer, 0.0f }; }
};

struct Style {
    Dir dir = Dir::Col;
    LayoutMode layout = LayoutMode::Flex;
    WrapMode wrap = WrapMode::NoWrap;
    GridAutoFlow gridFlow = GridAutoFlow::Row;
    u8 gridCols = 0;
    u8 gridRows = 0;
    u8 colSpan = 1;
    u8 rowSpan = 1;
    i32 colStart = 0;
    i32 rowStart = 0;
    f32 gridMinColW = 0.0f;
    const GridTrack* colTracks = nullptr;
    u8 colTrackCount = 0;
    const GridTrack* rowTracks = nullptr;
    u8 rowTrackCount = 0;
    Size w = Size::fit();
    Size h = Size::fit();
    f32 minW = 0.0f;
    f32 minH = 0.0f;
    f32 maxW = 0.0f;
    f32 maxH = 0.0f;
    f32 growVal = 0.0f;
    f32 shrink = 1.0f;
    Size basis = Size::fit();
    bool hasBasis = false;
    i32 orderVal = 0;
    Pad pad = {};
    Margin margin = {};
    f32 gap = 0.0f;
    f32 rGap = -1.0f;
    f32 cGap = -1.0f;
    Justify justify = Justify::Start;
    Align align = Align::Start;
    AlignSelf selfAlign = AlignSelf::Auto;
    AlignContent contentAlign = AlignContent::Start;
    Position pos = Position::Flow;
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 right = 0.0f;
    f32 bottom = 0.0f;
    bool hasLeft = false;
    bool hasTop = false;
    bool hasRight = false;
    bool hasBottom = false;
    f32 stickyTop = 0.0f;
    f32 stickyBottom = 0.0f;
    f32 stickyLeft = 0.0f;
    f32 stickyRight = 0.0f;
    bool hasStickyTop = false;
    bool hasStickyBottom = false;
    bool hasStickyLeft = false;
    bool hasStickyRight = false;
    u8 layer = 0;
    Color bg = Color::transparent();
    Gradient grad = {};
    Radius radius = {};
    f32 cornerSmooth = 0.0f;
    BlendMode blend = BlendMode::Normal;
    Border border = {};
    f32 outlineWidth = 0.0f;
    f32 outlineOffset = 0.0f;
    Color outlineColor = Color::transparent();
    Shadow shadow = {};
    Shadow insetShadow = {};
    Display display = Display::Auto;
    Visibility visibility = Visibility::Visible;
    PointerEvents pointer = PointerEvents::Auto;
    f32 blur = 0.0f;
    f32 blurSat = 1.0f;
    f32 blurGrain = 0.012f;
    f32 blurBright = 1.0f;
    f32 blurContrast = 1.0f;
    f32 blurVibrancy = 0.0f;
    f32 blurTintMix = 1.0f;
    bool blurPerElement = false;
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
    f32 aspect = 0.0f;
    bool groupLayer = false;
    Cursor cursor = Cursor::Arrow;

    constexpr Style& row() { dir = Dir::Row; layout = LayoutMode::Flex; return *this; }
    constexpr Style& col() { dir = Dir::Col; layout = LayoutMode::Flex; return *this; }
    constexpr Style& grid(u8 cols, u8 rows = 0) { layout = LayoutMode::Grid; gridCols = cols; gridRows = rows; align = Align::Stretch; return *this; }
    constexpr Style& gridAutoFit(f32 minColW) { layout = LayoutMode::Grid; gridMinColW = minColW; align = Align::Stretch; return *this; }
    constexpr Style& gridAutoFlow(GridAutoFlow f) { gridFlow = f; return *this; }
    constexpr Style& span(u8 cols, u8 rows = 1) { colSpan = cols > 0 ? cols : 1; rowSpan = rows > 0 ? rows : 1; return *this; }
    constexpr Style& gridArea(i32 cStart, i32 rStart, u8 cSpan = 1, u8 rSpan = 1) {
        colStart = cStart; rowStart = rStart; colSpan = cSpan > 0 ? cSpan : 1; rowSpan = rSpan > 0 ? rSpan : 1; return *this;
    }
    constexpr Style& stickyTopPx(f32 v = 0.0f) { pos = Position::Sticky; stickyTop = v; hasStickyTop = true; return *this; }
    constexpr Style& stickyBottomPx(f32 v = 0.0f) { pos = Position::Sticky; stickyBottom = v; hasStickyBottom = true; return *this; }
    constexpr Style& stickyLeftPx(f32 v = 0.0f) { pos = Position::Sticky; stickyLeft = v; hasStickyLeft = true; return *this; }
    constexpr Style& stickyRightPx(f32 v = 0.0f) { pos = Position::Sticky; stickyRight = v; hasStickyRight = true; return *this; }
    constexpr Style& squircle(f32 s = 0.6f) { cornerSmooth = s; return *this; }
    constexpr Style& smoothCorners(f32 s) { cornerSmooth = s; return *this; }
    constexpr Style& blendMode(BlendMode m) { blend = m; if (m != BlendMode::Normal) groupLayer = true; return *this; }
    constexpr Style& rowReverse() { dir = Dir::RowReverse; return *this; }
    constexpr Style& colReverse() { dir = Dir::ColReverse; return *this; }
    constexpr Style& flexDir(Dir d) { dir = d; return *this; }
    constexpr Style& wrapItems(bool v = true) { wrap = v ? WrapMode::Wrap : WrapMode::NoWrap; return *this; }
    constexpr Style& wrapReverse(bool v = true) { wrap = v ? WrapMode::WrapReverse : WrapMode::NoWrap; return *this; }
    constexpr Style& flexWrap(WrapMode m) { wrap = m; return *this; }
    constexpr Style& size(f32 ww, f32 hh) { w = Size::px(ww); h = Size::px(hh); return *this; }
    constexpr Style& width(f32 v) { w = Size::px(v); return *this; }
    constexpr Style& height(f32 v) { h = Size::px(v); return *this; }
    constexpr Style& wPct(f32 f) { w = Size::pct(f); return *this; }
    constexpr Style& hPct(f32 f) { h = Size::pct(f); return *this; }
    constexpr Style& grow(f32 weight = 1.0f) { w = Size::grow(weight); h = Size::grow(weight); return *this; }
    constexpr Style& growW(f32 weight = 1.0f) { w = Size::grow(weight); return *this; }
    constexpr Style& growH(f32 weight = 1.0f) { h = Size::grow(weight); return *this; }
    constexpr Style& flex(f32 g, f32 s = 1.0f, Size b = Size::px(0.0f)) {
        growVal = g; shrink = s; basis = b; hasBasis = true; return *this;
    }
    constexpr Style& flexNone() { growVal = 0.0f; shrink = 0.0f; hasBasis = false; return *this; }
    constexpr Style& flexAuto() { growVal = 1.0f; shrink = 1.0f; basis = Size::fit(); hasBasis = true; return *this; }
    constexpr Style& flexInitial() { growVal = 0.0f; shrink = 1.0f; basis = Size::fit(); hasBasis = true; return *this; }
    constexpr Style& flexGrow(f32 g) { growVal = g; return *this; }
    constexpr Style& flexShrink(f32 s) { shrink = s; return *this; }
    constexpr Style& flexBasis(Size b) { basis = b; hasBasis = true; return *this; }
    constexpr Style& basisPx(f32 v) { basis = Size::px(v); hasBasis = true; return *this; }
    constexpr Style& basisPct(f32 f) { basis = Size::pct(f); hasBasis = true; return *this; }
    constexpr Style& basisAuto() { basis = Size::fit(); hasBasis = true; return *this; }
    constexpr Style& order(i32 o) { orderVal = o; return *this; }
    constexpr Style& fixed() { shrink = 0.0f; return *this; }
    constexpr Style& minSize(f32 mw, f32 mh) { minW = mw; minH = mh; return *this; }
    constexpr Style& maxSize(f32 mw, f32 mh) { maxW = mw; maxH = mh; return *this; }
    constexpr Style& padAll(f32 v) { pad = Pad::all(v); return *this; }
    constexpr Style& padXY(f32 px, f32 py) { pad = Pad::xy(px, py); return *this; }
    constexpr Style& padTRBL(f32 t, f32 r, f32 b, f32 l) { pad = Pad::trbl(t, r, b, l); return *this; }
    constexpr Style& m(f32 v) { margin = Margin::all(v); return *this; }
    constexpr Style& m(Margin mg) { margin = mg; return *this; }
    constexpr Style& mXY(f32 mx, f32 my) { margin = Margin::xy(mx, my); return *this; }
    constexpr Style& mTRBL(f32 t, f32 r, f32 b, f32 l) { margin = Margin::trbl(t, r, b, l); return *this; }
    constexpr Style& mTop(f32 v) { margin.t = v; margin.autoT = false; return *this; }
    constexpr Style& mRight(f32 v) { margin.r = v; margin.autoR = false; return *this; }
    constexpr Style& mBottom(f32 v) { margin.b = v; margin.autoB = false; return *this; }
    constexpr Style& mLeft(f32 v) { margin.l = v; margin.autoL = false; return *this; }
    constexpr Style& mAuto() { margin = Margin::autoAll(); return *this; }
    constexpr Style& mAutoX() { margin.autoL = true; margin.autoR = true; return *this; }
    constexpr Style& mAutoY() { margin.autoT = true; margin.autoB = true; return *this; }
    constexpr Style& mAutoLeft() { margin.autoL = true; return *this; }
    constexpr Style& mAutoRight() { margin.autoR = true; return *this; }
    constexpr Style& mAutoTop() { margin.autoT = true; return *this; }
    constexpr Style& mAutoBottom() { margin.autoB = true; return *this; }
    constexpr Style& spaced(f32 g) { gap = g; rGap = -1.0f; cGap = -1.0f; return *this; }
    constexpr Style& gaps(f32 rg, f32 cg) { rGap = rg; cGap = cg; return *this; }
    constexpr Style& rowGap(f32 rg) { rGap = rg; return *this; }
    constexpr Style& colGap(f32 cg) { cGap = cg; return *this; }
    constexpr Style& center() { justify = Justify::Center; align = Align::Center; return *this; }
    constexpr Style& justifyContent(Justify j) { justify = j; return *this; }
    constexpr Style& justifyStart() { justify = Justify::Start; return *this; }
    constexpr Style& justifyCenter() { justify = Justify::Center; return *this; }
    constexpr Style& justifyEnd() { justify = Justify::End; return *this; }
    constexpr Style& between() { justify = Justify::Between; return *this; }
    constexpr Style& around() { justify = Justify::Around; return *this; }
    constexpr Style& evenly() { justify = Justify::Evenly; return *this; }
    constexpr Style& alignItems(Align a) { align = a; return *this; }
    constexpr Style& alignStart() { align = Align::Start; return *this; }
    constexpr Style& alignMid() { align = Align::Center; return *this; }
    constexpr Style& alignEnd() { align = Align::End; return *this; }
    constexpr Style& stretch() { align = Align::Stretch; return *this; }
    constexpr Style& baseline() { align = Align::Baseline; return *this; }
    constexpr Style& alignSelf(AlignSelf a) { selfAlign = a; return *this; }
    constexpr Style& selfAuto() { selfAlign = AlignSelf::Auto; return *this; }
    constexpr Style& selfStart() { selfAlign = AlignSelf::Start; return *this; }
    constexpr Style& selfCenter() { selfAlign = AlignSelf::Center; return *this; }
    constexpr Style& selfEnd() { selfAlign = AlignSelf::End; return *this; }
    constexpr Style& selfStretch() { selfAlign = AlignSelf::Stretch; return *this; }
    constexpr Style& selfBaseline() { selfAlign = AlignSelf::Baseline; return *this; }
    constexpr Style& alignContent(AlignContent a) { contentAlign = a; return *this; }
    constexpr Style& absolute(f32 px, f32 py, u8 z = 0) {
        pos = Position::Absolute; x = px; y = py; hasLeft = true; hasTop = true; layer = z; return *this;
    }
    constexpr Style& absoluteZ(u8 z = 0) { pos = Position::Absolute; layer = z; return *this; }
    constexpr Style& insetAll(f32 v, u8 z = 0) {
        pos = Position::Absolute; x = v; y = v; right = v; bottom = v;
        hasLeft = true; hasTop = true; hasRight = true; hasBottom = true; layer = z; return *this;
    }
    constexpr Style& insetTRBL(f32 t, f32 r, f32 b, f32 l, u8 z = 0) {
        pos = Position::Absolute; x = l; y = t; right = r; bottom = b;
        hasLeft = true; hasTop = true; hasRight = true; hasBottom = true; layer = z; return *this;
    }
    constexpr Style& pinTop(f32 v) { pos = Position::Absolute; y = v; hasTop = true; return *this; }
    constexpr Style& pinRight(f32 v) { pos = Position::Absolute; right = v; hasRight = true; return *this; }
    constexpr Style& pinBottom(f32 v) { pos = Position::Absolute; bottom = v; hasBottom = true; return *this; }
    constexpr Style& pinLeft(f32 v) { pos = Position::Absolute; x = v; hasLeft = true; return *this; }
    constexpr Style& z(u8 l) { layer = l; return *this; }
    constexpr Style& fill(Color c) { bg = c; return *this; }
    constexpr Style& fillV(Color top, Color bot) { grad = Gradient::linear(90.0f, top, bot); return *this; }
    constexpr Style& fillH(Color left, Color rt) { grad = Gradient::linear(0.0f, left, rt); return *this; }
    constexpr Style& gradient(Gradient g) { grad = g; return *this; }
    constexpr Style& round(f32 r) { radius = Radius::all(r); return *this; }
    constexpr Style& round(Radius r) { radius = r; return *this; }
    constexpr Style& pill() { radius = Radius::pill(); return *this; }
    constexpr Style& bdr(f32 wt, Color c) { border = Border::all(wt, c); return *this; }
    constexpr Style& bdr(Border b) { border = b; return *this; }
    constexpr Style& outline(f32 wt, Color c, f32 offset = 0.0f) {
        outlineWidth = wt; outlineColor = c; outlineOffset = offset; return *this;
    }
    constexpr Style& focusRing(Color c, f32 wt = 2.0f, f32 offset = 2.0f) {
        return outline(wt, c, offset);
    }
    constexpr Style& displayNone(bool v = true) { display = v ? Display::None : Display::Auto; return *this; }
    constexpr Style& hidden(bool v = true) { visibility = v ? Visibility::Hidden : Visibility::Visible; return *this; }
    constexpr Style& setVisibility(Visibility v) { visibility = v; return *this; }
    constexpr Style& pointerEvents(PointerEvents p) { pointer = p; return *this; }
    constexpr Style& noPointer() { pointer = PointerEvents::None; return *this; }
    constexpr Style& shd(Shadow s) { shadow = s; return *this; }
    constexpr Style& rim(Color c) { insetShadow = Shadow::inset(0.0f, 1.0f, 0.0f, 0.0f, c); return *this; }
    constexpr Style& glassBlur(f32 r, f32 sat = 1.15f, f32 grain = 0.012f) {
        blur = r; blurSat = sat; blurGrain = grain; return *this;
    }
    constexpr Style& glass(const BlurStyle& b) {
        blur = b.radius; blurSat = b.saturation; blurGrain = b.grain;
        blurBright = b.brightness; blurContrast = b.contrast;
        blurVibrancy = b.vibrancy; blurTintMix = b.tintMix; blurPerElement = b.perElement;
        if (b.tint.visible()) bg = b.tint;
        if (b.opacity < 0.999f) opacity *= b.opacity;
        return *this;
    }
    constexpr Style& glow(f32 intensity) { emissive = intensity; return *this; }
    constexpr Style& glow(const GlowStyle& g) {
        shadow = Shadow::drop(g.offset.x, g.offset.y, g.radius, g.spread, g.color.mulAlpha(g.intensity));
        emissive = g.emissive; return *this;
    }
    constexpr Style& neonGlow(Color c, f32 glowRadius = 24.0f, f32 intensity = 0.78f, f32 em = 1.0f) {
        shadow = Shadow::drop(0.0f, 0.0f, glowRadius, 1.0f, c.mulAlpha(intensity));
        emissive = em; return *this;
    }
    constexpr Style& scaled(f32 s) { scaleX = s; scaleY = s; return *this; }
    constexpr Style& scaled(f32 sx, f32 sy) { scaleX = sx; scaleY = sy; return *this; }
    constexpr Style& rotate(f32 deg) { rotDeg = deg; return *this; }
    constexpr Style& image(TextureId tex, ImageFit fit = ImageFit::Cover, Color tint = Color::white()) {
        imageTex = tex; imageFit = fit; imageTint = tint; return *this;
    }
    constexpr Style& clipped(bool v = true) { clip = v; return *this; }
    constexpr Style& scrollBoth() { scrollX = true; scrollY = true; clip = true; return *this; }
    constexpr Style& alpha(f32 a) { opacity = a; return *this; }
    constexpr Style& aspectRatio(f32 r) { aspect = r; return *this; }
    constexpr Style& layered(bool v = true) { groupLayer = v; return *this; }
    constexpr Style& clickable(Cursor c = Cursor::Hand) { interactive = true; cursor = c; return *this; }
    constexpr Style& canFocus(bool v = true) { focusable = v; return *this; }
    constexpr Style& dragCaption() { caption = true; return *this; }
};

}

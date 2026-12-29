#pragma once

#include "geom.h"
#include "types.h"
#include <string>
#include <vector>

namespace laque {

struct SvgMat {
    f32 a = 1.0f;
    f32 b = 0.0f;
    f32 c = 0.0f;
    f32 d = 1.0f;
    f32 e = 0.0f;
    f32 f = 0.0f;

    static constexpr SvgMat identity() { return {}; }
    Vec2 map(Vec2 p) const { return { a * p.x + c * p.y + e, b * p.x + d * p.y + f }; }
    static SvgMat mul(const SvgMat& m, const SvgMat& n) {
        return {
            m.a * n.a + m.c * n.b,
            m.b * n.a + m.d * n.b,
            m.a * n.c + m.c * n.d,
            m.b * n.c + m.d * n.d,
            m.a * n.e + m.c * n.f + m.e,
            m.b * n.e + m.d * n.f + m.f
        };
    }
};

struct SvgStop {
    f32 offset = 0.0f;
    Color color = Color::black();
};

enum class SvgGradKind : u8 { None, Linear, Radial };
enum class SvgSpread : u8 { Pad, Reflect, Repeat };
enum class SvgFillRule : u8 { NonZero, EvenOdd };
enum class SvgLineCap : u8 { Butt, Round, Square };
enum class SvgLineJoin : u8 { Miter, Round, Bevel };
enum class SvgAspect : u8 { Meet, Slice, None };

struct SvgGrad {
    std::string id;
    std::string href;
    SvgGradKind kind = SvgGradKind::Linear;
    SvgSpread spread = SvgSpread::Pad;
    bool userSpace = false;
    f32 x1 = 0.0f, y1 = 0.0f, x2 = 1.0f, y2 = 0.0f;
    f32 cx = 0.5f, cy = 0.5f, r = 0.5f, fx = 0.5f, fy = 0.5f;
    SvgMat xform = SvgMat::identity();
    std::vector<SvgStop> stops;
};

struct SvgPaint {
    enum Kind : u8 { None, Solid, Grad, Current } kind = Solid;
    Color color = Color::black();
    std::string gradId;
};

struct SvgSubPath {
    std::vector<Vec2> pts;
    bool closed = false;
};

struct SvgClipPath {
    std::string id;
    std::vector<SvgSubPath> subpaths;
    SvgMat xform = SvgMat::identity();
    SvgFillRule fillRule = SvgFillRule::NonZero;
};

struct SvgShape {
    std::vector<SvgSubPath> subpaths;
    SvgPaint fill{ SvgPaint::Solid, Color::black(), {} };
    SvgPaint stroke{ SvgPaint::None, Color::transparent(), {} };
    f32 strokeWidth = 1.0f;
    f32 fillOpacity = 1.0f;
    f32 strokeOpacity = 1.0f;
    f32 opacity = 1.0f;
    f32 miterLimit = 4.0f;
    f32 dashOffset = 0.0f;
    std::vector<f32> dashArray;
    SvgFillRule fillRule = SvgFillRule::NonZero;
    SvgLineCap lineCap = SvgLineCap::Butt;
    SvgLineJoin lineJoin = SvgLineJoin::Miter;
    SvgMat xform = SvgMat::identity();
    bool visible = true;
    std::string clipId;
};

struct SvgDoc {
    f32 width = 0.0f;
    f32 height = 0.0f;
    Rect viewBox = {};
    bool hasViewBox = false;
    SvgAspect aspect = SvgAspect::Meet;
    std::vector<SvgGrad> grads;
    std::vector<SvgClipPath> clipPaths;
    std::vector<SvgShape> shapes;

    bool valid() const { return !shapes.empty() && (width > 0.0f || hasViewBox); }
    Vec2 size() const {
        if (width > 0.0f && height > 0.0f) return { width, height };
        if (hasViewBox && viewBox.w > 0.0f && viewBox.h > 0.0f) return { viewBox.w, viewBox.h };
        return { 64.0f, 64.0f };
    }
    const SvgGrad* findGrad(Str id) const {
        for (const auto& g : grads) {
            if (g.id == id) return &g;
        }
        return nullptr;
    }
    const SvgClipPath* findClip(Str id) const {
        for (const auto& c : clipPaths) {
            if (c.id == id) return &c;
        }
        return nullptr;
    }
};

bool parseSvg(Str xml, SvgDoc& out);
bool loadSvgFile(Str path, SvgDoc& out);
bool rasterizeSvg(const SvgDoc& doc, u32 width, u32 height, std::vector<u8>& outRgba);

namespace svg {
bool parseColor(Str text, Color current, Color& out);
SvgMat parseTransform(Str text);
void parsePathData(Str d, std::vector<SvgSubPath>& out);
void parsePoints(Str pts, bool closed, std::vector<SvgSubPath>& out);
void makeRectPath(f32 x, f32 y, f32 w, f32 h, f32 rx, f32 ry, std::vector<SvgSubPath>& out);
void makeEllipsePath(f32 cx, f32 cy, f32 rx, f32 ry, std::vector<SvgSubPath>& out);
void applyDashPattern(const std::vector<SvgSubPath>& in, const std::vector<f32>& dash, f32 offset, std::vector<SvgSubPath>& out);
Color sampleGrad(const SvgDoc& doc, const SvgGrad& g, Vec2 localPt, Rect bbox);
SvgMat computeViewTransform(const SvgDoc& doc, Rect dst);
}

}

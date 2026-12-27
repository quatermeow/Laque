#pragma once

#include "geom.h"
#include "types.h"
#include <vector>

namespace laque {

class Context;

struct Path {
    std::vector<Vec2> pts;
    bool closed = false;

    void clear();
    Path& moveTo(Vec2 p);
    Path& moveTo(f32 x, f32 y);
    Path& lineTo(Vec2 p);
    Path& lineTo(f32 x, f32 y);
    Path& quadTo(Vec2 c, Vec2 p, i32 steps = 10);
    Path& cubicTo(Vec2 c1, Vec2 c2, Vec2 p, i32 steps = 14);
    Path& circle(Vec2 center, f32 radius, i32 segs = 24);
    Path& ellipse(Vec2 center, f32 rx, f32 ry, i32 segs = 24);
    Path& roundedRect(Rect r, f32 radius, i32 cornerSegs = 6);
    Path& close();

    void fill(Context& ui, Color color, Rect clip, u8 layer = 0, Vec4 clipRad = {}, f32 emissive = 0.0f) const;
    void fillGrad(Context& ui, Vec2 p0, Vec2 p1, Color c0, Color c1, Rect clip, u8 layer = 0, Vec4 clipRad = {}, f32 emissive = 0.0f) const;
    void fillRadial(Context& ui, Vec2 center, f32 radius, Color inner, Color outer, Rect clip, u8 layer = 0, Vec4 clipRad = {}, f32 emissive = 0.0f) const;
    void stroke(Context& ui, f32 width, Color color, Rect clip, u8 layer = 0, f32 aa = 0.8f, Vec4 clipRad = {}, f32 emissive = 0.0f) const;
};

}

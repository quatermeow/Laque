#pragma once

#include "context.h"

namespace laque {

struct Mat4 {
    f32 m[16] = {};

    static Mat4 identity();
    static Mat4 mul(const Mat4& a, const Mat4& b);
    static Mat4 perspective(f32 fovRad, f32 aspect, f32 zNear, f32 zFar);
    static Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up);
    Vec4 mulVec4(Vec4 v) const;
};

enum class GizmoMode : u8 {
    Translate,
    Rotate,
    Scale,
};

struct GizmoResult {
    bool changed = false;
    bool active = false;
    i32 activeAxis = -1;
};

GizmoResult transformGizmo3D(Context& ui, Id id, Rect viewport, const Mat4& view, const Mat4& proj,
    GizmoMode mode, Vec3& position, Vec3& rotationDeg, Vec3& scale);

i32 viewCube(Context& ui, Id id, Rect rect, const Mat4& view, Vec3& outCamDir);

}

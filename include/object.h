#pragma once

#include "context.h"

namespace laque {

enum class ObjKind : u8 {
    Rect,
    Circle,
    Pill,
    Icon,
    Text,
    Image,
    Shader,
    Gradient,
};

struct ObjectState {
    Vec2 pos = { 40.0f, 40.0f };
    Vec2 size = { 120.0f, 72.0f };
    f32 rotDeg = 0.0f;
    Vec2 scale = { 1.0f, 1.0f };
    u8 layer = 1;
    bool selected = false;
    bool locked = false;
    bool visible = true;
};

struct ObjectStyle {
    ObjKind kind = ObjKind::Rect;
    Color fill = Color::hex(0x1E202B);
    Gradient grad = {};
    Radius radius = Radius::all(10.0f);
    Border border = {};
    Shadow shadow = {};
    Shadow insetShadow = {};
    BlurStyle blur = {};
    bool useBlur = false;
    GlowStyle glow = {};
    bool useGlow = false;
    f32 opacity = 1.0f;
    Icon icon = Icon::Sparkle;
    Color iconColor = Color::white();
    Str text = {};
    TextStyle textStyle = {};
    TextureId texture = kNoTexture;
    ImageFit imageFit = ImageFit::Cover;
    Color imageTint = Color::white();
    ShaderId shader = kNoShader;
    ShaderParams shaderParams = {};
    TextureId shaderTex = kNoTexture;
    bool draggable = true;
    bool resizable = true;
    bool rotatable = true;
    bool showGizmo = false;
    bool selectable = true;
    f32 snapGrid = 0.0f;
    Rect bounds = {};
    Vec2 minSize = { 28.0f, 28.0f };
    Vec2 maxSize = { 1600.0f, 1200.0f };
    Motion hover = {};
    Motion active = {};
    Motion idle = {};
};

struct ObjectResult {
    Response resp = {};
    bool moved = false;
    bool resized = false;
    bool rotated = false;
    bool selectedChanged = false;
};

bool transformGizmo(Context& ui, Id id, ObjectState& state, Rect bounds = {}, f32 snapGrid = 0.0f, Vec2 minSize = { 28.0f, 28.0f }, Vec2 maxSize = { 1600.0f, 1200.0f });
ObjectResult object(Context& ui, Id id, ObjectState& state, const ObjectStyle& style);
ObjectResult object(Context& ui, Str key, ObjectState& state, const ObjectStyle& style);
void objectBoard(Context& ui, Id id, const Style& style, bool showGrid, f32 gridStep, const Context::Fn& children);
void objectBoard(Context& ui, Str key, const Style& style, bool showGrid, f32 gridStep, const Context::Fn& children);

}

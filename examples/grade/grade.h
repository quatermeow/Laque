#pragma once

#include <laque.h>
#include <string>
#include <vector>

namespace grd {

using namespace laque;

struct ColorWheel {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 lum = 0.0f;
    bool dragging = false;
};

struct ShotGrade {
    const char* name;
    const char* tc;
    const char* cam;
    i32 sceneKind;
    f32 exposure;
    f32 contrast;
    f32 temp;
    f32 tint;
    f32 sat;
    f32 highlights;
    f32 shadows;
    f32 grain;
    ColorWheel lift;
    ColorWheel gamma;
    ColorWheel gain;
    f32 curve[3];
};

struct GradeState {
    std::vector<ShotGrade> shots;
    i32 activeShot = 0;
    i32 viewTab = 0;
    i32 scopeMode = 0;
    bool compareWipe = false;
    f32 wipePos = 0.50f;
    bool draggingWipe = false;
    i32 dragCurvePt = -1;

    ShaderId viewerShader = kNoShader;
    TextureId wheelTex = kNoTexture;
    TextureId scopeTex = kNoTexture;
    u64 scopeHash = 0;
    std::vector<u8> scopePixels;

    bool snapshotMode = false;
    bool requestMin = false;
    bool requestMax = false;
    bool requestQuit = false;
    bool isMaximized = false;

    void init();
    ShotGrade& cur();
    const ShotGrade& cur() const;
    void resetGrade();
    void release(Context& ui);
};

void wheelToRgb(const ColorWheel& w, f32 gain, f32& r, f32& g, f32& b);
void ensureWheelTex(Context& ui, GradeState& st);
void ensureScopeTex(Context& ui, GradeState& st);
void drawHairSlider(Context& ui, Str key, Str label, f32& val, f32 minV, f32 maxV, const char* fmt, bool bipolar);
void drawColorWheelWidget(Context& ui, GradeState& st, Str key, Str title, ColorWheel& wheel);
void drawToneCurve(Context& ui, GradeState& st);
void buildGradeFrame(Context& ui, GradeState& st);

}

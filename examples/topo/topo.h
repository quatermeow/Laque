#pragma once

#include <laque.h>
#include <string>
#include <vector>

namespace tp {

using namespace laque;

struct Waypoint {
    const char* name;
    const char* coord;
    f32 x;
    f32 y;
    f32 elevM;
    f32 legKm;
};

struct TopoState {
    std::vector<Waypoint> waypoints;
    i32 activeWp = 1;
    i32 mapMode = 0;
    bool showGrid = true;
    bool showRoute = true;
    bool showLabels = true;

    f32 panX = 0.0f;
    f32 panY = 0.0f;
    f32 targetPanX = 0.0f;
    f32 targetPanY = 0.0f;
    f32 zoom = 1.0f;
    f32 modeW[3] = { 1.0f, 0.0f, 0.0f };
    bool panning = false;
    Vec2 panStartMouse = {};
    Vec2 panStartOffset = {};

    f32 sunAzimuth = 315.0f;
    f32 relief = 1.15f;
    f32 contourDensity = 1.0f;
    f32 seaLevel = 0.34f;
    f32 profileHover = -1.0f;

    std::vector<f32> profileSamples;
    ShaderId mapShader = kNoShader;

    bool requestMin = false;
    bool requestMax = false;
    bool requestQuit = false;
    bool isMaximized = false;

    void init();
    void rebuildProfile();
    f32 sampleElevation(f32 wx, f32 wy) const;
    void release(Context& ui);
};

void buildTopoFrame(Context& ui, TopoState& st);

}

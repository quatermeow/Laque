#pragma once

#include <laque.h>
#include <string>
#include <vector>

namespace eng {

struct Entity {
    std::string name;
    int depth = 0;
    bool isGroup = false;
    bool expanded = true;
    bool visible = true;
    bool locked = false;
    laque::Icon icon = laque::Icon::Cube;

    laque::Vec3 pos = { 0.0f, 0.0f, 0.0f };
    laque::Vec3 rot = { 0.0f, 0.0f, 0.0f };
    laque::Vec3 scale = { 1.0f, 1.0f, 1.0f };

    int meshType = 0;
    bool castShadows = true;
    bool recvShadows = true;
    float lodBias = 1.0f;

    laque::Color albedo = laque::Color::hex(0x9E9E9E);
    float roughness = 0.62f;
    float metallic = 0.08f;
    int shaderType = 0;

    bool isStatic = true;
    int colliderType = 0;
    float mass = 42.0f;
    float friction = 0.55f;
};

struct AssetItem {
    std::string name;
    std::string kind;
    laque::Icon icon;
    float shade;
};

struct LogEntry {
    std::string time;
    std::string level;
    std::string text;
};

struct EngineState {
    std::vector<Entity> entities;
    int selected = 4;
    std::string outlinerFilter;

    std::vector<AssetItem> assets;
    std::vector<LogEntry> logs;
    std::vector<float> frameHist;

    int toolMode = 1;
    int viewMode = 0;
    int bottomTab = 0;
    bool playing = false;
    bool showGrid = true;
    bool snap = true;

    bool secTransform = true;
    bool secMesh = true;
    bool secMaterial = true;
    bool secPhysics = false;
    bool secPerf = true;

    float leftWidth = 236.0f;
    float rightWidth = 296.0f;
    float bottomHeight = 178.0f;

    float camYaw = 0.78f;
    float camPitch = 0.36f;
    float camDist = 7.2f;
    laque::Vec3 camTarget = { 0.0f, 1.35f, 0.0f };
    bool orbiting = false;
    bool panning = false;
    int hoverAxis = -1;
    int dragAxis = -1;
    laque::Vec3 dragStartPos = {};
    laque::Vec3 dragStartRot = {};
    laque::Vec3 dragStartScale = {};
    laque::Vec2 dragStartMouse = {};
    laque::Vec2 dragAxisScreen = {};

    laque::ShaderId vpShader = laque::kNoShader;
    laque::TextureId vpDataTex = laque::kNoTexture;
    int renderedMeshes = 0;
    int renderedTris = 0;
    std::vector<float> vpData;

    bool ctxOpen = false;
    laque::Vec2 ctxPos = {};
    bool menuFile = false;
    bool menuScene = false;
    bool menuView = false;

    bool requestQuit = false;
    bool requestMin = false;
    bool requestMax = false;
    bool isMaximized = false;

    void init();
    void releaseViewport(laque::Context& ui);
    Entity& current();
    void focusSelected();
    void log(const char* lvl, const std::string& msg);
};

void drawTopBar(laque::Context& ui, EngineState& st);
void drawOutliner(laque::Context& ui, EngineState& st);
void drawViewport(laque::Context& ui, EngineState& st);
void drawInspector(laque::Context& ui, EngineState& st);
void drawBottomDock(laque::Context& ui, EngineState& st);
void drawStatusBar(laque::Context& ui, EngineState& st);

}

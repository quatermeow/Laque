#include "engine.h"
#include <algorithm>
#include <cmath>

namespace eng {

using namespace laque;

void EngineState::init() {
    entities.clear();
    auto add = [&](const char* name, int depth, bool grp, Icon ic, Vec3 p, Vec3 r, Vec3 s, int mesh, Color alb, float rough, float metal) {
        Entity e{};
        e.name = name;
        e.depth = depth;
        e.isGroup = grp;
        e.icon = ic;
        e.pos = p;
        e.rot = r;
        e.scale = s;
        e.meshType = mesh;
        e.albedo = alb;
        e.roughness = rough;
        e.metallic = metal;
        entities.push_back(std::move(e));
    };

    add("Scene", 0, true, Icon::Layers, { 0, 0, 0 }, { 0, 0, 0 }, { 1, 1, 1 }, 0, Color::hex(0x888888), 0.7f, 0.0f);
    add("Key light", 1, false, Icon::Light, { 4.8f, 6.4f, 4.2f }, { -42, 36, 0 }, { 1, 1, 1 }, 0, Color::hex(0xEBE6DE), 0.4f, 0.0f);
    add("Main camera", 1, false, Icon::Camera, { -3.2f, 2.5f, 5.2f }, { -12, -32, 0 }, { 1, 1, 1 }, 0, Color::hex(0xCCCCCC), 0.4f, 0.0f);
    add("Architecture", 1, true, Icon::FolderOpen, { 0, 0, 0 }, { 0, 0, 0 }, { 1, 1, 1 }, 0, Color::hex(0x888888), 0.7f, 0.0f);
    add("Concrete monolith", 2, false, Icon::Cube, { -0.15f, 1.80f, -0.05f }, { 0.0f, 16.0f, 0.0f }, { 1.10f, 2.76f, 0.76f }, 1, Color::hex(0xB4B6B9), 0.72f, 0.04f);
    add("Plinth base", 2, false, Icon::Cube, { 0.0f, 0.21f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 4.20f, 0.42f, 3.00f }, 0, Color::hex(0x5E6064), 0.80f, 0.06f);
    add("Stepped collar", 2, false, Icon::Cube, { -0.15f, 0.49f, -0.05f }, { 0.0f, 16.0f, 0.0f }, { 1.56f, 0.14f, 1.22f }, 0, Color::hex(0x76797E), 0.76f, 0.08f);
    add("Side column", 2, false, Icon::Cube, { -1.42f, 1.44f, -0.62f }, { 0.0f, 0.0f, 0.0f }, { 0.48f, 2.04f, 0.48f }, 2, Color::hex(0x8C8F94), 0.64f, 0.14f);
    add("Cantilever beam", 2, false, Icon::Cube, { 0.72f, 2.48f, 0.20f }, { 0.0f, 16.0f, 0.0f }, { 2.30f, 0.34f, 0.62f }, 0, Color::hex(0xC9CBCF), 0.56f, 0.18f);
    add("Bench slab", 2, false, Icon::Cube, { 1.15f, 0.62f, 0.82f }, { 0.0f, 0.0f, 0.0f }, { 1.25f, 0.40f, 0.46f }, 0, Color::hex(0x7E8186), 0.78f, 0.04f);
    add("Steel sphere", 2, false, Icon::Cube, { 1.15f, 1.07f, 0.82f }, { 0.0f, 0.0f, 0.0f }, { 0.50f, 0.50f, 0.50f }, 4, Color::hex(0xD4D6DA), 0.22f, 0.88f);
    add("Floor plane", 2, false, Icon::Grid, { 0, 0, 0 }, { 0, 0, 0 }, { 14, 1, 14 }, 3, Color::hex(0x2D2E30), 0.90f, 0.0f);
    add("Environment", 1, true, Icon::Folder, { 0, 0, 0 }, { 0, 0, 0 }, { 1, 1, 1 }, 0, Color::hex(0x707070), 0.8f, 0.0f);
    add("Fog volume", 2, false, Icon::Layers, { 0, 1.5f, 0 }, { 0, 0, 0 }, { 8, 4, 8 }, 0, Color::hex(0x7A7A7A), 0.8f, 0.0f);

    selected = 4;

    assets = {
        { "concrete.mat", "Material", Icon::Palette, 0.62f },
        { "brushed.mat", "Material", Icon::Palette, 0.74f },
        { "slate.mat", "Material", Icon::Palette, 0.28f },
        { "monolith.mesh", "Mesh", Icon::Cube, 0.55f },
        { "column.mesh", "Mesh", Icon::Cube, 0.48f },
        { "plinth.mesh", "Mesh", Icon::Cube, 0.36f },
        { "sphere.mesh", "Mesh", Icon::Cube, 0.66f },
        { "studio.hdr", "Light", Icon::Light, 0.72f },
        { "main.scene", "Scene", Icon::Layers, 0.52f },
        { "camera.cpp", "Script", Icon::Code, 0.40f },
    };

    logs = {
        { "09:14:02", "info", "Monolith editor ready" },
        { "09:14:02", "info", "Loaded content/main.scene (14 entities)" },
        { "09:14:03", "warn", "Side column uses box collider approximation" },
    };

    frameHist.assign(56, 1.8f);
    for (size_t i = 0; i < frameHist.size(); ++i) {
        float t = static_cast<float>(i) * 0.27f;
        frameHist[i] = 1.65f + std::sin(t) * 0.35f + std::cos(t * 2.1f) * 0.18f;
    }
}

void EngineState::releaseViewport(Context& ui) {
    if (vpDataTex != kNoTexture) {
        ui.destroyTexture(vpDataTex);
        vpDataTex = kNoTexture;
    }
    if (vpShader != kNoShader) {
        ui.destroyShader(vpShader);
        vpShader = kNoShader;
    }
}

Entity& EngineState::current() {
    if (entities.empty()) init();
    selected = std::clamp(selected, 0, static_cast<int>(entities.size()) - 1);
    return entities[selected];
}

void EngineState::focusSelected() {
    const Entity& e = current();
    if (e.isGroup || e.meshType == 3) {
        camTarget = { 0.0f, 1.35f, 0.0f };
        camDist = 7.6f;
    } else {
        camTarget = e.pos;
        float r = std::max({ e.scale.x, e.scale.y, e.scale.z });
        camDist = clampf(r * 2.75f + 1.8f, 3.0f, 14.0f);
    }
}

void EngineState::log(const char* lvl, const std::string& msg) {
    logs.push_back({ "09:14:12", lvl, msg });
    if (logs.size() > 64) logs.erase(logs.begin());
}

}

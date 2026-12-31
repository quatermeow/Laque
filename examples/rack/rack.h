#pragma once

#include <laque.h>
#include <array>
#include <string>

namespace rck {

using namespace laque;

struct Patch {
    const char* name;
    i32 waveA;
    i32 waveB;
    f32 detune;
    f32 mix;
    f32 sub;
    f32 drive;
    f32 cutoff;
    f32 reso;
    f32 envAmt;
    f32 attack;
    f32 decay;
    f32 sustain;
    f32 release;
    f32 bpm;
    f32 master;
    std::array<std::array<u8, 16>, 4> steps;
};

struct RackState {
    std::array<Patch, 4> patches{};
    i32 activePatch = 0;
    i32 pageTab = 0;
    i32 scopeView = 0;
    bool playing = false;
    f32 playhead = 3.0f;
    i32 dragEnvPt = -1;
    i32 activeKey = 4;
    std::array<bool, 24> keyHeld{};

    bool requestMin = false;
    bool requestMax = false;
    bool requestQuit = false;
    bool isMaximized = false;

    void init();
    Patch& cur() { return patches[static_cast<size_t>(activePatch)]; }
    const Patch& cur() const { return patches[static_cast<size_t>(activePatch)]; }
};

void drawDial(Context& ui, Str key, Str label, f32& val, f32 minV, f32 maxV, const char* fmt, Color arcCol);
void drawLcdScope(Context& ui, RackState& st);
void drawAdsrAndFilter(Context& ui, RackState& st);
void drawVuMeter(Context& ui, f32 level, f32 phase);
void drawRackSlider(Context& ui, Str key, Str label, f32& val, f32 minV, f32 maxV, const char* fmt, Color fillCol);
void drawKeyboard(Context& ui, RackState& st);
void buildRackFrame(Context& ui, RackState& st);

}

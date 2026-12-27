#pragma once

#include "context.h"

namespace laque {

enum class FxKind : u8 {
    Aurora,
    Hologram,
    DotGrid,
    CyberGrid,
    Plasma,
    Spinner,
    LensGlass,
    Count,
};

struct ShaderPack {
    ShaderId ids[static_cast<u32>(FxKind::Count)] = {};

    void init(Context& ui);
    void shutdown(Context& ui);
    ShaderId get(FxKind kind) const;
    bool ready() const;

    Response draw(Context& ui, Str key, FxKind kind, const Style& style, const ShaderParams& params = {}, TextureId tex = kNoTexture) const;
};

namespace fx {

Str auroraSrc();
Str hologramSrc();
Str dotGridSrc();
Str cyberGridSrc();
Str plasmaSrc();
Str spinnerSrc();
Str lensGlassSrc();

ShaderParams makeTintParams(Color a, Color b, f32 speed = 1.0f, f32 intensity = 1.0f);

}

}

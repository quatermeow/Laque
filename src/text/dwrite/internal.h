#pragma once

#include "core/flatmap.h"
#include "text/atlas.h"
#include <backend.h>
#include <dwrite.h>
#include <vector>
#include <windows.h>

namespace laque {

struct FaceSlot {
    IDWriteFontFace* face = nullptr;
    f32 unitsPerEm = 2048.0f;
    f32 ascentRatio = 0.85f;
    f32 descentRatio = 0.22f;
    f32 capHeightRatio = 0.70f;
    f32 lineGapRatio = 0.12f;
};

struct DWriteState {
    IDWriteFactory* factory = nullptr;
    IDWriteFontCollection* sysFonts = nullptr;
    FaceSlot faces[2][4] = {};
    FaceSlot italicFaces[2][4] = {};
    std::vector<void*> memLoaders;
    GlyphAtlas atlas{ 2048, 2048 };
    FlatMap<GlyphInfo> cache;
    f32 dpi = 1.0f;
    bool ready = false;
};

bool initDWriteFaces(DWriteState& st);
bool loadDWriteFontFile(DWriteState& st, Str path, TextFamily slot);
bool loadDWriteFontMemory(DWriteState& st, Span<const u8> data, TextFamily slot);
void releaseDWriteFaces(DWriteState& st);
GlyphInfo rasterizeDWriteGlyph(DWriteState& st, u32 cp, TextFamily family, f32 size, Weight weight, bool italic = false);
TextEngine* createDWriteTextEngine();

}

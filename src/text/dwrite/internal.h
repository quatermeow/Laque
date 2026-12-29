#pragma once

#include "core/flatmap.h"
#include "text/atlas.h"
#include <backend.h>
#include <dwrite.h>
#include <dwrite_2.h>
#include <vector>
#include <windows.h>

namespace laque {

struct FaceSlot {
    IDWriteFontFace* face = nullptr;
    IDWriteFontFace1* face1 = nullptr;
    f32 unitsPerEm = 2048.0f;
    f32 ascentRatio = 0.85f;
    f32 descentRatio = 0.22f;
    f32 capHeightRatio = 0.70f;
    f32 lineGapRatio = 0.12f;
    bool attempted = false;
    bool custom = false;
    bool hasKerning = false;
};

struct DWriteState {
    IDWriteFactory* factory = nullptr;
    IDWriteFactory2* factory2 = nullptr;
    IDWriteFontFallback* fallback = nullptr;
    IDWriteFontCollection* sysFonts = nullptr;
    FaceSlot faces[2][4] = {};
    FaceSlot italicFaces[2][4] = {};
    std::vector<void*> memLoaders;
    std::vector<u8> rgbScratch;
    std::vector<u8> alphaScratch;
    GlyphAtlas atlas{ 2048, 2048 };
    ColorAtlas colorAtlas{ 1024, 1024 };
    IDWriteFontFace* emojiFace = nullptr;
    f32 emojiUpem = 2048.0f;
    bool emojiAttempted = false;
    std::vector<u8> rgbaScratch;
    FlatMap<GlyphInfo> cache;
    FlatMap<f32> advanceCache;
    FlatMap<f32> kernCache;
    f32 dpi = 1.0f;
    bool ready = false;
};

bool initDWriteFaces(DWriteState& st);
const FaceSlot& ensureDWriteFace(DWriteState& st, TextFamily family, Weight weight, bool italic);
bool loadDWriteFontFile(DWriteState& st, Str path, TextFamily slot);
bool loadDWriteFontMemory(DWriteState& st, Span<const u8> data, TextFamily slot);
void releaseDWriteFaces(DWriteState& st);
f32 measureDWriteAdvance(DWriteState& st, u32 cp, TextFamily family, f32 size, Weight weight);
f32 measureDWriteKerning(DWriteState& st, u32 leftCp, u32 rightCp, TextFamily family, f32 size, Weight weight);
GlyphInfo rasterizeDWriteGlyph(DWriteState& st, u32 cp, TextFamily family, f32 size, Weight weight, bool italic = false);
bool tryRasterizeDWriteColorEmoji(DWriteState& st, u32 cp, IDWriteFontFace* face, u16 glyphIdx, f32 advLogical, f32 pxEm, GlyphInfo& out);
IDWriteFontFace* ensureDWriteEmojiFace(DWriteState& st);
TextEngine* createDWriteTextEngine();

}

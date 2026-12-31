#pragma once

#include "core/flatmap.h"
#include "text/atlas.h"
#include <backend.h>
#include <dwrite.h>
#include <dwrite_1.h>
#include <dwrite_2.h>
#include <memory>
#include <string>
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
    f32 xHeightRatio = 0.52f;
    f32 lineGapRatio = 0.12f;
    f32 underlinePosRatio = -0.10f;
    f32 underlineThickRatio = 0.06f;
    f32 strikePosRatio = 0.28f;
    f32 strikeThickRatio = 0.06f;
    bool attempted = false;
    bool custom = false;
    bool hasKerning = false;
};

struct FallbackCacheEntry {
    IDWriteFontFace* face = nullptr;
    f32 unitsPerEm = 2048.0f;
    u16 glyphIdx = 0;
};

struct CachedShape {
    std::string text;
    std::vector<ShapedGlyph> glyphs;
    f32 advance = 0.0f;
    u64 meta = 0;
};

struct CachedMeasure {
    std::string text;
    TextMetrics metrics{};
    u64 meta = 0;
    u32 maxWQ = 0;
};

struct ShapeScratch {
    std::wstring wtext;
    std::vector<u32> utf8Offsets;
    std::vector<UINT16> clusterMap;
    std::vector<DWRITE_SHAPING_TEXT_PROPERTIES> textProps;
    std::vector<UINT16> glyphIndices;
    std::vector<DWRITE_SHAPING_GLYPH_PROPERTIES> glyphProps;
    std::vector<FLOAT> advances;
    std::vector<DWRITE_GLYPH_OFFSET> offsets;
    std::vector<u32> glyphCp;
};

struct DWriteState {
    IDWriteFactory* factory = nullptr;
    IDWriteFactory2* factory2 = nullptr;
    IDWriteFontFallback* fallback = nullptr;
    IDWriteTextAnalyzer* analyzer = nullptr;
    IDWriteFontCollection* sysFonts = nullptr;
    wchar_t locale[LOCALE_NAME_MAX_LENGTH] = L"en-US";
    FaceSlot faces[2][4] = {};
    FaceSlot italicFaces[2][4] = {};
    bool customSlot[2] = {};
    std::vector<FaceSlot> customFallbacks;
    std::vector<void*> memLoaders;
    std::vector<std::unique_ptr<std::vector<u8>>> memBuffers;
    std::vector<u8> rgbScratch;
    std::vector<u8> alphaScratch;
    std::vector<u8> rgbaScratch;
    ShapeScratch shapeScratch;
    GlyphAtlas atlas{ 2048, 2048, 4096 };
    ColorAtlas colorAtlas{ 1024, 1024, 4096 };
    IDWriteFontFace* emojiFace = nullptr;
    f32 emojiUpem = 2048.0f;
    bool emojiAttempted = false;
    FlatMap<GlyphInfo> cache;
    FlatMap<GlyphInfo> faceGlyphCache;
    FlatMap<f32> advanceCache;
    FlatMap<f32> kernCache;
    FlatMap<FallbackCacheEntry> fallbackCache;
    FlatMap<CachedShape> shapeCache;
    FlatMap<CachedMeasure> measureCache;
    f32 asciiAdv[2][4][128] = {};
    u8 asciiAdvValid[2][4][128] = {};
    u32 lastShapeAtlasGen = 0;
    u32 lastShapeColorGen = 0;
    f32 dpi = 1.0f;
    FontRenderMode renderMode = FontRenderMode::Auto;
    bool ready = false;
};

void releaseFaceSlot(FaceSlot& s);
void fillDWriteSlotMetrics(IDWriteFontFace* face, FaceSlot& out, bool custom);
bool initDWriteFaces(DWriteState& st);
const FaceSlot& ensureDWriteFace(DWriteState& st, TextFamily family, Weight weight, bool italic);
void resetDWriteCaches(DWriteState& st, bool clearFallbackCache);
void clearDWriteFallbackCache(DWriteState& st);
bool loadDWriteFontFile(DWriteState& st, Str path, TextFamily slot);
bool loadDWriteFontStyled(DWriteState& st, Str path, TextFamily slot, Weight weight, bool italic);
bool loadDWriteFontMemory(DWriteState& st, Span<const u8> data, TextFamily slot);
bool loadDWriteFontStyledMemory(DWriteState& st, Span<const u8> data, TextFamily slot, Weight weight, bool italic);
bool loadDWriteFontFamily(DWriteState& st, Str familyName, TextFamily slot);
bool addDWriteFallbackFile(DWriteState& st, Str path);
bool addDWriteFallbackMemory(DWriteState& st, Span<const u8> data);
void clearDWriteCustomFonts(DWriteState& st, TextFamily slot);
void releaseDWriteFaces(DWriteState& st);
IDWriteFontFace* resolveDWriteFallback(DWriteState& st, u32 cp, Weight weight, bool italic, f32& outUpem, u16& outGid);
f32 measureDWriteAdvance(DWriteState& st, u32 cp, TextFamily family, f32 size, Weight weight);
f32 measureDWriteKerning(DWriteState& st, u32 leftCp, u32 rightCp, TextFamily family, f32 size, Weight weight);
GlyphInfo rasterizeDWriteGlyph(DWriteState& st, u32 cp, TextFamily family, f32 size, Weight weight, bool italic, f32 subX);
GlyphInfo rasterizeDWriteFaceGlyph(DWriteState& st, IDWriteFontFace* face, f32 upem, u16 glyphIdx, u32 cp, f32 size, f32 subX);
bool shapeDWriteLine(DWriteState& st, Str utf8, const TextStyle& style, f32 startX, std::vector<ShapedGlyph>& out, f32& outAdvance);
bool tryRasterizeDWriteColorEmoji(DWriteState& st, u32 cp, IDWriteFontFace* face, u16 glyphIdx, f32 advLogical, f32 pxEm, GlyphInfo& out);
IDWriteFontFace* ensureDWriteEmojiFace(DWriteState& st);
TextEngine* createDWriteTextEngine();

}

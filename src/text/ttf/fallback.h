#pragma once

#include "text/ttf/font.h"
#include <string>
#include <vector>

namespace laque::ttf {

bool isRtlCodepoint(u32 cp);
bool isBidiNeutral(u32 cp);
bool isAsciiDigit(u32 cp);
bool hasRtlText(Str utf8);
u32 mirrorBracket(u32 cp);
void reorderBidiLine(const u32* inCps, u32 count, std::vector<u32>& outCps);

bool readFontFile(const char* path, std::vector<u8>& out);

struct ResolvedGlyph {
    const Font* font = nullptr;
    u16 gid = 0;
    u8 fontId = 0;
};

class FontStack {
public:
    void initSystemFonts();
    bool setPrimary(TextFamily slot, Span<const u8> bytes, u32 faceIndex = 0);
    bool addFallback(Span<const u8> bytes, u32 faceIndex = 0);
    bool addFallbackPath(Str path);

    const Font& primary(TextFamily family, bool bold = false, bool italic = false) const;
    ResolvedGlyph resolve(u32 cp, TextFamily family, bool bold, bool italic);
    const Font* fontById(u8 fontId) const;

private:
    bool tryLoadSlot(Font& dst, const char* const* paths, size_t count);
    void ensureFallbacksFor(u32 cp);
    bool isLoadedPath(const std::string& p) const;

    Font m_sans;
    Font m_sansBold;
    Font m_sansItalic;
    Font m_mono;
    Font m_monoBold;
    std::vector<Font> m_fallbacks;
    std::vector<std::string> m_pendingFallbacks;
    std::vector<std::string> m_loadedPaths;
    u32 m_nextFallbackIdx = 0;
};

}

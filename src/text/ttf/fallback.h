#pragma once

#include "text/ttf/font.h"
#include "text/unicode.h"
#include <string>
#include <vector>

namespace laque::ttf {

bool readFontFile(const char* path, std::vector<u8>& out);

struct ResolvedGlyph {
    const Font* font = nullptr;
    u16 gid = 0;
    u8 fontId = 0;
    bool fauxBold = false;
    bool fauxItalic = false;
};

class FontStack {
public:
    void initSystemFonts();
    bool setPrimary(TextFamily slot, Span<const u8> bytes, u32 faceIndex = 0);
    bool setStyled(TextFamily slot, Weight weight, bool italic, Span<const u8> bytes, u32 faceIndex = 0);
    bool loadFamily(Str familyName, TextFamily slot);
    void clearCustom(TextFamily slot);
    bool addFallback(Span<const u8> bytes, u32 faceIndex = 0);
    bool addFallbackPath(Str path);

    const Font& primary(TextFamily family, bool bold = false, bool italic = false) const;
    ResolvedGlyph resolve(u32 cp, TextFamily family, bool bold, bool italic);
    const Font* fontById(u8 fontId) const;

private:
    bool tryLoadSlot(Font& dst, const char* const* paths, size_t count);
    void ensureFallbacksFor(u32 cp);
    bool isLoadedPath(const std::string& p) const;
    void loadSystemSlotsFor(u32 fi);

    Font m_slots[2][2][2];
    bool m_customSlot[2] = {};
    std::vector<Font> m_fallbacks;
    std::vector<std::string> m_pendingFallbacks;
    std::vector<std::string> m_loadedPaths;
    u32 m_nextFallbackIdx = 0;
};

}

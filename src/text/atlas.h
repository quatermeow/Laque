#pragma once

#include <types.h>
#include <vector>

namespace laque {

struct AtlasRect {
    u32 x = 0;
    u32 y = 0;
    u32 w = 0;
    u32 h = 0;
    bool ok = false;
};

class GlyphAtlas {
public:
    GlyphAtlas(u32 width = 2048, u32 height = 2048);

    void reset();
    AtlasRect alloc(u32 w, u32 h);
    void write(u32 x, u32 y, u32 w, u32 h, const u8* src, u32 srcStride);

    const u8* data() const { return m_pixels.data(); }
    u32 width() const { return m_width; }
    u32 height() const { return m_height; }
    bool dirty() const { return m_dirty; }
    void clearDirty() { m_dirty = false; }
    bool wasReset() const { return m_wasReset; }
    void clearReset() { m_wasReset = false; }

private:
    u32 m_width = 0;
    u32 m_height = 0;
    u32 m_penX = 1;
    u32 m_penY = 1;
    u32 m_rowH = 0;
    bool m_dirty = false;
    bool m_wasReset = false;
    std::vector<u8> m_pixels;
};

}

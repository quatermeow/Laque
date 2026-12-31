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
    GlyphAtlas(u32 width = 2048, u32 height = 2048, u32 maxDim = 4096);

    void reset();
    bool grow();
    AtlasRect alloc(u32 w, u32 h);
    void write(u32 x, u32 y, u32 w, u32 h, const u8* src, u32 srcStride);

    const u8* data() const { return m_pixels.data(); }
    u32 width() const { return m_width; }
    u32 height() const { return m_height; }
    u32 generation() const { return m_generation; }
    bool dirty() const { return m_dirty; }
    bool dirtyRect(u32& x0, u32& y0, u32& x1, u32& y1) const {
        if (!m_dirty || m_dirtyX1 <= m_dirtyX0 || m_dirtyY1 <= m_dirtyY0) return false;
        x0 = m_dirtyX0;
        y0 = m_dirtyY0;
        x1 = m_dirtyX1;
        y1 = m_dirtyY1;
        return true;
    }
    void clearDirty();
    bool wasReset() const { return m_wasReset; }
    void clearReset() { m_wasReset = false; }
    void markPendingReset() { m_pendingReset = true; }
    bool consumePendingReset() {
        if (!m_pendingReset) return false;
        m_pendingReset = false;
        reset();
        return true;
    }

private:
    u32 m_width = 0;
    u32 m_height = 0;
    u32 m_maxDim = 4096;
    u32 m_penX = 1;
    u32 m_penY = 1;
    u32 m_rowH = 0;
    u32 m_dirtyX0 = 0;
    u32 m_dirtyY0 = 0;
    u32 m_dirtyX1 = 0;
    u32 m_dirtyY1 = 0;
    u32 m_generation = 1;
    bool m_dirty = false;
    bool m_wasReset = false;
    bool m_pendingReset = false;
    std::vector<u8> m_pixels;
};

class ColorAtlas {
public:
    ColorAtlas(u32 width = 1024, u32 height = 1024, u32 maxDim = 4096);

    void reset();
    bool grow();
    AtlasRect alloc(u32 w, u32 h);
    void write(u32 x, u32 y, u32 w, u32 h, const u8* rgba, u32 srcStrideBytes);

    const u8* data() const { return m_pixels.data(); }
    u32 width() const { return m_width; }
    u32 height() const { return m_height; }
    u32 generation() const { return m_generation; }
    bool dirty() const { return m_dirty; }
    bool dirtyRect(u32& x0, u32& y0, u32& x1, u32& y1) const {
        if (!m_dirty || m_dirtyX1 <= m_dirtyX0 || m_dirtyY1 <= m_dirtyY0) return false;
        x0 = m_dirtyX0;
        y0 = m_dirtyY0;
        x1 = m_dirtyX1;
        y1 = m_dirtyY1;
        return true;
    }
    void clearDirty();
    bool wasReset() const { return m_wasReset; }
    void clearReset() { m_wasReset = false; }
    void markPendingReset() { m_pendingReset = true; }
    bool consumePendingReset() {
        if (!m_pendingReset) return false;
        m_pendingReset = false;
        reset();
        return true;
    }

private:
    u32 m_width = 0;
    u32 m_height = 0;
    u32 m_maxDim = 4096;
    u32 m_penX = 1;
    u32 m_penY = 1;
    u32 m_rowH = 0;
    u32 m_dirtyX0 = 0;
    u32 m_dirtyY0 = 0;
    u32 m_dirtyX1 = 0;
    u32 m_dirtyY1 = 0;
    u32 m_generation = 1;
    bool m_dirty = false;
    bool m_wasReset = false;
    bool m_pendingReset = false;
    std::vector<u8> m_pixels;
};

}

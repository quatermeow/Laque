#include "text/atlas.h"
#include <algorithm>
#include <cstring>

namespace laque {

GlyphAtlas::GlyphAtlas(u32 width, u32 height, u32 maxDim)
    : m_width(width), m_height(height), m_maxDim(maxDim > width ? maxDim : width),
      m_pixels(static_cast<size_t>(width) * height, 0) {
    m_dirtyX0 = 0;
    m_dirtyY0 = 0;
    m_dirtyX1 = width;
    m_dirtyY1 = height;
    m_dirty = true;
}

void GlyphAtlas::reset() {
    std::memset(m_pixels.data(), 0, m_pixels.size());
    m_penX = 1;
    m_penY = 1;
    m_rowH = 0;
    m_dirtyX0 = 0;
    m_dirtyY0 = 0;
    m_dirtyX1 = m_width;
    m_dirtyY1 = m_height;
    m_dirty = true;
    m_wasReset = true;
    m_pendingReset = false;
    ++m_generation;
}

bool GlyphAtlas::grow() {
    u32 nw = m_width;
    u32 nh = m_height;
    if (m_width < m_maxDim && m_width <= m_height) {
        nw = std::min(m_width * 2u, m_maxDim);
    } else if (m_height < m_maxDim) {
        nh = std::min(m_height * 2u, m_maxDim);
    } else {
        return false;
    }
    std::vector<u8> next(static_cast<size_t>(nw) * nh, 0);
    for (u32 row = 0; row < m_height; ++row) {
        std::memcpy(next.data() + static_cast<size_t>(row) * nw,
            m_pixels.data() + static_cast<size_t>(row) * m_width,
            m_width);
    }
    m_pixels.swap(next);
    m_width = nw;
    m_height = nh;
    m_dirtyX0 = 0;
    m_dirtyY0 = 0;
    m_dirtyX1 = m_width;
    m_dirtyY1 = m_height;
    m_dirty = true;
    m_wasReset = true;
    ++m_generation;
    return true;
}

void GlyphAtlas::clearDirty() {
    m_dirty = false;
    m_dirtyX0 = m_width;
    m_dirtyY0 = m_height;
    m_dirtyX1 = 0;
    m_dirtyY1 = 0;
}

AtlasRect GlyphAtlas::alloc(u32 w, u32 h) {
    if (w == 0 || h == 0) return { 0, 0, 0, 0, true };
    if (w + 2 > m_width || h + 2 > m_height) return {};
    if (m_penX + w + 2 > m_width) {
        m_penX = 1;
        m_penY += m_rowH + 2;
        m_rowH = 0;
    }
    if (m_penY + h + 2 > m_height) {
        return {};
    }
    AtlasRect r{ m_penX, m_penY, w, h, true };
    m_penX += w + 2;
    if (h > m_rowH) m_rowH = h;
    return r;
}

void GlyphAtlas::write(u32 x, u32 y, u32 w, u32 h, const u8* src, u32 srcStride) {
    if (!src || x + w > m_width || y + h > m_height) return;
    for (u32 row = 0; row < h; ++row) {
        u8* dst = m_pixels.data() + static_cast<size_t>(y + row) * m_width + x;
        std::memcpy(dst, src + static_cast<size_t>(row) * srcStride, w);
    }
    if (!m_dirty) {
        m_dirtyX0 = x;
        m_dirtyY0 = y;
        m_dirtyX1 = x + w;
        m_dirtyY1 = y + h;
        m_dirty = true;
    } else {
        m_dirtyX0 = std::min(m_dirtyX0, x);
        m_dirtyY0 = std::min(m_dirtyY0, y);
        m_dirtyX1 = std::max(m_dirtyX1, x + w);
        m_dirtyY1 = std::max(m_dirtyY1, y + h);
    }
}

ColorAtlas::ColorAtlas(u32 width, u32 height, u32 maxDim)
    : m_width(width), m_height(height), m_maxDim(maxDim > width ? maxDim : width),
      m_pixels(static_cast<size_t>(width) * height * 4u, 0) {}

void ColorAtlas::reset() {
    std::memset(m_pixels.data(), 0, m_pixels.size());
    m_penX = 1;
    m_penY = 1;
    m_rowH = 0;
    m_dirtyX0 = 0;
    m_dirtyY0 = 0;
    m_dirtyX1 = m_width;
    m_dirtyY1 = m_height;
    m_dirty = true;
    m_wasReset = true;
    m_pendingReset = false;
    ++m_generation;
}

bool ColorAtlas::grow() {
    u32 nw = m_width;
    u32 nh = m_height;
    if (m_width < m_maxDim && m_width <= m_height) {
        nw = std::min(m_width * 2u, m_maxDim);
    } else if (m_height < m_maxDim) {
        nh = std::min(m_height * 2u, m_maxDim);
    } else {
        return false;
    }
    std::vector<u8> next(static_cast<size_t>(nw) * nh * 4u, 0);
    size_t oldStride = static_cast<size_t>(m_width) * 4u;
    size_t newStride = static_cast<size_t>(nw) * 4u;
    for (u32 row = 0; row < m_height; ++row) {
        std::memcpy(next.data() + static_cast<size_t>(row) * newStride,
            m_pixels.data() + static_cast<size_t>(row) * oldStride,
            oldStride);
    }
    m_pixels.swap(next);
    m_width = nw;
    m_height = nh;
    m_dirtyX0 = 0;
    m_dirtyY0 = 0;
    m_dirtyX1 = m_width;
    m_dirtyY1 = m_height;
    m_dirty = true;
    m_wasReset = true;
    ++m_generation;
    return true;
}

void ColorAtlas::clearDirty() {
    m_dirty = false;
    m_dirtyX0 = m_width;
    m_dirtyY0 = m_height;
    m_dirtyX1 = 0;
    m_dirtyY1 = 0;
}

AtlasRect ColorAtlas::alloc(u32 w, u32 h) {
    if (w == 0 || h == 0) return { 0, 0, 0, 0, true };
    if (w + 2 > m_width || h + 2 > m_height) return {};
    if (m_penX + w + 2 > m_width) {
        m_penX = 1;
        m_penY += m_rowH + 2;
        m_rowH = 0;
    }
    if (m_penY + h + 2 > m_height) return {};
    AtlasRect r{ m_penX, m_penY, w, h, true };
    m_penX += w + 2;
    if (h > m_rowH) m_rowH = h;
    return r;
}

void ColorAtlas::write(u32 x, u32 y, u32 w, u32 h, const u8* rgba, u32 srcStrideBytes) {
    if (!rgba || x + w > m_width || y + h > m_height) return;
    size_t dstStride = static_cast<size_t>(m_width) * 4u;
    for (u32 row = 0; row < h; ++row) {
        u8* dst = m_pixels.data() + static_cast<size_t>(y + row) * dstStride + static_cast<size_t>(x) * 4u;
        std::memcpy(dst, rgba + static_cast<size_t>(row) * srcStrideBytes, static_cast<size_t>(w) * 4u);
    }
    if (!m_dirty) {
        m_dirtyX0 = x;
        m_dirtyY0 = y;
        m_dirtyX1 = x + w;
        m_dirtyY1 = y + h;
        m_dirty = true;
    } else {
        m_dirtyX0 = std::min(m_dirtyX0, x);
        m_dirtyY0 = std::min(m_dirtyY0, y);
        m_dirtyX1 = std::max(m_dirtyX1, x + w);
        m_dirtyY1 = std::max(m_dirtyY1, y + h);
    }
}

}

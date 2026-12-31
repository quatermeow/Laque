#pragma once

#include <types.h>
#include <vector>

namespace laque::ttf {

struct CffEdge {
    f32 x0 = 0.0f;
    f32 y0 = 0.0f;
    f32 x1 = 0.0f;
    f32 y1 = 0.0f;
};

class CffFont {
public:
    bool parse(const u8* fileData, size_t fileSize, u32 cffOff, u32 cffLen);
    bool valid() const { return m_valid; }
    u16 glyphCount() const { return m_numGlyphs; }
    bool buildGlyphEdges(u16 gid, f32 scale, std::vector<CffEdge>& out) const;

private:
    struct IndexInfo {
        u32 count = 0;
        u8 offSize = 0;
        size_t offTable = 0;
        size_t dataBase = 0;
        bool valid = false;
    };

    struct SubrData {
        IndexInfo idx{};
        i32 bias = 0;
    };

    IndexInfo parseIndex(size_t pos) const;
    bool getIndexItem(const IndexInfo& idx, u32 i, size_t& outStart, size_t& outLen) const;
    void parseTopDict(size_t start, size_t len);
    void parsePrivateDict(size_t start, size_t len, u32 privBase, SubrData& outSubrs) const;
    i32 calcBias(u32 count) const;

    const u8* m_data = nullptr;
    size_t m_size = 0;
    size_t m_base = 0;
    size_t m_end = 0;
    bool m_valid = false;
    bool m_isCid = false;
    u16 m_numGlyphs = 0;
    u32 m_charStringsOff = 0;
    u32 m_fdArrayOff = 0;
    u32 m_fdSelectOff = 0;
    u32 m_privateOff = 0;
    u32 m_privateSize = 0;
    IndexInfo m_charStrings{};
    SubrData m_globalSubrs{};
    SubrData m_localSubrs{};
    std::vector<SubrData> m_fdSubrs;

    u8 selectFd(u16 gid) const;
};

}

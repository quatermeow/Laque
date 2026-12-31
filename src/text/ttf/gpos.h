#pragma once

#include <types.h>
#include <vector>

namespace laque::ttf {

class GposKerning {
public:
    bool parse(const u8* data, size_t size, u32 gposOff, u32 gposLen);
    bool valid() const { return !m_subtables.empty(); }
    i32 kerning(u16 leftGid, u16 rightGid) const;

private:
    struct PairSubtable {
        u32 offset = 0;
        u16 format = 0;
        u16 valueFormat1 = 0;
        u16 valueFormat2 = 0;
        u16 valSize1 = 0;
        u16 valSize2 = 0;
        bool hasXAdv1 = false;
    };

    i32 coverageIndex(u32 covOff, u16 gid) const;
    u16 classValue(u32 clsOff, u16 gid) const;
    i32 readXAdvance(size_t recOff, u16 valueFormat) const;
    void addSubtable(u32 subOff);

    const u8* m_data = nullptr;
    size_t m_size = 0;
    std::vector<PairSubtable> m_subtables;
};

}

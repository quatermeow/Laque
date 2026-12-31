#include "text/ttf/gpos.h"

namespace laque::ttf {

namespace {

inline u16 gpU16(const u8* p, size_t off, size_t sz) {
    if (off + 2 > sz) return 0;
    return static_cast<u16>((static_cast<u16>(p[off]) << 8) | p[off + 1]);
}

inline std::int16_t gpI16(const u8* p, size_t off, size_t sz) {
    return static_cast<std::int16_t>(gpU16(p, off, sz));
}

inline u32 gpU32(const u8* p, size_t off, size_t sz) {
    if (off + 4 > sz) return 0;
    return (static_cast<u32>(p[off]) << 24) |
           (static_cast<u32>(p[off + 1]) << 16) |
           (static_cast<u32>(p[off + 2]) << 8) |
           static_cast<u32>(p[off + 3]);
}

u16 valueRecordSize(u16 fmt) {
    u16 bits = 0;
    for (u16 i = 0; i < 8; ++i) {
        if (fmt & (1u << i)) bits += 2u;
    }
    return bits;
}

}

i32 GposKerning::readXAdvance(size_t recOff, u16 valueFormat) const {
    if (!(valueFormat & 0x0004u)) return 0;
    u16 off = 0;
    if (valueFormat & 0x0001u) off += 2;
    if (valueFormat & 0x0002u) off += 2;
    return gpI16(m_data, recOff + off, m_size);
}

i32 GposKerning::coverageIndex(u32 covOff, u16 gid) const {
    if (covOff + 4 > m_size) return -1;
    u16 fmt = gpU16(m_data, covOff, m_size);
    u16 count = gpU16(m_data, covOff + 2, m_size);
    if (fmt == 1) {
        u32 lo = 0, hi = count;
        while (lo < hi) {
            u32 mid = lo + (hi - lo) / 2u;
            u16 g = gpU16(m_data, covOff + 4u + mid * 2u, m_size);
            if (gid < g) hi = mid;
            else if (gid > g) lo = mid + 1u;
            else return static_cast<i32>(mid);
        }
        return -1;
    }
    if (fmt == 2) {
        u32 lo = 0, hi = count;
        while (lo < hi) {
            u32 mid = lo + (hi - lo) / 2u;
            size_t ro = covOff + 4u + mid * 6u;
            u16 start = gpU16(m_data, ro, m_size);
            u16 end = gpU16(m_data, ro + 2u, m_size);
            if (gid < start) hi = mid;
            else if (gid > end) lo = mid + 1u;
            else return static_cast<i32>(gpU16(m_data, ro + 4u, m_size) + (gid - start));
        }
    }
    return -1;
}

u16 GposKerning::classValue(u32 clsOff, u16 gid) const {
    if (clsOff + 4 > m_size) return 0;
    u16 fmt = gpU16(m_data, clsOff, m_size);
    if (fmt == 1 && clsOff + 6 <= m_size) {
        u16 start = gpU16(m_data, clsOff + 2u, m_size);
        u16 count = gpU16(m_data, clsOff + 4u, m_size);
        if (gid >= start && gid < start + count) {
            return gpU16(m_data, clsOff + 6u + static_cast<size_t>(gid - start) * 2u, m_size);
        }
        return 0;
    }
    if (fmt == 2) {
        u16 count = gpU16(m_data, clsOff + 2u, m_size);
        u32 lo = 0, hi = count;
        while (lo < hi) {
            u32 mid = lo + (hi - lo) / 2u;
            size_t ro = clsOff + 4u + mid * 6u;
            u16 start = gpU16(m_data, ro, m_size);
            u16 end = gpU16(m_data, ro + 2u, m_size);
            if (gid < start) hi = mid;
            else if (gid > end) lo = mid + 1u;
            else return gpU16(m_data, ro + 4u, m_size);
        }
    }
    return 0;
}

void GposKerning::addSubtable(u32 subOff) {
    if (subOff + 10 > m_size) return;
    u16 fmt = gpU16(m_data, subOff, m_size);
    if (fmt != 1 && fmt != 2) return;
    u16 vf1 = gpU16(m_data, subOff + 4u, m_size);
    u16 vf2 = gpU16(m_data, subOff + 6u, m_size);
    PairSubtable st{};
    st.offset = subOff;
    st.format = fmt;
    st.valueFormat1 = vf1;
    st.valueFormat2 = vf2;
    st.valSize1 = valueRecordSize(vf1);
    st.valSize2 = valueRecordSize(vf2);
    st.hasXAdv1 = (vf1 & 0x0004u) != 0;
    if (st.hasXAdv1) m_subtables.push_back(st);
}

bool GposKerning::parse(const u8* data, size_t size, u32 gposOff, u32 gposLen) {
    m_subtables.clear();
    m_data = data;
    m_size = size;
    if (!data || gposOff >= size || gposLen < 10 || gposLen > size - gposOff) return false;
    u16 featListOff = gpU16(data, gposOff + 6u, size);
    u16 lookupListOff = gpU16(data, gposOff + 8u, size);
    if (!featListOff || !lookupListOff) return false;

    u32 featList = gposOff + featListOff;
    u32 lookupList = gposOff + lookupListOff;
    if (featList + 2 > size || lookupList + 2 > size) return false;

    u16 featCount = gpU16(data, featList, size);
    u16 lookupCount = gpU16(data, lookupList, size);
    std::vector<bool> wantLookup(lookupCount, false);
    for (u16 i = 0; i < featCount; ++i) {
        size_t fro = featList + 2u + static_cast<size_t>(i) * 6u;
        if (fro + 6 > size) break;
        u32 tag = gpU32(data, fro, size);
        if (tag != 0x6B65726Eu) continue;
        u16 foff = gpU16(data, fro + 4u, size);
        size_t ft = featList + foff;
        if (ft + 4 > size) continue;
        u16 lc = gpU16(data, ft + 2u, size);
        for (u16 j = 0; j < lc; ++j) {
            u16 li = gpU16(data, ft + 4u + static_cast<size_t>(j) * 2u, size);
            if (li < lookupCount) wantLookup[li] = true;
        }
    }

    for (u16 li = 0; li < lookupCount; ++li) {
        if (!wantLookup[li]) continue;
        u16 loff = gpU16(data, lookupList + 2u + static_cast<size_t>(li) * 2u, size);
        u32 ltab = lookupList + loff;
        if (ltab + 6 > size) continue;
        u16 ltype = gpU16(data, ltab, size);
        u16 subCount = gpU16(data, ltab + 4u, size);
        for (u16 si = 0; si < subCount; ++si) {
            u16 soff = gpU16(data, ltab + 6u + static_cast<size_t>(si) * 2u, size);
            u32 sub = ltab + soff;
            if (ltype == 2) {
                addSubtable(sub);
            } else if (ltype == 9 && sub + 8 <= size) {
                u16 extFmt = gpU16(data, sub, size);
                u16 extType = gpU16(data, sub + 2u, size);
                u32 extOff = gpU32(data, sub + 4u, size);
                if (extFmt == 1 && extType == 2 && extOff != 0) addSubtable(sub + extOff);
            }
        }
    }
    return !m_subtables.empty();
}

i32 GposKerning::kerning(u16 leftGid, u16 rightGid) const {
    for (const PairSubtable& st : m_subtables) {
        u16 covRel = gpU16(m_data, st.offset + 2u, m_size);
        i32 ci = coverageIndex(st.offset + covRel, leftGid);
        if (ci < 0) continue;
        if (st.format == 1) {
            u16 pairSetCount = gpU16(m_data, st.offset + 8u, m_size);
            if (static_cast<u16>(ci) >= pairSetCount) continue;
            u16 psRel = gpU16(m_data, st.offset + 10u + static_cast<size_t>(ci) * 2u, m_size);
            size_t ps = st.offset + psRel;
            if (ps + 2 > m_size) continue;
            u16 pvCount = gpU16(m_data, ps, m_size);
            size_t recSize = 2u + st.valSize1 + st.valSize2;
            u32 lo = 0, hi = pvCount;
            while (lo < hi) {
                u32 mid = lo + (hi - lo) / 2u;
                size_t po = ps + 2u + static_cast<size_t>(mid) * recSize;
                u16 second = gpU16(m_data, po, m_size);
                if (rightGid < second) hi = mid;
                else if (rightGid > second) lo = mid + 1u;
                else return readXAdvance(po + 2u, st.valueFormat1);
            }
        } else if (st.format == 2 && st.offset + 16 <= m_size) {
            u16 cls1Rel = gpU16(m_data, st.offset + 8u, m_size);
            u16 cls2Rel = gpU16(m_data, st.offset + 10u, m_size);
            u16 cls1Count = gpU16(m_data, st.offset + 12u, m_size);
            u16 cls2Count = gpU16(m_data, st.offset + 14u, m_size);
            u16 c1 = classValue(st.offset + cls1Rel, leftGid);
            u16 c2 = classValue(st.offset + cls2Rel, rightGid);
            if (c1 >= cls1Count || c2 >= cls2Count) continue;
            size_t recSize = st.valSize1 + st.valSize2;
            size_t recOff = st.offset + 16u + (static_cast<size_t>(c1) * cls2Count + c2) * recSize;
            if (recOff + st.valSize1 > m_size) continue;
            return readXAdvance(recOff, st.valueFormat1);
        }
    }
    return 0;
}

}

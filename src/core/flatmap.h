#pragma once

#include <types.h>
#include <cstdlib>
#include <cstring>
#include <new>

namespace laque {

template <typename V>
class FlatMap {
public:
    struct Entry {
        Id key = 0;
        u8 used = 0;
        V value{};
    };

    FlatMap() = default;
    ~FlatMap() { clearFree(); }

    FlatMap(const FlatMap&) = delete;
    FlatMap& operator=(const FlatMap&) = delete;

    u32 size() const { return m_count; }
    u32 capacity() const { return m_cap; }
    Entry* entries() { return m_entries; }
    const Entry* entries() const { return m_entries; }

    V* find(Id key) {
        if (m_cap == 0 || key == 0) return nullptr;
        u32 mask = m_cap - 1;
        u32 i = static_cast<u32>(key ^ (key >> 32)) & mask;
        for (;;) {
            if (!m_entries[i].used) return nullptr;
            if (m_entries[i].key == key) return &m_entries[i].value;
            i = (i + 1) & mask;
        }
    }

    const V* find(Id key) const {
        if (m_cap == 0 || key == 0) return nullptr;
        u32 mask = m_cap - 1;
        u32 i = static_cast<u32>(key ^ (key >> 32)) & mask;
        for (;;) {
            if (!m_entries[i].used) return nullptr;
            if (m_entries[i].key == key) return &m_entries[i].value;
            i = (i + 1) & mask;
        }
    }

    V& getOrInsert(Id key, bool* inserted = nullptr) {
        if (key == 0) key = 1;
        if (m_count * 10 >= m_cap * 7) {
            grow(m_cap == 0 ? 64u : m_cap * 2u);
        }
        u32 mask = m_cap - 1;
        u32 i = static_cast<u32>(key ^ (key >> 32)) & mask;
        for (;;) {
            if (!m_entries[i].used) {
                m_entries[i].key = key;
                m_entries[i].used = 1;
                new (&m_entries[i].value) V{};
                ++m_count;
                if (inserted) *inserted = true;
                return m_entries[i].value;
            }
            if (m_entries[i].key == key) {
                if (inserted) *inserted = false;
                return m_entries[i].value;
            }
            i = (i + 1) & mask;
        }
    }

    template <typename Pred>
    void eraseIf(Pred&& pred) {
        if (m_cap == 0 || m_count == 0) return;
        u32 mask = m_cap - 1;
        u32 idx = 0;
        while (idx < m_cap) {
            if (!m_entries[idx].used || !pred(m_entries[idx].key, m_entries[idx].value)) {
                ++idx;
                continue;
            }
            m_entries[idx].value.~V();
            m_entries[idx].used = 0;
            m_entries[idx].key = 0;
            --m_count;
            u32 hole = idx;
            u32 scan = (idx + 1) & mask;
            while (m_entries[scan].used) {
                u32 home = static_cast<u32>(m_entries[scan].key ^ (m_entries[scan].key >> 32)) & mask;
                bool moveIt = (hole < scan)
                    ? (home <= hole || home > scan)
                    : (home <= hole && home > scan);
                if (moveIt) {
                    m_entries[hole].key = m_entries[scan].key;
                    m_entries[hole].used = 1;
                    new (&m_entries[hole].value) V(static_cast<V&&>(m_entries[scan].value));
                    m_entries[scan].value.~V();
                    m_entries[scan].used = 0;
                    m_entries[scan].key = 0;
                    hole = scan;
                }
                scan = (scan + 1) & mask;
            }
        }
    }

    void clear() {
        if (!m_entries) return;
        for (u32 i = 0; i < m_cap; ++i) {
            if (m_entries[i].used) {
                m_entries[i].value.~V();
                m_entries[i].used = 0;
                m_entries[i].key = 0;
            }
        }
        m_count = 0;
    }

private:
    void clearFree() {
        if (!m_entries) return;
        for (u32 i = 0; i < m_cap; ++i) {
            if (m_entries[i].used) m_entries[i].value.~V();
        }
        std::free(m_entries);
        m_entries = nullptr;
        m_cap = 0;
        m_count = 0;
    }

    void grow(u32 newCap) {
        Entry* old = m_entries;
        u32 oldCap = m_cap;
        m_entries = static_cast<Entry*>(std::calloc(newCap, sizeof(Entry)));
        if (!m_entries) std::abort();
        m_cap = newCap;
        m_count = 0;
        u32 mask = m_cap - 1;
        for (u32 i = 0; i < oldCap; ++i) {
            if (!old[i].used) continue;
            u32 j = static_cast<u32>(old[i].key ^ (old[i].key >> 32)) & mask;
            while (m_entries[j].used) j = (j + 1) & mask;
            m_entries[j].key = old[i].key;
            m_entries[j].used = 1;
            new (&m_entries[j].value) V(static_cast<V&&>(old[i].value));
            old[i].value.~V();
            ++m_count;
        }
        std::free(old);
    }

    Entry* m_entries = nullptr;
    u32 m_cap = 0;
    u32 m_count = 0;
};

}

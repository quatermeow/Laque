#pragma once

#include <types.h>
#include <cstring>
#include <new>
#include <type_traits>

namespace laque {

struct ArenaPage {
    ArenaPage* next = nullptr;
    size_t cap = 0;
    size_t used = 0;
    u8* data = nullptr;
};

class Arena {
public:
    explicit Arena(size_t pageSize = 262144);
    ~Arena();

    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;

    void* alloc(size_t bytes, size_t align = 8);
    void reset();
    void release();
    size_t bytesUsed() const;
    size_t capacityBytes() const;
    size_t peakBytes() const { return m_peakBytes; }
    u32 pageCount() const { return m_pageCount; }

    template <typename T, typename... Args>
    T* make(Args&&... args) {
        void* p = alloc(sizeof(T), alignof(T));
        return new (p) T(static_cast<Args&&>(args)...);
    }

    template <typename T>
    T* allocArray(u32 count) {
        static_assert(std::is_trivially_destructible_v<T>);
        if (count == 0) return nullptr;
        void* p = alloc(sizeof(T) * static_cast<size_t>(count), alignof(T));
        if constexpr (std::is_scalar_v<T> || std::is_trivially_copyable_v<T>) {
            std::memset(p, 0, sizeof(T) * static_cast<size_t>(count));
        } else {
            for (u32 i = 0; i < count; ++i) {
                new (static_cast<T*>(p) + i) T{};
            }
        }
        return static_cast<T*>(p);
    }

    Str copyStr(Str s);

private:
    ArenaPage* newPage(size_t minBytes);

    ArenaPage* m_head = nullptr;
    ArenaPage* m_cur = nullptr;
    size_t m_pageSize = 262144;
    size_t m_peakBytes = 0;
    u32 m_pageCount = 0;
};

}

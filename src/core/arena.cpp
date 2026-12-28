#include "core/arena.h"
#include <cstdlib>

namespace laque {

Arena::Arena(size_t pageSize) : m_pageSize(pageSize) {
    m_head = newPage(pageSize);
    m_cur = m_head;
}

Arena::~Arena() {
    release();
}

ArenaPage* Arena::newPage(size_t minBytes) {
    size_t cap = minBytes > m_pageSize ? minBytes : m_pageSize;
    size_t total = sizeof(ArenaPage) + cap;
    u8* mem = static_cast<u8*>(std::malloc(total));
    if (!mem) std::abort();
    ArenaPage* page = reinterpret_cast<ArenaPage*>(mem);
    page->next = nullptr;
    page->cap = cap;
    page->used = 0;
    page->data = mem + sizeof(ArenaPage);
    ++m_pageCount;
    return page;
}

void* Arena::alloc(size_t bytes, size_t align) {
    if (align < 8) align = 8;
    size_t mask = align - 1;
    size_t start = (m_cur->used + mask) & ~mask;
    if (start + bytes > m_cur->cap) {
        if (m_cur->next && m_cur->next->cap >= bytes) {
            m_cur = m_cur->next;
            m_cur->used = 0;
        } else {
            ArenaPage* next = newPage(bytes + align);
            next->next = m_cur->next;
            m_cur->next = next;
            m_cur = next;
        }
        start = 0;
    }
    void* ptr = m_cur->data + start;
    m_cur->used = start + bytes;
    return ptr;
}

void Arena::reset() {
    size_t used = bytesUsed();
    if (used > m_peakBytes) m_peakBytes = used;
    ArenaPage* p = m_head;
    while (p) {
        p->used = 0;
        p = p->next;
    }
    m_cur = m_head;
}

void Arena::release() {
    ArenaPage* p = m_head;
    while (p) {
        ArenaPage* next = p->next;
        std::free(p);
        p = next;
    }
    m_head = nullptr;
    m_cur = nullptr;
    m_pageCount = 0;
}

size_t Arena::bytesUsed() const {
    size_t total = 0;
    ArenaPage* p = m_head;
    while (p) {
        total += p->used;
        p = p->next;
    }
    return total;
}

size_t Arena::capacityBytes() const {
    size_t total = 0;
    ArenaPage* p = m_head;
    while (p) {
        total += p->cap;
        p = p->next;
    }
    return total;
}

Str Arena::copyStr(Str s) {
    if (s.empty()) return {};
    char* dst = static_cast<char*>(alloc(s.size(), 1));
    std::memcpy(dst, s.data(), s.size());
    return Str(dst, s.size());
}

}

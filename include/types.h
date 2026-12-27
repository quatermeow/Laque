#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string_view>
#include <type_traits>
#include <vector>

namespace laque {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using i32 = std::int32_t;
using i64 = std::int64_t;
using f32 = float;
using f64 = double;
using Id = u64;
using Str = std::string_view;

constexpr u32 kInvalidIndex = 0xFFFFFFFFu;
constexpr Id kNoId = 0ull;

template <typename T>
struct Span {
    using Value = std::remove_const_t<T>;
    const T* ptr = nullptr;
    u32 count = 0;

    constexpr Span() = default;
    constexpr Span(const T* p, u32 c) : ptr(p), count(c) {}
    template <size_t N>
    constexpr Span(const Value (&arr)[N]) : ptr(arr), count(static_cast<u32>(N)) {}
    template <size_t N>
    constexpr Span(const std::array<Value, N>& arr) : ptr(arr.data()), count(static_cast<u32>(N)) {}
    Span(const std::vector<Value>& vec) : ptr(vec.data()), count(static_cast<u32>(vec.size())) {}
    constexpr Span(std::initializer_list<Value> list) : ptr(list.begin()), count(static_cast<u32>(list.size())) {}
    constexpr const T* begin() const { return ptr; }
    constexpr const T* end() const { return ptr + count; }
    constexpr const T& operator[](u32 i) const { return ptr[i]; }
    constexpr bool empty() const { return count == 0; }
};

constexpr u64 hashBytes(const char* data, size_t len, u64 seed = 14695981039346656037ull) {
    u64 h = seed;
    for (size_t i = 0; i < len; ++i) {
        h ^= static_cast<u8>(data[i]);
        h *= 1099511628211ull;
    }
    return h;
}

constexpr Id hashId(Str text, Id seed = 14695981039346656037ull) {
    Id h = hashBytes(text.data(), text.size(), seed);
    return h == 0 ? 1ull : h;
}

constexpr Id hashCombine(Id a, Id b) {
    Id h = a ^ (b + 0x9e3779b97f4a7c15ull + (a << 6) + (a >> 2));
    return h == 0 ? 1ull : h;
}

constexpr Id hashInt(Id scope, u64 value) {
    return hashCombine(scope, value * 0xff51afd7ed558ccdull + 1ull);
}

inline Str strFromCStr(const char* s) {
    return s ? Str(s, std::strlen(s)) : Str{};
}

}

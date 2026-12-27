#pragma once

#include "types.h"

namespace laque {

enum class LayoutMode : u8 {
    Flex,
    Grid,
};

enum class GridAutoFlow : u8 {
    Row,
    Col,
};

enum class TrackKind : u8 {
    Auto,
    Px,
    Pct,
    Fr,
    MinMax,
};

struct GridTrack {
    TrackKind kind = TrackKind::Fr;
    f32 value = 1.0f;
    f32 minV = 0.0f;
    f32 maxV = 0.0f;

    static constexpr GridTrack autoTrack() { return { TrackKind::Auto, 0.0f, 0.0f, 0.0f }; }
    static constexpr GridTrack px(f32 v) { return { TrackKind::Px, v, 0.0f, 0.0f }; }
    static constexpr GridTrack pct(f32 f) { return { TrackKind::Pct, f, 0.0f, 0.0f }; }
    static constexpr GridTrack fr(f32 weight = 1.0f) { return { TrackKind::Fr, weight, 0.0f, 0.0f }; }
    static constexpr GridTrack minmax(f32 minPx, f32 maxFr = 1.0f) { return { TrackKind::MinMax, maxFr, minPx, 0.0f }; }
    static constexpr GridTrack minmaxPx(f32 minPx, f32 maxPx) { return { TrackKind::MinMax, 0.0f, minPx, maxPx }; }
};

}

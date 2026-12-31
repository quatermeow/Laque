#pragma once

#include "layout/node.h"

namespace laque {

inline f32 clampDim(f32 v, f32 lo, f32 hi) {
    if (v < lo) v = lo;
    if (hi > 0.0f && v > hi) v = hi;
    return v;
}

inline bool isRowDir(Dir d) {
    return d == Dir::Row || d == Dir::RowReverse;
}

inline bool isReverseDir(Dir d) {
    return d == Dir::RowReverse || d == Dir::ColReverse;
}

inline Align resolveAlign(Align parent, AlignSelf self) {
    switch (self) {
    case AlignSelf::Start: return Align::Start;
    case AlignSelf::Center: return Align::Center;
    case AlignSelf::End: return Align::End;
    case AlignSelf::Stretch: return Align::Stretch;
    case AlignSelf::Baseline: return Align::Baseline;
    case AlignSelf::Auto: break;
    }
    return parent;
}

inline f32 effColGap(const Style& s) {
    return s.cGap >= 0.0f ? s.cGap : s.gap;
}

inline f32 effRowGap(const Style& s) {
    return s.rGap >= 0.0f ? s.rGap : s.gap;
}

inline f32 effMainGap(const Style& s) {
    return isRowDir(s.dir) ? effColGap(s) : effRowGap(s);
}

inline f32 effCrossGap(const Style& s) {
    return isRowDir(s.dir) ? effRowGap(s) : effColGap(s);
}

inline f32 flexGrowOf(const LayoutNode& ch, bool row) {
    if (ch.style.growVal > 0.0f) return ch.style.growVal;
    Size sz = row ? ch.style.w : ch.style.h;
    if (sz.kind == SizeKind::Grow) return sz.value > 0.0f ? sz.value : 1.0f;
    return 0.0f;
}

inline f32 resolveMainBasis(const LayoutNode& ch, bool row, f32 innerMain) {
    f32 lo = row ? ch.style.minW : ch.style.minH;
    f32 hi = row ? ch.style.maxW : ch.style.maxH;
    f32 v = row ? ch.fitW : ch.fitH;
    if (ch.style.hasBasis) {
        switch (ch.style.basis.kind) {
        case SizeKind::Px: v = ch.style.basis.value; break;
        case SizeKind::Pct: v = innerMain * ch.style.basis.value; break;
        case SizeKind::Grow: v = 0.0f; break;
        case SizeKind::Fit: break;
        }
    } else {
        Size sz = row ? ch.style.w : ch.style.h;
        switch (sz.kind) {
        case SizeKind::Px: v = sz.value; break;
        case SizeKind::Pct: v = innerMain * sz.value; break;
        case SizeKind::Grow: v = 0.0f; break;
        case SizeKind::Fit: break;
        }
    }
    return clampDim(v, lo, hi);
}

inline f32 resolveCrossMargin(const Margin& m, bool row, f32 freeCross, f32& startOff, f32& endOff) {
    bool aS = row ? m.autoT : m.autoL;
    bool aE = row ? m.autoB : m.autoR;
    startOff = aS ? 0.0f : (row ? m.t : m.l);
    endOff = aE ? 0.0f : (row ? m.b : m.r);
    if (freeCross > 0.0f) {
        if (aS && aE) {
            f32 half = freeCross * 0.5f;
            startOff += half;
            endOff += half;
            return 0.0f;
        }
        if (aS) {
            startOff += freeCross;
            return 0.0f;
        }
        if (aE) {
            endOff += freeCross;
            return 0.0f;
        }
    }
    return freeCross;
}

inline f32 nodeBaseline(const LayoutNode& n) {
    if (n.baseline > 0.0f) return n.baseline;
    return n.rectH > 0.0f ? n.rectH : n.fitH;
}

struct FlexRange {
    u32 start = 0;
    u32 count = 0;
    f32 crossSize = 0.0f;
    f32 maxAscent = 0.0f;
};

void collectFlow(const NodeTree& tree, u32 parentIdx, u32* out, u32& count);
u32* collectFlowArena(const NodeTree& tree, u32 parentIdx, u32* stackBuf, u32 stackCap, Arena& arena, u32& outCount);
u32 countFlowChildren(const NodeTree& tree, u32 parentIdx);
void computeJustify(Justify j, f32 freeSpace, u32 count, f32 baseGap, f32& startOff, f32& stepGap);
void computeAlignContent(AlignContent ac, f32 freeSpace, u32 lineCount, f32 baseGap, f32& startOff, f32& stepGap, f32& extraLine);
f32 distributeFlexLine(NodeTree& tree, Arena& arena, const u32* items, u32 count, f32* sizes, bool row, f32 availMain, f32 gap, bool allowShrink);
void placeMainAxis(NodeTree& tree, const u32* items, const f32* sizes, u32 count, bool row, bool reverse, Justify j, f32 innerStart, f32 innerMain, f32 remaining, f32 baseGap, f32* outPos);
void resolveAbsoluteAxis(const LayoutNode& ch, bool row, f32 parentStart, f32 parentSize, f32& outPos, f32& outSize);
void shiftSubtreeX(NodeTree& tree, u32 idx, f32 dx);
void shiftSubtreeY(NodeTree& tree, u32 idx, f32 dy);

}

#include "layout/common.h"

namespace laque {

u32 countFlowChildren(const NodeTree& tree, u32 parentIdx) {
    const LayoutNode& p = tree.get(parentIdx);
    u32 n = 0;
    for (u32 c = p.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
        const LayoutNode& ch = tree.get(c);
        if (ch.style.pos != Position::Absolute && ch.style.display != Display::None) ++n;
    }
    return n;
}

void collectFlow(const NodeTree& tree, u32 parentIdx, u32* out, u32& count) {
    const LayoutNode& p = tree.get(parentIdx);
    count = 0;
    bool hasOrder = false;
    for (u32 c = p.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
        const LayoutNode& ch = tree.get(c);
        if (ch.style.pos == Position::Absolute || ch.style.display == Display::None) continue;
        if (ch.style.orderVal != 0) hasOrder = true;
        out[count++] = c;
    }
    if (!hasOrder || count <= 1) return;
    for (u32 i = 1; i < count; ++i) {
        u32 key = out[i];
        i32 keyOrd = tree.get(key).style.orderVal;
        u32 j = i;
        while (j > 0 && tree.get(out[j - 1]).style.orderVal > keyOrd) {
            out[j] = out[j - 1];
            --j;
        }
        out[j] = key;
    }
}

u32* collectFlowArena(const NodeTree& tree, u32 parentIdx, u32* stackBuf, u32 stackCap, Arena& arena, u32& outCount) {
    const LayoutNode& p = tree.get(parentIdx);
    u32 n = 0;
    bool hasOrder = false;
    u32* out = stackBuf;
    u32 cap = stackCap;
    if (p.childCount > stackCap) {
        out = arena.allocArray<u32>(p.childCount);
        cap = p.childCount;
    }
    for (u32 c = p.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
        const LayoutNode& ch = tree.get(c);
        if (ch.style.pos == Position::Absolute || ch.style.display == Display::None) continue;
        if (ch.style.orderVal != 0) hasOrder = true;
        if (n < cap) out[n++] = c;
    }
    outCount = n;
    if (hasOrder && n > 1) {
        for (u32 i = 1; i < n; ++i) {
            u32 key = out[i];
            i32 keyOrd = tree.get(key).style.orderVal;
            u32 j = i;
            while (j > 0 && tree.get(out[j - 1]).style.orderVal > keyOrd) {
                out[j] = out[j - 1];
                --j;
            }
            out[j] = key;
        }
    }
    return out;
}

void computeJustify(Justify j, f32 freeSpace, u32 count, f32 baseGap, f32& startOff, f32& stepGap) {
    startOff = 0.0f;
    stepGap = baseGap;
    if (freeSpace <= 0.0f || count == 0) return;
    switch (j) {
    case Justify::Start:
        break;
    case Justify::Center:
        startOff = freeSpace * 0.5f;
        break;
    case Justify::End:
        startOff = freeSpace;
        break;
    case Justify::Between:
        if (count > 1) stepGap = baseGap + freeSpace / static_cast<f32>(count - 1);
        break;
    case Justify::Around: {
        f32 unit = freeSpace / static_cast<f32>(count);
        startOff = unit * 0.5f;
        stepGap = baseGap + unit;
        break;
    }
    case Justify::Evenly: {
        f32 unit = freeSpace / static_cast<f32>(count + 1);
        startOff = unit;
        stepGap = baseGap + unit;
        break;
    }
    }
}

void computeAlignContent(AlignContent ac, f32 freeSpace, u32 lineCount, f32 baseGap, f32& startOff, f32& stepGap, f32& extraLine) {
    startOff = 0.0f;
    stepGap = baseGap;
    extraLine = 0.0f;
    if (freeSpace <= 0.0f || lineCount == 0) return;
    switch (ac) {
    case AlignContent::Start:
        break;
    case AlignContent::Center:
        startOff = freeSpace * 0.5f;
        break;
    case AlignContent::End:
        startOff = freeSpace;
        break;
    case AlignContent::Between:
        if (lineCount > 1) stepGap = baseGap + freeSpace / static_cast<f32>(lineCount - 1);
        break;
    case AlignContent::Around: {
        f32 unit = freeSpace / static_cast<f32>(lineCount);
        startOff = unit * 0.5f;
        stepGap = baseGap + unit;
        break;
    }
    case AlignContent::Evenly: {
        f32 unit = freeSpace / static_cast<f32>(lineCount + 1);
        startOff = unit;
        stepGap = baseGap + unit;
        break;
    }
    case AlignContent::Stretch:
        extraLine = freeSpace / static_cast<f32>(lineCount);
        break;
    }
}

f32 distributeFlexLine(NodeTree& tree, Arena& arena, const u32* items, u32 count, f32* sizes, bool row, f32 availMain, f32 gap, bool allowShrink) {
    if (count == 0) return availMain;
    f32 totalGaps = count > 1 ? gap * static_cast<f32>(count - 1) : 0.0f;
    f32 baseSum = 0.0f;
    f32 marginSum = 0.0f;
    f32 growSumFast = 0.0f;
    f32 shrinkSumFast = 0.0f;
    for (u32 i = 0; i < count; ++i) {
        const LayoutNode& ch = tree.get(items[i]);
        baseSum += sizes[i];
        marginSum += row ? ch.style.margin.horiz() : ch.style.margin.vert();
        growSumFast += flexGrowOf(ch, row);
        shrinkSumFast += ch.style.shrink;
    }
    f32 initialFree = availMain - baseSum - marginSum - totalGaps;
    if (initialFree > -0.001f && initialFree < 0.001f) return 0.0f;
    if (initialFree > 0.0f && growSumFast <= 0.0f) return initialFree;
    if (initialFree < 0.0f && (!allowShrink || shrinkSumFast <= 0.0f)) return initialFree;

    constexpr u32 kStack = 64;
    bool frozenStack[kStack] = {};
    f32 targetStack[kStack] = {};
    f32 basisStack[kStack] = {};
    bool* frozen = count <= kStack ? frozenStack : arena.allocArray<bool>(count);
    f32* targets = count <= kStack ? targetStack : arena.allocArray<f32>(count);
    f32* origBasis = count <= kStack ? basisStack : arena.allocArray<f32>(count);

    for (u32 i = 0; i < count; ++i) {
        frozen[i] = false;
        origBasis[i] = sizes[i];
        targets[i] = sizes[i];
    }

    if (initialFree > 0.0f) {
        f32 activeGrowSum = 0.0f;
        for (u32 i = 0; i < count; ++i) {
            f32 g = flexGrowOf(tree.get(items[i]), row);
            if (g <= 0.0f) frozen[i] = true;
            else activeGrowSum += g;
        }
        if (activeGrowSum <= 0.0f) return initialFree;

        f32 remTarget = initialFree;
        if (activeGrowSum < 1.0f) remTarget = initialFree * activeGrowSum;

        for (u32 iter = 0; iter < count; ++iter) {
            f32 usedFrozen = 0.0f;
            f32 growSum = 0.0f;
            u32 unfrozen = 0;
            for (u32 i = 0; i < count; ++i) {
                if (frozen[i]) {
                    usedFrozen += sizes[i] - origBasis[i];
                    continue;
                }
                growSum += flexGrowOf(tree.get(items[i]), row);
                ++unfrozen;
            }
            if (unfrozen == 0 || growSum <= 0.0f) break;
            f32 freeNow = remTarget - usedFrozen;
            if (freeNow <= 0.0f) {
                for (u32 i = 0; i < count; ++i) {
                    if (!frozen[i]) sizes[i] = origBasis[i];
                }
                break;
            }
            bool anyClamped = false;
            for (u32 i = 0; i < count; ++i) {
                if (frozen[i]) continue;
                const LayoutNode& ch = tree.get(items[i]);
                f32 g = flexGrowOf(ch, row);
                f32 lo = row ? ch.style.minW : ch.style.minH;
                f32 hi = row ? ch.style.maxW : ch.style.maxH;
                f32 next = origBasis[i] + freeNow * (g / growSum);
                f32 clamped = clampDim(next, lo, hi);
                targets[i] = clamped;
                if (clamped != next) {
                    sizes[i] = clamped;
                    frozen[i] = true;
                    anyClamped = true;
                }
            }
            if (!anyClamped) {
                for (u32 i = 0; i < count; ++i) {
                    if (!frozen[i]) sizes[i] = targets[i];
                }
                break;
            }
        }
    } else if (allowShrink) {
        f32 activeShrinkSum = 0.0f;
        for (u32 i = 0; i < count; ++i) {
            const LayoutNode& ch = tree.get(items[i]);
            f32 s = ch.style.shrink;
            if (s <= 0.0f) frozen[i] = true;
            else activeShrinkSum += s;
        }
        if (activeShrinkSum <= 0.0f) return initialFree;

        for (u32 iter = 0; iter < count; ++iter) {
            f32 usedSum = 0.0f;
            f32 scaledSum = 0.0f;
            u32 unfrozen = 0;
            for (u32 i = 0; i < count; ++i) {
                usedSum += sizes[i];
                if (frozen[i]) continue;
                const LayoutNode& ch = tree.get(items[i]);
                f32 wt = ch.style.shrink * (origBasis[i] > 1.0f ? origBasis[i] : 1.0f);
                scaledSum += wt;
                ++unfrozen;
            }
            if (unfrozen == 0 || scaledSum <= 0.0f) break;
            f32 deficit = (usedSum + marginSum + totalGaps) - availMain;
            if (deficit <= 0.001f) break;

            bool anyClamped = false;
            for (u32 i = 0; i < count; ++i) {
                if (frozen[i]) continue;
                const LayoutNode& ch = tree.get(items[i]);
                f32 wt = ch.style.shrink * (origBasis[i] > 1.0f ? origBasis[i] : 1.0f);
                f32 lo = row ? ch.style.minW : ch.style.minH;
                f32 hi = row ? ch.style.maxW : ch.style.maxH;
                f32 next = sizes[i] - deficit * (wt / scaledSum);
                f32 clamped = clampDim(next, lo, hi);
                targets[i] = clamped;
                if (clamped != next) {
                    sizes[i] = clamped;
                    frozen[i] = true;
                    anyClamped = true;
                }
            }
            if (!anyClamped) {
                for (u32 i = 0; i < count; ++i) {
                    if (!frozen[i]) sizes[i] = targets[i];
                }
                break;
            }
        }
    }

    f32 finalSum = 0.0f;
    for (u32 i = 0; i < count; ++i) finalSum += sizes[i];
    return availMain - finalSum - marginSum - totalGaps;
}

void placeMainAxis(NodeTree& tree, const u32* items, const f32* sizes, u32 count, bool row, bool reverse, Justify j, f32 innerStart, f32 innerMain, f32 remaining, f32 baseGap, f32* outPos) {
    if (count == 0) return;
    u32 autoCount = 0;
    for (u32 i = 0; i < count; ++i) {
        const Margin& mg = tree.get(items[i]).style.margin;
        if (row) {
            if (mg.autoL) ++autoCount;
            if (mg.autoR) ++autoCount;
        } else {
            if (mg.autoT) ++autoCount;
            if (mg.autoB) ++autoCount;
        }
    }

    f32 autoShare = 0.0f;
    f32 remForJustify = remaining;
    if (remaining > 0.0f && autoCount > 0) {
        autoShare = remaining / static_cast<f32>(autoCount);
        remForJustify = 0.0f;
    }

    f32 startOff = 0.0f;
    f32 stepGap = baseGap;
    computeJustify(j, remForJustify, count, baseGap, startOff, stepGap);

    if (!reverse) {
        f32 cur = innerStart + startOff;
        for (u32 i = 0; i < count; ++i) {
            const Margin& mg = tree.get(items[i]).style.margin;
            f32 mS = row ? (mg.autoL ? autoShare : mg.l) : (mg.autoT ? autoShare : mg.t);
            f32 mE = row ? (mg.autoR ? autoShare : mg.r) : (mg.autoB ? autoShare : mg.b);
            cur += mS;
            outPos[i] = cur;
            cur += sizes[i] + mE + stepGap;
        }
    } else {
        f32 cur = innerStart + innerMain - startOff;
        for (u32 i = 0; i < count; ++i) {
            const Margin& mg = tree.get(items[i]).style.margin;
            f32 mS = row ? (mg.autoR ? autoShare : mg.r) : (mg.autoB ? autoShare : mg.b);
            f32 mE = row ? (mg.autoL ? autoShare : mg.l) : (mg.autoT ? autoShare : mg.t);
            cur -= mS;
            outPos[i] = cur - sizes[i];
            cur = outPos[i] - mE - stepGap;
        }
    }
}

void resolveAbsoluteAxis(const LayoutNode& ch, bool row, f32 parentStart, f32 parentSize, f32& outPos, f32& outSize) {
    const Style& st = ch.style;
    const Margin& mg = st.margin;
    Size sz = row ? st.w : st.h;
    f32 lo = row ? st.minW : st.minH;
    f32 hi = row ? st.maxW : st.maxH;
    f32 fit = row ? ch.fitW : ch.fitH;
    bool hasStart = row ? st.hasLeft : st.hasTop;
    bool hasEnd = row ? st.hasRight : st.hasBottom;
    f32 startVal = row ? st.x : st.y;
    f32 endVal = row ? st.right : st.bottom;
    bool aS = row ? mg.autoL : mg.autoT;
    bool aE = row ? mg.autoR : mg.autoB;
    f32 mS = aS ? 0.0f : (row ? mg.l : mg.t);
    f32 mE = aE ? 0.0f : (row ? mg.r : mg.b);

    if (hasStart && hasEnd) {
        if (sz.kind == SizeKind::Px) outSize = clampDim(sz.value, lo, hi);
        else if (sz.kind == SizeKind::Pct) outSize = clampDim(parentSize * sz.value, lo, hi);
        else outSize = clampDim(parentSize - startVal - endVal - mS - mE, lo, hi);

        f32 free = parentSize - startVal - endVal - outSize - mS - mE;
        f32 off = mS;
        if (free > 0.0f) {
            if (aS && aE) off += free * 0.5f;
            else if (aS) off += free;
        }
        outPos = parentStart + startVal + off;
        return;
    }

    if (sz.kind == SizeKind::Px) outSize = clampDim(sz.value, lo, hi);
    else if (sz.kind == SizeKind::Pct) outSize = clampDim(parentSize * sz.value, lo, hi);
    else if (sz.kind == SizeKind::Grow) {
        f32 used = (hasStart ? startVal : 0.0f) + (hasEnd ? endVal : 0.0f) + mS + mE;
        outSize = clampDim(parentSize - used, lo, hi);
    } else {
        outSize = clampDim(fit, lo, hi);
    }

    if (hasEnd && !hasStart) {
        outPos = parentStart + parentSize - endVal - outSize - mE;
    } else {
        outPos = parentStart + startVal + mS;
    }
}

void shiftSubtreeX(NodeTree& tree, u32 idx, f32 dx) {
    if (idx == kInvalidIndex || dx == 0.0f) return;
    LayoutNode& n = tree.get(idx);
    n.rectX += dx;
    for (u32 c = n.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
        shiftSubtreeX(tree, c, dx);
    }
}

void shiftSubtreeY(NodeTree& tree, u32 idx, f32 dy) {
    if (idx == kInvalidIndex || dy == 0.0f) return;
    LayoutNode& n = tree.get(idx);
    n.rectY += dy;
    for (u32 c = n.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
        shiftSubtreeY(tree, c, dy);
    }
}

}

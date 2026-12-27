#include "layout/common.h"
#include <cmath>

namespace laque {

namespace {

void arrangeAbsChildrenW(NodeTree& tree, Arena& arena, u32 parentIdx) {
    const LayoutNode& n = tree.get(parentIdx);
    for (u32 c = n.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
        const LayoutNode& ch = tree.get(c);
        if (ch.style.pos != Position::Absolute || ch.style.display == Display::None) continue;
        f32 px = 0.0f, pw = 0.0f;
        resolveAbsoluteAxis(ch, true, n.rectX, n.rectW, px, pw);
        arrangeWidths(tree, arena, c, px, pw);
    }
}

void arrangeAbsChildrenH(NodeTree& tree, Arena& arena, u32 parentIdx) {
    const LayoutNode& n = tree.get(parentIdx);
    for (u32 c = n.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
        const LayoutNode& ch = tree.get(c);
        if (ch.style.pos != Position::Absolute || ch.style.display == Display::None) continue;
        f32 py = 0.0f, ph = 0.0f;
        resolveAbsoluteAxis(ch, false, n.rectY, n.rectH, py, ph);
        arrangeHeights(tree, arena, c, py, ph);
    }
}

f32 resolveCrossWidth(const LayoutNode& ch, Align eff, f32 innerW, bool allowStretch) {
    f32 mH = ch.style.margin.horiz();
    f32 cw = ch.fitW;
    if (ch.style.w.kind == SizeKind::Px) cw = ch.style.w.value;
    else if (ch.style.w.kind == SizeKind::Pct) cw = innerW * ch.style.w.value;
    else if (ch.style.w.kind == SizeKind::Grow) cw = innerW - mH;
    else if (eff == Align::Stretch && allowStretch && !ch.style.margin.autoL && !ch.style.margin.autoR) cw = innerW - mH;
    cw = clampDim(cw, ch.style.minW, ch.style.maxW);
    if (allowStretch && cw + mH > innerW && ch.style.shrink > 0.0f && ch.style.w.kind != SizeKind::Px) {
        cw = clampDim(innerW - mH, ch.style.minW, ch.style.maxW);
    }
    return cw;
}

f32 placeCrossAxisPos(const LayoutNode& ch, Align eff, bool row, f32 lineStart, f32 lineSize, f32 itemSize, f32 maxAsc) {
    f32 free = lineSize - itemSize;
    f32 mS = 0.0f, mE = 0.0f;
    bool hasAuto = row ? (ch.style.margin.autoT || ch.style.margin.autoB) : (ch.style.margin.autoL || ch.style.margin.autoR);
    if (hasAuto) {
        resolveCrossMargin(ch.style.margin, row, free, mS, mE);
        return lineStart + mS;
    }
    mS = row ? ch.style.margin.t : ch.style.margin.l;
    mE = row ? ch.style.margin.b : ch.style.margin.r;
    f32 rem = free - mS - mE;
    if (eff == Align::Baseline && row) {
        f32 asc = mS + nodeBaseline(ch);
        return lineStart + mS + (maxAsc - asc);
    }
    if (eff == Align::Center) return std::floor(lineStart + mS + rem * 0.5f + 0.5f);
    if (eff == Align::End) return lineStart + mS + rem;
    return lineStart + mS;
}

f32 resolveRowChildH(const LayoutNode& ch, Align eff, f32 lineH) {
    f32 mV = ch.style.margin.vert();
    f32 chH = ch.fitH;
    if (ch.style.h.kind == SizeKind::Px) chH = ch.style.h.value;
    else if (ch.style.h.kind == SizeKind::Pct) chH = lineH * ch.style.h.value;
    else if (ch.style.h.kind == SizeKind::Grow) chH = lineH - mV;
    else if (eff == Align::Stretch && !ch.style.margin.autoT && !ch.style.margin.autoB) chH = lineH - mV;
    return clampDim(chH, ch.style.minH, ch.style.maxH);
}

void arrangeRowWrapHeights(NodeTree& tree, Arena& arena, u32 idx, const u32* flow, u32 count, f32 innerY, f32 innerH) {
    LayoutNode& n = tree.get(idx);
    f32 cGap = effCrossGap(n.style);
    bool wrapRev = n.style.wrap == WrapMode::WrapReverse;

    constexpr u32 kStack = 64;
    FlexRange lineStack[kStack];
    FlexRange* lines = count <= kStack ? lineStack : arena.allocArray<FlexRange>(count);
    u32 lineCount = 0;

    u32 start = 0;
    while (start < count) {
        u16 lineIdx = tree.get(flow[start]).wrapLine;
        u32 end = start;
        f32 maxAsc = 0.0f;
        f32 maxDesc = 0.0f;
        f32 maxNonBase = 0.0f;
        bool anyBase = false;
        while (end < count && tree.get(flow[end]).wrapLine == lineIdx) {
            const LayoutNode& ch = tree.get(flow[end]);
            Align eff = resolveAlign(n.style.align, ch.style.selfAlign);
            f32 chH = ch.style.h.kind == SizeKind::Px ? ch.style.h.value :
                      ch.style.h.kind == SizeKind::Pct ? innerH * ch.style.h.value : ch.fitH;
            chH = clampDim(chH, ch.style.minH, ch.style.maxH);
            f32 outerH = chH + ch.style.margin.vert();
            if (eff == Align::Baseline) {
                anyBase = true;
                f32 asc = (ch.style.margin.autoT ? 0.0f : ch.style.margin.t) + nodeBaseline(ch);
                f32 desc = outerH - asc;
                if (desc < 0.0f) desc = 0.0f;
                if (asc > maxAsc) maxAsc = asc;
                if (desc > maxDesc) maxDesc = desc;
            } else if (outerH > maxNonBase) {
                maxNonBase = outerH;
            }
            ++end;
        }
        f32 lh = anyBase ? (maxAsc + maxDesc) : 0.0f;
        if (maxNonBase > lh) lh = maxNonBase;
        lines[lineCount++] = { start, end - start, lh, maxAsc };
        start = end;
    }

    f32 linesTotal = 0.0f;
    for (u32 i = 0; i < lineCount; ++i) {
        if (i > 0) linesTotal += cGap;
        linesTotal += lines[i].crossSize;
    }
    f32 startOff = 0.0f, stepGap = cGap, extraLine = 0.0f;
    computeAlignContent(n.style.contentAlign, innerH - linesTotal, lineCount, cGap, startOff, stepGap, extraLine);

    f32 scrollY = n.style.scrollY ? n.scrollY : 0.0f;
    f32 curY = (wrapRev ? (innerY + innerH - startOff) : (innerY + startOff)) - scrollY;
    for (u32 li = 0; li < lineCount; ++li) {
        FlexRange& ln = lines[li];
        f32 lh = ln.crossSize + extraLine;
        f32 lineTop = wrapRev ? (curY - lh) : curY;
        for (u32 i = 0; i < ln.count; ++i) {
            u32 ci = flow[ln.start + i];
            const LayoutNode& ch = tree.get(ci);
            Align eff = resolveAlign(n.style.align, ch.style.selfAlign);
            f32 chH = resolveRowChildH(ch, eff, lh);
            f32 cy = placeCrossAxisPos(ch, eff, true, lineTop, lh, chH, ln.maxAscent);
            arrangeHeights(tree, arena, ci, cy, chH);
        }
        curY = wrapRev ? (lineTop - stepGap) : (lineTop + lh + stepGap);
    }
    n.contentH = linesTotal + n.style.pad.vert();
}

void arrangeColWrapHeights(NodeTree& tree, Arena& arena, u32 idx, const u32* flow, u32 count, f32 innerX, f32 innerW, f32 innerY, f32 innerH) {
    LayoutNode& n = tree.get(idx);
    f32 mGap = effMainGap(n.style);
    f32 cGap = effCrossGap(n.style);
    bool rev = isReverseDir(n.style.dir);
    bool wrapRev = n.style.wrap == WrapMode::WrapReverse;

    constexpr u32 kStack = 64;
    FlexRange colStack[kStack];
    f32 hStack[kStack];
    f32 pStack[kStack];
    FlexRange* cols = count <= kStack ? colStack : arena.allocArray<FlexRange>(count);
    f32* heights = count <= kStack ? hStack : arena.allocArray<f32>(count);
    f32* positions = count <= kStack ? pStack : arena.allocArray<f32>(count);
    u32 colCount = 0;

    for (u32 i = 0; i < count; ++i) heights[i] = resolveMainBasis(tree.get(flow[i]), false, innerH);

    u32 start = 0;
    while (start < count) {
        u32 end = start;
        f32 lh = 0.0f;
        f32 maxW = 0.0f;
        while (end < count) {
            const LayoutNode& ch = tree.get(flow[end]);
            f32 gap = end > start ? mGap : 0.0f;
            f32 outerH = heights[end] + ch.style.margin.vert();
            if (end > start && innerH > 0.0f && lh + gap + outerH > innerH + 0.01f) break;
            lh += gap + outerH;
            f32 outerW = ch.rectW + ch.style.margin.horiz();
            if (outerW > maxW) maxW = outerW;
            ++end;
        }
        cols[colCount++] = { start, end - start, maxW, 0.0f };
        start = end;
    }

    f32 colsTotalW = 0.0f;
    for (u32 i = 0; i < colCount; ++i) {
        if (i > 0) colsTotalW += cGap;
        colsTotalW += cols[i].crossSize;
    }
    f32 startOff = 0.0f, stepGap = cGap, extraW = 0.0f;
    computeAlignContent(n.style.contentAlign, innerW - colsTotalW, colCount, cGap, startOff, stepGap, extraW);

    f32 scrollX = n.style.scrollX ? n.scrollX : 0.0f;
    f32 scrollY = n.style.scrollY ? n.scrollY : 0.0f;
    f32 curX = (wrapRev ? (innerX + innerW - startOff) : (innerX + startOff)) - scrollX;
    f32 maxColH = 0.0f;

    for (u32 li = 0; li < colCount; ++li) {
        FlexRange& col = cols[li];
        f32 cw = col.crossSize + extraW;
        f32 colLeft = wrapRev ? (curX - cw) : curX;
        f32 rem = distributeFlexLine(tree, arena, flow + col.start, col.count, heights + col.start, false, innerH, mGap, !n.style.scrollY);
        placeMainAxis(tree, flow + col.start, heights + col.start, col.count, false, rev, n.style.justify, innerY - scrollY, innerH, rem, mGap, positions + col.start);

        f32 colUsedH = 0.0f;
        for (u32 i = 0; i < col.count; ++i) {
            u32 ci = flow[col.start + i];
            LayoutNode& ch = tree.get(ci);
            Align eff = resolveAlign(n.style.align, ch.style.selfAlign);
            f32 newW = resolveCrossWidth(ch, eff, cw, true);
            f32 newX = placeCrossAxisPos(ch, eff, false, colLeft, cw, newW, 0.0f);
            if (std::fabs(newW - ch.rectW) > 0.01f) {
                arrangeWidths(tree, arena, ci, newX, newW);
            } else {
                shiftSubtreeX(tree, ci, newX - ch.rectX);
            }
            arrangeHeights(tree, arena, ci, positions[col.start + i], heights[col.start + i]);
            colUsedH += ch.rectH + ch.style.margin.vert() + (i > 0 ? mGap : 0.0f);
        }
        if (colUsedH > maxColH) maxColH = colUsedH;
        curX = wrapRev ? (colLeft - stepGap) : (colLeft + cw + stepGap);
    }
    n.contentW = colsTotalW + n.style.pad.horiz();
    n.contentH = maxColH + n.style.pad.vert();
}

}

void arrangeWidths(NodeTree& tree, Arena& arena, u32 idx, f32 x, f32 availW) {
    if (idx == kInvalidIndex) return;
    LayoutNode& n = tree.get(idx);
    if (n.style.display == Display::None) {
        n.rectX = x; n.rectW = 0.0f;
        return;
    }
    n.rectX = x;
    n.rectW = clampDim(availW, n.style.minW, n.style.maxW);
    if (n.kind != NodeKind::Box) return;

    f32 innerX = n.rectX + n.style.border.l + n.style.pad.l;
    f32 innerW = n.rectW - n.style.border.l - n.style.border.r - n.style.pad.horiz();
    if (innerW < 0.0f) innerW = 0.0f;

    arrangeAbsChildrenW(tree, arena, idx);
    if (n.style.layout == LayoutMode::Grid) {
        arrangeGridWidths(tree, arena, idx, innerX, innerW);
        return;
    }
    u32 flowCount = countFlowChildren(tree, idx);
    if (flowCount == 0) {
        n.contentW = n.style.pad.horiz();
        return;
    }

    constexpr u32 kStack = 64;
    u32 flowStack[kStack];
    u32* flow = flowCount <= kStack ? flowStack : arena.allocArray<u32>(flowCount);
    u32 actual = 0;
    collectFlow(tree, idx, flow, actual);

    if (!isRowDir(n.style.dir)) {
        f32 maxContentW = 0.0f;
        f32 scrollX = n.style.scrollX ? n.scrollX : 0.0f;
        for (u32 i = 0; i < actual; ++i) {
            u32 ci = flow[i];
            const LayoutNode& ch = tree.get(ci);
            Align eff = resolveAlign(n.style.align, ch.style.selfAlign);
            f32 cw = resolveCrossWidth(ch, eff, innerW, !n.style.scrollX);
            f32 cx = placeCrossAxisPos(ch, eff, false, innerX, innerW, cw, 0.0f) - scrollX;
            arrangeWidths(tree, arena, ci, cx, cw);
            f32 outer = cw + ch.style.margin.horiz();
            if (outer > maxContentW) maxContentW = outer;
        }
        n.contentW = maxContentW + n.style.pad.horiz();
        return;
    }

    f32 mGap = effMainGap(n.style);
    bool rev = isReverseDir(n.style.dir);
    bool wrapped = n.style.wrap != WrapMode::NoWrap;
    f32 scrollX = n.style.scrollX ? n.scrollX : 0.0f;

    f32 wStack[kStack];
    f32 pStack[kStack];
    f32* widths = actual <= kStack ? wStack : arena.allocArray<f32>(actual);
    f32* positions = actual <= kStack ? pStack : arena.allocArray<f32>(actual);
    for (u32 i = 0; i < actual; ++i) widths[i] = resolveMainBasis(tree.get(flow[i]), true, innerW);

    if (!wrapped) {
        f32 rem = distributeFlexLine(tree, arena, flow, actual, widths, true, innerW, mGap, !n.style.scrollX);
        placeMainAxis(tree, flow, widths, actual, true, rev, n.style.justify, innerX - scrollX, innerW, rem, mGap, positions);
        f32 totalW = 0.0f;
        for (u32 i = 0; i < actual; ++i) {
            arrangeWidths(tree, arena, flow[i], positions[i], widths[i]);
            totalW += tree.get(flow[i]).rectW + tree.get(flow[i]).style.margin.horiz() + (i > 0 ? mGap : 0.0f);
        }
        n.contentW = totalW + n.style.pad.horiz();
        return;
    }

    u32 start = 0;
    u16 lineIdx = 0;
    f32 maxLineW = 0.0f;
    while (start < actual) {
        u32 end = start;
        f32 lw = 0.0f;
        while (end < actual) {
            const LayoutNode& ch = tree.get(flow[end]);
            f32 gap = end > start ? mGap : 0.0f;
            f32 outerW = widths[end] + ch.style.margin.horiz();
            if (end > start && innerW > 0.0f && lw + gap + outerW > innerW + 0.01f) break;
            lw += gap + outerW;
            ++end;
        }
        u32 len = end - start;
        for (u32 i = 0; i < len; ++i) tree.get(flow[start + i]).wrapLine = lineIdx;
        f32 rem = distributeFlexLine(tree, arena, flow + start, len, widths + start, true, innerW, mGap, !n.style.scrollX);
        placeMainAxis(tree, flow + start, widths + start, len, true, rev, n.style.justify, innerX - scrollX, innerW, rem, mGap, positions + start);
        f32 usedLineW = 0.0f;
        for (u32 i = 0; i < len; ++i) {
            arrangeWidths(tree, arena, flow[start + i], positions[start + i], widths[start + i]);
            usedLineW += tree.get(flow[start + i]).rectW + tree.get(flow[start + i]).style.margin.horiz() + (i > 0 ? mGap : 0.0f);
        }
        if (usedLineW > maxLineW) maxLineW = usedLineW;
        start = end;
        ++lineIdx;
    }
    n.contentW = maxLineW + n.style.pad.horiz();
}

void arrangeHeights(NodeTree& tree, Arena& arena, u32 idx, f32 y, f32 availH) {
    if (idx == kInvalidIndex) return;
    LayoutNode& n = tree.get(idx);
    if (n.style.display == Display::None) {
        n.rectY = y; n.rectH = 0.0f;
        return;
    }
    n.rectY = y;
    n.rectH = clampDim(availH, n.style.minH, n.style.maxH);
    if (n.kind != NodeKind::Box) return;

    f32 innerX = n.rectX + n.style.border.l + n.style.pad.l;
    f32 innerW = n.rectW - n.style.border.l - n.style.border.r - n.style.pad.horiz();
    if (innerW < 0.0f) innerW = 0.0f;
    f32 innerY = n.rectY + n.style.border.t + n.style.pad.t;
    f32 innerH = n.rectH - n.style.border.t - n.style.border.b - n.style.pad.vert();
    if (innerH < 0.0f) innerH = 0.0f;

    arrangeAbsChildrenH(tree, arena, idx);
    if (n.style.layout == LayoutMode::Grid) {
        arrangeGridHeights(tree, arena, idx, innerY, innerH);
        return;
    }
    u32 flowCount = countFlowChildren(tree, idx);
    if (flowCount == 0) {
        n.contentH = n.style.pad.vert();
        return;
    }

    constexpr u32 kStack = 64;
    u32 flowStack[kStack];
    u32* flow = flowCount <= kStack ? flowStack : arena.allocArray<u32>(flowCount);
    u32 actual = 0;
    collectFlow(tree, idx, flow, actual);

    bool row = isRowDir(n.style.dir);
    bool wrapped = n.style.wrap != WrapMode::NoWrap;

    if (row) {
        if (wrapped) {
            arrangeRowWrapHeights(tree, arena, idx, flow, actual, innerY, innerH);
            return;
        }
        f32 maxAsc = 0.0f;
        for (u32 i = 0; i < actual; ++i) {
            const LayoutNode& ch = tree.get(flow[i]);
            Align eff = resolveAlign(n.style.align, ch.style.selfAlign);
            if (eff == Align::Baseline) {
                f32 asc = (ch.style.margin.autoT ? 0.0f : ch.style.margin.t) + nodeBaseline(ch);
                if (asc > maxAsc) maxAsc = asc;
            }
        }
        f32 scrollY = n.style.scrollY ? n.scrollY : 0.0f;
        f32 maxH = 0.0f;
        for (u32 i = 0; i < actual; ++i) {
            u32 ci = flow[i];
            const LayoutNode& ch = tree.get(ci);
            Align eff = resolveAlign(n.style.align, ch.style.selfAlign);
            f32 chH = resolveRowChildH(ch, eff, innerH);
            f32 cy = placeCrossAxisPos(ch, eff, true, innerY, innerH, chH, maxAsc) - scrollY;
            arrangeHeights(tree, arena, ci, cy, chH);
            f32 outer = chH + ch.style.margin.vert();
            if (outer > maxH) maxH = outer;
        }
        n.contentH = maxH + n.style.pad.vert();
        return;
    }

    if (wrapped) {
        arrangeColWrapHeights(tree, arena, idx, flow, actual, innerX, innerW, innerY, innerH);
        return;
    }

    f32 mGap = effMainGap(n.style);
    bool rev = isReverseDir(n.style.dir);
    f32 scrollY = n.style.scrollY ? n.scrollY : 0.0f;
    f32 hStack[kStack];
    f32 pStack[kStack];
    f32* heights = actual <= kStack ? hStack : arena.allocArray<f32>(actual);
    f32* positions = actual <= kStack ? pStack : arena.allocArray<f32>(actual);
    for (u32 i = 0; i < actual; ++i) heights[i] = resolveMainBasis(tree.get(flow[i]), false, innerH);

    f32 rem = distributeFlexLine(tree, arena, flow, actual, heights, false, innerH, mGap, !n.style.scrollY);
    placeMainAxis(tree, flow, heights, actual, false, rev, n.style.justify, innerY - scrollY, innerH, rem, mGap, positions);

    f32 totalH = 0.0f;
    for (u32 i = 0; i < actual; ++i) {
        arrangeHeights(tree, arena, flow[i], positions[i], heights[i]);
        totalH += tree.get(flow[i]).rectH + tree.get(flow[i]).style.margin.vert() + (i > 0 ? mGap : 0.0f);
    }
    n.contentH = totalH + n.style.pad.vert();
}

}

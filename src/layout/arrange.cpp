#include "layout/node.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace laque {

namespace {

f32 clampDim(f32 v, f32 lo, f32 hi) {
    if (v < lo) v = lo;
    if (hi > 0.0f && v > hi) v = hi;
    return v;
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

}

void arrangeWidths(NodeTree& tree, u32 idx, f32 x, f32 availW) {
    if (idx == kInvalidIndex) return;
    LayoutNode& n = tree.get(idx);
    n.rectX = x;
    n.rectW = clampDim(availW, n.style.minW, n.style.maxW);

    if (n.kind != NodeKind::Box) return;

    f32 innerX = n.rectX + n.style.border.l + n.style.pad.l;
    f32 innerW = n.rectW - n.style.border.l - n.style.border.r - n.style.pad.horiz();
    if (innerW < 0.0f) innerW = 0.0f;

    u32 flowCount = 0;
    for (u32 c = n.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
        if (tree.get(c).style.pos != Position::Absolute) ++flowCount;
    }

    if (n.style.dir == Dir::Col) {
        f32 maxContentW = 0.0f;
        for (u32 c = n.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
            LayoutNode& ch = tree.get(c);
            if (ch.style.pos == Position::Absolute) {
                f32 cw = ch.style.w.kind == SizeKind::Px ? ch.style.w.value :
                         ch.style.w.kind == SizeKind::Pct ? n.rectW * ch.style.w.value :
                         ch.style.w.kind == SizeKind::Grow ? n.rectW : ch.fitW;
                arrangeWidths(tree, c, n.rectX + ch.style.x, cw);
                continue;
            }
            f32 cw = ch.fitW;
            if (ch.style.w.kind == SizeKind::Px) cw = ch.style.w.value;
            else if (ch.style.w.kind == SizeKind::Pct) cw = innerW * ch.style.w.value;
            else if (ch.style.w.kind == SizeKind::Grow) cw = innerW;
            else if (n.style.align == Align::Stretch && !n.style.scrollX) cw = innerW;
            cw = clampDim(cw, ch.style.minW, ch.style.maxW);
            if (!n.style.scrollX && cw > innerW && ch.style.shrink > 0.0f && ch.style.w.kind != SizeKind::Px) {
                cw = clampDim(innerW, ch.style.minW, ch.style.maxW);
            }

            f32 cx = innerX;
            if (n.style.align == Align::Center) cx = innerX + (innerW - cw) * 0.5f;
            else if (n.style.align == Align::End) cx = innerX + (innerW - cw);
            if (n.style.scrollX) cx -= n.scrollX;

            arrangeWidths(tree, c, cx, cw);
            if (cw > maxContentW) maxContentW = cw;
        }
        n.contentW = maxContentW + n.style.pad.horiz();
        return;
    }

    std::vector<u32> flow;
    flow.reserve(flowCount);
    for (u32 c = n.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
        LayoutNode& ch = tree.get(c);
        if (ch.style.pos == Position::Absolute) {
            f32 cw = ch.style.w.kind == SizeKind::Px ? ch.style.w.value :
                     ch.style.w.kind == SizeKind::Pct ? n.rectW * ch.style.w.value :
                     ch.style.w.kind == SizeKind::Grow ? n.rectW : ch.fitW;
            arrangeWidths(tree, c, n.rectX + ch.style.x, cw);
        } else {
            flow.push_back(c);
        }
    }

    if (flow.empty()) {
        n.contentW = n.style.pad.horiz();
        return;
    }

    std::vector<f32> widths(flow.size(), 0.0f);
    f32 baseSum = 0.0f;
    f32 growSum = 0.0f;
    f32 shrinkSum = 0.0f;

    for (size_t i = 0; i < flow.size(); ++i) {
        LayoutNode& ch = tree.get(flow[i]);
        f32 w = ch.fitW;
        if (ch.style.w.kind == SizeKind::Px) w = ch.style.w.value;
        else if (ch.style.w.kind == SizeKind::Pct) w = innerW * ch.style.w.value;
        else if (ch.style.w.kind == SizeKind::Grow) {
            w = ch.style.minW;
            growSum += ch.style.w.value > 0.0f ? ch.style.w.value : 1.0f;
        }
        w = clampDim(w, ch.style.minW, ch.style.maxW);
        widths[i] = w;
        baseSum += w;
        if (ch.style.w.kind != SizeKind::Grow && ch.style.shrink > 0.0f) {
            shrinkSum += ch.style.shrink * (w > 1.0f ? w : 1.0f);
        }
    }

    f32 totalGaps = flow.size() > 1 ? n.style.gap * static_cast<f32>(flow.size() - 1) : 0.0f;
    f32 remaining = innerW - baseSum - totalGaps;

    if (!n.style.wrap) {
        if (remaining > 0.0f && growSum > 0.0f) {
            f32 used = 0.0f;
            for (size_t i = 0; i < flow.size(); ++i) {
                LayoutNode& ch = tree.get(flow[i]);
                if (ch.style.w.kind != SizeKind::Grow) continue;
                f32 wt = ch.style.w.value > 0.0f ? ch.style.w.value : 1.0f;
                f32 share = remaining * (wt / growSum);
                f32 nextW = clampDim(widths[i] + share, ch.style.minW, ch.style.maxW);
                used += nextW - widths[i];
                widths[i] = nextW;
            }
            remaining -= used;
        } else if (remaining < 0.0f && !n.style.scrollX && shrinkSum > 0.0f) {
            f32 deficit = -remaining;
            for (size_t i = 0; i < flow.size(); ++i) {
                LayoutNode& ch = tree.get(flow[i]);
                if (ch.style.w.kind == SizeKind::Grow || ch.style.shrink <= 0.0f) continue;
                f32 wt = ch.style.shrink * (widths[i] > 1.0f ? widths[i] : 1.0f);
                f32 cut = deficit * (wt / shrinkSum);
                widths[i] = clampDim(widths[i] - cut, ch.style.minW, ch.style.maxW);
            }
            remaining = 0.0f;
        }

        f32 startOff = 0.0f;
        f32 stepGap = n.style.gap;
        computeJustify(n.style.justify, remaining, static_cast<u32>(flow.size()), n.style.gap, startOff, stepGap);
        f32 curX = innerX + startOff - (n.style.scrollX ? n.scrollX : 0.0f);
        f32 totalW = 0.0f;
        for (size_t i = 0; i < flow.size(); ++i) {
            arrangeWidths(tree, flow[i], curX, widths[i]);
            curX += tree.get(flow[i]).rectW + stepGap;
            totalW += tree.get(flow[i]).rectW + (i > 0 ? n.style.gap : 0.0f);
        }
        n.contentW = totalW + n.style.pad.horiz();
        return;
    }

    size_t lineStart = 0;
    f32 maxLineW = 0.0f;
    while (lineStart < flow.size()) {
        size_t lineEnd = lineStart;
        f32 lw = 0.0f;
        while (lineEnd < flow.size()) {
            f32 gap = lineEnd > lineStart ? n.style.gap : 0.0f;
            if (lineEnd > lineStart && innerW > 0.0f && lw + gap + widths[lineEnd] > innerW) break;
            lw += gap + widths[lineEnd];
            ++lineEnd;
        }
        f32 freeW = innerW - lw;
        f32 startOff = 0.0f;
        f32 stepGap = n.style.gap;
        computeJustify(n.style.justify, freeW, static_cast<u32>(lineEnd - lineStart), n.style.gap, startOff, stepGap);
        f32 curX = innerX + startOff;
        for (size_t i = lineStart; i < lineEnd; ++i) {
            arrangeWidths(tree, flow[i], curX, widths[i]);
            curX += tree.get(flow[i]).rectW + stepGap;
        }
        if (lw > maxLineW) maxLineW = lw;
        lineStart = lineEnd;
    }
    n.contentW = maxLineW + n.style.pad.horiz();
}

void arrangeHeights(NodeTree& tree, u32 idx, f32 y, f32 availH) {
    if (idx == kInvalidIndex) return;
    LayoutNode& n = tree.get(idx);
    n.rectY = y;
    n.rectH = clampDim(availH, n.style.minH, n.style.maxH);

    if (n.kind != NodeKind::Box) return;

    f32 innerY = n.rectY + n.style.border.t + n.style.pad.t;
    f32 innerH = n.rectH - n.style.border.t - n.style.border.b - n.style.pad.vert();
    if (innerH < 0.0f) innerH = 0.0f;
    f32 innerW = n.rectW - n.style.border.l - n.style.border.r - n.style.pad.horiz();
    if (innerW < 0.0f) innerW = 0.0f;

    if (n.style.dir == Dir::Row) {
        std::vector<u32> flow;
        for (u32 c = n.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
            LayoutNode& ch = tree.get(c);
            if (ch.style.pos == Position::Absolute) {
                f32 chH = ch.style.h.kind == SizeKind::Px ? ch.style.h.value :
                          ch.style.h.kind == SizeKind::Pct ? n.rectH * ch.style.h.value :
                          ch.style.h.kind == SizeKind::Grow ? n.rectH : ch.fitH;
                arrangeHeights(tree, c, n.rectY + ch.style.y, chH);
            } else {
                flow.push_back(c);
            }
        }
        if (flow.empty()) {
            n.contentH = n.style.pad.vert();
            return;
        }
        if (!n.style.wrap) {
            f32 maxH = 0.0f;
            for (u32 c : flow) {
                LayoutNode& ch = tree.get(c);
                f32 chH = ch.fitH;
                if (ch.style.h.kind == SizeKind::Px) chH = ch.style.h.value;
                else if (ch.style.h.kind == SizeKind::Pct) chH = innerH * ch.style.h.value;
                else if (ch.style.h.kind == SizeKind::Grow) chH = innerH;
                else if (n.style.align == Align::Stretch) chH = innerH;
                chH = clampDim(chH, ch.style.minH, ch.style.maxH);

                f32 cy = innerY;
                if (n.style.align == Align::Center) cy = std::floor(innerY + (innerH - chH) * 0.5f + 0.5f);
                else if (n.style.align == Align::End) cy = innerY + (innerH - chH);
                if (n.style.scrollY) cy -= n.scrollY;

                arrangeHeights(tree, c, cy, chH);
                if (chH > maxH) maxH = chH;
            }
            n.contentH = maxH + n.style.pad.vert();
            return;
        }

        size_t lineStart = 0;
        f32 curY = innerY - (n.style.scrollY ? n.scrollY : 0.0f);
        f32 totalH = 0.0f;
        while (lineStart < flow.size()) {
            size_t lineEnd = lineStart;
            f32 lw = 0.0f;
            f32 lh = 0.0f;
            while (lineEnd < flow.size()) {
                LayoutNode& ch = tree.get(flow[lineEnd]);
                f32 gap = lineEnd > lineStart ? n.style.gap : 0.0f;
                if (lineEnd > lineStart && innerW > 0.0f && lw + gap + ch.rectW > innerW) break;
                lw += gap + ch.rectW;
                f32 chH = ch.style.h.kind == SizeKind::Px ? ch.style.h.value : ch.fitH;
                chH = clampDim(chH, ch.style.minH, ch.style.maxH);
                if (chH > lh) lh = chH;
                ++lineEnd;
            }
            for (size_t i = lineStart; i < lineEnd; ++i) {
                LayoutNode& ch = tree.get(flow[i]);
                f32 chH = ch.style.h.kind == SizeKind::Px ? ch.style.h.value : ch.fitH;
                if (n.style.align == Align::Stretch) chH = lh;
                chH = clampDim(chH, ch.style.minH, ch.style.maxH);
                f32 cy = curY;
                if (n.style.align == Align::Center) cy = curY + (lh - chH) * 0.5f;
                else if (n.style.align == Align::End) cy = curY + (lh - chH);
                arrangeHeights(tree, flow[i], cy, chH);
            }
            curY += lh + n.style.gap;
            totalH += lh + (lineStart > 0 ? n.style.gap : 0.0f);
            lineStart = lineEnd;
        }
        n.contentH = totalH + n.style.pad.vert();
        return;
    }

    std::vector<u32> flow;
    for (u32 c = n.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
        LayoutNode& ch = tree.get(c);
        if (ch.style.pos == Position::Absolute) {
            f32 chH = ch.style.h.kind == SizeKind::Px ? ch.style.h.value :
                      ch.style.h.kind == SizeKind::Pct ? n.rectH * ch.style.h.value :
                      ch.style.h.kind == SizeKind::Grow ? n.rectH : ch.fitH;
            arrangeHeights(tree, c, n.rectY + ch.style.y, chH);
        } else {
            flow.push_back(c);
        }
    }

    if (flow.empty()) {
        n.contentH = n.style.pad.vert();
        return;
    }

    std::vector<f32> heights(flow.size(), 0.0f);
    f32 baseSum = 0.0f;
    f32 growSum = 0.0f;
    f32 shrinkSum = 0.0f;

    for (size_t i = 0; i < flow.size(); ++i) {
        LayoutNode& ch = tree.get(flow[i]);
        f32 h = ch.fitH;
        if (ch.style.h.kind == SizeKind::Px) h = ch.style.h.value;
        else if (ch.style.h.kind == SizeKind::Pct) h = innerH * ch.style.h.value;
        else if (ch.style.h.kind == SizeKind::Grow) {
            h = ch.style.minH;
            growSum += ch.style.h.value > 0.0f ? ch.style.h.value : 1.0f;
        }
        h = clampDim(h, ch.style.minH, ch.style.maxH);
        heights[i] = h;
        baseSum += h;
        if (ch.style.h.kind != SizeKind::Grow && ch.style.shrink > 0.0f) {
            shrinkSum += ch.style.shrink * (h > 1.0f ? h : 1.0f);
        }
    }

    f32 totalGaps = flow.size() > 1 ? n.style.gap * static_cast<f32>(flow.size() - 1) : 0.0f;
    f32 remaining = innerH - baseSum - totalGaps;

    if (remaining > 0.0f && growSum > 0.0f) {
        f32 used = 0.0f;
        for (size_t i = 0; i < flow.size(); ++i) {
            LayoutNode& ch = tree.get(flow[i]);
            if (ch.style.h.kind != SizeKind::Grow) continue;
            f32 wt = ch.style.h.value > 0.0f ? ch.style.h.value : 1.0f;
            f32 share = remaining * (wt / growSum);
            f32 nextH = clampDim(heights[i] + share, ch.style.minH, ch.style.maxH);
            used += nextH - heights[i];
            heights[i] = nextH;
        }
        remaining -= used;
    } else if (remaining < 0.0f && !n.style.scrollY && shrinkSum > 0.0f) {
        f32 deficit = -remaining;
        for (size_t i = 0; i < flow.size(); ++i) {
            LayoutNode& ch = tree.get(flow[i]);
            if (ch.style.h.kind == SizeKind::Grow || ch.style.shrink <= 0.0f) continue;
            f32 wt = ch.style.shrink * (heights[i] > 1.0f ? heights[i] : 1.0f);
            f32 cut = deficit * (wt / shrinkSum);
            heights[i] = clampDim(heights[i] - cut, ch.style.minH, ch.style.maxH);
        }
        remaining = 0.0f;
    }

    f32 startOff = 0.0f;
    f32 stepGap = n.style.gap;
    computeJustify(n.style.justify, remaining, static_cast<u32>(flow.size()), n.style.gap, startOff, stepGap);

    f32 curY = innerY + startOff - (n.style.scrollY ? n.scrollY : 0.0f);
    f32 totalH = 0.0f;
    for (size_t i = 0; i < flow.size(); ++i) {
        arrangeHeights(tree, flow[i], curY, heights[i]);
        curY += tree.get(flow[i]).rectH + stepGap;
        totalH += tree.get(flow[i]).rectH + (i > 0 ? n.style.gap : 0.0f);
    }
    n.contentH = totalH + n.style.pad.vert();
}

}

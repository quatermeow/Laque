#include "layout/common.h"
#include <cmath>
#include <cstring>

namespace laque {

namespace {

Str joinSpansArena(Span<const TextSpan> spans, Arena& arena, char* stackBuf, size_t stackCap) {
    size_t total = 0;
    for (u32 i = 0; i < spans.count; ++i) total += spans[i].text.size();
    if (total == 0) return {};
    char* dst = total <= stackCap ? stackBuf : static_cast<char*>(arena.alloc(total, 1));
    size_t off = 0;
    for (u32 i = 0; i < spans.count; ++i) {
        size_t len = spans[i].text.size();
        if (len > 0) {
            std::memcpy(dst + off, spans[i].text.data(), len);
            off += len;
        }
    }
    return Str{ dst, total };
}

f32 childOuterMeasureW(const LayoutNode& ch) {
    f32 cw = ch.style.w.kind == SizeKind::Px ? ch.style.w.value : ch.fitW;
    if (ch.style.hasBasis && ch.style.basis.kind == SizeKind::Px) cw = ch.style.basis.value;
    cw = clampDim(cw, ch.style.minW, ch.style.maxW);
    return cw + ch.style.margin.horiz();
}

f32 childOuterMeasureH(const LayoutNode& ch) {
    f32 chH = ch.style.h.kind == SizeKind::Px ? ch.style.h.value : ch.fitH;
    if (ch.style.hasBasis && ch.style.basis.kind == SizeKind::Px) chH = ch.style.basis.value;
    chH = clampDim(chH, ch.style.minH, ch.style.maxH);
    return chH + ch.style.margin.vert();
}

}

void measureWidths(NodeTree& tree, TextEngine& text, Arena& arena, u32 idx) {
    if (idx == kInvalidIndex) return;
    LayoutNode& n = tree.get(idx);
    if (n.style.display == Display::None) {
        n.fitW = 0.0f;
        n.rectW = 0.0f;
        return;
    }

    if (n.kind == NodeKind::Icon) {
        n.fitW = clampDim(n.iconSize, n.style.minW, n.style.maxW);
        n.rectW = n.fitW;
        return;
    }

    if (n.kind == NodeKind::Text) {
        if (n.textStyle.wrap) {
            n.fitW = clampDim(0.0f, n.style.minW, n.style.maxW);
            n.rectW = n.fitW;
            return;
        }
        char stackBuf[256];
        Str full = n.spans.count > 0 ? joinSpansArena(n.spans, arena, stackBuf, sizeof(stackBuf)) : n.text;
        TextMetrics m = text.measure(full, n.textStyle, 0.0f);
        n.fitW = clampDim(std::ceil(m.width), n.style.minW, n.style.maxW);
        n.rectW = n.fitW;
        n.measuredTextH = m.height > 0.0f ? m.height : text.lineHeight(n.textStyle);
        n.measuredTextAsc = m.ascent > 0.0f ? m.ascent : text.ascent(n.textStyle);
        return;
    }

    f32 sumW = 0.0f;
    f32 maxChildW = 0.0f;
    u32 flowCount = 0;

    for (u32 c = n.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
        measureWidths(tree, text, arena, c);
    }

    if (n.style.layout == LayoutMode::Grid) {
        measureGridWidths(tree, arena, idx);
        return;
    }

    for (u32 c = n.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
        LayoutNode& ch = tree.get(c);
        if (ch.style.pos == Position::Absolute || ch.style.display == Display::None) continue;
        f32 cw = childOuterMeasureW(ch);
        sumW += cw;
        if (cw > maxChildW) maxChildW = cw;
        ++flowCount;
    }

    f32 innerW = 0.0f;
    if (isRowDir(n.style.dir)) {
        f32 mg = effMainGap(n.style);
        f32 gaps = flowCount > 1 ? mg * static_cast<f32>(flowCount - 1) : 0.0f;
        innerW = sumW + gaps;
    } else {
        innerW = maxChildW;
    }

    f32 padW = n.style.pad.horiz();
    f32 bdrW = n.style.border.l + n.style.border.r;
    n.fitW = innerW + padW + bdrW;

    if (n.style.w.kind == SizeKind::Px) {
        n.rectW = clampDim(n.style.w.value, n.style.minW, n.style.maxW);
    } else if (n.style.aspect > 0.001f && n.style.h.kind == SizeKind::Px) {
        n.fitW = clampDim(n.style.h.value * n.style.aspect, n.style.minW, n.style.maxW);
        n.rectW = n.fitW;
    } else {
        n.fitW = clampDim(n.fitW, n.style.minW, n.style.maxW);
        n.rectW = n.fitW;
    }
}

void measureHeights(NodeTree& tree, TextEngine& text, Arena& arena, u32 idx) {
    if (idx == kInvalidIndex) return;
    LayoutNode& n = tree.get(idx);
    if (n.style.display == Display::None) {
        n.fitH = 0.0f;
        n.rectH = 0.0f;
        n.baseline = 0.0f;
        return;
    }

    if (n.kind == NodeKind::Icon) {
        n.fitH = clampDim(n.iconSize, n.style.minH, n.style.maxH);
        n.rectH = n.fitH;
        n.baseline = n.fitH * 0.8f;
        return;
    }

    if (n.kind == NodeKind::Text) {
        if (!n.textStyle.wrap && n.measuredTextH > 0.0f) {
            n.fitH = clampDim(n.measuredTextH, n.style.minH, n.style.maxH);
            n.rectH = n.fitH;
            n.baseline = n.measuredTextAsc;
            return;
        }
        char stackBuf[256];
        Str full = n.spans.count > 0 ? joinSpansArena(n.spans, arena, stackBuf, sizeof(stackBuf)) : n.text;
        f32 wrapW = n.textStyle.wrap ? (n.rectW > 1.0f ? n.rectW : 0.0f) : 0.0f;
        TextMetrics m = text.measure(full, n.textStyle, wrapW);
        f32 h = m.height > 0.0f ? m.height : text.lineHeight(n.textStyle);
        n.fitH = clampDim(h, n.style.minH, n.style.maxH);
        n.rectH = n.fitH;
        n.baseline = m.ascent > 0.0f ? m.ascent : text.ascent(n.textStyle);
        return;
    }

    f32 padV = n.style.pad.vert();
    f32 bdrV = n.style.border.t + n.style.border.b;
    f32 padH = n.style.pad.horiz();
    f32 bdrH = n.style.border.l + n.style.border.r;
    f32 innerAvailW = n.rectW - padH - bdrH;
    if (innerAvailW < 0.0f) innerAvailW = 0.0f;

    bool row = isRowDir(n.style.dir);
    bool wrapped = n.style.wrap != WrapMode::NoWrap;
    f32 cGap = effCrossGap(n.style);

    u32 flowCount = countFlowChildren(tree, idx);
    constexpr u32 kStack = 64;
    u32 flowStack[kStack];
    u32* flow = flowCount <= kStack ? flowStack : arena.allocArray<u32>(flowCount);

    for (u32 c = n.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
        measureHeights(tree, text, arena, c);
    }

    if (n.style.layout == LayoutMode::Grid) {
        measureGridHeights(tree, arena, idx);
        n.baseline = n.rectH;
        return;
    }

    u32 actualFlow = 0;
    collectFlow(tree, idx, flow, actualFlow);

    f32 innerH = 0.0f;
    f32 firstLineBaseline = 0.0f;
    bool hasBaseline = false;

    if (row) {
        if (wrapped && innerAvailW > 0.0f) {
            u32 start = 0;
            u32 lineOut = 0;
            while (start < actualFlow) {
                u16 lineId = tree.get(flow[start]).wrapLine;
                u32 end = start;
                f32 maxAsc = 0.0f;
                f32 maxDesc = 0.0f;
                f32 maxNonBase = 0.0f;
                bool anyBase = false;
                while (end < actualFlow && tree.get(flow[end]).wrapLine == lineId) {
                    const LayoutNode& ch = tree.get(flow[end]);
                    Align eff = resolveAlign(n.style.align, ch.style.selfAlign);
                    f32 chH = childOuterMeasureH(ch);
                    if (eff == Align::Baseline) {
                        anyBase = true;
                        f32 asc = (ch.style.margin.autoT ? 0.0f : ch.style.margin.t) + nodeBaseline(ch);
                        f32 desc = chH - asc;
                        if (desc < 0.0f) desc = 0.0f;
                        if (asc > maxAsc) maxAsc = asc;
                        if (desc > maxDesc) maxDesc = desc;
                    } else if (chH > maxNonBase) {
                        maxNonBase = chH;
                    }
                    ++end;
                }
                f32 lh = anyBase ? (maxAsc + maxDesc) : 0.0f;
                if (maxNonBase > lh) lh = maxNonBase;
                if (lineOut > 0) innerH += cGap;
                if (lineOut == 0 && anyBase) {
                    firstLineBaseline = maxAsc;
                    hasBaseline = true;
                } else if (lineOut == 0 && end > start) {
                    const LayoutNode& ch0 = tree.get(flow[start]);
                    firstLineBaseline = (ch0.style.margin.autoT ? 0.0f : ch0.style.margin.t) + nodeBaseline(ch0);
                    hasBaseline = true;
                }
                innerH += lh;
                start = end;
                ++lineOut;
            }
        } else {
            f32 maxAsc = 0.0f;
            f32 maxDesc = 0.0f;
            f32 maxNonBase = 0.0f;
            bool anyBase = false;
            for (u32 i = 0; i < actualFlow; ++i) {
                const LayoutNode& ch = tree.get(flow[i]);
                Align eff = resolveAlign(n.style.align, ch.style.selfAlign);
                f32 chH = childOuterMeasureH(ch);
                if (eff == Align::Baseline) {
                    anyBase = true;
                    f32 asc = (ch.style.margin.autoT ? 0.0f : ch.style.margin.t) + nodeBaseline(ch);
                    f32 desc = chH - asc;
                    if (desc < 0.0f) desc = 0.0f;
                    if (asc > maxAsc) maxAsc = asc;
                    if (desc > maxDesc) maxDesc = desc;
                } else if (chH > maxNonBase) {
                    maxNonBase = chH;
                }
            }
            innerH = anyBase ? (maxAsc + maxDesc) : 0.0f;
            if (maxNonBase > innerH) innerH = maxNonBase;
            if (anyBase) {
                firstLineBaseline = maxAsc;
                hasBaseline = true;
            } else if (actualFlow > 0) {
                const LayoutNode& ch0 = tree.get(flow[0]);
                firstLineBaseline = (ch0.style.margin.autoT ? 0.0f : ch0.style.margin.t) + nodeBaseline(ch0);
                hasBaseline = true;
            }
        }
    } else {
        f32 sumH = 0.0f;
        for (u32 i = 0; i < actualFlow; ++i) {
            const LayoutNode& ch = tree.get(flow[i]);
            sumH += childOuterMeasureH(ch);
        }
        f32 mg = effMainGap(n.style);
        f32 gaps = actualFlow > 1 ? mg * static_cast<f32>(actualFlow - 1) : 0.0f;
        innerH = sumH + gaps;
        if (actualFlow > 0) {
            const LayoutNode& ch0 = tree.get(flow[0]);
            firstLineBaseline = (ch0.style.margin.autoT ? 0.0f : ch0.style.margin.t) + nodeBaseline(ch0);
            hasBaseline = true;
        }
    }

    n.fitH = innerH + padV + bdrV;
    if (n.style.aspect > 0.001f && n.rectW > 0.0f && n.style.h.kind != SizeKind::Px) {
        n.fitH = clampDim(n.rectW / n.style.aspect, n.style.minH, n.style.maxH);
        n.rectH = n.fitH;
    } else if (n.style.h.kind == SizeKind::Px) {
        n.rectH = clampDim(n.style.h.value, n.style.minH, n.style.maxH);
    } else {
        n.fitH = clampDim(n.fitH, n.style.minH, n.style.maxH);
        n.rectH = n.fitH;
    }

    if (hasBaseline) {
        n.baseline = n.style.border.t + n.style.pad.t + firstLineBaseline;
    } else {
        n.baseline = n.rectH;
    }
}

}

#include "layout/node.h"
#include <algorithm>
#include <string>

namespace laque {

namespace {

f32 clampDim(f32 v, f32 lo, f32 hi) {
    if (v < lo) v = lo;
    if (hi > 0.0f && v > hi) v = hi;
    return v;
}

Str joinSpans(Span<const TextSpan> spans, std::string& scratch) {
    scratch.clear();
    for (u32 i = 0; i < spans.count; ++i) {
        scratch.append(spans[i].text.data(), spans[i].text.size());
    }
    return scratch;
}

}

void measureWidths(NodeTree& tree, TextEngine& text, u32 idx) {
    if (idx == kInvalidIndex) return;
    LayoutNode& n = tree.get(idx);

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
        std::string scratch;
        Str full = n.spans.count > 0 ? joinSpans(n.spans, scratch) : n.text;
        TextMetrics m = text.measure(full, n.textStyle, 0.0f);
        n.fitW = clampDim(std::ceil(m.width), n.style.minW, n.style.maxW);
        n.rectW = n.fitW;
        return;
    }

    f32 sumW = 0.0f;
    f32 maxChildW = 0.0f;
    u32 flowCount = 0;

    for (u32 c = n.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
        measureWidths(tree, text, c);
        LayoutNode& ch = tree.get(c);
        if (ch.style.pos == Position::Absolute) continue;
        f32 cw = ch.style.w.kind == SizeKind::Px ? ch.style.w.value : ch.fitW;
        cw = clampDim(cw, ch.style.minW, ch.style.maxW);
        sumW += cw;
        if (cw > maxChildW) maxChildW = cw;
        ++flowCount;
    }

    f32 innerW = 0.0f;
    if (n.style.dir == Dir::Row) {
        f32 gaps = flowCount > 1 ? n.style.gap * static_cast<f32>(flowCount - 1) : 0.0f;
        innerW = sumW + gaps;
    } else {
        innerW = maxChildW;
    }

    f32 padW = n.style.pad.horiz();
    f32 bdrW = n.style.border.l + n.style.border.r;
    n.fitW = innerW + padW + bdrW;

    if (n.style.w.kind == SizeKind::Px) {
        n.rectW = clampDim(n.style.w.value, n.style.minW, n.style.maxW);
    } else {
        n.fitW = clampDim(n.fitW, n.style.minW, n.style.maxW);
        n.rectW = n.fitW;
    }
}

void measureHeights(NodeTree& tree, TextEngine& text, u32 idx) {
    if (idx == kInvalidIndex) return;
    LayoutNode& n = tree.get(idx);

    if (n.kind == NodeKind::Icon) {
        n.fitH = clampDim(n.iconSize, n.style.minH, n.style.maxH);
        n.rectH = n.fitH;
        return;
    }

    if (n.kind == NodeKind::Text) {
        std::string scratch;
        Str full = n.spans.count > 0 ? joinSpans(n.spans, scratch) : n.text;
        f32 wrapW = n.textStyle.wrap ? (n.rectW > 1.0f ? n.rectW : 0.0f) : 0.0f;
        TextMetrics m = text.measure(full, n.textStyle, wrapW);
        f32 h = m.height > 0.0f ? m.height : text.lineHeight(n.textStyle);
        n.fitH = clampDim(h, n.style.minH, n.style.maxH);
        n.rectH = n.fitH;
        return;
    }

    f32 padV = n.style.pad.vert();
    f32 bdrV = n.style.border.t + n.style.border.b;
    f32 padH = n.style.pad.horiz();
    f32 bdrH = n.style.border.l + n.style.border.r;
    f32 innerAvailW = n.rectW - padH - bdrH;
    if (innerAvailW < 0.0f) innerAvailW = 0.0f;

    f32 sumH = 0.0f;
    f32 maxChildH = 0.0f;
    f32 lineW = 0.0f;
    f32 lineH = 0.0f;
    f32 wrappedTotalH = 0.0f;
    u32 flowCount = 0;

    for (u32 c = n.firstChild; c != kInvalidIndex; c = tree.get(c).nextSibling) {
        measureHeights(tree, text, c);
        LayoutNode& ch = tree.get(c);
        if (ch.style.pos == Position::Absolute) continue;
        f32 chH = ch.style.h.kind == SizeKind::Px ? ch.style.h.value : ch.fitH;
        chH = clampDim(chH, ch.style.minH, ch.style.maxH);

        if (n.style.dir == Dir::Row && n.style.wrap && innerAvailW > 0.0f) {
            f32 cw = ch.rectW;
            f32 gap = lineW > 0.0f ? n.style.gap : 0.0f;
            if (lineW > 0.0f && lineW + gap + cw > innerAvailW) {
                wrappedTotalH += lineH + n.style.gap;
                lineW = cw;
                lineH = chH;
            } else {
                lineW += gap + cw;
                if (chH > lineH) lineH = chH;
            }
        } else {
            sumH += chH;
            if (chH > maxChildH) maxChildH = chH;
        }
        ++flowCount;
    }

    f32 innerH = 0.0f;
    if (n.style.dir == Dir::Row) {
        if (n.style.wrap && innerAvailW > 0.0f) {
            innerH = wrappedTotalH + lineH;
        } else {
            innerH = maxChildH;
        }
    } else {
        f32 gaps = flowCount > 1 ? n.style.gap * static_cast<f32>(flowCount - 1) : 0.0f;
        innerH = sumH + gaps;
    }

    n.fitH = innerH + padV + bdrV;
    if (n.style.h.kind == SizeKind::Px) {
        n.rectH = clampDim(n.style.h.value, n.style.minH, n.style.maxH);
    } else {
        n.fitH = clampDim(n.fitH, n.style.minH, n.style.maxH);
        n.rectH = n.fitH;
    }
}

}

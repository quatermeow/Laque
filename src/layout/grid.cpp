#include "layout/common.h"
#include <cmath>

namespace laque {

namespace {

struct GridItem {
    u32 node = kInvalidIndex;
    u32 col = 0;
    u32 row = 0;
    u32 cSpan = 1;
    u32 rSpan = 1;
};

struct GridPlan {
    GridItem* items = nullptr;
    u32 itemCount = 0;
    u32 numCols = 1;
    u32 numRows = 1;
    bool hasColSpan = false;
    bool hasRowSpan = false;
    f32* colW = nullptr;
    f32* rowH = nullptr;
};

bool isOccupied(const bool* occ, u32 numCols, u32 numRows, u32 r, u32 c, u32 rSpan, u32 cSpan) {
    if (r + rSpan > numRows || c + cSpan > numCols) return true;
    for (u32 y = r; y < r + rSpan; ++y) {
        for (u32 x = c; x < c + cSpan; ++x) {
            if (occ[y * numCols + x]) return true;
        }
    }
    return false;
}

void markOccupied(bool* occ, u32 numCols, u32 r, u32 c, u32 rSpan, u32 cSpan) {
    for (u32 y = r; y < r + rSpan; ++y) {
        for (u32 x = c; x < c + cSpan; ++x) {
            occ[y * numCols + x] = true;
        }
    }
}

u32 resolveNumCols(const Style& st, f32 innerW, u32 flowCount) {
    if (st.colTrackCount > 0 && st.colTracks) return st.colTrackCount;
    if (st.gridCols > 0) return st.gridCols;
    if (st.gridMinColW > 1.0f && innerW > 0.0f) {
        f32 cg = effColGap(st);
        u32 n = static_cast<u32>((innerW + cg) / (st.gridMinColW + cg));
        if (n < 1) n = 1;
        if (flowCount > 0 && n > flowCount) n = flowCount;
        return n;
    }
    return flowCount > 0 ? flowCount : 1;
}

struct GridPlanCacheEntry {
    u32 parentIdx = kInvalidIndex;
    f32 innerW = -1.0f;
    bool widthDep = false;
    GridPlan plan{};
};

struct GridPlanCache {
    static constexpr u32 kSlots = 16;
    GridPlanCacheEntry entries[kSlots] = {};
    u32 cursor = 0;
};

GridPlan buildGridPlan(NodeTree& tree, Arena& arena, u32 parentIdx, f32 innerW) {
    const LayoutNode& n = tree.get(parentIdx);
    const Style& st = n.style;
    bool widthDep = !(st.colTrackCount > 0 && st.colTracks) && (st.gridCols == 0) && (st.gridMinColW > 1.0f);
    if (!tree.gridCache) {
        GridPlanCache* nc = arena.make<GridPlanCache>();
        tree.gridCache = nc;
    }
    GridPlanCache* cache = static_cast<GridPlanCache*>(tree.gridCache);
    for (u32 i = 0; i < GridPlanCache::kSlots; ++i) {
        const GridPlanCacheEntry& e = cache->entries[i];
        if (e.parentIdx == parentIdx && (!widthDep || std::fabs(e.innerW - innerW) < 0.01f)) {
            return e.plan;
        }
    }
    GridPlan gp{};
    if (n.childCount == 0) return gp;

    constexpr u32 kStack = 64;
    u32 flowStack[kStack];
    u32 actual = 0;
    u32* flow = collectFlowArena(tree, parentIdx, flowStack, kStack, arena, actual);
    if (actual == 0) return gp;
    gp.itemCount = actual;
    gp.items = arena.allocArray<GridItem>(actual);

    u32 maxCols = resolveNumCols(st, innerW, actual);
    u32 maxRows = st.rowTrackCount > 0 && st.rowTracks ? st.rowTrackCount : (st.gridRows > 0 ? st.gridRows : 0);

    u32 totalCells = 0;
    bool hasExplicit = false;
    bool hasRowSpan = false;
    for (u32 i = 0; i < actual; ++i) {
        const Style& cs = tree.get(flow[i]).style;
        u32 csSpan = cs.colSpan > 0 ? cs.colSpan : 1;
        u32 rsSpan = cs.rowSpan > 0 ? cs.rowSpan : 1;
        if (cs.colStart > 0 || cs.rowStart > 0) hasExplicit = true;
        if (csSpan > 1) gp.hasColSpan = true;
        if (rsSpan > 1) { hasRowSpan = true; gp.hasRowSpan = true; }
        if (cs.colStart > 0) {
            u32 needC = static_cast<u32>(cs.colStart - 1) + csSpan;
            if (needC > maxCols) maxCols = needC;
        }
        if (cs.rowStart > 0) {
            u32 needR = static_cast<u32>(cs.rowStart - 1) + rsSpan;
            if (needR > maxRows) maxRows = needR;
        }
        totalCells += csSpan * rsSpan;
    }
    if (maxCols < 1) maxCols = 1;
    bool colFlow = st.gridFlow == GridAutoFlow::Col;

    if (!hasExplicit && !hasRowSpan && !colFlow) {
        u32 usedRows = st.rowTrackCount > 0 && st.rowTracks ? st.rowTrackCount : (st.gridRows > 0 ? st.gridRows : 1);
        u32 curR = 0, curC = 0;
        for (u32 i = 0; i < actual; ++i) {
            const Style& cs = tree.get(flow[i]).style;
            u32 cSpan = cs.colSpan > 0 ? cs.colSpan : 1;
            if (cSpan > maxCols) cSpan = maxCols;
            if (curC + cSpan > maxCols) { curC = 0; ++curR; }
            gp.items[i] = { flow[i], curC, curR, cSpan, 1 };
            if (curR + 1 > usedRows) usedRows = curR + 1;
            curC += cSpan;
        }
        gp.numCols = maxCols;
        gp.numRows = usedRows;
        cache->entries[cache->cursor] = { parentIdx, innerW, widthDep, gp };
        cache->cursor = (cache->cursor + 1u) & (GridPlanCache::kSlots - 1u);
        return gp;
    }

    u32 estRows = (totalCells + maxCols - 1) / maxCols + actual;
    if (maxRows < estRows) maxRows = estRows;
    if (maxRows < 1) maxRows = 1;

    bool* occ = arena.allocArray<bool>(maxCols * maxRows);
    u32 usedRows = st.rowTrackCount > 0 && st.rowTracks ? st.rowTrackCount : (st.gridRows > 0 ? st.gridRows : 1);
    u32 usedCols = maxCols;

    for (u32 i = 0; i < actual; ++i) {
        const Style& cs = tree.get(flow[i]).style;
        u32 cSpan = cs.colSpan > 0 ? cs.colSpan : 1;
        if (cSpan > maxCols) cSpan = maxCols;
        u32 rSpan = cs.rowSpan > 0 ? cs.rowSpan : 1;
        gp.items[i] = { flow[i], 0, 0, cSpan, rSpan };
        if (cs.colStart > 0 && cs.rowStart > 0) {
            u32 c = static_cast<u32>(cs.colStart - 1);
            u32 r = static_cast<u32>(cs.rowStart - 1);
            if (r + rSpan > maxRows) r = maxRows - rSpan;
            gp.items[i].col = c;
            gp.items[i].row = r;
            markOccupied(occ, maxCols, r, c, rSpan, cSpan);
            if (r + rSpan > usedRows) usedRows = r + rSpan;
            if (c + cSpan > usedCols) usedCols = c + cSpan;
        }
    }

    u32 curR = 0, curC = 0;
    u32 rowCapForCol = st.rowTrackCount > 0 ? st.rowTrackCount : (st.gridRows > 0 ? st.gridRows : 1);
    for (u32 i = 0; i < actual; ++i) {
        const Style& cs = tree.get(gp.items[i].node).style;
        if (cs.colStart > 0 && cs.rowStart > 0) continue;
        u32 cSpan = gp.items[i].cSpan;
        u32 rSpan = gp.items[i].rSpan;
        bool placed = false;
        if (cs.colStart > 0) {
            u32 c = static_cast<u32>(cs.colStart - 1);
            for (u32 r = 0; r + rSpan <= maxRows; ++r) {
                if (!isOccupied(occ, maxCols, maxRows, r, c, rSpan, cSpan)) {
                    gp.items[i].col = c; gp.items[i].row = r;
                    markOccupied(occ, maxCols, r, c, rSpan, cSpan);
                    if (r + rSpan > usedRows) usedRows = r + rSpan;
                    placed = true; break;
                }
            }
        } else if (colFlow) {
            while (curC + cSpan <= maxCols) {
                for (u32 r = curR; r + rSpan <= rowCapForCol && r + rSpan <= maxRows; ++r) {
                    if (!isOccupied(occ, maxCols, maxRows, r, curC, rSpan, cSpan)) {
                        gp.items[i].col = curC; gp.items[i].row = r;
                        markOccupied(occ, maxCols, r, curC, rSpan, cSpan);
                        if (r + rSpan > usedRows) usedRows = r + rSpan;
                        curR = r + rSpan;
                        placed = true; break;
                    }
                }
                if (placed) break;
                curR = 0;
                ++curC;
            }
        }
        if (!placed) {
            for (u32 pass = 0; pass < maxRows * maxCols; ++pass) {
                if (curC + cSpan > maxCols) { curC = 0; ++curR; }
                if (curR + rSpan > maxRows) break;
                if (!isOccupied(occ, maxCols, maxRows, curR, curC, rSpan, cSpan)) {
                    gp.items[i].col = curC; gp.items[i].row = curR;
                    markOccupied(occ, maxCols, curR, curC, rSpan, cSpan);
                    if (curR + rSpan > usedRows) usedRows = curR + rSpan;
                    curC += cSpan;
                    placed = true; break;
                }
                ++curC;
            }
        }
    }

    gp.numCols = usedCols;
    gp.numRows = usedRows;
    cache->entries[cache->cursor] = { parentIdx, innerW, widthDep, gp };
    cache->cursor = (cache->cursor + 1u) & (GridPlanCache::kSlots - 1u);
    return gp;
}

GridTrack trackAt(const GridTrack* arr, u8 count, u32 idx) {
    if (arr && idx < count) return arr[idx];
    return GridTrack::fr(1.0f);
}

void resolveTracks(NodeTree& tree, Arena& arena, const GridPlan& gp, bool isCols, const GridTrack* spec, u8 specCount, f32 avail, f32 gap, f32* outSizes) {
    u32 n = isCols ? gp.numCols : gp.numRows;
    if (n == 0) return;
    constexpr u32 kStack = 32;
    bool isFrStack[kStack];
    f32 frWtStack[kStack];
    f32 maxCapStack[kStack];
    bool* isFr = n <= kStack ? isFrStack : arena.allocArray<bool>(n);
    f32* frWt = n <= kStack ? frWtStack : arena.allocArray<f32>(n);
    f32* maxCap = n <= kStack ? maxCapStack : arena.allocArray<f32>(n);
    for (u32 i = 0; i < n; ++i) {
        GridTrack tr = spec && specCount > 0 ? trackAt(spec, specCount, i) : (isCols ? GridTrack::fr(1.0f) : GridTrack::autoTrack());
        outSizes[i] = 0.0f;
        isFr[i] = false;
        frWt[i] = 0.0f;
        maxCap[i] = 0.0f;
        if (tr.kind == TrackKind::Px) {
            outSizes[i] = tr.value;
        } else if (tr.kind == TrackKind::Pct) {
            outSizes[i] = avail > 0.0f ? avail * tr.value : 0.0f;
        } else if (tr.kind == TrackKind::Fr) {
            isFr[i] = true;
            frWt[i] = tr.value > 0.0f ? tr.value : 1.0f;
        } else if (tr.kind == TrackKind::MinMax) {
            outSizes[i] = tr.minV;
            if (tr.maxV > 0.0f) maxCap[i] = tr.maxV;
            else {
                isFr[i] = true;
                frWt[i] = tr.value > 0.0f ? tr.value : 1.0f;
            }
        }
    }

    for (u32 k = 0; k < gp.itemCount; ++k) {
        const GridItem& it = gp.items[k];
        const LayoutNode& ch = tree.get(it.node);
        u32 start = isCols ? it.col : it.row;
        u32 span = isCols ? it.cSpan : it.rSpan;
        f32 sz = isCols
            ? (ch.style.w.kind == SizeKind::Px ? ch.style.w.value : ch.fitW) + ch.style.margin.horiz()
            : (ch.style.h.kind == SizeKind::Px ? ch.style.h.value : ch.fitH) + ch.style.margin.vert();
        if (span == 1 && start < n) {
            GridTrack tr = spec && specCount > 0 ? trackAt(spec, specCount, start) : (isCols ? GridTrack::fr(1.0f) : GridTrack::autoTrack());
            if (tr.kind == TrackKind::Auto || (tr.kind == TrackKind::MinMax && tr.maxV > 0.0f)) {
                if (sz > outSizes[start]) outSizes[start] = sz;
                if (maxCap[start] > 0.0f && outSizes[start] > maxCap[start]) outSizes[start] = maxCap[start];
            } else if (isFr[start] && tr.kind == TrackKind::MinMax && tr.minV > outSizes[start]) {
                outSizes[start] = tr.minV;
            }
        }
    }

    if (isCols ? gp.hasColSpan : gp.hasRowSpan) {
        for (u32 k = 0; k < gp.itemCount; ++k) {
            const GridItem& it = gp.items[k];
            u32 start = isCols ? it.col : it.row;
            u32 span = isCols ? it.cSpan : it.rSpan;
            if (span <= 1) continue;
            const LayoutNode& ch = tree.get(it.node);
            f32 sz = isCols
                ? (ch.style.w.kind == SizeKind::Px ? ch.style.w.value : ch.fitW) + ch.style.margin.horiz()
                : (ch.style.h.kind == SizeKind::Px ? ch.style.h.value : ch.fitH) + ch.style.margin.vert();
            f32 cur = gap * static_cast<f32>(span - 1);
            u32 autoCnt = 0;
            for (u32 j = start; j < start + span && j < n; ++j) {
                cur += outSizes[j];
                if (!isFr[j]) {
                    GridTrack tr = spec && specCount > 0 ? trackAt(spec, specCount, j) : (isCols ? GridTrack::fr(1.0f) : GridTrack::autoTrack());
                    if (tr.kind == TrackKind::Auto) ++autoCnt;
                }
            }
            if (sz > cur && autoCnt > 0) {
                f32 add = (sz - cur) / static_cast<f32>(autoCnt);
                for (u32 j = start; j < start + span && j < n; ++j) {
                    GridTrack tr = spec && specCount > 0 ? trackAt(spec, specCount, j) : (isCols ? GridTrack::fr(1.0f) : GridTrack::autoTrack());
                    if (tr.kind == TrackKind::Auto) outSizes[j] += add;
                }
            }
        }
    }

    f32 gaps = n > 1 ? gap * static_cast<f32>(n - 1) : 0.0f;
    f32 fixedSum = 0.0f;
    f32 frSum = 0.0f;
    for (u32 i = 0; i < n; ++i) {
        if (isFr[i]) frSum += frWt[i];
        else fixedSum += outSizes[i];
    }
    f32 freeSpace = avail - fixedSum - gaps;
    if (freeSpace > 0.0f && frSum > 0.0f) {
        bool* frozen = arena.allocArray<bool>(n);
        for (u32 iter = 0; iter < n; ++iter) {
            f32 used = 0.0f, remFr = 0.0f;
            for (u32 i = 0; i < n; ++i) {
                if (!isFr[i]) continue;
                if (frozen[i]) used += outSizes[i];
                else remFr += frWt[i];
            }
            if (remFr <= 0.0f) break;
            f32 shareUnit = (freeSpace - used) / remFr;
            if (shareUnit < 0.0f) shareUnit = 0.0f;
            bool clamped = false;
            for (u32 i = 0; i < n; ++i) {
                if (!isFr[i] || frozen[i]) continue;
                f32 want = shareUnit * frWt[i];
                if (want < outSizes[i]) {
                    frozen[i] = true;
                    clamped = true;
                }
            }
            if (!clamped) {
                for (u32 i = 0; i < n; ++i) {
                    if (isFr[i] && !frozen[i]) outSizes[i] = shareUnit * frWt[i];
                }
                break;
            }
        }
    }
}

}

void measureGridWidths(NodeTree& tree, Arena& arena, u32 idx) {
    LayoutNode& n = tree.get(idx);
    const Style& st = n.style;
    f32 cGap = effColGap(st);
    f32 innerEst = st.w.kind == SizeKind::Px ? (st.w.value - st.pad.horiz() - st.border.l - st.border.r) : 0.0f;
    if (innerEst < 0.0f) innerEst = 0.0f;
    GridPlan gp = buildGridPlan(tree, arena, idx, innerEst);
    if (gp.itemCount == 0) {
        n.fitW = st.pad.horiz() + st.border.l + st.border.r;
        n.rectW = st.w.kind == SizeKind::Px ? clampDim(st.w.value, st.minW, st.maxW) : clampDim(n.fitW, st.minW, st.maxW);
        return;
    }
    f32* colW = arena.allocArray<f32>(gp.numCols);
    resolveTracks(tree, arena, gp, true, st.colTracks, st.colTrackCount, innerEst, cGap, colW);
    f32 totalW = gp.numCols > 1 ? cGap * static_cast<f32>(gp.numCols - 1) : 0.0f;
    for (u32 i = 0; i < gp.numCols; ++i) {
        f32 cw = colW[i];
        if (cw < st.gridMinColW) cw = st.gridMinColW;
        totalW += cw;
    }
    n.fitW = totalW + st.pad.horiz() + st.border.l + st.border.r;
    if (st.w.kind == SizeKind::Px) n.rectW = clampDim(st.w.value, st.minW, st.maxW);
    else { n.fitW = clampDim(n.fitW, st.minW, st.maxW); n.rectW = n.fitW; }
}

void measureGridHeights(NodeTree& tree, Arena& arena, u32 idx) {
    LayoutNode& n = tree.get(idx);
    const Style& st = n.style;
    f32 rGap = effRowGap(st);
    f32 innerW = n.rectW - st.pad.horiz() - st.border.l - st.border.r;
    if (innerW < 0.0f) innerW = 0.0f;
    f32 innerH = st.h.kind == SizeKind::Px ? (st.h.value - st.pad.vert() - st.border.t - st.border.b) : 0.0f;
    if (innerH < 0.0f) innerH = 0.0f;
    GridPlan gp = buildGridPlan(tree, arena, idx, innerW);
    if (gp.itemCount == 0) {
        n.fitH = st.pad.vert() + st.border.t + st.border.b;
        n.rectH = st.h.kind == SizeKind::Px ? clampDim(st.h.value, st.minH, st.maxH) : clampDim(n.fitH, st.minH, st.maxH);
        return;
    }
    f32* rowH = arena.allocArray<f32>(gp.numRows);
    resolveTracks(tree, arena, gp, false, st.rowTracks, st.rowTrackCount, innerH, rGap, rowH);
    f32 totalH = gp.numRows > 1 ? rGap * static_cast<f32>(gp.numRows - 1) : 0.0f;
    for (u32 i = 0; i < gp.numRows; ++i) totalH += rowH[i];
    n.fitH = totalH + st.pad.vert() + st.border.t + st.border.b;
    if (st.aspect > 0.001f && n.rectW > 0.0f && st.h.kind != SizeKind::Px) {
        n.fitH = clampDim(n.rectW / st.aspect, st.minH, st.maxH);
        n.rectH = n.fitH;
    } else if (st.h.kind == SizeKind::Px) {
        n.rectH = clampDim(st.h.value, st.minH, st.maxH);
    } else {
        n.fitH = clampDim(n.fitH, st.minH, st.maxH);
        n.rectH = n.fitH;
    }
}

void arrangeGridWidths(NodeTree& tree, Arena& arena, u32 idx, f32 innerX, f32 innerW) {
    LayoutNode& n = tree.get(idx);
    const Style& st = n.style;
    f32 cGap = effColGap(st);
    GridPlan gp = buildGridPlan(tree, arena, idx, innerW);
    if (gp.itemCount == 0) { n.contentW = st.pad.horiz(); return; }
    f32* colW = arena.allocArray<f32>(gp.numCols);
    f32* colX = arena.allocArray<f32>(gp.numCols);
    resolveTracks(tree, arena, gp, true, st.colTracks, st.colTrackCount, innerW, cGap, colW);
    f32 usedW = gp.numCols > 1 ? cGap * static_cast<f32>(gp.numCols - 1) : 0.0f;
    for (u32 i = 0; i < gp.numCols; ++i) usedW += colW[i];
    f32 startOff = 0.0f, stepGap = cGap;
    computeJustify(st.justify, innerW - usedW, gp.numCols, cGap, startOff, stepGap);
    f32 scrollX = st.scrollX ? n.scrollX : 0.0f;
    f32 cur = innerX + startOff - scrollX;
    for (u32 i = 0; i < gp.numCols; ++i) { colX[i] = cur; cur += colW[i] + stepGap; }
    for (u32 k = 0; k < gp.itemCount; ++k) {
        const GridItem& it = gp.items[k];
        const LayoutNode& ch = tree.get(it.node);
        f32 cellX = colX[it.col];
        f32 cellW = stepGap * static_cast<f32>(it.cSpan - 1);
        for (u32 j = it.col; j < it.col + it.cSpan && j < gp.numCols; ++j) cellW += colW[j];
        f32 mH = ch.style.margin.horiz();
        f32 cw = ch.style.w.kind == SizeKind::Px ? ch.style.w.value :
                 ch.style.w.kind == SizeKind::Pct ? cellW * ch.style.w.value : (cellW - mH);
        cw = clampDim(cw, ch.style.minW, ch.style.maxW);
        f32 cx = cellX + ch.style.margin.l;
        Align eff = resolveAlign(st.align, ch.style.selfAlign);
        if (ch.style.w.kind == SizeKind::Fit && ch.style.selfAlign != AlignSelf::Auto && eff != Align::Stretch) {
            cw = clampDim(ch.fitW, ch.style.minW, ch.style.maxW);
        }
        if (eff == Align::Center) cx = cellX + (cellW - cw) * 0.5f;
        else if (eff == Align::End) cx = cellX + cellW - cw - ch.style.margin.r;
        arrangeWidths(tree, arena, it.node, cx, cw);
    }
    n.contentW = usedW + st.pad.horiz();
}

void arrangeGridHeights(NodeTree& tree, Arena& arena, u32 idx, f32 innerY, f32 innerH) {
    LayoutNode& n = tree.get(idx);
    const Style& st = n.style;
    f32 rGap = effRowGap(st);
    f32 innerW = n.rectW - st.pad.horiz() - st.border.l - st.border.r;
    if (innerW < 0.0f) innerW = 0.0f;
    GridPlan gp = buildGridPlan(tree, arena, idx, innerW);
    if (gp.itemCount == 0) { n.contentH = st.pad.vert(); return; }
    f32* rowH = arena.allocArray<f32>(gp.numRows);
    f32* rowY = arena.allocArray<f32>(gp.numRows);
    resolveTracks(tree, arena, gp, false, st.rowTracks, st.rowTrackCount, innerH, rGap, rowH);
    f32 usedH = gp.numRows > 1 ? rGap * static_cast<f32>(gp.numRows - 1) : 0.0f;
    for (u32 i = 0; i < gp.numRows; ++i) usedH += rowH[i];
    f32 startOff = 0.0f, stepGap = rGap, extra = 0.0f;
    computeAlignContent(st.contentAlign, innerH - usedH, gp.numRows, rGap, startOff, stepGap, extra);
    f32 scrollY = st.scrollY ? n.scrollY : 0.0f;
    f32 cur = innerY + startOff - scrollY;
    for (u32 i = 0; i < gp.numRows; ++i) { rowY[i] = cur; cur += rowH[i] + extra + stepGap; }
    for (u32 k = 0; k < gp.itemCount; ++k) {
        const GridItem& it = gp.items[k];
        const LayoutNode& ch = tree.get(it.node);
        f32 cellY = rowY[it.row];
        f32 cellH = stepGap * static_cast<f32>(it.rSpan - 1);
        for (u32 j = it.row; j < it.row + it.rSpan && j < gp.numRows; ++j) cellH += rowH[j] + extra;
        f32 mV = ch.style.margin.vert();
        Align eff = resolveAlign(st.align, ch.style.selfAlign);
        f32 chH = ch.fitH;
        if (ch.style.h.kind == SizeKind::Px) chH = ch.style.h.value;
        else if (ch.style.h.kind == SizeKind::Pct) chH = cellH * ch.style.h.value;
        else if (ch.style.h.kind == SizeKind::Grow || eff == Align::Stretch) chH = cellH - mV;
        chH = clampDim(chH, ch.style.minH, ch.style.maxH);
        f32 cy = cellY + ch.style.margin.t;
        if (eff == Align::Center) cy = cellY + (cellH - chH) * 0.5f;
        else if (eff == Align::End) cy = cellY + cellH - chH - ch.style.margin.b;
        arrangeHeights(tree, arena, it.node, cy, chH);
    }
    n.contentH = usedH + st.pad.vert();
}

}

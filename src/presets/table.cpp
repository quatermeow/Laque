#include <kit.h>
#include <algorithm>

namespace laque {

void table(Context& ui, Str key, Span<const TableColumn> cols, i32 rowCount, f32 rowH,
    const Style& style, TableState& state,
    const std::function<void(i32 row, i32 col, Rect cellRect)>& cellFn) {
    state.sortChanged = false;
    state.rowActivated = false;
    if (cols.count == 0) return;
    const Theme& t = ui.theme();
    Id base = ui.makeId(key);

    if (state.widths.size() != cols.count) {
        state.widths.resize(cols.count);
        for (u32 i = 0; i < cols.count; ++i) state.widths[i] = cols[i].width;
    }
    if (state.colOrder.size() != cols.count) {
        state.colOrder.resize(cols.count);
        for (u32 i = 0; i < cols.count; ++i) state.colOrder[i] = static_cast<i32>(i);
    }
    if (state.hidden.size() != cols.count) {
        state.hidden.assign(cols.count, false);
    }

    if (state.resizingCol >= 0 && state.resizingCol < static_cast<i32>(cols.count)) {
        if (ui.mouseDown(MouseBtn::Left)) {
            f32 nw = state.resizeStartW + (ui.mousePos().x - state.resizeStartMouseX);
            state.widths[static_cast<size_t>(state.resizingCol)] = std::max(44.0f, nw);
            ui.requestRedraw();
        } else {
            state.resizingCol = -1;
        }
    }
    if (!ui.mouseDown(MouseBtn::Left)) state.draggingCol = -1;

    std::vector<i32> visOrder;
    visOrder.reserve(cols.count);
    for (i32 ci : state.colOrder) {
        if (ci >= 0 && ci < static_cast<i32>(cols.count) && !state.hidden[static_cast<size_t>(ci)]) {
            visOrder.push_back(ci);
        }
    }
    i32 frozen = clampf(static_cast<f32>(state.frozenCols), 0.0f, static_cast<f32>(visOrder.size())) >= 0.0f
        ? std::min(state.frozenCols, static_cast<i32>(visOrder.size())) : 0;

    Style root = style;
    root.dir = Dir::Col;
    if (!root.bg.visible() && root.grad.kind == GradKind::None) root.fill(t.dark ? Color::hex(0x0E1117) : Color::white());
    if (!root.radius.any()) root.round(10.0f);
    if (!root.border.any()) root.bdr(1.0f, t.border);
    root.clip = true;

    ui.col(base, root, [&] {
        Id hdrId = hashCombine(base, hashId("hdr"));
        Response hdrResp = ui.row(hdrId, Style{}.wPct(1.0f).height(32.0f).fixed()
            .fill(t.surfaceAlt).bdr(Border::bottom(1.0f, t.borderStrong)).clickable(Cursor::Arrow), [&] {
            for (u32 vi = 0; vi < static_cast<u32>(visOrder.size()); ++vi) {
                i32 c = visOrder[vi];
                const TableColumn& col = cols[static_cast<u32>(c)];
                Id cid = hashInt(hashCombine(base, hashId("ch")), static_cast<u64>(c + 1));
                Id rszId = hashCombine(cid, hashId("rsz"));
                bool sorted = (state.sortCol == c);
                bool isFrozenEdge = (frozen > 0 && static_cast<i32>(vi + 1) == frozen);
                f32 hv = ui.hoverAnim(cid);
                Style cs = Style{}.height(32.0f).padTRBL(0.0f, 12.0f, 0.0f, 10.0f).spaced(5.0f).alignMid()
                    .fill(sorted ? t.accentSoft.withAlpha(0.6f) : t.hoverBg.withAlpha(hv * 0.65f))
                    .bdr(isFrozenEdge ? Border::right(2.0f, t.accent.withAlpha(0.65f))
                        : (vi + 1 < visOrder.size() ? Border::right(1.0f, t.border.withAlpha(0.5f)) : Border{}))
                    .clipped();
                if (col.grow > 0.0f && state.resizingCol != c) cs.growW(col.grow);
                else cs.width(state.widths[static_cast<size_t>(c)]).fixed();
                if (col.align == TextAlign::Right) cs.justify = Justify::End;
                else if (col.align == TextAlign::Center) cs.justify = Justify::Center;
                if (col.sortable) cs.clickable();

                Response r = ui.row(cid, cs, [&] {
                    ui.text(col.title, TextStyle{}.sz(11.5f).wt(Weight::SemiBold)
                        .col(sorted ? t.accent : t.muted).trim());
                    if (sorted) {
                        ui.icon(state.sortAsc ? Icon::ChevronUp : Icon::ChevronDown, 10.5f, t.accent);
                    }
                    Response rr = ui.box(rszId, Style{}.size(7.0f, 32.0f).pinRight(0.0f).pinTop(0.0f).clickable(Cursor::ResizeEW));
                    if (rr.pressed && ui.mouseClicked(MouseBtn::Left)) {
                        state.resizingCol = c;
                        state.resizeStartMouseX = ui.mousePos().x;
                        state.resizeStartW = ui.prevRect(cid).w > 20.0f ? ui.prevRect(cid).w : state.widths[static_cast<size_t>(c)];
                    }
                });
                if (col.sortable && r.clicked && state.resizingCol < 0 && state.draggingCol < 0) {
                    if (state.sortCol == c) state.sortAsc = !state.sortAsc;
                    else { state.sortCol = c; state.sortAsc = true; }
                    state.sortChanged = true;
                }
                if (r.rightClicked) {
                    state.colMenuOpen = true;
                    state.colMenuPos = ui.mousePos();
                }
                if (r.pressed && state.resizingCol < 0 && ui.mouseDown(MouseBtn::Left)) {
                    Vec2 d = ui.mouseDelta();
                    if (state.draggingCol < 0 && d.x * d.x > 16.0f) state.draggingCol = static_cast<i32>(vi);
                }
                if (state.draggingCol >= 0 && state.draggingCol != static_cast<i32>(vi) && r.hovered && ui.mouseDown(MouseBtn::Left)) {
                    i32 srcCol = visOrder[static_cast<size_t>(state.draggingCol)];
                    auto itA = std::find(state.colOrder.begin(), state.colOrder.end(), srcCol);
                    auto itB = std::find(state.colOrder.begin(), state.colOrder.end(), c);
                    if (itA != state.colOrder.end() && itB != state.colOrder.end()) std::swap(*itA, *itB);
                    state.draggingCol = static_cast<i32>(vi);
                }
            }
        });
        if (hdrResp.rightClicked) {
            state.colMenuOpen = true;
            state.colMenuPos = ui.mousePos();
        }

        Id listId = hashCombine(base, hashId("rows"));
        ui.virtualList(listId, rowCount, rowH, Style{}.grow().wPct(1.0f), [&](i32 row) {
            Id rid = hashInt(listId, static_cast<u64>(row + 1));
            bool sel = (state.selectedRow == row);
            f32 hv = ui.hoverAnim(rid);
            Color bg = sel ? t.accentSoft
                : Color::lerpOklab((row % 2 == 1) ? (t.dark ? Color::rgba(255, 255, 255, 5) : Color::rgba(0, 0, 0, 6)) : Color::transparent(),
                    t.hoverBg, hv * 0.75f);
            Response rr = ui.row(rid, Style{}.wPct(1.0f).height(rowH).fixed()
                .fill(bg).bdr(Border::bottom(1.0f, t.border.withAlpha(0.32f))).clickable(Cursor::Arrow), [&] {
                for (u32 vi = 0; vi < static_cast<u32>(visOrder.size()); ++vi) {
                    i32 c = visOrder[vi];
                    const TableColumn& col = cols[static_cast<u32>(c)];
                    Id cellId = hashCombine(rid, static_cast<u64>(c + 1));
                    bool isFrozenEdge = (frozen > 0 && static_cast<i32>(vi + 1) == frozen);
                    Style cs = Style{}.height(rowH).padXY(10.0f, 0.0f).alignMid().clipped();
                    if (isFrozenEdge) cs.bdr(Border::right(2.0f, t.accent.withAlpha(0.45f)));
                    if (col.grow > 0.0f) cs.growW(col.grow);
                    else cs.width(state.widths[static_cast<size_t>(c)]).fixed();
                    if (col.align == TextAlign::Right) cs.justify = Justify::End;
                    else if (col.align == TextAlign::Center) cs.justify = Justify::Center;
                    Rect cr = ui.prevRect(cellId);
                    ui.row(cellId, cs, [&] {
                        if (cellFn) cellFn(row, c, cr);
                    });
                }
            });
            if (rr.clicked) state.selectedRow = row;
            if (rr.doubleClicked) {
                state.selectedRow = row;
                state.rowActivated = true;
            }
        });
    });

    if (state.colMenuOpen) {
        contextMenu(ui, hashCombine(base, hashId("cmenu")), state.colMenuOpen, state.colMenuPos, [&] {
            for (u32 c = 0; c < cols.count; ++c) {
                bool vis = !state.hidden[c];
                if (menuItem(ui, cols[c].title, vis ? "ON" : "OFF", vis ? Icon::Check : Icon::None)) {
                    state.hidden[c] = vis;
                }
            }
            menuSeparator(ui);
            if (menuItem(ui, "Reset columns", {}, Icon::Refresh)) {
                for (u32 i = 0; i < cols.count; ++i) {
                    state.colOrder[i] = static_cast<i32>(i);
                    state.hidden[i] = false;
                    state.widths[i] = cols[i].width;
                }
                state.colMenuOpen = false;
            }
        });
    }
}

}

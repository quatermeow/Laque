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

    Style root = style;
    root.dir = Dir::Col;
    if (!root.bg.visible() && root.grad.kind == GradKind::None) root.fill(t.dark ? Color::hex(0x0E1117) : Color::white());
    if (!root.radius.any()) root.round(10.0f);
    if (!root.border.any()) root.bdr(1.0f, t.border);
    root.clip = true;

    ui.col(base, root, [&] {
        ui.row(hashCombine(base, hashId("hdr")), Style{}.wPct(1.0f).height(32.0f).fixed()
            .fill(t.surfaceAlt).bdr(Border::bottom(1.0f, t.borderStrong)), [&] {
            for (u32 c = 0; c < cols.count; ++c) {
                const TableColumn& col = cols[c];
                Id cid = hashInt(hashCombine(base, hashId("ch")), c + 1);
                bool sorted = (state.sortCol == static_cast<i32>(c));
                f32 hv = ui.hoverAnim(cid);
                Style cs = Style{}.height(32.0f).padXY(10.0f, 0.0f).spaced(5.0f).alignMid()
                    .fill(sorted ? t.accentSoft.withAlpha(0.6f) : t.hoverBg.withAlpha(hv * 0.65f))
                    .bdr(c + 1 < cols.count ? Border::right(1.0f, t.border.withAlpha(0.5f)) : Border{})
                    .clipped();
                if (col.grow > 0.0f) cs.growW(col.grow);
                else cs.width(state.widths[c]).fixed();
                if (col.align == TextAlign::Right) cs.justify = Justify::End;
                else if (col.align == TextAlign::Center) cs.justify = Justify::Center;
                if (col.sortable) cs.clickable();

                Response r = ui.row(cid, cs, [&] {
                    ui.text(col.title, TextStyle{}.sz(11.5f).wt(Weight::SemiBold)
                        .col(sorted ? t.accent : t.muted).trim());
                    if (sorted) {
                        ui.icon(state.sortAsc ? Icon::ChevronUp : Icon::ChevronDown, 10.5f, t.accent);
                    }
                });
                if (col.sortable && r.clicked) {
                    if (state.sortCol == static_cast<i32>(c)) state.sortAsc = !state.sortAsc;
                    else {
                        state.sortCol = static_cast<i32>(c);
                        state.sortAsc = true;
                    }
                    state.sortChanged = true;
                }
            }
        });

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
                for (u32 c = 0; c < cols.count; ++c) {
                    const TableColumn& col = cols[c];
                    Id cellId = hashCombine(rid, static_cast<u64>(c + 1));
                    Style cs = Style{}.height(rowH).padXY(10.0f, 0.0f).alignMid().clipped();
                    if (col.grow > 0.0f) cs.growW(col.grow);
                    else cs.width(state.widths[c]).fixed();
                    if (col.align == TextAlign::Right) cs.justify = Justify::End;
                    else if (col.align == TextAlign::Center) cs.justify = Justify::Center;
                    Rect cr = ui.prevRect(cellId);
                    ui.row(cellId, cs, [&] {
                        if (cellFn) cellFn(row, static_cast<i32>(c), cr);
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
}

}

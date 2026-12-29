#include <tools.h>
#include <algorithm>
#include <cstdio>

namespace laque {

namespace {

i32 daysInMonth(i32 y, i32 m) {
    static const i32 kDays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) return 29;
    return kDays[std::clamp(m - 1, 0, 11)];
}

i32 firstWeekday(i32 y, i32 m) {
    static const i32 t[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    if (m < 3) --y;
    i32 dow = (y + y / 4 - y / 100 + y / 400 + t[m - 1] + 1) % 7;
    return (dow + 6) % 7;
}

}

bool calendar(Context& ui, Str key, DateValue& date, f32 width) {
    const Theme& t = ui.theme();
    Id base = ui.makeId(key);
    bool changed = false;
    static const char* kMonths[12] = {
        "January", "February", "March", "April", "May", "June",
        "July", "August", "September", "October", "November", "December",
    };
    static const char* kDow[7] = { "Mo", "Tu", "We", "Th", "Fr", "Sa", "Su" };

    date.month = std::clamp(date.month, 1, 12);
    i32 dim = daysInMonth(date.year, date.month);
    date.day = std::clamp(date.day, 1, dim);
    i32 startDow = firstWeekday(date.year, date.month);
    char hdr[48];
    std::snprintf(hdr, sizeof(hdr), "%s %d", kMonths[date.month - 1], date.year);

    ui.col(base, Style{}.width(width).padAll(10.0f).spaced(8.0f).round(10.0f)
        .fill(t.surface).bdr(1.0f, t.border), [&] {
        ui.row(Style{}.growW().between().alignMid(), [&] {
            if (iconButton(ui, hashCombine(base, hashId("prev")), Icon::CaretLeft, 24.0f, 12.0f).clicked) {
                if (--date.month < 1) { date.month = 12; --date.year; }
                changed = true;
            }
            ui.text(hdr, TextStyle{}.sz(12.5f).wt(Weight::SemiBold).col(t.text));
            if (iconButton(ui, hashCombine(base, hashId("next")), Icon::CaretRight, 24.0f, 12.0f).clicked) {
                if (++date.month > 12) { date.month = 1; ++date.year; }
                changed = true;
            }
        });
        ui.box(Style{}.growW().grid(7).gaps(4.0f, 2.0f), [&] {
            for (int d = 0; d < 7; ++d) {
                ui.row(Style{}.height(20.0f).center(), [&] {
                    ui.text(kDow[d], TextStyle{}.sz(10.5f).col(t.subtle));
                });
            }
            for (int i = 0; i < startDow; ++i) ui.box(Style{}.height(26.0f));
            for (int day = 1; day <= dim; ++day) {
                Id did = hashInt(hashCombine(base, hashId("d")), static_cast<u64>(day));
                bool sel = (date.day == day);
                f32 hv = ui.hoverAnim(did);
                char num[16];
                std::snprintf(num, sizeof(num), "%d", day);
                Response r = ui.row(did, Style{}.height(26.0f).center().round(5.0f)
                    .fill(sel ? t.accent : t.hoverBg.withAlpha(hv)).clickable(), [&] {
                    ui.text(num, TextStyle{}.sz(11.5f).wt(sel ? Weight::SemiBold : Weight::Regular)
                        .col(sel ? t.accentText : t.text));
                });
                if (r.clicked) {
                    date.day = day;
                    changed = true;
                }
            }
        });
    });
    return changed;
}

bool datePicker(Context& ui, Str key, DateValue& date, f32 width) {
    const Theme& t = ui.theme();
    Id base = ui.makeId(key);
    std::string stKey = "dp_" + std::string(key);
    bool open = ui.stateStore().getBool(stKey, false);
    char label[32];
    std::snprintf(label, sizeof(label), "%04d-%02d-%02d", date.year, date.month, date.day);

    Response r = ui.row(base, Style{}.width(width).height(28.0f).padXY(10.0f, 0.0f).between().alignMid()
        .round(6.0f).fill(t.dark ? Color::rgba(0, 0, 0, 74) : Color::white()).bdr(1.0f, open ? t.accent : t.border).clickable(), [&] {
        ui.text(label, TextStyle{}.mono().sz(12.0f).col(t.text));
        ui.icon(Icon::ChevronDown, 11.0f, t.muted);
    });
    if (r.clicked) open = !open;

    bool changed = false;
    if (open) {
        PopupOpts opts{};
        opts.width = 256.0f;
        opts.estHeight = 250.0f;
        opts.pad = 0.0f;
        popup(ui, hashCombine(base, hashId("pop")), ui.prevRect(base), open, opts, [&] {
            std::string calKey = std::string(key) + "_cal";
            if (calendar(ui, calKey, date, 256.0f)) {
                changed = true;
                open = false;
            }
        });
    }
    ui.stateStore().setBool(stKey, open);
    return changed;
}

bool colorPalette(Context& ui, Str key, Color& selected, Span<const Color> swatches, f32 swatchSize, i32 cols) {
    if (swatches.count == 0 || cols < 1) return false;
    const Theme& t = ui.theme();
    Id base = ui.makeId(key);
    bool changed = false;
    u32 selPack = selected.pack();
    f32 gridW = static_cast<f32>(cols) * swatchSize + static_cast<f32>(cols - 1) * 6.0f;
    ui.box(base, Style{}.width(gridW).fixed().grid(static_cast<u8>(cols)).gaps(6.0f, 6.0f), [&] {
        for (u32 i = 0; i < swatches.count; ++i) {
            Id sid = hashInt(base, i + 1);
            bool act = (swatches[i].pack() == selPack);
            Response r = ui.box(sid, Style{}.size(swatchSize, swatchSize).round(5.0f)
                .fill(swatches[i]).bdr(act ? 2.0f : 1.0f, act ? t.text : Color::black(0.28f)).clickable());
            if (r.clicked) {
                selected = swatches[i];
                changed = true;
            }
        }
    });
    return changed;
}

bool treeSelect(Context& ui, Str key, Id& selectedId, Span<const TreeItem> items, f32 width) {
    const Theme& t = ui.theme();
    Id base = ui.makeId(key);
    std::string stKey = "ts_" + std::string(key);
    bool open = ui.stateStore().getBool(stKey, false);
    Str curLabel = "Select...";
    for (u32 i = 0; i < items.count; ++i) {
        if (items[i].id == selectedId) { curLabel = items[i].label; break; }
    }
    Response r = ui.row(base, Style{}.width(width).height(28.0f).padXY(10.0f, 0.0f).between().alignMid()
        .round(6.0f).fill(t.dark ? Color::rgba(0, 0, 0, 74) : Color::white()).bdr(1.0f, open ? t.accent : t.border).clickable(), [&] {
        ui.text(curLabel, TextStyle{}.sz(12.0f).col(t.text).trim());
        ui.icon(open ? Icon::ChevronDown : Icon::ChevronRight, 11.0f, t.muted);
    });
    if (r.clicked) open = !open;

    bool changed = false;
    if (open) {
        PopupOpts opts{};
        opts.width = width;
        opts.estHeight = 200.0f;
        popup(ui, hashCombine(base, hashId("pop")), ui.prevRect(base), open, opts, [&] {
            for (u32 i = 0; i < items.count; ++i) {
                Id rid = hashInt(hashCombine(base, hashId("r")), i + 1);
                bool act = (items[i].id == selectedId);
                Response rr = ui.row(rid, Style{}.growW().height(24.0f).padXY(8.0f, 0.0f).spaced(6.0f).alignMid()
                    .round(5.0f).fill(act ? t.accentSoft : Color::transparent()).clickable(), [&] {
                    ui.icon(items[i].icon, 12.0f, act ? t.accent : t.muted);
                    ui.text(items[i].label, TextStyle{}.sz(12.0f).col(act ? t.text : t.muted).trim());
                });
                if (rr.clicked) {
                    selectedId = items[i].id;
                    changed = true;
                    open = false;
                }
            }
        });
    }
    ui.stateStore().setBool(stKey, open);
    return changed;
}

}

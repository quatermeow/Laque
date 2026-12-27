#include <kit.h>
#include <algorithm>
#include <vector>

namespace laque {

i32 commandPalette(Context& ui, Str key, CommandPaletteState& state, Span<const CommandItem> items) {
    Id base = ui.makeId(key);
    f32 p = ui.anim(hashCombine(base, hashId("cpA")), state.open ? 1.0f : 0.0f, AnimSpec::snappy());
    if (!state.open && p <= 0.02f) return -1;

    if (state.open && ui.keyPressed(Key::Escape)) {
        state.open = false;
        ui.clearFocus();
        return -1;
    }

    struct Ranked {
        i32 idx = -1;
        i32 score = 0;
    };
    std::vector<Ranked> ranked;
    ranked.reserve(items.count);
    for (u32 i = 0; i < items.count; ++i) {
        i32 s = fuzzyScore(state.query, items[i].title);
        if (s < 0 && !items[i].category.empty()) {
            i32 cs = fuzzyScore(state.query, items[i].category);
            if (cs >= 0) s = cs / 2;
        }
        if (s >= 0) ranked.push_back({ static_cast<i32>(i), s });
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const Ranked& a, const Ranked& b) {
        return a.score > b.score;
    });

    if (ranked.empty()) state.cursor = 0;
    else if (state.cursor >= static_cast<i32>(ranked.size())) state.cursor = static_cast<i32>(ranked.size()) - 1;
    if (state.cursor < 0) state.cursor = 0;

    i32 chosen = -1;
    if (state.open && !ranked.empty()) {
        if (ui.keyPressed(Key::Down)) state.cursor = (state.cursor + 1) % static_cast<i32>(ranked.size());
        if (ui.keyPressed(Key::Up)) state.cursor = (state.cursor + static_cast<i32>(ranked.size()) - 1) % static_cast<i32>(ranked.size());
        if (ui.keyPressed(Key::Enter)) {
            chosen = ranked[static_cast<size_t>(state.cursor)].idx;
            state.open = false;
            state.query.clear();
            ui.clearFocus();
        }
    }

    const Theme& t = ui.theme();
    bool dismiss = false;
    ui.overlay(5, Color::black(0.50f * p), [&] {
        ui.col(Style{}.grow().alignMid().padTRBL(92.0f, 0.0f, 0.0f, 0.0f), [&] {
            f32 sc = lerpf(0.96f, 1.0f, p);
            ui.col(hashCombine(base, hashId("card")), Style{}.width(540.0f).round(14.0f)
                .glassBlur(24.0f, 1.22f, 0.006f)
                .fill(t.elevated.withAlpha(t.dark ? 0.90f : 0.98f))
                .bdr(1.0f, t.borderStrong).rim(t.rim)
                .shd(Shadow::soft(42.0f, 0.62f))
                .scaled(sc).alpha(p).clipped().clickable(Cursor::Arrow), [&] {
                ui.row(Style{}.wPct(1.0f).height(50.0f).padXY(16.0f, 0.0f).spaced(10.0f).alignMid()
                    .bdr(Border::bottom(1.0f, t.border)), [&] {
                    ui.icon(Icon::Search, 16.0f, t.accent);
                    input(ui, hashCombine(base, hashId("q")), state.query, InputStyle{
                        .placeholder = "Type a command or search...",
                        .h = 34.0f,
                        .fontSize = 14.0f,
                        .padX = 4.0f,
                        .bg = Color::transparent(),
                        .border = Color::transparent(),
                        .focusOnMount = state.focusReq,
                    });
                    state.focusReq = false;
                    kbd(ui, "Esc");
                });

                ui.scroll(hashCombine(base, hashId("list")), Style{}.wPct(1.0f).maxSize(540.0f, 360.0f).padAll(8.0f).spaced(2.0f), [&] {
                    if (ranked.empty()) {
                        ui.row(Style{}.wPct(1.0f).height(64.0f).center(), [&] {
                            ui.text("No matching commands", TextStyle{}.sz(13.0f).col(t.subtle));
                        });
                    } else {
                        for (size_t i = 0; i < ranked.size(); ++i) {
                            const CommandItem& it = items[static_cast<u32>(ranked[i].idx)];
                            bool active = (static_cast<i32>(i) == state.cursor);
                            Id rid = hashInt(hashCombine(base, hashId("it")), static_cast<u64>(i + 1));
                            f32 hv = ui.hoverAnim(rid);
                            Color ac = it.accent.visible() ? it.accent : t.accent;
                            Response r = ui.row(rid, Style{}.wPct(1.0f).height(38.0f).padXY(12.0f, 0.0f).between().alignMid()
                                .round(8.0f)
                                .fill(active ? t.accentSoft : t.hoverBg.withAlpha(hv * 0.7f))
                                .clickable(), [&] {
                                ui.row(Style{}.spaced(10.0f).alignMid(), [&] {
                                    ui.icon(it.icon, 14.5f, active ? ac : t.muted);
                                    ui.text(it.title, TextStyle{}.sz(13.0f).wt(active ? Weight::SemiBold : Weight::Regular)
                                        .col(active ? t.text : t.text.mulAlpha(0.92f)));
                                    if (!it.category.empty()) {
                                        ui.text(it.category, TextStyle{}.sz(11.5f).col(t.subtle));
                                    }
                                });
                                if (!it.shortcut.empty()) {
                                    kbd(ui, it.shortcut);
                                }
                            });
                            if (r.hovered) state.cursor = static_cast<i32>(i);
                            if (r.clicked) {
                                chosen = ranked[i].idx;
                                state.open = false;
                                state.query.clear();
                                ui.clearFocus();
                            }
                        }
                    }
                });
            });
        });
    }, &dismiss);
    if (dismiss) {
        state.open = false;
        ui.clearFocus();
    }
    return chosen;
}

}

#include "core/flatmap.h"
#include <widgets.h>
#include <algorithm>
#include <cmath>

namespace laque {

namespace {

struct WinDrag {
    Vec2 startMouse = {};
    Rect startRect = {};
    i32 mode = 0;
};

FlatMap<WinDrag>& winDragMap() {
    static FlatMap<WinDrag> map;
    return map;
}

}

bool floatingWindow(Context& ui, Id id, WindowState& state, const WindowOpts& opts, const Context::Fn& body) {
    if (!state.open) return false;
    const Theme& t = ui.theme();
    Vec2 vp = ui.viewport();

    f32 titleH = opts.showTitlebar ? 30.0f : 0.0f;
    f32 visH = state.collapsed ? titleH : state.rect.h;
    state.rect.w = clampf(state.rect.w, opts.minSize.x, opts.maxSize.x);
    state.rect.h = clampf(state.rect.h, opts.minSize.y, opts.maxSize.y);
    state.rect.x = clampf(state.rect.x, 4.0f, std::max(4.0f, vp.x - state.rect.w - 4.0f));
    state.rect.y = clampf(state.rect.y, 4.0f, std::max(4.0f, vp.y - visH - 4.0f));

    Color bg = opts.bg.visible() ? opts.bg : (opts.useGlass ? opts.glass.tint : t.elevated.withAlpha(t.dark ? 0.96f : 0.98f));
    Color bdr = opts.border.visible() ? opts.border : t.borderStrong;

    Style winSt = Style{}.size(state.rect.w, visH).absolute(state.rect.x, state.rect.y, state.layer)
        .round(opts.radius).bdr(1.0f, bdr).clipped()
        .shd(Shadow::drop(0.0f, 14.0f, 34.0f, -6.0f, Color::black(t.dark ? 0.60f : 0.16f)))
        .rim(t.rim);
    if (opts.useGlass) winSt.glass(opts.glass);
    else winSt.fill(bg);
    if (opts.useGlow) winSt.glow(opts.glow);

    ui.col(id, winSt, [&] {
        if (opts.showTitlebar) {
            Id barId = hashCombine(id, hashId("wbar"));
            WinDrag& wd = winDragMap().getOrInsert(barId);
            Response br = ui.row(barId, Style{}.wPct(1.0f).height(titleH).padXY(10.0f, 0.0f).between().alignMid()
                .fill(t.dark ? Color::rgba(255, 255, 255, 10) : Color::rgba(15, 23, 42, 8))
                .bdr(state.collapsed ? Border{} : Border::bottom(1.0f, t.border))
                .clickable(opts.movable ? Cursor::Hand : Cursor::Arrow), [&] {
                ui.row(Style{}.spaced(7.0f).alignMid(), [&] {
                    if (opts.icon != Icon::None) ui.icon(opts.icon, 13.5f, t.accent);
                    ui.text(opts.title, TextStyle{}.sz(12.0f).wt(Weight::SemiBold).col(t.text).trim());
                });
                ui.row(Style{}.spaced(2.0f).alignMid(), [&] {
                    if (opts.collapsible) {
                        if (iconButton(ui, hashCombine(id, hashId("wcol")), state.collapsed ? Icon::ChevronRight : Icon::ChevronDown, 20.0f, 11.5f, false, t.muted, 4.0f).clicked) {
                            state.collapsed = !state.collapsed;
                        }
                    }
                    if (opts.closable) {
                        if (iconButton(ui, hashCombine(id, hashId("wcls")), Icon::Close, 20.0f, 11.5f, false, t.muted, 4.0f).clicked) {
                            state.open = false;
                        }
                    }
                });
            });
            if (opts.collapsible && br.doubleClicked) state.collapsed = !state.collapsed;
            if (opts.movable) {
                if (br.pressed && ui.mouseClicked(MouseBtn::Left)) {
                    wd.startMouse = ui.mousePos();
                    wd.startRect = state.rect;
                    wd.mode = 1;
                }
                if (br.pressed && ui.mouseDown(MouseBtn::Left) && wd.mode == 1) {
                    Vec2 d = ui.mousePos() - wd.startMouse;
                    state.rect.x = clampf(wd.startRect.x + d.x, 4.0f, std::max(4.0f, vp.x - state.rect.w - 4.0f));
                    state.rect.y = clampf(wd.startRect.y + d.y, 4.0f, std::max(4.0f, vp.y - visH - 4.0f));
                    ui.requestRedraw();
                } else if (!ui.mouseDown(MouseBtn::Left)) {
                    wd.mode = 0;
                }
            }
        }
        if (!state.collapsed) {
            ui.col(Style{}.grow().wPct(1.0f).padAll(10.0f).spaced(8.0f).clipped(), [&] {
                if (body) body();
            });
        }
    });

    if (opts.resizable && !state.collapsed) {
        Id gripId = hashCombine(id, hashId("wgrip"));
        Rect gr{ state.rect.right() - 14.0f, state.rect.bottom() - 14.0f, 14.0f, 14.0f };
        Response grs = ui.hit(gripId, gr, Cursor::ResizeNWSE, false, state.layer);
        WinDrag& gd = winDragMap().getOrInsert(gripId);
        if (grs.pressed && ui.mouseClicked(MouseBtn::Left)) {
            gd.startMouse = ui.mousePos();
            gd.startRect = state.rect;
            gd.mode = 2;
        }
        if (grs.pressed && ui.mouseDown(MouseBtn::Left) && gd.mode == 2) {
            Vec2 d = ui.mousePos() - gd.startMouse;
            state.rect.w = clampf(gd.startRect.w + d.x, opts.minSize.x, opts.maxSize.x);
            state.rect.h = clampf(gd.startRect.h + d.y, opts.minSize.y, opts.maxSize.y);
            ui.requestRedraw();
        } else if (!ui.mouseDown(MouseBtn::Left)) {
            gd.mode = 0;
        }
        ui.emitLine({ gr.x + 5.0f, gr.bottom() - 3.0f }, { gr.right() - 3.0f, gr.y + 5.0f }, 1.2f, t.muted.mulAlpha(0.55f), {}, {}, state.layer);
        ui.emitLine({ gr.x + 9.0f, gr.bottom() - 3.0f }, { gr.right() - 3.0f, gr.y + 9.0f }, 1.2f, t.muted.mulAlpha(0.55f), {}, {}, state.layer);
    }
    return state.open;
}

bool floatingWindow(Context& ui, Str key, WindowState& state, const WindowOpts& opts, const Context::Fn& body) {
    return floatingWindow(ui, ui.makeId(key), state, opts, body);
}

}

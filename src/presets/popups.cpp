#include "ui/internal.h"
#include <widgets.h>
#include <cstdio>

namespace laque {

namespace {

FlatMap<u8>& popupOpenMap() {
    static FlatMap<u8> map;
    return map;
}

Id& activePopupId() {
    static Id active = kNoId;
    return active;
}

bool& activeMenuHoveredFlag() {
    static bool flag = false;
    return flag;
}

void drawPopupFrame(Context& ui, Id id, f32 x, f32 y, f32 w, f32 animT, const Context::Fn& body, Color customBg = Color::transparent()) {
    const Theme& t = ui.theme();
    f32 offY = (1.0f - animT) * -4.0f;
    Color bg = customBg.visible() ? customBg : t.elevated.withAlpha(t.dark ? 0.94f : 0.97f);

    ui.col(id, Style{}.width(w).padAll(4.0f).spaced(1.0f)
        .absolute(x, y + offY, 4)
        .fill(bg).round(8.0f)
        .bdr(1.0f, t.borderStrong)
        .shd(Shadow::drop(0.0f, 10.0f, 28.0f, -4.0f, Color::black(t.dark ? 0.56f : 0.14f)))
        .rim(t.rim)
        .glassBlur(16.0f)
        .clipped()
        .alpha(clampf(animT, 0.0f, 1.0f))
        .clickable(Cursor::Arrow), body);
}

}

bool combo(Context& ui, Id id, i32& selected, Span<const Str> items, const ComboStyle& style) {
    const Theme& t = ui.theme();
    u8& isOpen = popupOpenMap().getOrInsert(id);
    if (isOpen && activePopupId() != id) isOpen = 0;

    f32 hv = ui.hoverAnim(id);
    Str cur = (selected >= 0 && selected < static_cast<i32>(items.count)) ? items[selected] : Str{};

    Color baseBg = style.bg.visible() ? style.bg : (t.dark ? Color::rgba(0, 0, 0, 76) : Color::white());
    Color hovBg = style.hoverBg.visible() ? style.hoverBg : (t.dark ? t.surface : Color::hex(0xF8F8F6));
    Color bdrCol = style.border.visible() ? style.border : (isOpen ? t.borderStrong : Color::lerpOklab(t.border, t.borderStrong, hv));
    Color fgCol = style.text.visible() ? style.text : t.text;
    Color carCol = style.caretColor.visible() ? style.caretColor : t.subtle;

    Response r = ui.row(id, Style{}.growW().height(style.h).padXY(style.padX, 0.0f).between().alignMid()
        .fill(Color::lerpOklab(baseBg, hovBg, hv))
        .round(style.radius)
        .bdr(style.showBorder ? Border::all(1.0f, bdrCol) : Border{})
        .clickable(), [&] {
        ui.row(Style{}.growW().minSize(0.0f, 0.0f).clipped(), [&] {
            ui.text(cur, TextStyle{}.sz(style.fontSize).wt(style.weight).col(fgCol).trim());
        });
        ui.icon(isOpen ? style.openIcon : style.closedIcon, style.iconSize, carCol);
    });
    if (r.clicked) {
        if (isOpen) {
            isOpen = 0;
            activePopupId() = kNoId;
        } else {
            isOpen = 1;
            activePopupId() = id;
        }
        ui.requestRedraw();
    }

    f32 popAnim = ui.anim(hashCombine(id, hashId("panim")), isOpen ? 1.0f : 0.0f, AnimSpec::timed(0.11f, Ease::OutCubic));
    bool changed = false;
    if (isOpen || popAnim > 0.03f) {
        Rect ar = ui.prevRect(id);
        Vec2 vp = ui.viewport();
        f32 popW = clampf(ar.w, 96.0f, 360.0f);
        f32 popH = static_cast<f32>(items.count) * 26.0f + 10.0f;
        f32 px = clampf(ar.x, 4.0f, vp.x - popW - 4.0f);
        f32 py = (ar.bottom() + popH + 6.0f < vp.y) ? ar.bottom() + 4.0f : ar.y - popH - 4.0f;

        if (isOpen && ui.keyPressed(Key::Escape, ModNone)) {
            isOpen = 0;
            activePopupId() = kNoId;
        }

        bool dismiss = false;
        ui.overlay(4, Color::transparent(), [&] {
            drawPopupFrame(ui, hashCombine(id, hashId("pop")), px, py, popW, popAnim, [&] {
                for (u32 i = 0; i < items.count; ++i) {
                    Id oid = hashInt(hashCombine(id, hashId("opt")), i + 1);
                    bool act = (selected == static_cast<i32>(i));
                    f32 ohv = ui.hoverAnim(oid);
                    Color rowBg = Color::lerpOklab(act ? t.activeBg : Color::transparent(),
                                                   t.hoverBg, ohv);
                    Response ir = ui.row(oid, Style{}.growW().height(25.0f).padXY(8.0f, 0.0f).between().alignMid()
                        .fill(rowBg).round(5.0f).clickable(), [&] {
                        ui.text(items[i], TextStyle{}.sz(12.0f).wt(act ? Weight::Medium : Weight::Regular).col(act ? t.text : Color::lerpOklab(t.muted, t.text, ohv)).trim());
                        if (act) ui.icon(Icon::Check, 11.5f, t.text.mulAlpha(0.85f));
                    });
                    if (isOpen && ir.clicked) {
                        selected = static_cast<i32>(i);
                        changed = true;
                        isOpen = 0;
                        activePopupId() = kNoId;
                    }
                }
            }, style.popBg);
        }, &dismiss);
        if (isOpen && dismiss) {
            isOpen = 0;
            activePopupId() = kNoId;
        }
    }
    return changed;
}

bool combo(Context& ui, Id id, i32& selected, Span<const Str> items, f32 height) {
    return combo(ui, id, selected, items, ComboStyle{}.height(height));
}

bool multiCombo(Context& ui, Id id, bool* selected, Span<const Str> items, const ComboStyle& style) {
    const Theme& t = ui.theme();
    u8& isOpen = popupOpenMap().getOrInsert(id);
    if (isOpen && activePopupId() != id) isOpen = 0;

    std::string summary;
    if (selected) {
        for (u32 i = 0; i < items.count; ++i) {
            if (!selected[i]) continue;
            if (!summary.empty()) summary += ", ";
            summary.append(items[i].data(), items[i].size());
        }
    }
    if (summary.empty()) summary = "None";

    f32 hv = ui.hoverAnim(id);
    Color baseBg = style.bg.visible() ? style.bg : (t.dark ? Color::rgba(0, 0, 0, 76) : Color::white());
    Color hovBg = style.hoverBg.visible() ? style.hoverBg : (t.dark ? t.surface : Color::hex(0xF8F8F6));
    Color bdrCol = style.border.visible() ? style.border : (isOpen ? t.borderStrong : Color::lerpOklab(t.border, t.borderStrong, hv));
    Color fgCol = style.text.visible() ? style.text : t.text;
    Color carCol = style.caretColor.visible() ? style.caretColor : t.subtle;

    Response r = ui.row(id, Style{}.growW().height(style.h).padXY(style.padX, 0.0f).between().alignMid()
        .fill(Color::lerpOklab(baseBg, hovBg, hv))
        .round(style.radius).bdr(style.showBorder ? Border::all(1.0f, bdrCol) : Border{})
        .clickable(), [&] {
        ui.row(Style{}.growW().minSize(0.0f, 0.0f).clipped(), [&] {
            ui.text(summary, TextStyle{}.sz(style.fontSize).wt(style.weight).col(fgCol).trim());
        });
        ui.icon(isOpen ? style.openIcon : style.closedIcon, style.iconSize, carCol);
    });
    if (r.clicked) {
        if (isOpen) { isOpen = 0; activePopupId() = kNoId; }
        else { isOpen = 1; activePopupId() = id; }
        ui.requestRedraw();
    }

    bool changed = false;
    f32 popAnim = ui.anim(hashCombine(id, hashId("mpanim")), isOpen ? 1.0f : 0.0f, AnimSpec::timed(0.11f, Ease::OutCubic));
    if (isOpen || popAnim > 0.03f) {
        Rect ar = ui.prevRect(id);
        Vec2 vp = ui.viewport();
        f32 popW = clampf(ar.w, 130.0f, 360.0f);
        f32 popH = static_cast<f32>(items.count) * 26.0f + 10.0f;
        f32 px = clampf(ar.x, 4.0f, vp.x - popW - 4.0f);
        f32 py = (ar.bottom() + popH + 6.0f < vp.y) ? ar.bottom() + 4.0f : ar.y - popH - 4.0f;
        if (isOpen && ui.keyPressed(Key::Escape, ModNone)) { isOpen = 0; activePopupId() = kNoId; }

        bool dismiss = false;
        ui.overlay(4, Color::transparent(), [&] {
            drawPopupFrame(ui, hashCombine(id, hashId("mpop")), px, py, popW, popAnim, [&] {
                for (u32 i = 0; i < items.count; ++i) {
                    Id oid = hashInt(hashCombine(id, hashId("mopt")), i + 1);
                    bool act = selected ? selected[i] : false;
                    f32 ohv = ui.hoverAnim(oid);
                    Response ir = ui.row(oid, Style{}.growW().height(25.0f).padXY(8.0f, 0.0f).between().alignMid()
                        .fill(Color::lerpOklab(act ? t.accentSoft : Color::transparent(), t.hoverBg, ohv))
                        .round(5.0f).clickable(), [&] {
                        ui.text(items[i], TextStyle{}.sz(12.0f).wt(act ? Weight::Medium : Weight::Regular).col(act ? t.text : t.muted).trim());
                        if (act) ui.icon(Icon::Check, 11.5f, t.accent);
                    });
                    if (isOpen && ir.clicked && selected) {
                        selected[i] = !selected[i];
                        changed = true;
                    }
                }
            }, style.popBg);
        }, &dismiss);
        if (isOpen && dismiss) { isOpen = 0; activePopupId() = kNoId; }
    }
    return changed;
}

bool multiCombo(Context& ui, Id id, bool* selected, Span<const Str> items, f32 height) {
    return multiCombo(ui, id, selected, items, ComboStyle{}.height(height));
}

bool bannerSection(Context& ui, Id id, Str title, bool& open, const BannerStyle& style, const Context::Fn& body) {
    f32 hv = ui.hoverAnim(id);
    f32 ex = ui.anim(hashCombine(id, hashId("bexp")), open ? 1.0f : 0.0f, AnimSpec::snappy());
    Color bg = Color::lerpOklab(style.idleBg, style.activeBg, open ? 1.0f : hv * 0.35f);
    if (open && hv > 0.02f) bg = bg.lighten(hv * 0.05f);
    Color fg = open ? style.activeFg : (style.idleFg.visible() ? style.idleFg : style.activeFg);

    ui.col(Style{}.growW().spaced(style.gap), [&] {
        Response hr = ui.row(id, Style{}.growW().height(style.h).padXY(style.padX, 0.0f).between().alignMid()
            .fill(bg).round(style.radius).clickable(), [&] {
            ui.text(title, TextStyle{}.sz(style.fontSize).wt(Weight::SemiBold).col(fg));
            ui.icon(open ? style.openIcon : style.closedIcon, style.iconSize, fg.mulAlpha(0.88f));
        });
        if (hr.clicked) open = !open;
        if (open || ex > 0.03f) {
            ui.col(Style{}.growW().spaced(style.gap).alpha(clampf(ex, 0.0f, 1.0f)), body);
        }
    });
    return open;
}

bool bannerSection(Context& ui, Id id, Str title, bool& open, Color activeBg, Color idleBg, Color fg, const Context::Fn& body, f32 h, f32 radius) {
    BannerStyle bs{};
    bs.h = h;
    bs.radius = radius;
    bs.activeBg = activeBg;
    bs.idleBg = idleBg;
    bs.activeFg = fg;
    bs.idleFg = fg;
    return bannerSection(ui, id, title, open, bs, body);
}

bool combo(Context& ui, Str key, i32& selected, Span<const Str> items, f32 height) {
    return combo(ui, ui.makeId(key), selected, items, height);
}

void menuBar(Context& ui, const Context::Fn& items) {
    activeMenuHoveredFlag() = false;
    ui.row(Style{}.height(26.0f).spaced(1.0f).alignMid(), items);
}

bool menuItem(Context& ui, Str label, Str shortcut, Icon icon, bool danger) {
    const Theme& t = ui.theme();
    Id id = ui.makeId(label);
    f32 hv = ui.hoverAnim(id);
    Color base = danger ? t.err : t.text.mulAlpha(0.84f);
    Color fg = Color::lerpOklab(base, danger ? t.err : t.text, hv);
    Response r = ui.row(id, Style{}.growW().height(26.0f).padXY(8.0f, 0.0f).between().alignMid()
        .fill(Color::lerpOklab(Color::transparent(), danger ? t.err.withAlpha(0.15f) : t.hoverBg, hv))
        .round(5.0f).clickable(), [&] {
        ui.row(Style{}.spaced(8.0f).alignMid(), [&] {
            ui.row(Style{}.size(14.0f, 14.0f).center().fixed(), [&] {
                if (icon != Icon::None) ui.icon(icon, 13.0f, danger ? t.err : Color::lerpOklab(t.muted, t.text, hv));
            });
            ui.text(label, TextStyle{}.sz(12.0f).wt(Weight::Regular).col(fg));
        });
        if (!shortcut.empty()) {
            ui.text(shortcut, TextStyle{}.mono().sz(10.5f).col(t.subtle));
        }
    });
    return r.clicked;
}

void menuSeparator(Context& ui) {
    ui.row(Style{}.growW().padXY(8.0f, 4.0f), [&] {
        ui.divider(false, 1.0f, ui.theme().border);
    });
}

void menuTrigger(Context& ui, Id id, Str label, bool& open, const Context::Fn& items) {
    const Theme& t = ui.theme();
    if (open && activePopupId() != id) open = false;
    f32 hv = ui.hoverAnim(id);
    Color bg = open ? t.activeBg : Color::lerpOklab(Color::transparent(), t.hoverBg, hv);
    Response r = ui.row(id, Style{}.height(24.0f).padXY(8.0f, 0.0f).center().fill(bg).round(5.0f).clickable(), [&] {
        ui.text(label, TextStyle{}.sz(12.0f).wt(Weight::Regular).col(open ? t.text : Color::lerpOklab(t.muted, t.text, hv)));
    });
    if (r.hovered && activePopupId() != kNoId && activePopupId() != id && !activeMenuHoveredFlag()) {
        activePopupId() = id;
        open = true;
        activeMenuHoveredFlag() = true;
    }
    if (r.clicked) {
        if (open) {
            open = false;
            activePopupId() = kNoId;
        } else {
            open = true;
            activePopupId() = id;
        }
    }
    if (open) {
        Rect ar = ui.prevRect(id);
        contextMenu(ui, hashCombine(id, hashId("menu")), open, { ar.x, ar.bottom() + 4.0f }, items);
        if (!open && activePopupId() == id) activePopupId() = kNoId;
    }
}

void contextMenu(Context& ui, Id id, bool& open, Vec2 pos, const Context::Fn& items) {
    f32 popAnim = ui.anim(hashCombine(id, hashId("manim")), open ? 1.0f : 0.0f, AnimSpec::timed(0.11f, Ease::OutCubic));
    if (!open && popAnim < 0.03f) return;
    Vec2 vp = ui.viewport();
    f32 w = 204.0f;
    f32 px = clampf(pos.x, 4.0f, vp.x - w - 4.0f);
    f32 py = clampf(pos.y, 4.0f, vp.y - 160.0f);
    if (open && ui.keyPressed(Key::Escape, ModNone)) open = false;

    bool dismiss = false;
    ui.overlay(4, Color::transparent(), [&] {
        drawPopupFrame(ui, id, px, py, w, popAnim, items);
    }, &dismiss);
    if (open && dismiss) open = false;
}

void popup(Context& ui, Id id, Rect anchor, bool& open, const PopupOpts& opts, const Context::Fn& body) {
    f32 popAnim = ui.anim(hashCombine(id, hashId("pop_anim")), open ? 1.0f : 0.0f, AnimSpec::timed(0.11f, Ease::OutCubic));
    if (!open && popAnim < 0.03f) return;
    if (open && opts.closeOnEsc && ui.keyPressed(Key::Escape, ModNone)) open = false;

    const Theme& t = ui.theme();
    Vec2 vp = ui.viewport();
    f32 w = opts.width > 40.0f ? opts.width : 40.0f;
    f32 estH = opts.estHeight > 24.0f ? opts.estHeight : 24.0f;
    f32 px = clampf(anchor.x, 6.0f, std::max(6.0f, vp.x - w - 6.0f));
    f32 belowY = anchor.bottom() + opts.gap;
    f32 aboveY = anchor.y - estH - opts.gap;
    f32 py = (opts.flipUp && belowY + estH + 6.0f > vp.y && aboveY >= 6.0f)
        ? aboveY
        : clampf(belowY, 6.0f, std::max(6.0f, vp.y - estH - 6.0f));
    f32 offY = (1.0f - popAnim) * -4.0f;

    Color bg = opts.bg.visible() ? opts.bg : t.elevated.withAlpha(t.dark ? 0.96f : 0.98f);
    Color bdr = opts.border.visible() ? opts.border : t.borderStrong;

    bool dismiss = false;
    auto draw = [&] {
        ui.col(id, Style{}.width(w).padAll(opts.pad)
            .absolute(px, py + offY, opts.layer)
            .fill(bg).round(opts.radius)
            .bdr(1.0f, bdr)
            .shd(Shadow::drop(0.0f, 12.0f, 32.0f, -4.0f, Color::black(t.dark ? 0.62f : 0.16f)))
            .rim(t.rim).glassBlur(16.0f).clipped()
            .alpha(clampf(popAnim, 0.0f, 1.0f))
            .clickable(Cursor::Arrow), body);
    };
    if (opts.closeOnOutside) {
        ui.overlay(opts.layer, Color::transparent(), draw, &dismiss);
        if (open && dismiss) open = false;
    } else {
        draw();
    }
}

void popup(Context& ui, Str key, Rect anchor, bool& open, const PopupOpts& opts, const Context::Fn& body) {
    popup(ui, ui.makeId(key), anchor, open, opts, body);
}

}

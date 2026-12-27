#include <widgets.h>

namespace laque {

Response button(Context& ui, Id id, Str label, const ButtonStyle& style) {
    const Theme& t = ui.theme();
    f32 hv = ui.hoverAnim(id);
    f32 av = ui.activeAnim(id);

    Color baseBg = Color::transparent();
    Color hvBg = t.hoverBg;
    Color fg = t.text;
    Border bdr{};
    Shadow shd{};
    Shadow inset{};

    switch (style.variant) {
    case BtnVariant::Ghost:
        baseBg = style.active ? t.activeBg : Color::transparent();
        hvBg = t.hoverBg;
        fg = style.active ? t.text : t.muted;
        break;
    case BtnVariant::Secondary:
        baseBg = style.active ? t.activeBg : (t.dark ? Color::rgba(255, 255, 255, 16) : t.surface);
        hvBg = t.dark ? Color::rgba(255, 255, 255, 28) : Color::hex(0xF8F8F6);
        fg = t.text;
        bdr = Border::all(1.0f, style.active ? t.borderStrong : t.border);
        shd = Shadow::drop(0.0f, 1.0f, 3.0f, 0.0f, Color::black(t.dark ? 0.22f : 0.06f));
        inset = Shadow::inset(0.0f, 1.0f, 0.0f, 0.0f, t.rim);
        break;
    case BtnVariant::Primary:
        baseBg = t.accent;
        hvBg = t.accentHover;
        fg = t.accentText;
        shd = Shadow::drop(0.0f, 1.0f, 3.0f, 0.0f, Color::black(t.dark ? 0.34f : 0.16f));
        inset = Shadow::inset(0.0f, 1.0f, 0.0f, 0.0f, Color::white(t.dark ? 0.16f : 0.10f));
        break;
    case BtnVariant::Danger:
        baseBg = t.err.withAlpha(t.dark ? 0.12f : 0.10f);
        hvBg = t.err.withAlpha(t.dark ? 0.22f : 0.18f);
        fg = t.err;
        bdr = Border::all(1.0f, t.err.withAlpha(0.28f));
        break;
    case BtnVariant::Outline:
        baseBg = Color::transparent();
        hvBg = t.hoverBg;
        fg = t.text;
        bdr = Border::all(1.0f, Color::lerpOklab(t.border, t.borderStrong, hv));
        break;
    }

    if (style.customBg.visible()) {
        baseBg = style.customBg;
        hvBg = style.customBg.lighten(0.06f);
    }
    if (style.customFg.visible()) fg = style.customFg;

    Color bg = Color::lerpOklab(baseBg, hvBg, hv);
    if (av > 0.01f) bg = bg.darken(av * 0.06f);
    if (style.variant == BtnVariant::Ghost && hv > 0.01f) {
        fg = Color::lerpOklab(fg, t.text, hv);
    }

    Style box{};
    box.dir = Dir::Row;
    box.w = style.w;
    box.h = Size::px(style.h);
    box.pad = Pad::xy(style.padX, 0.0f);
    box.gap = style.gap;
    box.align = style.align;
    box.justify = style.justify;
    box.radius = Radius::all(style.radius > 0.0f ? style.radius : 6.0f);
    box.bg = bg;
    box.border = bdr;
    box.shadow = shd;
    box.insetShadow = inset;
    box.interactive = !style.disabled;
    box.cursor = style.disabled ? Cursor::Arrow : Cursor::Hand;
    box.opacity = style.disabled ? 0.42f : 1.0f;

    ui.setA11y(id, A11yRole::Button, label, {}, false, false, style.disabled);
    return ui.row(id, box, [&] {
        if (style.icon != Icon::None) {
            ui.icon(style.icon, style.iconSize, fg);
        }
        if (!label.empty()) {
            ui.text(label, TextStyle{
                .size = style.fontSize,
                .weight = style.weight,
                .color = fg,
            });
        }
        if (style.trailingIcon != Icon::None) {
            ui.icon(style.trailingIcon, style.iconSize * 0.85f, fg.mulAlpha(0.72f));
        }
    });
}

Response button(Context& ui, Str label, const ButtonStyle& style) {
    return button(ui, ui.makeId(label), label, style);
}

Response iconButton(Context& ui, Id id, Icon glyph, f32 size, f32 iconSize, bool active, Color fg, f32 radius) {
    const Theme& t = ui.theme();
    f32 hv = ui.hoverAnim(id);
    f32 av = ui.activeAnim(id);
    Color base = active ? t.activeBg : Color::transparent();
    Color bg = Color::lerpOklab(base, t.hoverBg, hv);
    if (av > 0.01f) bg = t.activeBg;
    Color col = fg.visible() ? fg : Color::lerpOklab(active ? t.text : t.muted, t.text, hv);

    ui.setA11y(id, A11yRole::Button, {}, active ? "1" : "0", active, true, false);
    return ui.row(id, Style{}.size(size, size).fixed().center()
        .fill(bg).round(radius).clickable(), [&] {
        ui.icon(glyph, iconSize, col);
    });
}

Response iconButton(Context& ui, Str key, Icon glyph, f32 size, f32 iconSize, bool active, Color fg, f32 radius) {
    return iconButton(ui, ui.makeId(key), glyph, size, iconSize, active, fg, radius);
}

void badge(Context& ui, Str label, const BadgeStyle& style) {
    const Theme& t = ui.theme();
    Color bg = style.bg.visible() ? style.bg : (t.dark ? t.elevated : Color::rgba(18, 18, 20, 12));
    Color fg = style.fg.visible() ? style.fg : t.muted;
    Style s{};
    s.pad = Pad::xy(style.padX > 0.0f ? style.padX : 6.0f, style.padY > 0.0f ? style.padY : 1.5f);
    s.radius = Radius::all(style.radius > 0.0f ? style.radius : 4.0f);
    s.bg = bg;
    if (style.border.visible()) s.border = Border::all(1.0f, style.border);
    s.align = Align::Center;
    s.justify = Justify::Center;
    s.shrink = 0.0f;
    ui.row(kNoId, s, [&] {
        ui.text(label, TextStyle{ .size = style.fontSize, .weight = Weight::Medium, .color = fg });
    });
}

void kbd(Context& ui, Str shortcut) {
    const Theme& t = ui.theme();
    ui.row(kNoId, Style{}.height(20.0f).padXY(6.0f, 0.0f).center().fixed().round(4.0f)
        .fill(t.dark ? Color::rgba(0, 0, 0, 88) : Color::hex(0xF6F6F3))
        .bdr(1.0f, t.border), [&] {
        ui.text(shortcut, TextStyle{}.mono().sz(10.0f).wt(Weight::Medium).col(t.muted));
    });
}

TabResult tab(Context& ui, Id id, Str label, const TabStyle& style) {
    const Theme& t = ui.theme();
    f32 hv = ui.hoverAnim(id);
    Id closeId = hashCombine(id, hashId("close"));
    f32 chv = ui.hoverAnim(closeId);

    Color bg = style.active ? t.codeBg : Color::lerpOklab(Color::transparent(), t.hoverBg, hv);
    Color fg = style.active ? t.text : Color::lerpOklab(t.muted, t.text, hv);
    Border bdr = style.active ? Border::right(1.0f, t.border) : Border::trbl(0.0f, 1.0f, 1.0f, 0.0f, t.border);

    bool closeClicked = false;
    ui.setA11y(id, A11yRole::Tab, label, {}, style.active, true, false);
    Response r = ui.row(id, Style{}.height(style.h).padTRBL(0.0f, 8.0f, 0.0f, 12.0f)
        .spaced(7.0f).alignMid().fixed().fill(bg).bdr(bdr).clickable(), [&] {
        if (style.icon != Icon::None) {
            Color ic = style.iconColor.visible() ? style.iconColor : fg;
            ui.icon(style.icon, 13.5f, ic);
        }
        ui.text(label, TextStyle{}.sz(style.fontSize).wt(style.active ? Weight::Medium : Weight::Regular).col(fg));
        if (style.closable) {
            bool showClose = style.active || hv > 0.05f || style.modified;
            Response cr = ui.row(closeId, Style{}.size(16.0f, 16.0f).center().round(4.0f)
                .fill(Color::lerpOklab(Color::transparent(), t.activeBg, chv)).clickable(), [&] {
                if (style.modified && chv < 0.1f && hv < 0.1f) {
                    ui.box(Style{}.size(5.5f, 5.5f).fill(t.accent).pill());
                } else if (showClose) {
                    ui.icon(Icon::Close, 10.0f, Color::lerpOklab(t.subtle, t.text, chv));
                }
            });
            closeClicked = cr.clicked;
        }
        if (style.active) {
            ui.box(Style{}.growW().height(1.5f).absolute(0.0f, style.h - 1.5f).fill(t.accent));
        }
    });

    return { r.clicked && !closeClicked, closeClicked };
}

Response treeRow(Context& ui, Id id, Str label, const TreeRowStyle& style) {
    const Theme& t = ui.theme();
    f32 hv = ui.hoverAnim(id);
    Color bg = style.selected ? t.activeBg : Color::lerpOklab(Color::transparent(), t.hoverBg, hv);
    Color fg = style.selected ? t.text : Color::lerpOklab(t.muted, t.text, hv);
    Color ic = style.iconColor.visible() ? style.iconColor : (style.isDir ? t.muted : t.subtle);

    return ui.row(id, Style{}.growW().height(style.h)
        .padTRBL(0.0f, 8.0f, 0.0f, 8.0f + static_cast<f32>(style.depth) * 14.0f)
        .spaced(6.0f).alignMid().round(5.0f).fill(bg).clickable(), [&] {
        if (style.isDir) {
            ui.icon(style.expanded ? Icon::ChevronDown : Icon::ChevronRight, 11.5f, t.subtle);
        } else {
            ui.box(Style{}.size(11.5f, 11.5f).fixed());
        }
        ui.icon(style.icon, 13.5f, ic);
        ui.row(Style{}.growW().minSize(0.0f, 0.0f).clipped(), [&] {
            ui.text(label, TextStyle{}.sz(12.5f).wt(style.selected ? Weight::Medium : Weight::Regular).col(fg).trim());
        });
        if (!style.badge.empty()) {
            Color bc = style.badgeColor.visible() ? style.badgeColor : t.muted;
            ui.text(style.badge, TextStyle{}.mono().sz(10.0f).wt(Weight::SemiBold).col(bc));
        }
    });
}

void tooltip(Context& ui, Str text, Rect anchor) {
    if (text.empty() || anchor.empty()) return;
    const Theme& t = ui.theme();
    ui.col(ui.makeId("tooltip"), Style{}.padXY(8.0f, 4.0f)
        .absolute(anchor.right() + 8.0f, anchor.y + (anchor.h - 24.0f) * 0.5f, 4)
        .fill(t.elevated).round(5.0f).bdr(1.0f, t.borderStrong)
        .shd(Shadow::drop(0.0f, 4.0f, 14.0f, 0.0f, Color::black(t.dark ? 0.48f : 0.12f))), [&] {
        ui.text(text, TextStyle{}.sz(11.0f).wt(Weight::Medium).col(t.text));
    });
}

void toast(Context& ui, Str title, Str detail, const ToastStyle& style) {
    const Theme& t = ui.theme();
    Vec2 vp = ui.viewport();
    Color ac = style.accent.visible() ? style.accent : t.accent;
    f32 w = 272.0f;
    ui.col(ui.makeId("toast"), Style{}.width(w).padTRBL(11.0f, 13.0f, 10.0f, 13.0f).spaced(8.0f)
        .absolute(vp.x - w - 16.0f, vp.y - 84.0f, 5)
        .fill(t.elevated.withAlpha(t.dark ? 0.96f : 0.98f)).round(8.0f).bdr(1.0f, t.border)
        .shd(Shadow::drop(0.0f, 10.0f, 28.0f, -4.0f, Color::black(t.dark ? 0.58f : 0.14f)))
        .rim(t.rim).glassBlur(14.0f).clipped(), [&] {
        ui.row(Style{}.spaced(9.0f).alignMid(), [&] {
            ui.icon(style.icon, 14.0f, ac);
            ui.col(Style{}.growW().spaced(1.0f), [&] {
                ui.text(title, TextStyle{}.sz(12.0f).wt(Weight::SemiBold).col(t.text));
                if (!detail.empty()) {
                    ui.text(detail, TextStyle{}.sz(11.0f).col(t.muted));
                }
            });
        });
        progressBar(ui, style.progress, 2.0f, ac);
    });
}

}

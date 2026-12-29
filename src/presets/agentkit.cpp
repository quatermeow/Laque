#include <kit.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace laque {

void ToastManager::push(Str title, Str detail, Icon icon, Color accent, f32 duration) {
    ToastEntry e{};
    e.title.assign(title);
    e.detail.assign(detail);
    e.icon = icon;
    e.accent = accent;
    e.maxLife = duration > 0.4f ? duration : 0.4f;
    e.life = e.maxLife;
    items.push_back(std::move(e));
    if (items.size() > 6) items.erase(items.begin());
}

void ToastManager::clear() {
    items.clear();
}

void ToastManager::updateAndDraw(Context& ui) {
    if (items.empty()) return;
    f32 dt = ui.deltaTime();
    std::vector<ToastItem> view;
    view.reserve(items.size());
    for (size_t i = 0; i < items.size();) {
        items[i].life -= dt;
        if (items[i].life <= 0.0f) {
            items.erase(items.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        ToastItem ti{};
        ti.title = items[i].title;
        ti.detail = items[i].detail;
        ti.icon = items[i].icon;
        ti.accent = items[i].accent;
        ti.progress = clampf(items[i].life / items[i].maxLife, 0.0f, 1.0f);
        view.push_back(ti);
        ++i;
    }
    if (!view.empty()) {
        toastStack(ui, { view.data(), static_cast<u32>(view.size()) });
        ui.requestRedraw();
    }
}

Response card(Context& ui, const Style& style, const Context::Fn& children) {
    const Theme& t = ui.theme();
    Style s = style;
    if (!s.bg.visible() && s.grad.kind == GradKind::None) s.fill(t.surface);
    if (!s.radius.any()) s.round(12.0f);
    if (!s.border.any()) s.bdr(1.0f, t.border);
    if (!s.insetShadow.visible() && t.dark) s.rim(t.rim);
    if (!s.shadow.visible()) s.shd(Shadow::drop(0.0f, 8.0f, 22.0f, 0.0f, Color::black(t.dark ? 0.28f : 0.08f)));
    return ui.col(s, children);
}

Response card(Context& ui, Str title, const Context::Fn& children, const Style& style) {
    Style s = style;
    if (s.w.kind == SizeKind::Fit) s.w = Size::pct(1.0f);
    return card(ui, s, [&] {
        h2(ui, title);
        if (children) children();
    });
}

Response panel(Context& ui, Str title, const Context::Fn& children, const Context::Fn& trailing) {
    const Theme& t = ui.theme();
    return ui.col(Style{}.growW().fill(t.surface).round(10.0f).bdr(1.0f, t.border).clipped(), [&] {
        ui.row(Style{}.growW().height(38.0f).padXY(14.0f, 0.0f).between().alignMid()
            .fill(t.surfaceAlt).bdr(Border::bottom(1.0f, t.border)), [&] {
            ui.text(title, TextStyle{}.sz(13.0f).wt(Weight::SemiBold).col(t.text));
            if (trailing) trailing();
        });
        ui.col(Style{}.growW().padAll(14.0f).spaced(10.0f), children);
    });
}

Response hstack(Context& ui, f32 gap, const Context::Fn& children, Align align) {
    Style s{};
    s.row().spaced(gap);
    s.align = align;
    return ui.row(s, children);
}

Response vstack(Context& ui, f32 gap, const Context::Fn& children, Align align) {
    Style s{};
    s.dir = Dir::Col;
    s.gap = gap;
    s.align = align;
    return ui.col(s, children);
}

Response centerBox(Context& ui, const Context::Fn& children, const Style& extra) {
    Style s = extra;
    s.center();
    return ui.col(s, children);
}

void grid(Context& ui, i32 cols, f32 gap, i32 itemCount, const std::function<void(i32)>& itemFn) {
    if (cols <= 0 || itemCount <= 0 || !itemFn) return;
    ui.col(Style{}.growW().spaced(gap), [&] {
        for (i32 r = 0; r < itemCount; r += cols) {
            ui.row(Style{}.growW().spaced(gap), [&] {
                for (i32 c = 0; c < cols; ++c) {
                    i32 idx = r + c;
                    if (idx < itemCount) {
                        ui.col(Style{}.growW().minSize(0.0f, 0.0f), [&] {
                            itemFn(idx);
                        });
                    } else {
                        ui.col(Style{}.growW().minSize(0.0f, 0.0f));
                    }
                }
            });
        }
    });
}

void scopeId(Context& ui, Str key, const Context::Fn& fn) {
    ui.pushId(key);
    if (fn) fn();
    ui.popId();
}

void formRow(Context& ui, Str title, const Context::Fn& control, Str hint, f32 labelW) {
    const Theme& t = ui.theme();
    ui.row(Style{}.growW().minSize(0.0f, 28.0f).spaced(12.0f).alignMid(), [&] {
        ui.col(Style{}.width(labelW).fixed().spaced(2.0f), [&] {
            ui.text(title, TextStyle{}.sz(12.5f).wt(Weight::Medium).col(t.text));
            if (!hint.empty()) {
                ui.text(hint, TextStyle{}.sz(11.0f).col(t.subtle).trim());
            }
        });
        ui.row(Style{}.growW().minSize(0.0f, 0.0f).alignMid().spaced(8.0f), control);
    });
}

void h1(Context& ui, Str text, Color color) {
    Color c = color.visible() ? color : ui.theme().text;
    ui.text(text, TextStyle{}.sz(24.0f).wt(Weight::Bold).col(c).track(-0.4f));
}

void h2(Context& ui, Str text, Color color) {
    Color c = color.visible() ? color : ui.theme().text;
    ui.text(text, TextStyle{}.sz(15.0f).wt(Weight::SemiBold).col(c).track(-0.1f));
}

void label(Context& ui, Str text, Color color) {
    Color c = color.visible() ? color : ui.theme().text;
    ui.text(text, TextStyle{}.sz(13.0f).wt(Weight::Medium).col(c));
}

void muted(Context& ui, Str text, bool wrap) {
    ui.text(text, TextStyle{}.sz(12.5f).col(ui.theme().muted).wrapped(wrap));
}

void mono(Context& ui, Str text, f32 size, Color color) {
    Color c = color.visible() ? color : ui.theme().text;
    ui.text(text, TextStyle{}.mono().sz(size).col(c));
}

void themeAccent(Context& ui, Color accent) {
    Theme t = ui.theme();
    t.accent = accent;
    t.accentHover = accent.lighten(t.dark ? 0.09f : -0.08f);
    t.accentSoft = accent.withAlpha(t.dark ? 0.18f : 0.12f);
    f32 lum = 0.2126f * accent.r + 0.7152f * accent.g + 0.0722f * accent.b;
    t.accentText = lum > 0.56f ? Color::hex(0x0A0C10) : Color::white();
    ui.setTheme(t);
}

i32 fuzzyScore(Str pattern, Str text) {
    if (pattern.empty()) return 1;
    if (text.empty()) return -1;
    size_t pi = 0;
    i32 score = 0;
    i32 streak = 0;
    for (size_t ti = 0; ti < text.size() && pi < pattern.size(); ++ti) {
        char tc = static_cast<char>(std::tolower(static_cast<unsigned char>(text[ti])));
        char pc = static_cast<char>(std::tolower(static_cast<unsigned char>(pattern[pi])));
        if (tc == pc) {
            ++pi;
            ++streak;
            bool wordStart = (ti == 0 || text[ti - 1] == ' ' || text[ti - 1] == '_' || text[ti - 1] == '/' || text[ti - 1] == '.');
            score += 10 + streak * 5 + (wordStart ? 12 : 0);
            if (text[ti] == pattern[pi - 1]) score += 2;
        } else {
            streak = 0;
            score -= 1;
        }
    }
    if (pi < pattern.size()) return -1;
    return score - static_cast<i32>(text.size() > pattern.size() ? (text.size() - pattern.size()) / 4 : 0);
}

bool alert(Context& ui, Str key, AlertKind kind, Str title, Str detail, bool closable) {
    const Theme& t = ui.theme();
    Color ac = t.info;
    Icon ic = Icon::Info;
    switch (kind) {
    case AlertKind::Info: ac = t.info.visible() ? t.info : t.accent; ic = Icon::Info; break;
    case AlertKind::Success: ac = t.ok; ic = Icon::Check; break;
    case AlertKind::Warn: ac = t.warn; ic = Icon::Warn; break;
    case AlertKind::Error: ac = t.err; ic = Icon::Error; break;
    }
    bool dismissed = false;
    Id id = ui.makeId(key);
    ui.row(id, Style{}.growW().padTRBL(10.0f, 12.0f, 10.0f, 12.0f).spaced(10.0f).alignMid()
        .fill(ac.withAlpha(t.dark ? 0.11f : 0.08f))
        .round(9.0f).bdr(1.0f, ac.withAlpha(0.32f)), [&] {
        ui.icon(ic, 15.0f, ac);
        ui.col(Style{}.growW().spaced(2.0f), [&] {
            ui.text(title, TextStyle{}.sz(12.5f).wt(Weight::SemiBold).col(t.text));
            if (!detail.empty()) {
                ui.text(detail, TextStyle{}.sz(11.5f).col(t.muted).wrapped());
            }
        });
        if (closable) {
            if (iconButton(ui, hashCombine(id, hashId("x")), Icon::Close, 22.0f, 11.0f, false, t.muted, 5.0f).clicked) {
                dismissed = true;
            }
        }
    });
    return dismissed;
}

i32 breadcrumbs(Context& ui, Str key, Span<const Str> items) {
    const Theme& t = ui.theme();
    i32 clicked = -1;
    Id base = ui.makeId(key);
    ui.row(base, Style{}.spaced(4.0f).alignMid(), [&] {
        for (u32 i = 0; i < items.count; ++i) {
            bool last = (i + 1 == items.count);
            Id iid = hashInt(base, i + 1);
            f32 hv = ui.hoverAnim(iid);
            Response r = ui.row(iid, Style{}.height(24.0f).padXY(6.0f, 0.0f).center().round(5.0f)
                .fill(last ? Color::transparent() : t.hoverBg.withAlpha(hv * 0.85f))
                .clickable(last ? Cursor::Arrow : Cursor::Hand), [&] {
                ui.text(items[i], TextStyle{}.sz(12.5f).wt(last ? Weight::SemiBold : Weight::Regular)
                    .col(last ? t.text : Color::lerpOklab(t.muted, t.text, hv)));
            });
            if (!last && r.clicked) clicked = static_cast<i32>(i);
            if (!last) ui.icon(Icon::ChevronRight, 11.0f, t.subtle);
        }
    });
    return clicked;
}

void stepper(Context& ui, Span<const Str> steps, i32 current) {
    const Theme& t = ui.theme();
    ui.row(Style{}.growW().spaced(8.0f).alignMid(), [&] {
        for (u32 i = 0; i < steps.count; ++i) {
            bool done = static_cast<i32>(i) < current;
            bool active = static_cast<i32>(i) == current;
            Color ring = done ? t.ok : (active ? t.accent : t.borderStrong);
            Color fg = (done || active) ? t.text : t.muted;
            ui.row(Style{}.spaced(7.0f).alignMid().fixed(), [&] {
                ui.row(Style{}.size(22.0f, 22.0f).center().pill()
                    .fill(done ? t.ok : (active ? t.accent : Color::transparent()))
                    .bdr(1.5f, ring), [&] {
                    if (done) {
                        ui.icon(Icon::Check, 12.0f, Color::hex(0x0A0C10));
                    } else {
                        char num[16];
                        std::snprintf(num, sizeof(num), "%u", i + 1);
                        ui.text(num, TextStyle{}.sz(11.0f).wt(Weight::SemiBold).col(active ? t.accentText : t.muted));
                    }
                });
                ui.text(steps[i], TextStyle{}.sz(12.0f).wt(active ? Weight::SemiBold : Weight::Medium).col(fg));
            });
            if (i + 1 < steps.count) {
                ui.box(Style{}.growW().height(1.5f).fill(done ? t.ok : t.border));
            }
        }
    });
}

bool chip(Context& ui, Str key, Str text, bool& selected, bool removable, bool* removed) {
    const Theme& t = ui.theme();
    Id id = ui.makeId(key);
    f32 hv = ui.hoverAnim(id);
    bool changed = false;
    Color bg = selected ? t.accentSoft : Color::lerpOklab(t.dark ? Color::rgba(0, 0, 0, 76) : Color::hex(0xEFEFEC), t.hoverBg, hv);
    Color bd = selected ? t.accent.withAlpha(0.65f) : Color::lerpOklab(t.border, t.borderStrong, hv);
    Color fg = selected ? t.accent : Color::lerpOklab(t.muted, t.text, hv);
    Response r = ui.row(id, Style{}.height(26.0f).padXY(10.0f, 0.0f).spaced(6.0f).alignMid().pill()
        .fill(bg).bdr(1.0f, bd).fixed().clickable(), [&] {
        ui.text(text, TextStyle{}.sz(12.0f).wt(Weight::Medium).col(fg));
        if (removable) {
            if (iconButton(ui, hashCombine(id, hashId("rm")), Icon::Close, 16.0f, 9.0f, false, fg, 999.0f).clicked) {
                if (removed) *removed = true;
            }
        }
    });
    if (r.clicked && !(removed && *removed)) {
        selected = !selected;
        changed = true;
    }
    return changed;
}

void spinner(Context& ui, f32 size, Color color, f32 stroke) {
    Color c = color.visible() ? color : ui.theme().accent;
    f32 phase = static_cast<f32>(ui.time()) * 5.2f;
    ui.canvas(Style{}.size(size, size).fixed(), [c, stroke, phase](Context& dui, Rect r, Rect clip, Vec4 cr, u8 layer) {
        Vec2 center = { r.cx(), r.cy() };
        f32 rad = std::min(r.w, r.h) * 0.5f - stroke;
        Path track;
        track.circle(center, rad, 24);
        track.stroke(dui, stroke, c.withAlpha(0.18f), clip, layer, 0.7f, cr);
        Path arc;
        constexpr i32 segs = 16;
        for (i32 i = 0; i <= segs; ++i) {
            f32 a = phase + static_cast<f32>(i) / static_cast<f32>(segs) * 2.4f;
            Vec2 p = { center.x + std::cos(a) * rad, center.y + std::sin(a) * rad };
            if (i == 0) arc.moveTo(p);
            else arc.lineTo(p);
        }
        arc.stroke(dui, stroke, c, clip, layer, 0.7f, cr);
    });
    ui.requestRedraw();
}

}

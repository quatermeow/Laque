#include <widgets.h>
#include <cstdio>

namespace laque {

namespace {

const char* keyName(Key k) {
    switch (k) {
    case Key::None: return "None";
    case Key::Escape: return "Esc";
    case Key::Enter: return "Enter";
    case Key::Tab: return "Tab";
    case Key::Backspace: return "Bksp";
    case Key::Delete: return "Del";
    case Key::Space: return "Space";
    case Key::Insert: return "Ins";
    case Key::Home: return "Home";
    case Key::End: return "End";
    case Key::PageUp: return "PgUp";
    case Key::PageDown: return "PgDn";
    case Key::Left: return "Left";
    case Key::Right: return "Right";
    case Key::Up: return "Up";
    case Key::Down: return "Down";
    case Key::Ctrl: return "Ctrl";
    case Key::F1: return "F1";
    case Key::F2: return "F2";
    case Key::F3: return "F3";
    case Key::F4: return "F4";
    case Key::F5: return "F5";
    case Key::F6: return "F6";
    case Key::F7: return "F7";
    case Key::F8: return "F8";
    case Key::F9: return "F9";
    case Key::F10: return "F10";
    case Key::F11: return "F11";
    case Key::F12: return "F12";
    default: break;
    }
    static char ch[2] = {};
    u16 v = static_cast<u16>(k);
    if (v >= static_cast<u16>(Key::A) && v <= static_cast<u16>(Key::Z)) {
        ch[0] = static_cast<char>('A' + (v - static_cast<u16>(Key::A)));
        return ch;
    }
    if (v >= static_cast<u16>(Key::D0) && v <= static_cast<u16>(Key::D9)) {
        ch[0] = static_cast<char>('0' + (v - static_cast<u16>(Key::D0)));
        return ch;
    }
    return "Key";
}

}

bool toggle(Context& ui, Str label, bool& value, const ToggleStyle& style) {
    return toggle(ui, ui.makeId(label), value, label, style);
}

bool slider(Context& ui, Str key, f32& value, f32 minV, f32 maxV, f32 width, const SliderStyle& style) {
    return slider(ui, ui.makeId(key), value, minV, maxV, width, style);
}

bool combo(Context& ui, Str key, i32& selected, Span<const Str> items, const ComboStyle& style) {
    return combo(ui, ui.makeId(key), selected, items, style);
}

bool multiCombo(Context& ui, Str key, bool* selected, Span<const Str> items, const ComboStyle& style) {
    return multiCombo(ui, ui.makeId(key), selected, items, style);
}

bool bannerSection(Context& ui, Str title, bool& open, const BannerStyle& style, const Context::Fn& body) {
    return bannerSection(ui, ui.makeId(title), title, open, style, body);
}

bool dragFloat(Context& ui, Str key, f32& value, f32 speed, f32 minV, f32 maxV, const char* fmt, const DragStyle& style) {
    return dragFloat(ui, ui.makeId(key), value, speed, minV, maxV, fmt, style);
}

bool modal(Context& ui, Str title, bool& open, const Context::Fn& body, f32 width) {
    Id aid = ui.makeId(title);
    f32 p = ui.anim(hashCombine(aid, hashId("modA")), open ? 1.0f : 0.0f, AnimSpec::snappy());
    if (!open && p <= 0.02f) return false;
    if (open && ui.keyPressed(Key::Escape)) {
        open = false;
        return false;
    }

    const Theme& t = ui.theme();
    bool dismiss = false;
    ui.overlay(5, Color::black(0.48f * p), [&] {
        ui.col(Style{}.grow().center(), [&] {
            f32 sc = lerpf(0.95f, 1.0f, p);
            ui.col(hashCombine(aid, hashId("card")), Style{}.width(width).padAll(20.0f).spaced(14.0f)
                .round(14.0f).glassBlur(22.0f, 1.2f, 0.006f)
                .fill(t.elevated.withAlpha(t.dark ? 0.88f : 0.96f))
                .bdr(1.0f, t.borderStrong).rim(t.rim)
                .shd(Shadow::soft(36.0f, 0.55f))
                .scaled(sc).alpha(p).clickable(Cursor::Arrow), [&] {
                ui.row(Style{}.wPct(1.0f).between().alignMid(), [&] {
                    ui.text(title, TextStyle{}.sz(15.5f).wt(Weight::SemiBold).col(t.text));
                    if (iconButton(ui, hashCombine(aid, hashId("cls")), Icon::Close, 26.0f, 12.0f).clicked) {
                        open = false;
                    }
                });
                ui.divider(false, 1.0f, t.border);
                if (body) body();
            });
        });
    }, &dismiss);
    if (dismiss) open = false;
    return open;
}

bool drawer(Context& ui, Str title, bool& open, bool rightSide, const Context::Fn& body, f32 width) {
    Id aid = ui.makeId(title);
    f32 p = ui.anim(hashCombine(aid, hashId("drwA")), open ? 1.0f : 0.0f, AnimSpec::snappy());
    if (!open && p <= 0.02f) return false;
    if (open && ui.keyPressed(Key::Escape)) {
        open = false;
        return false;
    }

    const Theme& t = ui.theme();
    Vec2 vp = ui.viewport();
    f32 x = rightSide ? lerpf(vp.x + 12.0f, vp.x - width, p) : lerpf(-width - 12.0f, 0.0f, p);
    ui.col(hashCombine(aid, hashId("drwP")), Style{}.size(width, vp.y).padAll(20.0f).spaced(14.0f)
        .absolute(x, 0.0f, 5)
        .glassBlur(24.0f, 1.22f, 0.006f)
        .fill(t.elevated.withAlpha(t.dark ? 0.84f : 0.96f))
        .bdr(rightSide ? Border::left(1.0f, t.borderStrong) : Border::right(1.0f, t.borderStrong))
        .shd(Shadow::soft(32.0f, 0.45f)).alpha(clampf(p * 1.2f, 0.0f, 1.0f)), [&] {
        ui.row(Style{}.wPct(1.0f).between().alignMid(), [&] {
            ui.text(title, TextStyle{}.sz(15.0f).wt(Weight::SemiBold).col(t.text));
            if (iconButton(ui, hashCombine(aid, hashId("dcls")), Icon::Close, 26.0f, 12.0f).clicked) {
                open = false;
            }
        });
        ui.divider(false, 1.0f, t.border);
        if (body) body();
    });
    return open;
}

bool keybind(Context& ui, Id id, Key& key, u8& mods, Str label) {
    const Theme& t = ui.theme();
    bool listening = ui.focused(id);
    bool changed = false;

    if (listening) {
        if (ui.keyPressed(Key::Escape)) {
            ui.clearFocus();
        } else {
            for (u16 k = static_cast<u16>(Key::Enter); k <= static_cast<u16>(Key::F12); ++k) {
                Key cand = static_cast<Key>(k);
                if (cand == Key::Ctrl) continue;
                if (ui.keyPressed(cand, ui.modifiers())) {
                    key = cand;
                    mods = ui.modifiers();
                    ui.clearFocus();
                    changed = true;
                    break;
                }
            }
        }
    }

    char buf[64];
    if (listening) {
        std::snprintf(buf, sizeof(buf), "Press key...");
    } else {
        std::string tmp;
        if (hasMod(mods, ModCtrl)) tmp += "Ctrl+";
        if (hasMod(mods, ModShift)) tmp += "Shift+";
        if (hasMod(mods, ModAlt)) tmp += "Alt+";
        tmp += keyName(key);
        std::snprintf(buf, sizeof(buf), "%s", tmp.c_str());
    }

    Response r = ui.row(id, Style{}.height(26.0f).padXY(10.0f, 0.0f).spaced(8.0f).alignMid().round(6.0f)
        .fill(listening ? t.accentSoft : (t.dark ? Color::rgba(0, 0, 0, 96) : Color::hex(0xF3F3F0)))
        .bdr(1.0f, listening ? t.accent : t.border).clickable(), [&] {
        if (!label.empty()) {
            ui.text(label, TextStyle{}.sz(12.0f).col(t.muted));
        }
        ui.text(buf, TextStyle{}.mono().sz(11.5f).wt(Weight::Medium).col(listening ? t.accent : t.text));
    });
    if (r.clicked) {
        ui.setFocus(id);
    }
    return changed;
}

bool keybind(Context& ui, Str label, Key& key, u8& mods) {
    return keybind(ui, ui.makeId(label), key, mods, label);
}

void toastStack(Context& ui, Span<const ToastItem> items) {
    if (items.count == 0) return;
    const Theme& t = ui.theme();
    Vec2 vp = ui.viewport();
    f32 w = 284.0f;
    f32 y = vp.y - 20.0f;
    for (i32 i = static_cast<i32>(items.count) - 1; i >= 0; --i) {
        const ToastItem& it = items[i];
        f32 h = it.detail.empty() ? 46.0f : 62.0f;
        y -= h;
        Color ac = it.accent.visible() ? it.accent : t.accent;
        ui.col(hashCombine(hashId("tstack"), static_cast<u64>(i)), Style{}.size(w, h)
            .padTRBL(10.0f, 13.0f, 9.0f, 13.0f).spaced(7.0f)
            .absolute(vp.x - w - 16.0f, y, 5)
            .glassBlur(16.0f, 1.18f, 0.006f)
            .fill(t.elevated.withAlpha(t.dark ? 0.88f : 0.96f))
            .round(9.0f).bdr(1.0f, t.borderStrong).rim(t.rim)
            .shd(Shadow::soft(22.0f, 0.42f)).clipped(), [&] {
            ui.row(Style{}.spaced(9.0f).alignMid(), [&] {
                ui.icon(it.icon, 14.0f, ac);
                ui.col(Style{}.growW().spaced(1.0f), [&] {
                    ui.text(it.title, TextStyle{}.sz(12.0f).wt(Weight::SemiBold).col(t.text));
                    if (!it.detail.empty()) {
                        ui.text(it.detail, TextStyle{}.sz(11.0f).col(t.muted));
                    }
                });
            });
            progressBar(ui, it.progress, 2.0f, ac);
        });
        y -= 10.0f;
    }
}

}

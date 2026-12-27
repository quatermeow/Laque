#include "core/str.h"
#include "core/flatmap.h"
#include <tools.h>
#include <algorithm>
#include <cmath>

namespace laque {

namespace {

struct InputEditState {
    size_t caret = 0;
    size_t anchor = 0;
    bool dragging = false;
};

FlatMap<InputEditState>& inputStates() {
    static FlatMap<InputEditState> map;
    return map;
}

size_t utf8NextChar(Str s, size_t pos) {
    if (pos >= s.size()) return s.size();
    size_t next = pos;
    utf8Decode(s, next);
    return next;
}

void clampEdit(InputEditState& es, size_t len) {
    if (es.caret > len) es.caret = len;
    if (es.anchor > len) es.anchor = len;
}

void eraseSelection(std::string& text, InputEditState& es) {
    size_t a = std::min(es.caret, es.anchor);
    size_t b = std::max(es.caret, es.anchor);
    if (a < b && b <= text.size()) {
        text.erase(a, b - a);
        es.caret = a;
        es.anchor = a;
    }
}

size_t hitOffsetInStr(Context& ui, Str disp, f32 targetX, const TextStyle& ts) {
    if (targetX <= 0.0f) return 0;
    f32 x = 0.0f;
    size_t i = 0;
    TextEngine& te = ui.textEngine();
    while (i < disp.size()) {
        size_t prev = i;
        u32 cp = utf8Decode(disp, i);
        f32 adv = te.glyphAdvance(cp, ts.family, ts.size, ts.weight);
        if (targetX < x + adv * 0.5f) return prev;
        x += adv;
    }
    return disp.size();
}

std::string buildMasked(Str text) {
    size_t count = 0;
    size_t i = 0;
    while (i < text.size()) {
        utf8Decode(text, i);
        ++count;
    }
    return std::string(count, '*');
}

}

bool inputEx(Context& ui, Id id, std::string& text, const InputExtStyle& style) {
    const Theme& t = ui.theme();
    if (style.focusOnMount && ui.focusedId() == kNoId) ui.setFocus(id);

    InputEditState& es = inputStates().getOrInsert(id);
    clampEdit(es, text.size());

    bool foc = ui.focused(id);
    if (foc) {
        ui.setTextInputFocused(true);
        ui.setA11y(id, A11yRole::TextInput, style.placeholder, style.password ? Str{} : Str(text));
    }

    TextStyle ts{ .size = style.fontSize, .color = text.empty() ? t.subtle : t.text };
    std::string disp = style.password ? buildMasked(text) : text;
    f32 hv = ui.hoverAnim(id);
    f32 fa = ui.focusAnim(id);
    bool changed = false;
    Rect prevR = ui.prevRect(id);
    f32 textStartX = prevR.x + style.padX + (style.icon != Icon::None ? 21.5f : 0.0f);

    if (foc) {
        auto chars = ui.textInputs();
        if (!style.readOnly && chars.count > 0) {
            eraseSelection(text, es);
            for (u32 i = 0; i < chars.count; ++i) {
                char buf[4];
                u32 n = utf8Encode(chars[i], buf);
                text.insert(es.caret, buf, n);
                es.caret += n;
            }
            es.anchor = es.caret;
            changed = true;
        }
        bool shift = hasMod(ui.modifiers(), ModShift);
        bool ctrl = hasMod(ui.modifiers(), ModCtrl);
        if (ui.keyPressedAny(Key::Left)) {
            es.caret = ctrl ? utf8WordLeft(text, es.caret) : utf8Prev(text, es.caret);
            if (!shift) es.anchor = es.caret;
        }
        if (ui.keyPressedAny(Key::Right)) {
            es.caret = ctrl ? utf8WordRight(text, es.caret) : utf8NextChar(text, es.caret);
            if (!shift) es.anchor = es.caret;
        }
        if (ui.keyPressedAny(Key::Home)) {
            es.caret = 0;
            if (!shift) es.anchor = 0;
        }
        if (ui.keyPressedAny(Key::End)) {
            es.caret = text.size();
            if (!shift) es.anchor = text.size();
        }
        if (ui.keyPressed(Key::A, ModCtrl)) {
            es.anchor = 0;
            es.caret = text.size();
        }
        if ((ui.keyPressed(Key::C, ModCtrl) || ui.keyPressed(Key::X, ModCtrl)) && es.caret != es.anchor && !style.password) {
            size_t a = std::min(es.caret, es.anchor);
            size_t b = std::max(es.caret, es.anchor);
            ui.setClipboard(Str(text.data() + a, b - a));
            if (ui.keyPressed(Key::X, ModCtrl) && !style.readOnly) {
                eraseSelection(text, es);
                changed = true;
            }
        }
        if (!style.readOnly && ui.keyPressed(Key::V, ModCtrl)) {
            eraseSelection(text, es);
            Str clip = ui.clipboard();
            std::string clean;
            clean.reserve(clip.size());
            for (char ch : clip) {
                if (ch != '\r' && ch != '\n') clean.push_back(ch);
            }
            text.insert(es.caret, clean);
            es.caret += clean.size();
            es.anchor = es.caret;
            changed = true;
        }
        if (!style.readOnly && ui.keyPressedAny(Key::Backspace)) {
            if (es.caret != es.anchor) {
                eraseSelection(text, es);
                changed = true;
            } else if (es.caret > 0) {
                size_t p = ctrl ? utf8WordLeft(text, es.caret) : utf8Prev(text, es.caret);
                text.erase(p, es.caret - p);
                es.caret = es.anchor = p;
                changed = true;
            }
        }
        if (!style.readOnly && ui.keyPressedAny(Key::Delete)) {
            if (es.caret != es.anchor) {
                eraseSelection(text, es);
                changed = true;
            } else if (es.caret < text.size()) {
                size_t n = ctrl ? utf8WordRight(text, es.caret) : utf8NextChar(text, es.caret);
                text.erase(es.caret, n - es.caret);
                changed = true;
            }
        }
        if (ui.keyPressed(Key::Escape, ModNone)) ui.clearFocus();
        disp = style.password ? buildMasked(text) : text;
    }

    Color bg = style.bg.visible() ? style.bg : (t.dark ? Color::rgba(0, 0, 0, 74) : Color::white());
    Color baseBdr = style.border.visible() ? style.border : t.border;
    Color bdrCol = Color::lerpOklab(Color::lerpOklab(baseBdr, t.borderStrong, hv), t.accent, fa);

    Style s{};
    s.dir = Dir::Row;
    s.w = style.w;
    s.h = Size::px(style.h);
    s.pad = Pad::xy(style.padX, 0.0f);
    s.gap = 8.0f;
    s.align = Align::Center;
    s.radius = Radius::all(style.radius > 0.0f ? style.radius : 6.0f);
    s.bg = bg;
    s.border = Border::all(1.0f, bdrCol);
    s.clip = true;
    s.interactive = true;
    s.focusable = true;
    s.cursor = Cursor::IBeam;

    Id clearId = hashCombine(id, hashId("clr"));
    bool clearClicked = false;
    Response r = ui.row(id, s, [&] {
        if (style.icon != Icon::None) ui.icon(style.icon, 13.5f, foc ? t.text : t.muted);
        ui.row(Style{}.growW().hPct(1.0f).alignMid().clipped(), [&] {
            Rect area = ui.prevRect(id);
            f32 tx = area.x + style.padX + (style.icon != Icon::None ? 21.5f : 0.0f);
            f32 ty = area.y + (style.h - style.fontSize) * 0.5f;
            if (foc && es.caret != es.anchor) {
                size_t a = std::min(es.caret, es.anchor);
                size_t b = std::max(es.caret, es.anchor);
                if (style.password) { a = 0; b = disp.size(); }
                f32 x0 = tx + ui.measureText(Str(disp.data(), std::min(a, disp.size())), ts).width;
                f32 x1 = tx + ui.measureText(Str(disp.data(), std::min(b, disp.size())), ts).width;
                ui.emitRect({ x0, area.y + 5.0f, std::max(2.0f, x1 - x0), style.h - 10.0f }, t.accent.withAlpha(0.32f), Radius::all(2.0f));
            }
            ui.text(text.empty() ? style.placeholder : Str(disp), ts);
            if (foc && std::fmod(ui.time(), 1.0) < 0.55) {
                size_t cxOff = style.password ? disp.size() : std::min(es.caret, disp.size());
                f32 cx = tx + ui.measureText(Str(disp.data(), cxOff), ts).width;
                ui.emitRect({ cx, ty - 1.0f, 1.5f, style.fontSize + 2.0f }, t.text);
                ui.requestRedraw();
            }
        });
        if (style.clearable && !style.readOnly && !text.empty()) {
            if (iconButton(ui, clearId, Icon::Close, 18.0f, 10.0f, false, t.subtle, 4.0f).clicked) {
                clearClicked = true;
            }
        }
    });

    if (clearClicked) {
        text.clear();
        es.caret = es.anchor = 0;
        return true;
    }
    if (r.pressed && ui.mouseClicked(MouseBtn::Left)) {
        size_t off = style.password ? text.size() : hitOffsetInStr(ui, disp, ui.mousePos().x - textStartX, ts);
        es.caret = off;
        if (r.doubleClicked && !style.password) {
            es.anchor = utf8WordLeft(text, off);
            es.caret = utf8WordRight(text, off);
        } else {
            es.anchor = off;
            es.dragging = true;
        }
    }
    if (es.dragging) {
        if (ui.mouseDown(MouseBtn::Left)) {
            if (!style.password) es.caret = hitOffsetInStr(ui, disp, ui.mousePos().x - textStartX, ts);
            ui.requestRedraw();
        } else {
            es.dragging = false;
        }
    }
    return changed;
}

bool inputEx(Context& ui, Str key, std::string& text, const InputExtStyle& style) {
    return inputEx(ui, ui.makeId(key), text, style);
}

bool inputMultiline(Context& ui, Id id, std::string& text, const Style& style, Str placeholder, bool readOnly) {
    const Theme& t = ui.theme();
    bool foc = ui.focused(id);
    bool changed = false;
    if (foc) {
        ui.setTextInputFocused(true);
        ui.setA11y(id, A11yRole::TextInput, placeholder, text);
        if (!readOnly) {
            auto chars = ui.textInputs();
            for (u32 i = 0; i < chars.count; ++i) {
                char buf[4];
                u32 n = utf8Encode(chars[i], buf);
                text.append(buf, n);
                changed = true;
            }
            if (ui.keyPressed(Key::Enter, ModNone)) {
                text.push_back('\n');
                changed = true;
            }
            if (ui.keyPressedAny(Key::Backspace) && !text.empty()) {
                text.resize(utf8Prev(text, text.size()));
                changed = true;
            }
            if (ui.keyPressed(Key::V, ModCtrl)) {
                text.append(ui.clipboard());
                changed = true;
            }
        }
        if (ui.keyPressed(Key::C, ModCtrl)) ui.setClipboard(text);
        if (ui.keyPressed(Key::Escape, ModNone)) ui.clearFocus();
    }

    Style s = style;
    if (!s.bg.visible() && s.grad.kind == GradKind::None) s.fill(t.dark ? Color::rgba(0, 0, 0, 74) : Color::white());
    if (!s.radius.any()) s.round(7.0f);
    if (!s.border.any()) s.bdr(1.0f, foc ? t.accent : t.border);
    s.padAll(10.0f);
    s.scrollY = true;
    s.clip = true;
    s.interactive = true;
    s.focusable = true;
    s.cursor = Cursor::IBeam;

    TextStyle ts{ .size = 12.5f, .color = text.empty() ? t.subtle : t.text };
    ts.wrapped(true);
    ui.col(id, s, [&] {
        ui.text(text.empty() ? placeholder : Str(text), ts);
        if (foc && std::fmod(ui.time(), 1.0) < 0.55) ui.requestRedraw();
    });
    return changed;
}

bool inputMultiline(Context& ui, Str key, std::string& text, const Style& style, Str placeholder, bool readOnly) {
    return inputMultiline(ui, ui.makeId(key), text, style, placeholder, readOnly);
}

}

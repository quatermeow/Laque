#include <widgets.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace laque {

namespace {

bool containsNoCase(Str hay, Str needle) {
    if (needle.empty()) return true;
    if (needle.size() > hay.size()) return false;
    for (size_t i = 0; i + needle.size() <= hay.size(); ++i) {
        bool ok = true;
        for (size_t j = 0; j < needle.size(); ++j) {
            if (std::tolower(static_cast<unsigned char>(hay[i + j])) !=
                std::tolower(static_cast<unsigned char>(needle[j]))) { ok = false; break; }
        }
        if (ok) return true;
    }
    return false;
}

}

Response animatedIcon(Context& ui, Id id, Icon glyph, f32 size, Color color, IconAnim anim, bool hoverGlow) {
    Motion hv{};
    hv.preset = anim;
    if (hoverGlow) hv.glow = 0.85f;
    MotionState ms = ui.evalMotion(id, hv);
    Color col = color.visible() ? color : ui.theme().text;
    Response r = ui.canvas(id, Style{}.size(size, size).fixed().clickable(),
        [glyph, size, col, ms, hoverGlow](Context& c, Rect box, Rect, Vec4, u8 ly) {
            Rect moved{ box.x + ms.offset.x, box.y + ms.offset.y, box.w, box.h };
            if (hoverGlow && ms.glow > 0.05f) {
                c.emitGlowCircle({ moved.cx(), moved.cy() }, size * 0.48f, GlowStyle::soft(col, size * 0.65f, ms.glow * 0.55f), ly);
            }
            c.emitIconTransformed(glyph, moved, col, ms.rotDeg, { ms.scaleX, ms.scaleY }, ms.strokeMul, ms.glow, ly);
        });
    return r;
}

Response animatedIcon(Context& ui, Str key, Icon glyph, f32 size, Color color, IconAnim anim, bool hoverGlow) {
    return animatedIcon(ui, ui.makeId(key), glyph, size, color, anim, hoverGlow);
}

Response animatedIconButton(Context& ui, Id id, Icon glyph, f32 btnSize, f32 iconSize, IconAnim anim, bool active, Color fg, f32 radius) {
    const Theme& t = ui.theme();
    f32 hv = ui.hoverAnim(id);
    Motion m{};
    m.preset = anim;
    m.glow = active ? 0.65f : 0.4f;
    MotionState ms = ui.evalMotion(id, m);
    Color bg = active ? t.accent.withAlpha(0.18f) : Color::lerpOklab(Color::transparent(), t.hoverBg, hv);
    Color ic = fg.visible() ? fg : (active ? t.accent : Color::lerpOklab(t.muted, t.text, hv));
    return ui.canvas(id, Style{}.size(btnSize, btnSize).fixed().fill(bg).round(radius)
        .bdr(active ? Border::all(1.0f, t.accent.withAlpha(0.45f)) : Border{}).clickable(),
        [glyph, iconSize, ic, ms, hv](Context& c, Rect box, Rect, Vec4, u8 ly) {
            Rect ir{ box.cx() - iconSize * 0.5f + ms.offset.x, box.cy() - iconSize * 0.5f + ms.offset.y, iconSize, iconSize };
            c.emitIconTransformed(glyph, ir, ic, ms.rotDeg, { ms.scaleX, ms.scaleY }, ms.strokeMul, ms.glow * hv, ly);
        });
}

Response animatedIconButton(Context& ui, Str key, Icon glyph, f32 btnSize, f32 iconSize, IconAnim anim, bool active, Color fg, f32 radius) {
    return animatedIconButton(ui, ui.makeId(key), glyph, btnSize, iconSize, anim, active, fg, radius);
}

bool selectable(Context& ui, Id id, bool& selected, Str label, f32 height, Icon icon) {
    const Theme& t = ui.theme();
    f32 hv = ui.hoverAnim(id);
    Color bg = selected ? t.accent.withAlpha(0.18f) : Color::lerpOklab(Color::transparent(), t.hoverBg, hv);
    Color fg = selected ? t.text : Color::lerpOklab(t.muted, t.text, hv);
    Response r = ui.row(id, Style{}.growW().height(height).padXY(8.0f, 0.0f).spaced(7.0f).alignMid()
        .fill(bg).round(5.0f).bdr(selected ? Border::all(1.0f, t.accent.withAlpha(0.35f)) : Border{}).clickable(), [&] {
        if (icon != Icon::None) ui.icon(icon, 13.0f, selected ? t.accent : t.muted);
        ui.text(label, TextStyle{}.sz(12.0f).wt(selected ? Weight::Medium : Weight::Regular).col(fg).trim());
    });
    if (r.clicked) { selected = !selected; return true; }
    return false;
}

bool selectable(Context& ui, Str key, bool& selected, Str label, f32 height, Icon icon) {
    return selectable(ui, ui.makeId(key), selected, label, height, icon);
}

bool radioButton(Context& ui, Id id, bool active, Str label) {
    const Theme& t = ui.theme();
    f32 hv = ui.hoverAnim(id);
    f32 dot = ui.anim(hashCombine(id, hashId("rbd")), active ? 1.0f : 0.0f, AnimSpec::snappy());
    Response r = ui.row(id, Style{}.spaced(7.0f).alignMid().clickable(), [&] {
        ui.box(Style{}.size(15.0f, 15.0f).center().pill().fixed()
            .fill(t.dark ? Color::rgba(0, 0, 0, 80) : Color::white())
            .bdr(1.2f, active ? t.accent : Color::lerpOklab(t.borderStrong, t.text, hv * 0.4f)), [&] {
            if (dot > 0.05f) ui.box(Style{}.size(7.0f * dot, 7.0f * dot).pill().fill(t.accent));
        });
        ui.text(label, TextStyle{}.sz(12.0f).col(active ? t.text : Color::lerpOklab(t.muted, t.text, hv)));
    });
    return r.clicked;
}

bool radioGroup(Context& ui, Id id, i32& selected, Span<const Str> items, bool horizontal) {
    bool changed = false;
    Style st = horizontal ? Style{}.row().spaced(12.0f).alignMid() : Style{}.col().spaced(6.0f);
    ui.box(st, [&] {
        for (u32 i = 0; i < items.count; ++i) {
            Id rid = hashInt(id, i + 1);
            if (radioButton(ui, rid, selected == static_cast<i32>(i), items[i]) && selected != static_cast<i32>(i)) {
                selected = static_cast<i32>(i);
                changed = true;
            }
        }
    });
    return changed;
}

bool listBox(Context& ui, Id id, i32& selected, Span<const Str> items, f32 height, Str filter) {
    const Theme& t = ui.theme();
    bool changed = false;
    ui.scroll(id, Style{}.growW().height(height).padAll(4.0f).spaced(2.0f).round(6.0f)
        .fill(t.dark ? Color::rgba(0, 0, 0, 72) : Color::white()).bdr(1.0f, t.border), [&] {
        for (u32 i = 0; i < items.count; ++i) {
            if (!containsNoCase(items[i], filter)) continue;
            bool isSel = (selected == static_cast<i32>(i));
            if (selectable(ui, hashInt(id, i + 1), isSel, items[i], 23.0f) && selected != static_cast<i32>(i)) {
                selected = static_cast<i32>(i);
                changed = true;
            }
        }
    });
    return changed;
}

bool collapsingHeader(Context& ui, Id id, Str title, bool& open, const Context::Fn& body) {
    return section(ui, id, title, open, body);
}

bool sliderInt(Context& ui, Id id, i32& value, i32 minV, i32 maxV, f32 width, const SliderStyle& style) {
    f32 fv = static_cast<f32>(value);
    if (slider(ui, id, fv, static_cast<f32>(minV), static_cast<f32>(maxV), width, style)) {
        i32 nv = static_cast<i32>(std::round(fv));
        if (nv != value) { value = nv; return true; }
    }
    return false;
}

bool sliderAngle(Context& ui, Id id, f32& deg, f32 minDeg, f32 maxDeg, f32 width) {
    bool c = false;
    ui.row(Style{}.spaced(8.0f).alignMid(), [&] {
        c = slider(ui, id, deg, minDeg, maxDeg, width);
        char buf[24];
        std::snprintf(buf, sizeof(buf), "%.0f°", deg);
        ui.text(buf, TextStyle{}.mono().sz(11.0f).col(ui.theme().muted));
    });
    return c;
}

bool sliderVec2(Context& ui, Id id, Vec2& value, f32 minV, f32 maxV) {
    bool c = false;
    ui.row(Style{}.growW().spaced(6.0f), [&] {
        c |= dragFloat(ui, hashCombine(id, hashId("vx")), value.x, (maxV - minV) * 0.005f, minV, maxV, "%.1f", "X", Color::hex(0xDC6B6B));
        c |= dragFloat(ui, hashCombine(id, hashId("vy")), value.y, (maxV - minV) * 0.005f, minV, maxV, "%.1f", "Y", Color::hex(0x63B37A));
    });
    return c;
}

bool inputInt(Context& ui, Id id, i32& value, i32 step) {
    bool c = false;
    ui.row(Style{}.spaced(4.0f).alignMid(), [&] {
        if (button(ui, hashCombine(id, hashId("m")), "-", ButtonStyle{ .variant = BtnVariant::Outline, .h = 24, .padX = 8, .radius = 5 }).clicked) { value -= step; c = true; }
        c |= dragInt(ui, id, value, static_cast<f32>(step) * 0.25f);
        if (button(ui, hashCombine(id, hashId("p")), "+", ButtonStyle{ .variant = BtnVariant::Outline, .h = 24, .padX = 8, .radius = 5 }).clicked) { value += step; c = true; }
    });
    return c;
}

bool inputFloat(Context& ui, Id id, f32& value, f32 step, const char* fmt) {
    bool c = false;
    ui.row(Style{}.spaced(4.0f).alignMid(), [&] {
        if (button(ui, hashCombine(id, hashId("m")), "-", ButtonStyle{ .variant = BtnVariant::Outline, .h = 24, .padX = 8, .radius = 5 }).clicked) { value -= step; c = true; }
        c |= dragFloat(ui, id, value, step * 0.2f, 0.0f, 0.0f, fmt);
        if (button(ui, hashCombine(id, hashId("p")), "+", ButtonStyle{ .variant = BtnVariant::Outline, .h = 24, .padX = 8, .radius = 5 }).clicked) { value += step; c = true; }
    });
    return c;
}

void bulletText(Context& ui, Str text) {
    const Theme& t = ui.theme();
    ui.row(Style{}.spaced(7.0f).alignMid(), [&] {
        ui.box(Style{}.size(5.0f, 5.0f).pill().fill(t.accent).fixed());
        ui.text(text, TextStyle{}.sz(12.0f).col(t.text));
    });
}

bool textLink(Context& ui, Id id, Str label) {
    const Theme& t = ui.theme();
    f32 hv = ui.hoverAnim(id);
    Response r = ui.row(id, Style{}.clickable(), [&] {
        ui.text(label, TextStyle{}.sz(12.0f).col(Color::lerpOklab(t.accent, t.text, hv * 0.3f)).ul(hv > 0.2f));
    });
    return r.clicked;
}

void helpMarker(Context& ui, Str tipText) {
    Id hid = ui.autoId();
    const Theme& t = ui.theme();
    f32 hv = ui.hoverAnim(hid);
    Response r = ui.row(hid, Style{}.size(16.0f, 16.0f).center().pill().fixed()
        .bdr(1.0f, Color::lerpOklab(t.borderStrong, t.accent, hv)).clickable(), [&] {
        ui.text("?", TextStyle{}.sz(10.0f).wt(Weight::Bold).col(Color::lerpOklab(t.muted, t.accent, hv)));
    });
    if (r.hovered) tooltip(ui, tipText, r.rect);
}

void flowGrid(Context& ui, f32 minColW, f32 gap, i32 count, const std::function<void(i32)>& itemFn) {
    ui.row(Style{}.growW().wrapItems().spaced(gap), [&] {
        for (i32 i = 0; i < count; ++i) {
            ui.col(Style{}.minSize(minColW, 0.0f).growW(), [&] {
                if (itemFn) itemFn(i);
            });
        }
    });
}

bool radioGroup(Context& ui, Str key, i32& selected, Span<const Str> items, bool horizontal) {
    return radioGroup(ui, ui.makeId(key), selected, items, horizontal);
}
bool listBox(Context& ui, Str key, i32& selected, Span<const Str> items, f32 height, Str filter) {
    return listBox(ui, ui.makeId(key), selected, items, height, filter);
}
bool collapsingHeader(Context& ui, Str title, bool& open, const Context::Fn& body) {
    return collapsingHeader(ui, ui.makeId(title), title, open, body);
}
bool sliderInt(Context& ui, Str key, i32& value, i32 minV, i32 maxV, f32 width, const SliderStyle& style) {
    return sliderInt(ui, ui.makeId(key), value, minV, maxV, width, style);
}
bool sliderAngle(Context& ui, Str key, f32& deg, f32 minDeg, f32 maxDeg, f32 width) {
    return sliderAngle(ui, ui.makeId(key), deg, minDeg, maxDeg, width);
}
bool sliderVec2(Context& ui, Str key, Vec2& value, f32 minV, f32 maxV) {
    return sliderVec2(ui, ui.makeId(key), value, minV, maxV);
}
bool inputInt(Context& ui, Str key, i32& value, i32 step) {
    return inputInt(ui, ui.makeId(key), value, step);
}
bool inputFloat(Context& ui, Str key, f32& value, f32 step, const char* fmt) {
    return inputFloat(ui, ui.makeId(key), value, step, fmt);
}
bool textLink(Context& ui, Str label) {
    return textLink(ui, ui.makeId(label), label);
}

}

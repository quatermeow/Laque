#include "ui/internal.h"
#include <widgets.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace laque {

bool toggle(Context& ui, Str label, bool& value) {
    return toggle(ui, ui.makeId(label), value, label);
}

bool checkbox(Context& ui, Str label, bool& value) {
    return checkbox(ui, ui.makeId(label), value, label);
}

bool slider(Context& ui, Str key, f32& value, f32 minV, f32 maxV, f32 width) {
    return slider(ui, ui.makeId(key), value, minV, maxV, width);
}

bool input(Context& ui, Str key, std::string& text, const InputStyle& style) {
    return input(ui, ui.makeId(key), text, style);
}

bool section(Context& ui, Id id, Str title, bool& open, const Context::Fn& body, const Context::Fn& trailing) {
    const Theme& t = ui.theme();
    f32 hv = ui.hoverAnim(id);
    f32 ex = ui.anim(hashCombine(id, hashId("exp")), open ? 1.0f : 0.0f, AnimSpec::snappy());

    ui.col(Style{}.growW().bdr(Border::bottom(1.0f, t.border)), [&] {
        Response hr = ui.row(id, Style{}.growW().height(32.0f).padXY(12.0f, 0.0f).between().alignMid()
            .fill(Color::lerpOklab(Color::transparent(), t.hoverBg, hv * 0.6f))
            .clickable(), [&] {
            ui.row(Style{}.spaced(7.0f).alignMid(), [&] {
                ui.icon(open ? Icon::ChevronDown : Icon::ChevronRight, 11.5f, t.subtle);
                ui.text(title, TextStyle{}.sz(12.0f).wt(Weight::SemiBold).col(t.text));
            });
            if (trailing) trailing();
        });
        if (hr.clicked) open = !open;

        if (open || ex > 0.02f) {
            ui.col(Style{}.growW().padTRBL(2.0f, 12.0f, 12.0f, 12.0f).spaced(7.0f).clipped().alpha(clampf(ex, 0.0f, 1.0f)), [&] {
                if (body) body();
            });
        }
    });
    return open;
}

bool section(Context& ui, Str title, bool& open, const Context::Fn& body, const Context::Fn& trailing) {
    return section(ui, ui.makeId(title), title, open, body, trailing);
}

void prop(Context& ui, Str label, const Context::Fn& control, f32 labelW) {
    const Theme& t = ui.theme();
    ui.row(Style{}.growW().minSize(0.0f, 24.0f).spaced(8.0f).alignMid(), [&] {
        ui.row(Style{}.width(labelW).fixed().clipped(), [&] {
            ui.text(label, TextStyle{}.sz(12.0f).col(t.muted).trim());
        });
        ui.row(Style{}.growW().minSize(0.0f, 0.0f).alignMid(), [&] {
            if (control) control();
        });
    });
}

void separatorText(Context& ui, Str label) {
    const Theme& t = ui.theme();
    ui.row(Style{}.growW().spaced(8.0f).alignMid().padXY(0.0f, 4.0f), [&] {
        ui.text(label, TextStyle{}.sz(11.0f).wt(Weight::Medium).col(t.subtle));
        ui.divider(false, 1.0f, t.border);
    });
}

bool dragFloat(Context& ui, Id id, f32& value, f32 speed, f32 minV, f32 maxV, const char* fmt, Str prefix, Color prefixColor) {
    const Theme& t = ui.theme();
    f32 hv = ui.hoverAnim(id);
    f32 av = ui.activeAnim(id);
    f32 prev = value;

    char buf[48];
    std::snprintf(buf, sizeof(buf), fmt ? fmt : "%.2f", value);

    Color baseBg = t.dark ? Color::rgba(0, 0, 0, 76) : Color::white();
    Color curBg = Color::lerpOklab(baseBg, t.dark ? t.surface : Color::hex(0xF8F8F6), hv * 0.7f + av * 0.3f);

    Response r = ui.row(id, Style{}.growW().height(24.0f).minSize(40.0f, 24.0f)
        .padXY(7.0f, 0.0f).spaced(6.0f).alignMid().round(5.0f)
        .fill(curBg)
        .bdr(1.0f, Color::lerpOklab(t.border, t.borderStrong, hv > av ? hv : av))
        .clipped().clickable(Cursor::ResizeEW), [&] {
        if (!prefix.empty()) {
            Color pc = prefixColor.visible() ? prefixColor : t.muted;
            ui.text(prefix, TextStyle{}.mono().sz(10.0f).wt(Weight::SemiBold).col(pc));
        }
        ui.text(buf, TextStyle{}.mono().sz(11.5f).col(t.text));
    });

    ContextImpl& c = ui.impl();
    if (r.pressed && c.mousePressedState[0]) {
        c.activeDragId = id;
        c.dragStartMouse = c.mouse;
        c.dragStartVal = value;
    }
    if (c.activeDragId == id && c.mouseDownState[0]) {
        f32 mult = hasMod(c.mods, ModShift) ? 0.1f : (hasMod(c.mods, ModCtrl) ? 5.0f : 1.0f);
        f32 next = c.dragStartVal + (c.mouse.x - c.dragStartMouse.x) * speed * mult;
        if (maxV > minV) next = clampf(next, minV, maxV);
        value = next;
        ui.requestRedraw();
    }
    return std::fabs(value - prev) > 0.00001f;
}

bool dragFloat(Context& ui, Id id, f32& value, f32 speed, f32 minV, f32 maxV, const char* fmt, const DragStyle& style) {
    const Theme& t = ui.theme();
    f32 hv = ui.hoverAnim(id);
    f32 av = ui.activeAnim(id);
    f32 prev = value;

    char buf[48];
    std::snprintf(buf, sizeof(buf), fmt ? fmt : "%.2f", value);

    Color baseBg = style.bg.visible() ? style.bg : (t.dark ? Color::rgba(0, 0, 0, 76) : Color::white());
    Color curBg = Color::lerpOklab(baseBg, baseBg.lighten(t.dark ? 0.05f : -0.02f), hv * 0.7f + av * 0.3f);
    Color bdrCol = style.border.visible() ? style.border : Color::lerpOklab(t.border, t.borderStrong, hv > av ? hv : av);
    Color fgCol = style.text.visible() ? style.text : t.text;

    Style rowSt = Style{}.growW().height(style.h).minSize(40.0f, style.h)
        .padXY(style.padX, 0.0f).alignMid().round(style.radius)
        .fill(curBg)
        .bdr(style.showBorder ? Border::all(1.0f, bdrCol) : Border{})
        .clipped().clickable(Cursor::ResizeEW);
    if (style.centered) rowSt.center();

    TextStyle ts = TextStyle{}.sz(style.fontSize).wt(style.weight).col(fgCol);
    if (style.mono) ts.mono();

    Response r = ui.row(id, rowSt, [&] {
        ui.text(buf, ts);
    });

    ContextImpl& c = ui.impl();
    if (r.pressed && c.mousePressedState[0]) {
        c.activeDragId = id;
        c.dragStartMouse = c.mouse;
        c.dragStartVal = value;
    }
    if (c.activeDragId == id && c.mouseDownState[0]) {
        f32 mult = hasMod(c.mods, ModShift) ? 0.1f : (hasMod(c.mods, ModCtrl) ? 5.0f : 1.0f);
        f32 next = c.dragStartVal + (c.mouse.x - c.dragStartMouse.x) * speed * mult;
        if (maxV > minV) next = clampf(next, minV, maxV);
        value = next;
        ui.requestRedraw();
    }
    return std::fabs(value - prev) > 0.00001f;
}

bool dragFloat(Context& ui, Str key, f32& value, f32 speed, f32 minV, f32 maxV, const char* fmt) {
    return dragFloat(ui, ui.makeId(key), value, speed, minV, maxV, fmt);
}

bool dragInt(Context& ui, Id id, i32& value, f32 speed, i32 minV, i32 maxV, Str prefix, Color prefixColor) {
    const Theme& t = ui.theme();
    f32 hv = ui.hoverAnim(id);
    f32 av = ui.activeAnim(id);
    i32 prev = value;

    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d", value);

    Color baseBg = t.dark ? Color::rgba(0, 0, 0, 76) : Color::white();
    Color curBg = Color::lerpOklab(baseBg, t.dark ? t.surface : Color::hex(0xF8F8F6), hv * 0.7f + av * 0.3f);

    Response r = ui.row(id, Style{}.growW().height(24.0f).minSize(36.0f, 24.0f)
        .padXY(7.0f, 0.0f).spaced(6.0f).alignMid().round(5.0f)
        .fill(curBg)
        .bdr(1.0f, Color::lerpOklab(t.border, t.borderStrong, hv > av ? hv : av))
        .clipped().clickable(Cursor::ResizeEW), [&] {
        if (!prefix.empty()) {
            Color pc = prefixColor.visible() ? prefixColor : t.muted;
            ui.text(prefix, TextStyle{}.mono().sz(10.0f).wt(Weight::SemiBold).col(pc));
        }
        ui.text(buf, TextStyle{}.mono().sz(11.5f).col(t.text));
    });

    ContextImpl& c = ui.impl();
    if (r.pressed && c.mousePressedState[0]) {
        c.activeDragId = id;
        c.dragStartMouse = c.mouse;
        c.dragStartVal = static_cast<f32>(value);
    }
    if (c.activeDragId == id && c.mouseDownState[0]) {
        f32 mult = hasMod(c.mods, ModShift) ? 0.25f : (hasMod(c.mods, ModCtrl) ? 4.0f : 1.0f);
        i32 next = static_cast<i32>(std::round(c.dragStartVal + (c.mouse.x - c.dragStartMouse.x) * speed * mult));
        if (maxV > minV) next = std::clamp(next, minV, maxV);
        value = next;
        ui.requestRedraw();
    }
    return value != prev;
}

bool dragVec3(Context& ui, Id id, Vec3& value, f32 speed, const char* fmt, bool colorAxes) {
    Color cx = colorAxes ? Color::hex(0xDC6B6B) : ui.theme().muted;
    Color cy = colorAxes ? Color::hex(0x63B37A) : ui.theme().muted;
    Color cz = colorAxes ? Color::hex(0x639CD9) : ui.theme().muted;
    bool ch = false;
    ui.row(Style{}.growW().spaced(4.0f).alignMid(), [&] {
        ch |= dragFloat(ui, hashCombine(id, hashId("x")), value.x, speed, 0.0f, 0.0f, fmt, "X", cx);
        ch |= dragFloat(ui, hashCombine(id, hashId("y")), value.y, speed, 0.0f, 0.0f, fmt, "Y", cy);
        ch |= dragFloat(ui, hashCombine(id, hashId("z")), value.z, speed, 0.0f, 0.0f, fmt, "Z", cz);
    });
    return ch;
}

bool dragVec3(Context& ui, Str key, Vec3& value, f32 speed, const char* fmt, bool colorAxes) {
    return dragVec3(ui, ui.makeId(key), value, speed, fmt, colorAxes);
}

bool segmented(Context& ui, Id id, i32& selected, Span<const Str> items, f32 height) {
    const Theme& t = ui.theme();
    bool changed = false;
    f32 h = std::floor(height + 0.5f);
    f32 bdrW = 1.0f;
    f32 pad = 2.0f;
    f32 itemH = h - (pad + bdrW) * 2.0f;
    f32 outerR = 7.0f;
    f32 innerR = outerR - (pad + bdrW);

    Color trackBg = t.dark ? Color::rgba(0, 0, 0, 96) : Color::hex(0xE4E4E0);
    Color pillBg = t.dark ? t.elevated : Color::white();

    ui.row(id, Style{}.height(h).padAll(pad).spaced(2.0f).alignMid().fixed()
        .fill(trackBg).round(outerR).bdr(bdrW, t.border), [&] {
        for (u32 i = 0; i < items.count; ++i) {
            Id iid = hashInt(id, i + 1);
            bool active = (selected == static_cast<i32>(i));
            f32 hv = ui.hoverAnim(iid);
            Color bg = active ? pillBg : Color::lerpOklab(Color::transparent(), t.hoverBg, hv);
            Color fg = active ? t.text : Color::lerpOklab(t.muted, t.text, hv);
            Response r = ui.row(iid, Style{}.height(itemH).padXY(10.0f, 0.0f).center().fixed()
                .fill(bg).round(innerR)
                .shd(active ? Shadow::drop(0.0f, 1.0f, 2.0f, 0.0f, Color::black(t.dark ? 0.34f : 0.10f)) : Shadow{})
                .rim(active && t.dark ? t.rim : Color::transparent())
                .clickable(), [&] {
                ui.text(items[i], TextStyle{}.sz(11.5f).wt(active ? Weight::Medium : Weight::Regular).col(fg));
            });
            if (r.clicked && !active) {
                selected = static_cast<i32>(i);
                changed = true;
            }
        }
    });
    return changed;
}

bool segmented(Context& ui, Str key, i32& selected, Span<const Str> items, f32 height) {
    return segmented(ui, ui.makeId(key), selected, items, height);
}

}

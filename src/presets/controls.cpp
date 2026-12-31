#include "core/str.h"
#include <widgets.h>
#include <cmath>
#include <cstdio>

namespace laque {

bool toggle(Context& ui, Id id, bool& value, Str label, const ToggleStyle& style) {
    const Theme& t = ui.theme();
    f32 pos = ui.anim(hashCombine(id, hashId("tog")), value ? 1.0f : 0.0f, AnimSpec::snappy());
    f32 w = style.w != 34.0f ? style.w : 32.0f;
    f32 h = style.h != 18.0f ? style.h : 18.0f;
    f32 pad = style.knobPad;
    Color offBg = style.trackBg.visible() ? style.trackBg : (t.dark ? Color::rgba(255, 255, 255, 28) : Color::hex(0xD6D6D2));
    Color onBg = style.activeBg.visible() ? style.activeBg : t.accent;
    bool lightAccentOnDark = t.dark && !style.activeBg.visible() && onBg.r > 0.7f && onBg.g > 0.7f && onBg.b > 0.7f;
    if (lightAccentOnDark) onBg = Color::hex(0x747C8C);
    Color track = Color::lerpOklab(offBg, onBg, pos);
    f32 knobSz = h - pad * 2.0f;
    f32 travel = w - h;
    Color kIdle = style.idleKnob.visible() ? style.idleKnob : Color::hex(0xF0F2F6);
    Color kAct = style.activeKnob.visible() ? style.activeKnob : Color::white();
    Color knobCol = Color::lerpOklab(kIdle, kAct, pos);
    Border bdr = !style.showBorder ? Border{}
        : (style.border.visible() ? Border::all(1.0f, style.border)
        : (t.dark ? Border::all(1.0f, Color::lerpOklab(Color::rgba(255, 255, 255, 30), onBg.withAlpha(0.65f), pos)) : Border{}));
    Radius trackRad = style.radius >= 0.0f ? Radius::all(style.radius) : Radius::pill();
    Radius knobRad = style.knobRadius >= 0.0f ? Radius::all(style.knobRadius) : Radius::pill();

    ui.setA11y(id, A11yRole::Toggle, label, value ? "On" : "Off", value, true, false);
    Response r = ui.row(id, Style{}.spaced(8.0f).alignMid().clickable(), [&] {
        ui.row(Style{}.size(w, h).padAll(pad).alignMid().fixed()
            .fill(track).round(trackRad).bdr(bdr)
            .rim(t.dark ? Color::rgba(255, 255, 255, 26) : Color::transparent()), [&] {
            Style ks = Style{}.size(knobSz, knobSz)
                .absolute(pad + pos * travel, pad)
                .fill(knobCol).round(knobRad)
                .shd(Shadow::drop(0.0f, 1.5f, 4.0f, 0.0f, Color::black(0.42f)));
            if (style.knobRingWidth > 0.0f && style.knobRingColor.visible()) {
                ks.bdr(style.knobRingWidth, style.knobRingColor);
            }
            ui.box(ks);
        });
        if (!label.empty()) {
            ui.text(label, TextStyle{}.sz(12.5f).col(t.text));
        }
    });
    if (r.clicked) {
        value = !value;
        return true;
    }
    return false;
}

bool checkbox(Context& ui, Id id, bool& value, Str label) {
    const Theme& t = ui.theme();
    f32 hv = ui.hoverAnim(id);
    f32 ck = ui.anim(hashCombine(id, hashId("chk")), value ? 1.0f : 0.0f, AnimSpec::timed(0.12f));
    Color idleBg = t.dark ? Color::rgba(0, 0, 0, 84) : Color::white();
    Color bg = Color::lerpOklab(idleBg, t.accent, ck);
    Color bdrCol = value ? t.accent : Color::lerpOklab(t.border, t.borderStrong, hv);
    Color checkCol = t.accentText;

    ui.setA11y(id, A11yRole::CheckBox, label, value ? "Checked" : "Unchecked", value, true, false);
    Response r = ui.row(id, Style{}.spaced(8.0f).alignMid().clickable(), [&] {
        ui.row(Style{}.size(15.0f, 15.0f).center().fixed()
            .fill(bg).round(4.0f).bdr(1.0f, bdrCol), [&] {
            if (ck > 0.05f) {
                ui.icon(Icon::Check, 10.5f, checkCol.mulAlpha(ck));
            }
        });
        if (!label.empty()) {
            ui.text(label, TextStyle{}.sz(12.5f).col(t.text));
        }
    });
    if (r.clicked) {
        value = !value;
        return true;
    }
    return false;
}

bool slider(Context& ui, Id id, f32& value, f32 minV, f32 maxV, f32 width, const SliderStyle& style) {
    const Theme& t = ui.theme();
    f32 range = maxV > minV ? maxV - minV : 1.0f;
    f32 frac = clampf((value - minV) / range, 0.0f, 1.0f);
    f32 hv = ui.hoverAnim(id);
    bool changed = false;

    f32 w = style.w != 180.0f ? style.w : width;
    f32 trackH = style.trackH != 4.0f ? style.trackH : 4.0f;
    f32 knobSz = style.knobSize != 14.0f ? style.knobSize : 13.0f;
    Color trBg = style.track.visible() ? style.track : (t.dark ? Color::rgba(255, 255, 255, 36) : Color::hex(0xDCDCD8));
    Color flBg = style.fill.visible() ? style.fill : t.accent;
    Color knBg = style.knob.visible() ? style.knob : Color::white();
    f32 rowH = knobSz + 8.0f;
    f32 knobY = (rowH - knobSz) * 0.5f;
    f32 drawKnob = knobSz + hv * 1.5f;
    Radius trackRad = style.radius >= 0.0f ? Radius::all(style.radius) : Radius::pill();
    Color dotAct = style.activeDotColor.visible() ? style.activeDotColor : flBg;
    Color dotIdle = style.idleDotColor.visible() ? style.idleDotColor : trBg;

    char a11yBuf[32];
    if (ui.a11yEnabled()) {
        std::snprintf(a11yBuf, sizeof(a11yBuf), "%.2f", value);
        ui.setA11y(id, A11yRole::Slider, {}, a11yBuf);
    }
    Response r = ui.row(id, Style{}.size(w, rowH).alignMid().fixed().clickable(), [&] {
        ui.box(Style{}.growW().height(trackH).fill(trBg).round(trackRad), [&] {
            if (style.showFill && frac > 0.002f) {
                ui.box(Style{}.size(w * frac, trackH).absolute(0.0f, 0.0f).fill(flBg).round(trackRad));
            }
        });
        if (style.dotMode && style.steps >= 2) {
            f32 ds = style.dotSize > 1.0f ? style.dotSize : 5.0f;
            for (i32 i = 0; i < style.steps; ++i) {
                f32 df = static_cast<f32>(i) / static_cast<f32>(style.steps - 1);
                bool activeDot = df <= frac + 0.001f;
                ui.box(Style{}.size(ds, ds)
                    .absolute(clampf(w * df - ds * 0.5f, 0.0f, w - ds), (rowH - ds) * 0.5f)
                    .pill().fill(activeDot ? dotAct : dotIdle));
            }
        }
        ui.box(Style{}.size(drawKnob, drawKnob)
            .absolute(clampf(w * frac - drawKnob * 0.5f, 0.0f, w - drawKnob), knobY - hv * 0.75f)
            .fill(knBg).pill()
            .bdr(style.knobBorder ? Border::all(1.0f, t.dark ? Color::black(0.28f) : Color::rgba(18, 18, 20, 38)) : Border{})
            .shd(Shadow::drop(0.0f, 1.5f, 5.0f, 0.0f, Color::black(0.45f))));
    });

    if ((r.pressed || r.clicked) && ui.mouseDown(MouseBtn::Left)) {
        Rect rr = ui.prevRect(id);
        if (rr.w > 1.0f) {
            f32 nf = clampf((ui.mousePos().x - rr.x) / rr.w, 0.0f, 1.0f);
            if (style.steps >= 2) {
                f32 denom = static_cast<f32>(style.steps - 1);
                nf = std::floor(nf * denom + 0.5f) / denom;
            }
            f32 nv = minV + nf * range;
            if (std::fabs(nv - value) > 0.0001f) {
                value = nv;
                changed = true;
            }
        }
    }
    return changed;
}

void progressBar(Context& ui, f32 value, f32 height, Color fill) {
    const Theme& t = ui.theme();
    f32 p = clampf(value, 0.0f, 1.0f);
    Color fc = fill.visible() ? fill : t.accent;
    ui.row(Style{}.growW().height(height)
        .fill(t.dark ? Color::rgba(0, 0, 0, 92) : Color::rgba(18, 18, 20, 14))
        .pill().clipped(), [&] {
        if (p > 0.001f) {
            ui.box(Style{ .w = Size::pct(p), .h = Size::px(height), .bg = fc, .radius = Radius::pill() });
        }
    });
}

bool splitPane(Context& ui, Id id, bool vertical, f32& value, f32 minV, f32 maxV, f32 thickness, bool invert) {
    const Theme& t = ui.theme();
    f32 hv = ui.hoverAnim(id);
    f32 av = ui.activeAnim(id);
    f32 glow = hv > av ? hv : av;

    Style s{};
    if (vertical) {
        s.w = Size::grow();
        s.h = Size::px(thickness);
        s.cursor = Cursor::ResizeNS;
    } else {
        s.w = Size::px(thickness);
        s.h = Size::grow();
        s.cursor = Cursor::ResizeEW;
    }
    s.shrink = 0.0f;
    s.interactive = true;
    s.align = Align::Center;
    s.justify = Justify::Center;

    Color lineCol = Color::lerpOklab(t.border, t.borderStrong, glow);
    ui.box(id, s, [&] {
        Style bar{};
        if (vertical) {
            bar.w = Size::grow();
            bar.h = Size::px(1.0f);
        } else {
            bar.w = Size::px(1.0f);
            bar.h = Size::grow();
        }
        bar.bg = lineCol;
        ui.box(bar);
    });

    f32 prev = value;
    ui.registerDragValue(id, &value, minV, maxV, vertical, invert);
    return std::fabs(value - prev) > 0.01f;
}

bool input(Context& ui, Id id, std::string& text, const InputStyle& style) {
    const Theme& t = ui.theme();
    if (style.focusOnMount && ui.focusedId() == kNoId) {
        ui.setFocus(id);
    }

    bool foc = ui.focused(id);
    if (foc) ui.setTextInputFocused(true);
    ui.setA11y(id, A11yRole::TextInput, style.placeholder, text);
    f32 hv = ui.hoverAnim(id);
    f32 fa = ui.focusAnim(id);
    bool changed = false;

    if (foc) {
        auto chars = ui.textInputs();
        for (u32 i = 0; i < chars.count; ++i) {
            char buf[4];
            u32 n = utf8Encode(chars[i], buf);
            text.append(buf, n);
            changed = true;
        }
        if (ui.keyPressed(Key::Backspace, ModNone) && !text.empty()) {
            text.resize(utf8Prev(text, text.size()));
            changed = true;
        }
        if (ui.keyPressed(Key::Backspace, ModCtrl) && !text.empty()) {
            text.resize(utf8WordLeft(text, text.size()));
            changed = true;
        }
        if (ui.keyPressed(Key::V, ModCtrl)) {
            Str clip = ui.clipboard();
            for (char ch : clip) {
                if (ch != '\r' && ch != '\n') {
                    text.push_back(ch);
                    changed = true;
                }
            }
        }
        if (ui.keyPressed(Key::Escape, ModNone)) {
            ui.clearFocus();
        }
    }

    Color bg = style.bg.visible() ? style.bg : (t.dark ? Color::rgba(0, 0, 0, 74) : Color::white());
    Color baseBdr = style.border.visible() ? style.border : t.border;
    Color bdrCol = Color::lerpOklab(Color::lerpOklab(baseBdr, t.borderStrong, hv), t.borderStrong.lighten(0.18f), fa);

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

    TextStyle ts{ .size = style.fontSize, .color = text.empty() ? t.subtle : t.text };
    ui.row(id, s, [&] {
        if (style.icon != Icon::None) {
            ui.icon(style.icon, 13.5f, foc ? t.text : t.muted);
        }
        ui.text(text.empty() ? style.placeholder : Str(text), ts);
        if (foc) {
            if (std::fmod(ui.time(), 1.0) < 0.55) {
                ui.box(Style{}.size(1.5f, style.fontSize + 2.0f).fixed().fill(t.text));
            }
            ui.requestRedraw();
        }
    });

    return changed;
}

}

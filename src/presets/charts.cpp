#include <kit.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace laque {

namespace {

constexpr f32 kPi = 3.1415926535f;

}

void plotLines(Context& ui, Str key, Span<const PlotSeries> series, f32 minV, f32 maxV, f32 height) {
    const Theme& t = ui.theme();
    Id id = ui.makeId(key);
    f32 range = maxV > minV ? (maxV - minV) : 1.0f;
    Rect prev = ui.prevRect(id);
    Vec2 mouse = ui.mousePos();
    bool isHov = ui.hovered(id) && prev.w > 10.0f;

    struct CopySeries {
        std::vector<f32> vals;
        Color col;
        bool fill;
        std::string name;
    };
    std::vector<CopySeries> copied;
    copied.reserve(series.count);
    for (u32 i = 0; i < series.count; ++i) {
        Color c = series[i].color.visible() ? series[i].color : t.accent;
        copied.push_back({ { series[i].values.begin(), series[i].values.end() }, c, series[i].fill, std::string(series[i].name) });
    }

    Color gridC = t.dark ? Color::rgba(255, 255, 255, 16) : Color::rgba(0, 0, 0, 14);
    Color curC = t.text.withAlpha(0.35f);
    f32 hovFrac = isHov ? clampf((mouse.x - prev.x - 10.0f) / std::max(prev.w - 20.0f, 1.0f), 0.0f, 1.0f) : -1.0f;

    ui.box(id, Style{}.wPct(1.0f).height(height).fill(t.dark ? Color::hex(0x0C1016) : Color::white())
        .round(10.0f).bdr(1.0f, t.border).clipped().clickable(Cursor::Arrow), [&] {
        ui.canvas(hashCombine(id, hashId("pl")), Style{}.absolute(0.0f, 0.0f).wPct(1.0f).hPct(1.0f),
            [copied, minV, range, gridC, curC, hovFrac](Context& c, Rect r, Rect clip, Vec4 cr, u8 layer) {
                f32 padX = 10.0f, padY = 28.0f;
                f32 iw = std::max(r.w - padX * 2.0f, 1.0f);
                f32 ih = std::max(r.h - padY - 18.0f, 1.0f);
                for (int g = 0; g <= 3; ++g) {
                    f32 gy = r.y + padY + ih * (static_cast<f32>(g) / 3.0f);
                    Path line;
                    line.moveTo(r.x + padX, gy).lineTo(r.right() - padX, gy);
                    line.stroke(c, 1.0f, gridC, clip, layer, 0.2f, cr);
                }
                for (const auto& s : copied) {
                    if (s.vals.size() < 2) continue;
                    Path p;
                    f32 stepX = iw / static_cast<f32>(s.vals.size() - 1);
                    for (size_t i = 0; i < s.vals.size(); ++i) {
                        f32 x = r.x + padX + static_cast<f32>(i) * stepX;
                        f32 f = clampf((s.vals[i] - minV) / range, 0.0f, 1.0f);
                        f32 y = r.y + padY + (1.0f - f) * ih;
                        if (i == 0) p.moveTo(x, y);
                        else p.lineTo(x, y);
                    }
                    if (s.fill) {
                        Path fp = p;
                        fp.lineTo(r.x + padX + iw, r.y + padY + ih).lineTo(r.x + padX, r.y + padY + ih).close();
                        fp.fillGrad(c, { r.x, r.y + padY }, { r.x, r.y + padY + ih },
                            s.col.withAlpha(0.18f), s.col.withAlpha(0.0f), clip, layer, cr);
                    }
                    p.stroke(c, 2.0f, s.col, clip, layer, 0.8f, cr);
                }
                if (hovFrac >= 0.0f) {
                    f32 cx = r.x + padX + hovFrac * iw;
                    Path vl;
                    vl.moveTo(cx, r.y + padY).lineTo(cx, r.y + padY + ih);
                    vl.stroke(c, 1.0f, curC, clip, layer, 0.4f, cr);
                }
            });

        char loTxt[24], hiTxt[24];
        std::snprintf(loTxt, sizeof(loTxt), "%.0f", minV);
        std::snprintf(hiTxt, sizeof(hiTxt), "%.0f", maxV);
        ui.row(Style{}.absolute(10.0f, 6.0f, 1).spaced(12.0f).alignMid(), [&] {
            ui.text(hiTxt, TextStyle{}.mono().sz(10.0f).col(t.subtle));
            for (const auto& s : copied) {
                ui.row(Style{}.spaced(5.0f).alignMid(), [&] {
                    ui.box(Style{}.size(7.0f, 7.0f).pill().fill(s.col));
                    ui.text(s.name, TextStyle{}.sz(10.5f).col(t.muted));
                });
            }
        });
        ui.row(Style{}.absolute(10.0f, height - 18.0f, 1), [&] {
            ui.text(loTxt, TextStyle{}.mono().sz(10.0f).col(t.subtle));
        });
    });

    if (hovFrac >= 0.0f && !copied.empty() && !copied[0].vals.empty()) {
        size_t idx = static_cast<size_t>(hovFrac * static_cast<f32>(copied[0].vals.size() - 1) + 0.5f);
        if (idx >= copied[0].vals.size()) idx = copied[0].vals.size() - 1;
        char tip[64];
        std::snprintf(tip, sizeof(tip), "%s: %.1f", copied[0].name.c_str(), copied[0].vals[idx]);
        tooltip(ui, tip, { mouse.x - 4.0f, prev.y + 8.0f, 8.0f, 8.0f });
    }
}

void barChart(Context& ui, Str key, Span<const f32> values, Span<const Str> labels, f32 maxV, f32 height, Color color) {
    const Theme& t = ui.theme();
    Color baseCol = color.visible() ? color : t.accent;
    f32 mx = maxV > 0.001f ? maxV : 1.0f;
    Id base = ui.makeId(key);
    ui.col(base, Style{}.wPct(1.0f).height(height).padTRBL(14.0f, 12.0f, 10.0f, 12.0f).spaced(6.0f)
        .fill(t.dark ? Color::hex(0x0C1016) : Color::white()).round(10.0f).bdr(1.0f, t.border), [&] {
        ui.row(Style{}.grow().wPct(1.0f).spaced(8.0f).alignEnd(), [&] {
            f32 barMaxH = std::max(height - 48.0f, 20.0f);
            for (u32 i = 0; i < values.count; ++i) {
                Id bid = hashInt(base, i + 1);
                f32 hv = ui.hoverAnim(bid);
                f32 frac = clampf(values[i] / mx, 0.0f, 1.0f);
                f32 bh = std::max(4.0f, barMaxH * frac);
                ui.col(bid, Style{}.growW().alignMid().clickable(Cursor::Arrow), [&] {
                    ui.box(Style{}.wPct(1.0f).height(bh).round(Radius::top(5.0f))
                        .fillV(baseCol.lighten(0.10f * hv), baseCol.withAlpha(0.55f + 0.35f * hv)));
                });
            }
        });
        if (labels.count > 0) {
            ui.row(Style{}.wPct(1.0f).spaced(8.0f), [&] {
                for (u32 i = 0; i < labels.count && i < values.count; ++i) {
                    ui.row(Style{}.growW().center(), [&] {
                        ui.text(labels[i], TextStyle{}.mono().sz(10.0f).col(t.subtle));
                    });
                }
            });
        }
    });
}

void gauge(Context& ui, Str key, f32 value01, Str title, Str readout, f32 size, Color color) {
    const Theme& t = ui.theme();
    Color ac = color.visible() ? color : t.accent;
    Color trk = t.dark ? Color::rgba(255, 255, 255, 22) : Color::rgba(0, 0, 0, 18);
    f32 v = clampf(value01, 0.0f, 1.0f);
    ui.col(ui.makeId(key), Style{}.size(size, size).center(), [&] {
        ui.canvas(Style{}.absolute(0.0f, 0.0f).size(size, size), [v, ac, trk](Context& c, Rect r, Rect clip, Vec4 cr, u8 layer) {
            Vec2 cen = { r.cx(), r.cy() };
            f32 rad = std::min(r.w, r.h) * 0.5f - 10.0f;
            f32 start = kPi * 0.75f;
            f32 sweep = kPi * 1.5f;
            Path tp, vp;
            constexpr int segs = 40;
            for (int i = 0; i <= segs; ++i) {
                f32 a = start + sweep * static_cast<f32>(i) / segs;
                Vec2 p = { cen.x + std::cos(a) * rad, cen.y + std::sin(a) * rad };
                if (i == 0) tp.moveTo(p);
                else tp.lineTo(p);
            }
            tp.stroke(c, 7.5f, trk, clip, layer, 0.85f, cr);
            int vsegs = std::max(2, static_cast<int>(segs * v));
            for (int i = 0; i <= vsegs; ++i) {
                f32 a = start + sweep * v * static_cast<f32>(i) / vsegs;
                Vec2 p = { cen.x + std::cos(a) * rad, cen.y + std::sin(a) * rad };
                if (i == 0) vp.moveTo(p);
                else vp.lineTo(p);
            }
            vp.stroke(c, 11.0f, ac.withAlpha(0.16f), clip, layer, 1.0f, cr);
            vp.stroke(c, 7.5f, ac, clip, layer, 0.85f, cr);
        });
        ui.col(Style{}.center().spaced(2.0f), [&] {
            ui.text(readout, TextStyle{}.sz(20.0f).wt(Weight::Bold).col(t.text));
            ui.text(title, TextStyle{}.sz(11.0f).col(t.muted));
        });
    });
}

void donutChart(Context& ui, Str key, Span<const DonutSlice> slices, f32 size, Str centerText) {
    const Theme& t = ui.theme();
    f32 total = 0.0f;
    for (u32 i = 0; i < slices.count; ++i) total += std::max(slices[i].value, 0.0f);
    if (total <= 0.001f) total = 1.0f;
    std::vector<DonutSlice> cp(slices.begin(), slices.end());
    ui.row(ui.makeId(key), Style{}.spaced(16.0f).alignMid(), [&] {
        ui.col(Style{}.size(size, size).center().fixed(), [&] {
            ui.canvas(Style{}.absolute(0.0f, 0.0f).size(size, size), [cp, total](Context& c, Rect r, Rect clip, Vec4 cr, u8 layer) {
                Vec2 cen = { r.cx(), r.cy() };
                f32 rad = std::min(r.w, r.h) * 0.5f - 10.0f;
                f32 ang = -kPi * 0.5f;
                for (const auto& s : cp) {
                    f32 sw = (std::max(s.value, 0.0f) / total) * (kPi * 2.0f);
                    if (sw < 0.02f) continue;
                    Path p;
                    int segs = std::max(4, static_cast<int>(sw * 12.0f));
                    for (int i = 0; i <= segs; ++i) {
                        f32 a = ang + sw * static_cast<f32>(i) / segs;
                        Vec2 pt = { cen.x + std::cos(a) * rad, cen.y + std::sin(a) * rad };
                        if (i == 0) p.moveTo(pt);
                        else p.lineTo(pt);
                    }
                    p.stroke(c, 12.0f, s.color, clip, layer, 0.85f, cr);
                    ang += sw;
                }
            });
            if (!centerText.empty()) {
                ui.text(centerText, TextStyle{}.sz(15.0f).wt(Weight::Bold).col(t.text));
            }
        });
        ui.col(Style{}.spaced(6.0f), [&] {
            for (const auto& s : cp) {
                ui.row(Style{}.spaced(7.0f).alignMid(), [&] {
                    ui.box(Style{}.size(8.0f, 8.0f).pill().fill(s.color));
                    ui.text(s.label, TextStyle{}.sz(12.0f).col(t.muted));
                });
            }
        });
    });
}

bool rangeSlider(Context& ui, Str key, f32& lo, f32& hi, f32 minV, f32 maxV, f32 width) {
    const Theme& t = ui.theme();
    Id id = ui.makeId(key);
    Id idLo = hashCombine(id, hashId("lo"));
    Id idHi = hashCombine(id, hashId("hi"));
    f32 range = maxV > minV ? (maxV - minV) : 1.0f;
    f32 ksz = 14.0f;
    f32 trackW = std::max(width - ksz, 1.0f);
    bool changed = false;
    Rect tr = ui.prevRect(id);
    Vec2 mouse = ui.mousePos();

    if (ui.pressed(idLo) && ui.mouseDown(MouseBtn::Left) && tr.w > ksz) {
        f32 f = clampf((mouse.x - tr.x - ksz * 0.5f) / trackW, 0.0f, 1.0f);
        lo = std::min(minV + f * range, hi);
        changed = true;
    }
    if (ui.pressed(idHi) && ui.mouseDown(MouseBtn::Left) && tr.w > ksz) {
        f32 f = clampf((mouse.x - tr.x - ksz * 0.5f) / trackW, 0.0f, 1.0f);
        hi = std::max(minV + f * range, lo);
        changed = true;
    }

    f32 f0 = clampf((lo - minV) / range, 0.0f, 1.0f);
    f32 f1 = clampf((hi - minV) / range, 0.0f, 1.0f);
    f32 x0 = f0 * trackW;
    f32 x1 = f1 * trackW;

    ui.box(id, Style{}.size(width, 22.0f).fixed(), [&] {
        ui.box(Style{}.size(width, 4.0f).absolute(0.0f, 9.0f).pill()
            .fill(t.dark ? Color::rgba(255, 255, 255, 24) : Color::rgba(0, 0, 0, 22)));
        ui.box(Style{}.size(std::max(4.0f, x1 - x0), 4.0f).absolute(x0 + ksz * 0.5f, 9.0f).pill().fill(t.accent));
        ui.box(idLo, Style{}.size(ksz, ksz).absolute(x0, 4.0f, 1).pill()
            .fill(Color::white()).bdr(1.5f, t.accent).clickable(Cursor::Hand));
        ui.box(idHi, Style{}.size(ksz, ksz).absolute(x1, 4.0f, 1).pill()
            .fill(Color::white()).bdr(1.5f, t.accent).clickable(Cursor::Hand));
    });
    return changed;
}

bool knob(Context& ui, Str key, f32& value, f32 minV, f32 maxV, f32 size, Str title, const char* fmt) {
    const Theme& t = ui.theme();
    Id id = ui.makeId(key);
    f32 range = maxV > minV ? (maxV - minV) : 1.0f;
    f32 prev = value;
    f32 v = clampf((value - minV) / range, 0.0f, 1.0f);
    Color ac = t.accent;
    Color trk = t.dark ? Color::rgba(255, 255, 255, 24) : Color::rgba(0, 0, 0, 20);
    Color body = t.dark ? t.elevated : Color::white();

    Response r = ui.col(id, Style{}.alignMid().spaced(4.0f).clickable(Cursor::ResizeNS), [&] {
        ui.canvas(Style{}.size(size, size).fixed(), [v, ac, trk, body](Context& c, Rect rc, Rect clip, Vec4 cr, u8 layer) {
            Vec2 cen = { rc.cx(), rc.cy() };
            f32 rad = std::min(rc.w, rc.h) * 0.5f - 5.0f;
            f32 start = kPi * 0.75f;
            f32 sweep = kPi * 1.5f;
            Path tp, vp;
            for (int i = 0; i <= 24; ++i) {
                f32 a = start + sweep * static_cast<f32>(i) / 24.0f;
                Vec2 p = { cen.x + std::cos(a) * rad, cen.y + std::sin(a) * rad };
                if (i == 0) tp.moveTo(p);
                else tp.lineTo(p);
            }
            tp.stroke(c, 3.5f, trk, clip, layer, 0.75f, cr);
            int vsegs = std::max(2, static_cast<int>(24 * v));
            for (int i = 0; i <= vsegs; ++i) {
                f32 a = start + sweep * v * static_cast<f32>(i) / vsegs;
                Vec2 p = { cen.x + std::cos(a) * rad, cen.y + std::sin(a) * rad };
                if (i == 0) vp.moveTo(p);
                else vp.lineTo(p);
            }
            vp.stroke(c, 3.5f, ac, clip, layer, 0.75f, cr);
            Path disk;
            disk.circle(cen, rad - 7.0f, 20);
            disk.fill(c, body, clip, layer, cr);
            f32 cur = start + sweep * v;
            Path ind;
            ind.moveTo({ cen.x + std::cos(cur) * 4.0f, cen.y + std::sin(cur) * 4.0f })
               .lineTo({ cen.x + std::cos(cur) * (rad - 9.0f), cen.y + std::sin(cur) * (rad - 9.0f) });
            ind.stroke(c, 2.2f, ac, clip, layer, 0.65f, cr);
        });
        char buf[24];
        std::snprintf(buf, sizeof(buf), fmt ? fmt : "%.2f", value);
        ui.text(buf, TextStyle{}.mono().sz(10.5f).col(t.text));
        if (!title.empty()) ui.text(title, TextStyle{}.sz(11.0f).col(t.muted));
    });

    if (r.pressed && ui.mouseDown(MouseBtn::Left)) {
        f32 dy = -ui.mouseDelta().y;
        f32 mult = hasMod(ui.modifiers(), ModShift) ? 0.2f : 1.0f;
        value = clampf(value + dy * range * 0.006f * mult, minV, maxV);
        ui.requestRedraw();
    }
    return std::fabs(value - prev) > 0.0001f;
}

}

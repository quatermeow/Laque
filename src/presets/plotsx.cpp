#include <kit.h>
#include <tools.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace laque {

void PlotViewState::reset(f32 minY, f32 maxY) {
    xMin = 0.0f;
    xMax = 1.0f;
    yMin = minY;
    yMax = maxY > minY ? maxY : minY + 1.0f;
    init = true;
    panning = false;
}

void plotLinesEx(Context& ui, Str key, Span<const PlotSeriesInfo> series, f32 defaultMinV, f32 defaultMaxV,
    PlotViewState& view, f32 height) {
    if (!view.init) view.reset(defaultMinV, defaultMaxV);
    const Theme& t = ui.theme();
    Id id = ui.makeId(key);
    Rect prev = ui.prevRect(id);
    Vec2 mouse = ui.mousePos();
    bool isHov = ui.hovered(id) && prev.w > 20.0f;

    if (isHov && std::fabs(ui.wheelDelta().y) > 0.001f) {
        f32 zoom = ui.wheelDelta().y > 0.0f ? 0.85f : 1.18f;
        f32 fx = clampf((mouse.x - prev.x) / std::max(prev.w, 1.0f), 0.0f, 1.0f);
        f32 fy = 1.0f - clampf((mouse.y - prev.y) / std::max(prev.h, 1.0f), 0.0f, 1.0f);
        f32 xSpan = clampf((view.xMax - view.xMin) * zoom, 0.05f, 1.0f);
        f32 ySpan = std::max((view.yMax - view.yMin) * zoom, 0.05f);
        f32 cx = lerpf(view.xMin, view.xMax, fx);
        f32 cy = lerpf(view.yMin, view.yMax, fy);
        view.xMin = clampf(cx - xSpan * fx, 0.0f, 1.0f - xSpan);
        view.xMax = view.xMin + xSpan;
        view.yMin = cy - ySpan * fy;
        view.yMax = view.yMin + ySpan;
        ui.requestRedraw();
    }
    if (isHov && ui.mouseDoubleClicked()) view.reset(defaultMinV, defaultMaxV);
    if (isHov && ui.mouseClicked(MouseBtn::Middle)) {
        view.panning = true;
        view.panStartMouse = mouse;
        view.panStartXMin = view.xMin; view.panStartXMax = view.xMax;
        view.panStartYMin = view.yMin; view.panStartYMax = view.yMax;
    }
    if (view.panning) {
        if (ui.mouseDown(MouseBtn::Middle) && prev.w > 1.0f && prev.h > 1.0f) {
            f32 dx = (mouse.x - view.panStartMouse.x) / prev.w * (view.panStartXMax - view.panStartXMin);
            f32 dy = (mouse.y - view.panStartMouse.y) / prev.h * (view.panStartYMax - view.panStartYMin);
            f32 xSpan = view.panStartXMax - view.panStartXMin;
            view.xMin = clampf(view.panStartXMin - dx, 0.0f, 1.0f - xSpan);
            view.xMax = view.xMin + xSpan;
            view.yMin = view.panStartYMin + dy;
            view.yMax = view.panStartYMax + dy;
            ui.requestRedraw();
        } else {
            view.panning = false;
        }
    }

    struct CopyS { std::vector<f32> vals; Color col; bool fill; std::string name; };
    std::vector<CopyS> copied;
    copied.reserve(series.count);
    for (u32 i = 0; i < series.count; ++i) {
        copied.push_back({ { series[i].values.begin(), series[i].values.end() },
            series[i].color.visible() ? series[i].color : t.accent, series[i].fill, std::string(series[i].name) });
    }
    f32 xMin = view.xMin, xMax = view.xMax, yMin = view.yMin, yMax = view.yMax;
    f32 yRange = yMax > yMin ? (yMax - yMin) : 1.0f;
    f32 xRange = xMax > xMin ? (xMax - xMin) : 1.0f;
    Color gridC = t.dark ? Color::rgba(255, 255, 255, 16) : Color::rgba(0, 0, 0, 14);
    Color curC = t.text.withAlpha(0.35f);
    f32 hovX = isHov ? clampf((mouse.x - prev.x - 10.0f) / std::max(prev.w - 20.0f, 1.0f), 0.0f, 1.0f) : -1.0f;
    f32 hovY = isHov ? clampf((mouse.y - prev.y - 26.0f) / std::max(prev.h - 44.0f, 1.0f), 0.0f, 1.0f) : -1.0f;

    ui.box(id, Style{}.wPct(1.0f).height(height).fill(t.dark ? Color::hex(0x0C1016) : Color::white())
        .round(10.0f).bdr(1.0f, t.border).clipped().clickable(Cursor::Arrow), [&] {
        ui.canvas(hashCombine(id, hashId("plx")), Style{}.insetAll(0.0f),
            [copied, xMin, xRange, yMin, yRange, gridC, curC, hovX, hovY](Context& c, Rect r, Rect clip, Vec4 cr, u8 layer) {
                f32 padX = 10.0f, padY = 26.0f;
                f32 iw = std::max(r.w - padX * 2.0f, 1.0f);
                f32 ih = std::max(r.h - padY - 18.0f, 1.0f);
                for (int g = 0; g <= 3; ++g) {
                    f32 gy = r.y + padY + ih * (static_cast<f32>(g) / 3.0f);
                    c.emitLine({ r.x + padX, gy }, { r.right() - padX, gy }, 1.0f, gridC, clip, cr, layer, 0.2f);
                }
                for (const auto& s : copied) {
                    if (s.vals.size() < 2) continue;
                    Path p;
                    bool started = false;
                    f32 lastX = 0.0f, firstX = 0.0f;
                    for (size_t i = 0; i < s.vals.size(); ++i) {
                        f32 tx = static_cast<f32>(i) / static_cast<f32>(s.vals.size() - 1);
                        if (tx < xMin - 0.05f || tx > xMin + xRange + 0.05f) continue;
                        f32 nx = (tx - xMin) / xRange;
                        f32 ny = clampf((s.vals[i] - yMin) / yRange, 0.0f, 1.0f);
                        f32 px = r.x + padX + nx * iw;
                        f32 py = r.y + padY + (1.0f - ny) * ih;
                        if (!started) { p.moveTo(px, py); firstX = px; started = true; }
                        else p.lineTo(px, py);
                        lastX = px;
                    }
                    if (!started) continue;
                    if (s.fill) {
                        Path fp = p;
                        fp.lineTo(lastX, r.y + padY + ih).lineTo(firstX, r.y + padY + ih).close();
                        fp.fillGrad(c, { r.x, r.y + padY }, { r.x, r.y + padY + ih },
                            s.col.withAlpha(0.18f), s.col.withAlpha(0.0f), clip, layer, cr);
                    }
                    p.stroke(c, 2.0f, s.col, clip, layer, 0.8f, cr);
                }
                if (hovX >= 0.0f && hovY >= 0.0f) {
                    f32 cx = r.x + padX + hovX * iw;
                    f32 cy = r.y + padY + hovY * ih;
                    c.emitLineDashed({ cx, r.y + padY }, { cx, r.y + padY + ih }, 1.0f, curC, 4.0f, 4.0f, clip, cr, layer);
                    c.emitLineDashed({ r.x + padX, cy }, { r.right() - padX, cy }, 1.0f, curC, 4.0f, 4.0f, clip, cr, layer);
                }
            });
        char lo[32], hi[32];
        std::snprintf(lo, sizeof(lo), "%.1f", yMin);
        std::snprintf(hi, sizeof(hi), "%.1f", yMax);
        ui.row(Style{}.absolute(10.0f, 6.0f, 1).spaced(10.0f).alignMid(), [&] {
            ui.text(hi, TextStyle{}.mono().sz(10.0f).col(t.subtle));
            for (const auto& s : copied) ui.text(s.name, TextStyle{}.sz(10.5f).col(s.col));
        });
        ui.row(Style{}.absolute(10.0f, height - 18.0f, 1), [&] {
            ui.text(lo, TextStyle{}.mono().sz(10.0f).col(t.subtle));
        });
    });

    if (hovX >= 0.0f && !copied.empty() && !copied[0].vals.empty()) {
        f32 tGlob = clampf(xMin + hovX * xRange, 0.0f, 1.0f);
        size_t idx = static_cast<size_t>(tGlob * static_cast<f32>(copied[0].vals.size() - 1) + 0.5f);
        idx = std::min(idx, copied[0].vals.size() - 1);
        char tip[64];
        std::snprintf(tip, sizeof(tip), "%s[%zu]: %.2f", copied[0].name.c_str(), idx, copied[0].vals[idx]);
        tooltip(ui, tip, { mouse.x - 4.0f, prev.y + 8.0f, 8.0f, 8.0f });
    }
}

void histogram(Context& ui, Str key, Span<const f32> samples, i32 bins, f32 height, Color color) {
    if (samples.count == 0 || bins < 1) return;
    f32 lo = samples[0], hi = samples[0];
    for (u32 i = 1; i < samples.count; ++i) {
        if (samples[i] < lo) lo = samples[i];
        if (samples[i] > hi) hi = samples[i];
    }
    f32 range = hi > lo ? (hi - lo) : 1.0f;
    std::vector<f32> counts(static_cast<size_t>(bins), 0.0f);
    for (u32 i = 0; i < samples.count; ++i) {
        i32 b = static_cast<i32>(((samples[i] - lo) / range) * static_cast<f32>(bins - 1) + 0.5f);
        b = std::clamp(b, 0, bins - 1);
        counts[static_cast<size_t>(b)] += 1.0f;
    }
    f32 mx = 1.0f;
    for (f32 c : counts) if (c > mx) mx = c;
    barChart(ui, key, { counts.data(), static_cast<u32>(counts.size()) }, {}, mx, height, color);
}

void heatmap(Context& ui, Str key, Span<const f32> values, i32 rows, i32 cols, f32 minV, f32 maxV, f32 height) {
    if (rows <= 0 || cols <= 0 || values.count < static_cast<u32>(rows * cols)) return;
    const Theme& t = ui.theme();
    f32 range = maxV > minV ? (maxV - minV) : 1.0f;
    std::vector<f32> copy(values.begin(), values.end());
    Color cLo = t.dark ? Color::hex(0x131A2E) : Color::hex(0xE0E7FF);
    Color cMid = t.dark ? Color::hex(0x3B82F6) : Color::hex(0x6366F1);
    Color cHi = Color::hex(0xF59E0B);

    ui.box(ui.makeId(key), Style{}.wPct(1.0f).height(height).round(10.0f).bdr(1.0f, t.border).clipped(), [&] {
        ui.canvas(Style{}.insetAll(0.0f), [copy, rows, cols, minV, range, cLo, cMid, cHi](Context& c, Rect r, Rect clip, Vec4 cr, u8 layer) {
            (void)clip; (void)cr;
            f32 cw = r.w / static_cast<f32>(cols);
            f32 ch = r.h / static_cast<f32>(rows);
            for (i32 y = 0; y < rows; ++y) {
                for (i32 x = 0; x < cols; ++x) {
                    f32 v = copy[static_cast<size_t>(y * cols + x)];
                    f32 f = clampf((v - minV) / range, 0.0f, 1.0f);
                    Color col = f < 0.5f ? Color::lerpOklab(cLo, cMid, f * 2.0f) : Color::lerpOklab(cMid, cHi, (f - 0.5f) * 2.0f);
                    c.emitRect({ r.x + static_cast<f32>(x) * cw + 1.0f, r.y + static_cast<f32>(y) * ch + 1.0f,
                        std::max(1.0f, cw - 2.0f), std::max(1.0f, ch - 2.0f) }, col, Radius::all(2.0f), {}, layer);
                }
            }
        });
    });
}

}

#include "core/flatmap.h"
#include "ui/internal.h"
#include <widgets.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace laque {

namespace {

struct PickerMemo {
    f32 hue = 0.0f;
    f32 sat = 0.0f;
    f32 val = 1.0f;
    i32 mode = 0;
    bool open = false;
    bool init = false;
    Color orig = Color::white();
};

FlatMap<PickerMemo>& pickerMemoMap() {
    static FlatMap<PickerMemo> map;
    return map;
}

Id& activePickerPopup() {
    static Id id = kNoId;
    return id;
}

TriVert tv(f32 x, f32 y, Color c, Rect clip, f32 rad) {
    return { x, y, c.pack(), clip.x, clip.y, clip.w, clip.h, rad, rad, rad, rad };
}

void drawChecker(Context& ui, Rect r, f32 cell, Rect clip, f32 rad, u8 layer) {
    Color c0 = Color::hex(0x3A3A40);
    Color c1 = Color::hex(0x5A5A62);
    u32 cols = static_cast<u32>(std::ceil(r.w / cell));
    u32 rows = static_cast<u32>(std::ceil(r.h / cell));
    for (u32 ry = 0; ry < rows; ++ry) {
        f32 y0 = r.y + static_cast<f32>(ry) * cell;
        f32 y1 = std::min(y0 + cell, r.bottom());
        for (u32 rx = 0; rx < cols; ++rx) {
            f32 x0 = r.x + static_cast<f32>(rx) * cell;
            f32 x1 = std::min(x0 + cell, r.right());
            Color col = ((rx + ry) & 1u) ? c1 : c0;
            ui.emitTri(tv(x0, y0, col, clip, rad), tv(x1, y0, col, clip, rad), tv(x1, y1, col, clip, rad), layer);
            ui.emitTri(tv(x0, y0, col, clip, rad), tv(x1, y1, col, clip, rad), tv(x0, y1, col, clip, rad), layer);
        }
    }
}

void emitFrame(Context& ui, Rect r, Color col, Rect clip, u8 layer, f32 rad) {
    QuadInst q{};
    q.x = std::floor(r.x + 0.5f);
    q.y = std::floor(r.y + 0.5f);
    q.w = std::floor(r.right() + 0.5f) - q.x;
    q.h = std::floor(r.bottom() + 0.5f) - q.y;
    q.clipX = clip.x; q.clipY = clip.y; q.clipW = clip.w; q.clipH = clip.h;
    q.clipRadTL = q.clipRadTR = q.clipRadBR = q.clipRadBL = rad;
    q.radTL = q.radTR = q.radBR = q.radBL = rad;
    q.bdrT = q.bdrR = q.bdrB = q.bdrL = 1.0f;
    q.borderColor = col.pack();
    q.opacity = 1.0f;
    q.kind = QuadSolid;
    ui.emitQuad(q, layer);
}

void drawSvSquare(Context& ui, Rect r, f32 hue, f32 sat, f32 val, const ColorPickerStyle& st, Color borderCol, Rect clip, u8 layer) {
    Rect sc = intersectRect(clip, r);
    const int kGrid = 12;
    f32 dx = r.w / static_cast<f32>(kGrid);
    f32 dy = r.h / static_cast<f32>(kGrid);
    for (int gy = 0; gy < kGrid; ++gy) {
        f32 v0 = 1.0f - static_cast<f32>(gy) / static_cast<f32>(kGrid);
        f32 v1 = 1.0f - static_cast<f32>(gy + 1) / static_cast<f32>(kGrid);
        f32 y0 = r.y + static_cast<f32>(gy) * dy;
        f32 y1 = y0 + dy;
        for (int gx = 0; gx < kGrid; ++gx) {
            f32 s0 = static_cast<f32>(gx) / static_cast<f32>(kGrid);
            f32 s1 = static_cast<f32>(gx + 1) / static_cast<f32>(kGrid);
            f32 x0 = r.x + static_cast<f32>(gx) * dx;
            f32 x1 = x0 + dx;
            Color tl = Color::fromHsv(hue, s0, v0, 1.0f);
            Color tr = Color::fromHsv(hue, s1, v0, 1.0f);
            Color br = Color::fromHsv(hue, s1, v1, 1.0f);
            Color bl = Color::fromHsv(hue, s0, v1, 1.0f);
            ui.emitTri(tv(x0, y0, tl, sc, st.radius), tv(x1, y0, tr, sc, st.radius), tv(x1, y1, br, sc, st.radius), layer);
            ui.emitTri(tv(x0, y0, tl, sc, st.radius), tv(x1, y1, br, sc, st.radius), tv(x0, y1, bl, sc, st.radius), layer);
        }
    }
    emitFrame(ui, r, borderCol, clip, layer, st.radius);

    Vec2 cur{
        clampf(r.x + sat * r.w, r.x + 2.0f, r.right() - 2.0f),
        clampf(r.y + (1.0f - val) * r.h, r.y + 2.0f, r.bottom() - 2.0f),
    };
    Vec4 cr = { st.radius, st.radius, st.radius, st.radius };
    ui.emitRing(cur, st.cursorRadius + 0.8f, st.cursorThickness, st.cursorInner, 20, clip, Vec4{}, layer);
    ui.emitRing(cur, st.cursorRadius - 0.6f, st.cursorThickness * 0.9f, st.cursorOuter, 20, clip, Vec4{}, layer);
    (void)cr;
}

void drawHueBar(Context& ui, Rect r, f32 hue, bool vertical, f32 rad, Color borderCol, Rect clip, u8 layer) {
    static const Color kSpec[7] = {
        Color::hex(0xFF0000), Color::hex(0xFFFF00), Color::hex(0x00FF00),
        Color::hex(0x00FFFF), Color::hex(0x0000FF), Color::hex(0xFF00FF),
        Color::hex(0xFF0000),
    };
    Rect sc = intersectRect(clip, r);
    for (int i = 0; i < 6; ++i) {
        if (vertical) {
            f32 seg = r.h / 6.0f;
            f32 y0 = r.y + static_cast<f32>(i) * seg;
            f32 y1 = (i == 5) ? r.bottom() : (y0 + seg);
            ui.emitTri(tv(r.x, y0, kSpec[i], sc, rad), tv(r.right(), y0, kSpec[i], sc, rad), tv(r.right(), y1, kSpec[i + 1], sc, rad), layer);
            ui.emitTri(tv(r.x, y0, kSpec[i], sc, rad), tv(r.right(), y1, kSpec[i + 1], sc, rad), tv(r.x, y1, kSpec[i + 1], sc, rad), layer);
        } else {
            f32 seg = r.w / 6.0f;
            f32 x0 = r.x + static_cast<f32>(i) * seg;
            f32 x1 = (i == 5) ? r.right() : (x0 + seg);
            ui.emitTri(tv(x0, r.y, kSpec[i], sc, rad), tv(x1, r.y, kSpec[i + 1], sc, rad), tv(x1, r.bottom(), kSpec[i + 1], sc, rad), layer);
            ui.emitTri(tv(x0, r.y, kSpec[i], sc, rad), tv(x1, r.bottom(), kSpec[i + 1], sc, rad), tv(x0, r.bottom(), kSpec[i], sc, rad), layer);
        }
    }
    emitFrame(ui, r, borderCol, clip, layer, rad);
    if (vertical) {
        f32 hy = std::floor(clampf(r.y + (hue / 360.0f) * r.h, r.y + 4.0f, r.bottom() - 4.0f) + 0.5f);
        emitFrame(ui, { r.x + 1.0f, hy - 3.0f, r.w - 2.0f, 6.0f }, Color::black(0.75f), clip, layer, 2.0f);
        emitFrame(ui, { r.x + 2.0f, hy - 2.0f, r.w - 4.0f, 4.0f }, Color::white(0.96f), clip, layer, 1.5f);
    } else {
        f32 hx = std::floor(clampf(r.x + (hue / 360.0f) * r.w, r.x + 4.0f, r.right() - 4.0f) + 0.5f);
        emitFrame(ui, { hx - 3.0f, r.y + 1.0f, 6.0f, r.h - 2.0f }, Color::black(0.75f), clip, layer, 2.0f);
        emitFrame(ui, { hx - 2.0f, r.y + 2.0f, 4.0f, r.h - 4.0f }, Color::white(0.96f), clip, layer, 1.5f);
    }
}

void drawAlphaBar(Context& ui, Rect r, Color baseRgb, f32 alpha, f32 rad, Color borderCol, Rect clip, u8 layer) {
    Rect sc = intersectRect(clip, r);
    drawChecker(ui, r, 5.0f, sc, rad, layer);
    Color c0 = baseRgb.withAlpha(0.0f);
    Color c1 = baseRgb.withAlpha(1.0f);
    ui.emitTri(tv(r.x, r.y, c0, sc, rad), tv(r.right(), r.y, c1, sc, rad), tv(r.right(), r.bottom(), c1, sc, rad), layer);
    ui.emitTri(tv(r.x, r.y, c0, sc, rad), tv(r.right(), r.bottom(), c1, sc, rad), tv(r.x, r.bottom(), c0, sc, rad), layer);
    emitFrame(ui, r, borderCol, clip, layer, rad);
    f32 ax = std::floor(clampf(r.x + alpha * r.w, r.x + 4.0f, r.right() - 4.0f) + 0.5f);
    emitFrame(ui, { ax - 3.0f, r.y + 1.0f, 6.0f, r.h - 2.0f }, Color::black(0.75f), clip, layer, 2.0f);
    emitFrame(ui, { ax - 2.0f, r.y + 2.0f, 4.0f, r.h - 4.0f }, Color::white(0.96f), clip, layer, 1.5f);
}

void formatHex(Color c, bool withAlpha, char* out, size_t cap) {
    u32 p = c.pack();
    u32 r = p & 255u, g = (p >> 8) & 255u, b = (p >> 16) & 255u, a = (p >> 24) & 255u;
    if (withAlpha) std::snprintf(out, cap, "#%02X%02X%02X%02X", r, g, b, a);
    else std::snprintf(out, cap, "#%02X%02X%02X", r, g, b);
}

void drawPickerSurface(Context& ui, Id id, Color& color, const ColorPickerStyle& st, bool showCompareOverride, bool& changed) {
    const Theme& t = ui.theme();
    PickerMemo& memo = pickerMemoMap().getOrInsert(id);

    f32 ch = 0.0f, cs = 0.0f, cv = 0.0f;
    color.toHsv(ch, cs, cv);
    if (!memo.init) {
        memo.hue = ch; memo.sat = cs; memo.val = cv; memo.orig = color; memo.init = true;
    } else if (cs > 0.001f && cv > 0.001f) {
        memo.hue = ch; memo.sat = cs; memo.val = cv;
    } else {
        memo.sat = cs; memo.val = cv;
    }

    f32 alpha = color.a;
    f32 gap = st.gap > 0.0f ? st.gap : 6.0f;
    f32 totalW = st.width > 120.0f ? st.width : 228.0f;
    f32 barT = st.barThickness > 8.0f ? st.barThickness : 14.0f;
    f32 svW = (st.showHue && st.verticalHue) ? (totalW - barT - gap) : totalW;
    f32 svH = st.svHeight > 40.0f ? st.svHeight : svW;
    Color bCol = st.border.visible() ? st.border : t.borderStrong;
    f32 barRad = std::min(st.radius, barT * 0.5f);

    Id svId = hashCombine(id, hashId("sv"));
    Id hueId = hashCombine(id, hashId("hue"));
    Id alpId = hashCombine(id, hashId("alp"));

    auto drawHueCtrl = [&](f32 w, f32 h, bool vert) {
        f32 drawH = memo.hue;
        ui.addCustomNode(hueId, Style{}.size(w, h).fixed().clickable(vert ? Cursor::ResizeNS : Cursor::ResizeEW),
            [drawH, vert, barRad, bCol](Context& dui, Rect ar, Rect cl, Vec4, u8 ly) {
                drawHueBar(dui, ar, drawH, vert, barRad, bCol, cl, ly);
            });
        ui.endNode();
        if (ui.pressed(hueId) && ui.mouseDown(MouseBtn::Left)) {
            Rect ar = ui.prevRect(hueId);
            f32 frac = vert
                ? (ar.h > 1.0f ? (ui.mousePos().y - ar.y) / ar.h : 0.0f)
                : (ar.w > 1.0f ? (ui.mousePos().x - ar.x) / ar.w : 0.0f);
            f32 nh = clampf(frac * 360.0f, 0.0f, 359.9f);
            if (std::fabs(nh - memo.hue) > 0.1f) {
                memo.hue = nh;
                color = Color::fromHsv(memo.hue, memo.sat, memo.val, alpha);
                changed = true;
                ui.requestRedraw();
            }
        }
    };

    Style rootSt = Style{}.width(totalW).spaced(gap).fixed();
    if (st.bg.visible()) rootSt.fill(st.bg).round(st.radius + 2.0f).padAll(8.0f);

    ui.col(rootSt, [&] {
        ui.row(Style{}.growW().height(svH).spaced(gap).fixed(), [&] {
            f32 drawH = memo.hue, drawS = memo.sat, drawV = memo.val;
            ColorPickerStyle sCopy = st;
            ui.addCustomNode(svId, Style{}.size(svW, svH).fixed().clickable(Cursor::Hand),
                [drawH, drawS, drawV, sCopy, bCol](Context& dui, Rect ar, Rect cl, Vec4, u8 ly) {
                    drawSvSquare(dui, ar, drawH, drawS, drawV, sCopy, bCol, cl, ly);
                });
            ui.endNode();
            if (ui.pressed(svId) && ui.mouseDown(MouseBtn::Left)) {
                Rect ar = ui.prevRect(svId);
                if (ar.w > 1.0f && ar.h > 1.0f) {
                    f32 ns = clampf((ui.mousePos().x - ar.x) / ar.w, 0.0f, 1.0f);
                    f32 nv = clampf(1.0f - (ui.mousePos().y - ar.y) / ar.h, 0.0f, 1.0f);
                    if (std::fabs(ns - memo.sat) > 0.0005f || std::fabs(nv - memo.val) > 0.0005f) {
                        memo.sat = ns; memo.val = nv;
                        color = Color::fromHsv(memo.hue, memo.sat, memo.val, alpha);
                        changed = true;
                        ui.requestRedraw();
                    }
                }
            }
            if (st.showHue && st.verticalHue) drawHueCtrl(barT, svH, true);
        });

        if (st.showHue && !st.verticalHue) drawHueCtrl(totalW, barT, false);

        if (st.showAlpha) {
            Color baseRgb = Color::fromHsv(memo.hue, memo.sat, memo.val, 1.0f);
            ui.addCustomNode(alpId, Style{}.growW().height(barT * 0.85f).fixed().clickable(Cursor::ResizeEW),
                [baseRgb, alpha, barRad, bCol](Context& dui, Rect ar, Rect cl, Vec4, u8 ly) {
                    drawAlphaBar(dui, ar, baseRgb, alpha, barRad, bCol, cl, ly);
                });
            ui.endNode();
            if (ui.pressed(alpId) && ui.mouseDown(MouseBtn::Left)) {
                Rect ar = ui.prevRect(alpId);
                if (ar.w > 1.0f) {
                    f32 na = clampf((ui.mousePos().x - ar.x) / ar.w, 0.0f, 1.0f);
                    if (std::fabs(na - alpha) > 0.001f) {
                        alpha = na; color.a = alpha;
                        changed = true;
                        ui.requestRedraw();
                    }
                }
            }
        }

        if (st.showSwatches && st.swatches.count > 0) {
            ui.row(Style{}.growW().spaced(5.0f).wrapItems(), [&] {
                for (u32 i = 0; i < st.swatches.count; ++i) {
                    Color sc = st.swatches[i];
                    Id sid = hashInt(hashCombine(id, hashId("swp")), i + 1);
                    f32 sh = ui.hoverAnim(sid);
                    Response sr = ui.box(sid, Style{}.size(18.0f, 18.0f).round(4.0f).fill(sc)
                        .bdr(1.0f, Color::lerpOklab(bCol, Color::white(0.85f), sh)).clickable());
                    if (sr.clicked) {
                        color = sc;
                        color.toHsv(memo.hue, memo.sat, memo.val);
                        changed = true;
                    }
                }
            });
        }

        if (st.compact) return;

        bool doCompare = st.showCompare || showCompareOverride;
        if (doCompare || st.showModes) {
            ui.row(Style{}.growW().spaced(8.0f).alignMid(), [&] {
                if (doCompare) {
                    Color oldCol = memo.orig, curCol = color;
                    Id oldId = hashCombine(id, hashId("old"));
                    ui.row(Style{}.size(54.0f, 24.0f).round(5.0f).clipped().fixed(), [&] {
                        ui.box(Style{}.size(27.0f, 24.0f).fill(curCol));
                        Response orr = ui.box(oldId, Style{}.size(27.0f, 24.0f).fill(oldCol).clickable());
                        if (orr.clicked) {
                            color = oldCol;
                            color.toHsv(memo.hue, memo.sat, memo.val);
                            changed = true;
                        }
                    });
                }
                if (st.showModes) {
                    Str modes[] = { "RGB", "HSV", "Hex" };
                    ui.row(Style{ .w = Size::grow(), .justify = Justify::End, .align = Align::Center }, [&] {
                        segmented(ui, hashCombine(id, hashId("mode")), memo.mode, { modes, 3 }, 24.0f);
                    });
                }
            });
        }

        if (!st.showInputs) return;
        u32 p = color.pack();
        if (memo.mode == 0) {
            i32 rv = static_cast<i32>(p & 255u);
            i32 gv = static_cast<i32>((p >> 8) & 255u);
            i32 bv = static_cast<i32>((p >> 16) & 255u);
            i32 av = static_cast<i32>((p >> 24) & 255u);
            bool rc = false;
            ui.row(Style{}.growW().spaced(4.0f), [&] {
                rc |= dragInt(ui, hashCombine(id, hashId("cr")), rv, 1.0f, 0, 255, "R", Color::hex(0xDC6B6B));
                rc |= dragInt(ui, hashCombine(id, hashId("cg")), gv, 1.0f, 0, 255, "G", Color::hex(0x63B37A));
                rc |= dragInt(ui, hashCombine(id, hashId("cb")), bv, 1.0f, 0, 255, "B", Color::hex(0x639CD9));
                if (st.showAlpha) rc |= dragInt(ui, hashCombine(id, hashId("ca")), av, 1.0f, 0, 255, "A", t.muted);
            });
            if (rc) {
                color = Color::rgba(static_cast<u8>(rv), static_cast<u8>(gv), static_cast<u8>(bv), static_cast<u8>(st.showAlpha ? av : 255));
                color.toHsv(memo.hue, memo.sat, memo.val);
                changed = true;
            }
        } else if (memo.mode == 1) {
            i32 hv = static_cast<i32>(std::round(memo.hue));
            i32 sv = static_cast<i32>(std::round(memo.sat * 100.0f));
            i32 vv = static_cast<i32>(std::round(memo.val * 100.0f));
            i32 av = static_cast<i32>(std::round(alpha * 100.0f));
            bool hc = false;
            ui.row(Style{}.growW().spaced(4.0f), [&] {
                hc |= dragInt(ui, hashCombine(id, hashId("ch")), hv, 1.0f, 0, 359, "H", t.muted);
                hc |= dragInt(ui, hashCombine(id, hashId("cs")), sv, 1.0f, 0, 100, "S", t.muted);
                hc |= dragInt(ui, hashCombine(id, hashId("cv")), vv, 1.0f, 0, 100, "V", t.muted);
                if (st.showAlpha) hc |= dragInt(ui, hashCombine(id, hashId("ca2")), av, 1.0f, 0, 100, "A", t.muted);
            });
            if (hc) {
                memo.hue = static_cast<f32>(hv);
                memo.sat = static_cast<f32>(sv) / 100.0f;
                memo.val = static_cast<f32>(vv) / 100.0f;
                alpha = st.showAlpha ? static_cast<f32>(av) / 100.0f : 1.0f;
                color = Color::fromHsv(memo.hue, memo.sat, memo.val, alpha);
                changed = true;
            }
        } else {
            char hex[16];
            formatHex(color, st.showAlpha, hex, sizeof(hex));
            Id copyId = hashCombine(id, hashId("copy"));
            f32 chv = ui.hoverAnim(copyId);
            Response cr = ui.row(copyId, Style{}.growW().height(24.0f).padXY(8.0f, 0.0f).between().alignMid()
                .fill(Color::lerpOklab(t.dark ? Color::rgba(0, 0, 0, 76) : Color::white(), t.hoverBg, chv))
                .round(5.0f).bdr(1.0f, Color::lerpOklab(t.border, t.borderStrong, chv)).clickable(), [&] {
                ui.text(hex, TextStyle{}.mono().sz(11.5f).col(t.text));
                ui.icon(Icon::Copy, 12.0f, Color::lerpOklab(t.subtle, t.text, chv));
            });
            if (cr.clicked) ui.setClipboard(hex);
        }
    });
}

}

bool colorPicker(Context& ui, Id id, Color& color, const ColorPickerStyle& style) {
    bool changed = false;
    drawPickerSurface(ui, id, color, style, false, changed);
    return changed;
}

bool colorPicker(Context& ui, Str key, Color& color, const ColorPickerStyle& style) {
    return colorPicker(ui, ui.makeId(key), color, style);
}

bool colorPicker(Context& ui, Id id, Color& color, bool showAlpha, bool compact, f32 width) {
    ColorPickerStyle st{};
    st.showAlpha = showAlpha;
    st.compact = compact;
    st.width = width;
    return colorPicker(ui, id, color, st);
}

bool colorPicker(Context& ui, Str key, Color& color, bool showAlpha, bool compact, f32 width) {
    return colorPicker(ui, ui.makeId(key), color, showAlpha, compact, width);
}

bool colorEdit(Context& ui, Id id, Color& color, const ColorPickerStyle& style) {
    const Theme& t = ui.theme();
    PickerMemo& memo = pickerMemoMap().getOrInsert(id);
    if (memo.open && activePickerPopup() != id) memo.open = false;

    char hex[16];
    formatHex(color, style.showAlpha, hex, sizeof(hex));
    f32 hv = ui.hoverAnim(id);
    Color curCol = color;

    Response r = ui.row(id, Style{}.growW().height(24.0f).padXY(6.0f, 0.0f).spaced(8.0f).alignMid()
        .fill(Color::lerpOklab(t.dark ? Color::rgba(0, 0, 0, 76) : Color::white(),
                               t.dark ? t.surface : Color::hex(0xF8F8F6), hv))
        .round(5.0f).bdr(1.0f, memo.open ? t.borderStrong : Color::lerpOklab(t.border, t.borderStrong, hv))
        .clickable(), [&] {
        ui.box(Style{}.size(14.0f, 14.0f).round(3.5f).fill(curCol).bdr(1.0f, t.borderStrong));
        ui.text(hex, TextStyle{}.mono().sz(11.5f).col(t.text));
    });
    if (r.clicked) {
        if (memo.open) { memo.open = false; activePickerPopup() = kNoId; }
        else {
            memo.open = true; memo.orig = color;
            color.toHsv(memo.hue, memo.sat, memo.val);
            memo.init = true; activePickerPopup() = id;
        }
        ui.requestRedraw();
    }

    bool changed = false;
    if (memo.open) {
        Rect ar = ui.prevRect(id);
        PopupOpts opts{};
        opts.width = style.width + 20.0f;
        opts.estHeight = style.compact ? (style.width + 36.0f) : (style.showAlpha ? 310.0f : 284.0f);
        opts.radius = 9.0f;
        opts.pad = 10.0f;
        popup(ui, hashCombine(id, hashId("cp_pop")), ar, memo.open, opts, [&] {
            drawPickerSurface(ui, id, color, style, true, changed);
        });
        if (!memo.open && activePickerPopup() == id) activePickerPopup() = kNoId;
    }
    return changed;
}

bool colorEdit(Context& ui, Str key, Color& color, const ColorPickerStyle& style) {
    return colorEdit(ui, ui.makeId(key), color, style);
}

bool colorEdit(Context& ui, Id id, Color& color, bool showAlpha) {
    ColorPickerStyle st{};
    st.showAlpha = showAlpha;
    return colorEdit(ui, id, color, st);
}

bool colorEdit(Context& ui, Str key, Color& color, bool showAlpha) {
    return colorEdit(ui, ui.makeId(key), color, showAlpha);
}

}

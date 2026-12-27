#include "core/flatmap.h"
#include "ui/internal.h"
#include <path.h>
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

TriVert tv(f32 x, f32 y, Color c, Rect clip) {
    return { x, y, c.pack(), clip.x, clip.y, clip.w, clip.h };
}

void drawChecker(Context& ui, Rect r, f32 cell, Rect clip, u8 layer) {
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
            ui.emitTri(tv(x0, y0, col, clip), tv(x1, y0, col, clip), tv(x1, y1, col, clip), layer);
            ui.emitTri(tv(x0, y0, col, clip), tv(x1, y1, col, clip), tv(x0, y1, col, clip), layer);
        }
    }
}

void emitFrame(Context& ui, Rect r, Color col, Rect clip, u8 layer, f32 rad = 0.0f) {
    QuadInst q{};
    q.x = std::floor(r.x + 0.5f);
    q.y = std::floor(r.y + 0.5f);
    q.w = std::floor(r.right() + 0.5f) - q.x;
    q.h = std::floor(r.bottom() + 0.5f) - q.y;
    q.clipX = clip.x; q.clipY = clip.y; q.clipW = clip.w; q.clipH = clip.h;
    q.radTL = rad; q.radTR = rad; q.radBR = rad; q.radBL = rad;
    q.bdrT = 1.0f; q.bdrR = 1.0f; q.bdrB = 1.0f; q.bdrL = 1.0f;
    q.borderColor = col.pack();
    q.opacity = 1.0f;
    q.kind = QuadSolid;
    ui.emitQuad(q, layer);
}

void drawSvSquare(Context& ui, Rect r, f32 hue, f32 sat, f32 val, Color borderCol, Rect clip, u8 layer) {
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
            ui.emitTri(tv(x0, y0, tl, clip), tv(x1, y0, tr, clip), tv(x1, y1, br, clip), layer);
            ui.emitTri(tv(x0, y0, tl, clip), tv(x1, y1, br, clip), tv(x0, y1, bl, clip), layer);
        }
    }

    Vec2 cur{
        clampf(r.x + sat * r.w, r.x + 2.0f, r.right() - 2.0f),
        clampf(r.y + (1.0f - val) * r.h, r.y + 2.0f, r.bottom() - 2.0f),
    };
    Path ringOut;
    ringOut.circle(cur, 6.2f, 18);
    ringOut.stroke(ui, 1.8f, Color::black(0.78f), clip, layer, 0.7f);
    Path ringIn;
    ringIn.circle(cur, 4.8f, 18);
    ringIn.stroke(ui, 1.6f, Color::white(0.96f), clip, layer, 0.7f);
    emitFrame(ui, r, borderCol, clip, layer, 0.0f);
}

void drawHueBar(Context& ui, Rect r, f32 hue, Color borderCol, Rect clip, u8 layer) {
    static const Color kSpec[7] = {
        Color::hex(0xFF0000), Color::hex(0xFFFF00), Color::hex(0x00FF00),
        Color::hex(0x00FFFF), Color::hex(0x0000FF), Color::hex(0xFF00FF),
        Color::hex(0xFF0000),
    };
    f32 segH = r.h / 6.0f;
    for (int i = 0; i < 6; ++i) {
        f32 y0 = r.y + static_cast<f32>(i) * segH;
        f32 y1 = (i == 5) ? r.bottom() : (y0 + segH);
        ui.emitTri(tv(r.x, y0, kSpec[i], clip), tv(r.right(), y0, kSpec[i], clip), tv(r.right(), y1, kSpec[i + 1], clip), layer);
        ui.emitTri(tv(r.x, y0, kSpec[i], clip), tv(r.right(), y1, kSpec[i + 1], clip), tv(r.x, y1, kSpec[i + 1], clip), layer);
    }

    f32 hy = std::floor(clampf(r.y + (hue / 360.0f) * r.h, r.y + 4.0f, r.bottom() - 4.0f) + 0.5f);
    emitFrame(ui, { r.x + 1.0f, hy - 3.0f, r.w - 2.0f, 6.0f }, Color::black(0.75f), clip, layer, 1.5f);
    emitFrame(ui, { r.x + 2.0f, hy - 2.0f, r.w - 4.0f, 4.0f }, Color::white(0.96f), clip, layer, 1.0f);
    emitFrame(ui, r, borderCol, clip, layer, 0.0f);
}

void drawAlphaBar(Context& ui, Rect r, Color baseRgb, f32 alpha, Color borderCol, Rect clip, u8 layer) {
    drawChecker(ui, r, 5.0f, clip, layer);
    Color c0 = baseRgb.withAlpha(0.0f);
    Color c1 = baseRgb.withAlpha(1.0f);
    ui.emitTri(tv(r.x, r.y, c0, clip), tv(r.right(), r.y, c1, clip), tv(r.right(), r.bottom(), c1, clip), layer);
    ui.emitTri(tv(r.x, r.y, c0, clip), tv(r.right(), r.bottom(), c1, clip), tv(r.x, r.bottom(), c0, clip), layer);

    f32 ax = std::floor(clampf(r.x + alpha * r.w, r.x + 4.0f, r.right() - 4.0f) + 0.5f);
    emitFrame(ui, { ax - 3.0f, r.y + 1.0f, 6.0f, r.h - 2.0f }, Color::black(0.75f), clip, layer, 1.5f);
    emitFrame(ui, { ax - 2.0f, r.y + 2.0f, 4.0f, r.h - 4.0f }, Color::white(0.96f), clip, layer, 1.0f);
    emitFrame(ui, r, borderCol, clip, layer, 0.0f);
}

void formatHex(Color c, bool withAlpha, char* out, size_t cap) {
    u32 p = c.pack();
    u32 r = p & 255u;
    u32 g = (p >> 8) & 255u;
    u32 b = (p >> 16) & 255u;
    u32 a = (p >> 24) & 255u;
    if (withAlpha) std::snprintf(out, cap, "#%02X%02X%02X%02X", r, g, b, a);
    else std::snprintf(out, cap, "#%02X%02X%02X", r, g, b);
}

void drawPickerSurface(Context& ui, Id id, Color& color, bool showAlpha, bool showOrigCompare, bool& changed) {
    const Theme& t = ui.theme();
    PickerMemo& memo = pickerMemoMap().getOrInsert(id);

    f32 ch = 0.0f;
    f32 cs = 0.0f;
    f32 cv = 0.0f;
    color.toHsv(ch, cs, cv);
    if (!memo.init) {
        memo.hue = ch;
        memo.sat = cs;
        memo.val = cv;
        memo.orig = color;
        memo.init = true;
    } else if (cs > 0.001f && cv > 0.001f) {
        memo.hue = ch;
        memo.sat = cs;
        memo.val = cv;
    } else {
        memo.sat = cs;
        memo.val = cv;
    }

    f32 alpha = color.a;
    f32 svSize = 192.0f;
    f32 hueW = 18.0f;
    f32 gap = 8.0f;
    f32 totalW = svSize + gap + hueW;

    Id svId = hashCombine(id, hashId("sv"));
    Id hueId = hashCombine(id, hashId("hue"));
    Id alpId = hashCombine(id, hashId("alp"));

    ui.col(Style{}.width(totalW).spaced(gap).fixed(), [&] {
        ui.row(Style{}.growW().height(svSize).spaced(gap).fixed(), [&] {
            f32 drawH = memo.hue;
            f32 drawS = memo.sat;
            f32 drawV = memo.val;
            Color bCol = t.borderStrong;
            ui.addCustomNode(svId, Style{}.size(svSize, svSize).clipped().fixed().clickable(Cursor::Hand),
                [drawH, drawS, drawV, bCol](Context& dui, Rect ar, Rect cl, Vec4, u8 ly) {
                    drawSvSquare(dui, ar, drawH, drawS, drawV, bCol, cl, ly);
                });
            ui.endNode();
            if (ui.pressed(svId) && ui.mouseDown(MouseBtn::Left)) {
                Rect ar = ui.prevRect(svId);
                if (ar.w > 1.0f && ar.h > 1.0f) {
                    f32 ns = clampf((ui.mousePos().x - ar.x) / ar.w, 0.0f, 1.0f);
                    f32 nv = clampf(1.0f - (ui.mousePos().y - ar.y) / ar.h, 0.0f, 1.0f);
                    if (std::fabs(ns - memo.sat) > 0.0005f || std::fabs(nv - memo.val) > 0.0005f) {
                        memo.sat = ns;
                        memo.val = nv;
                        color = Color::fromHsv(memo.hue, memo.sat, memo.val, alpha);
                        changed = true;
                        ui.requestRedraw();
                    }
                }
            }

            ui.addCustomNode(hueId, Style{}.size(hueW, svSize).clipped().fixed().clickable(Cursor::ResizeNS),
                [drawH, bCol](Context& dui, Rect ar, Rect cl, Vec4, u8 ly) {
                    drawHueBar(dui, ar, drawH, bCol, cl, ly);
                });
            ui.endNode();
            if (ui.pressed(hueId) && ui.mouseDown(MouseBtn::Left)) {
                Rect ar = ui.prevRect(hueId);
                if (ar.h > 1.0f) {
                    f32 nh = clampf((ui.mousePos().y - ar.y) / ar.h, 0.0f, 1.0f) * 359.9f;
                    if (std::fabs(nh - memo.hue) > 0.05f) {
                        memo.hue = nh;
                        color = Color::fromHsv(memo.hue, memo.sat, memo.val, alpha);
                        changed = true;
                        ui.requestRedraw();
                    }
                }
            }
        });

        if (showAlpha) {
            Color baseRgb = color.withAlpha(1.0f);
            Color bCol = t.borderStrong;
            ui.addCustomNode(alpId, Style{}.growW().height(14.0f).clipped().fixed().clickable(Cursor::ResizeEW),
                [baseRgb, alpha, bCol](Context& dui, Rect ar, Rect cl, Vec4, u8 ly) {
                    drawAlphaBar(dui, ar, baseRgb, alpha, bCol, cl, ly);
                });
            ui.endNode();
            if (ui.pressed(alpId) && ui.mouseDown(MouseBtn::Left)) {
                Rect ar = ui.prevRect(alpId);
                if (ar.w > 1.0f) {
                    f32 na = clampf((ui.mousePos().x - ar.x) / ar.w, 0.0f, 1.0f);
                    if (std::fabs(na - alpha) > 0.001f) {
                        alpha = na;
                        color.a = alpha;
                        changed = true;
                        ui.requestRedraw();
                    }
                }
            }
        }

        ui.row(Style{}.growW().spaced(8.0f).alignMid(), [&] {
            if (showOrigCompare) {
                Color oldCol = memo.orig;
                Color curCol = color;
                Id oldId = hashCombine(id, hashId("old"));
                Color bCol = t.borderStrong;
                ui.row(Style{}.size(54.0f, 24.0f).clipped().fixed(), [&] {
                    ui.addCustomNode(hashCombine(id, hashId("newsw")), Style{}.size(27.0f, 24.0f).fixed(),
                        [curCol, bCol](Context& dui, Rect ar, Rect cl, Vec4, u8 ly) {
                            drawChecker(dui, ar, 6.0f, cl, ly);
                            dui.emitTri(tv(ar.x, ar.y, curCol, cl), tv(ar.right(), ar.y, curCol, cl), tv(ar.right(), ar.bottom(), curCol, cl), ly);
                            dui.emitTri(tv(ar.x, ar.y, curCol, cl), tv(ar.right(), ar.bottom(), curCol, cl), tv(ar.x, ar.bottom(), curCol, cl), ly);
                            emitFrame(dui, { ar.x, ar.y, ar.w * 2.0f, ar.h }, bCol, cl, ly, 0.0f);
                        });
                    ui.endNode();
                    ui.addCustomNode(oldId, Style{}.size(27.0f, 24.0f).fixed().clickable(),
                        [oldCol, bCol](Context& dui, Rect ar, Rect cl, Vec4, u8 ly) {
                            drawChecker(dui, ar, 6.0f, cl, ly);
                            dui.emitTri(tv(ar.x, ar.y, oldCol, cl), tv(ar.right(), ar.y, oldCol, cl), tv(ar.right(), ar.bottom(), oldCol, cl), ly);
                            dui.emitTri(tv(ar.x, ar.y, oldCol, cl), tv(ar.right(), ar.bottom(), oldCol, cl), tv(ar.x, ar.bottom(), oldCol, cl), ly);
                            emitFrame(dui, { ar.x - ar.w, ar.y, ar.w * 2.0f, ar.h }, bCol, cl, ly, 0.0f);
                        });
                    ui.endNode();
                });
                if (ui.clicked(oldId)) {
                    color = oldCol;
                    color.toHsv(memo.hue, memo.sat, memo.val);
                    changed = true;
                }
            }
            Str modes[] = { "RGB", "HSV", "Hex" };
            ui.row(Style{ .w = Size::grow(), .justify = Justify::End, .align = Align::Center }, [&] {
                segmented(ui, hashCombine(id, hashId("mode")), memo.mode, { modes, 3 }, 24.0f);
            });
        });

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
                if (showAlpha) rc |= dragInt(ui, hashCombine(id, hashId("ca")), av, 1.0f, 0, 255, "A", t.muted);
            });
            if (rc) {
                color = Color::rgba(static_cast<u8>(rv), static_cast<u8>(gv), static_cast<u8>(bv), static_cast<u8>(showAlpha ? av : 255));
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
                hc |= dragInt(ui, hashCombine(id, hashId("cs")), sv, 0.5f, 0, 100, "S", t.muted);
                hc |= dragInt(ui, hashCombine(id, hashId("cv")), vv, 0.5f, 0, 100, "V", t.muted);
                if (showAlpha) hc |= dragInt(ui, hashCombine(id, hashId("cav")), av, 0.5f, 0, 100, "A", t.muted);
            });
            if (hc) {
                memo.hue = static_cast<f32>(hv);
                memo.sat = static_cast<f32>(sv) / 100.0f;
                memo.val = static_cast<f32>(vv) / 100.0f;
                alpha = showAlpha ? static_cast<f32>(av) / 100.0f : 1.0f;
                color = Color::fromHsv(memo.hue, memo.sat, memo.val, alpha);
                changed = true;
            }
        } else {
            char hex[16];
            formatHex(color, showAlpha, hex, sizeof(hex));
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

bool colorPicker(Context& ui, Id id, Color& color, bool showAlpha) {
    bool changed = false;
    drawPickerSurface(ui, id, color, showAlpha, false, changed);
    return changed;
}

bool colorPicker(Context& ui, Str key, Color& color, bool showAlpha) {
    return colorPicker(ui, ui.makeId(key), color, showAlpha);
}

bool colorEdit(Context& ui, Id id, Color& color, bool showAlpha) {
    const Theme& t = ui.theme();
    PickerMemo& memo = pickerMemoMap().getOrInsert(id);
    if (memo.open && activePickerPopup() != id) memo.open = false;

    char hex[16];
    formatHex(color, showAlpha, hex, sizeof(hex));
    f32 hv = ui.hoverAnim(id);
    Color curCol = color;

    Response r = ui.row(id, Style{}.growW().height(24.0f).padXY(6.0f, 0.0f).spaced(8.0f).alignMid()
        .fill(Color::lerpOklab(t.dark ? Color::rgba(0, 0, 0, 76) : Color::white(),
                               t.dark ? t.surface : Color::hex(0xF8F8F6), hv))
        .round(5.0f).bdr(1.0f, memo.open ? t.borderStrong : Color::lerpOklab(t.border, t.borderStrong, hv))
        .clickable(), [&] {
        Color bCol = t.borderStrong;
        ui.addCustomNode(hashCombine(id, hashId("sw")), Style{}.size(14.0f, 14.0f).clipped().fixed(),
            [curCol, bCol](Context& dui, Rect ar, Rect cl, Vec4, u8 ly) {
                if (curCol.a < 0.99f) drawChecker(dui, ar, 4.0f, cl, ly);
                dui.emitTri(tv(ar.x, ar.y, curCol, cl), tv(ar.right(), ar.y, curCol, cl), tv(ar.right(), ar.bottom(), curCol, cl), ly);
                dui.emitTri(tv(ar.x, ar.y, curCol, cl), tv(ar.right(), ar.bottom(), curCol, cl), tv(ar.x, ar.bottom(), curCol, cl), ly);
                emitFrame(dui, ar, bCol, cl, ly, 0.0f);
            });
        ui.endNode();
        ui.text(hex, TextStyle{}.mono().sz(11.5f).col(t.text));
    });
    if (r.clicked) {
        if (memo.open) {
            memo.open = false;
            activePickerPopup() = kNoId;
        } else {
            memo.open = true;
            memo.orig = color;
            color.toHsv(memo.hue, memo.sat, memo.val);
            memo.init = true;
            activePickerPopup() = id;
        }
        ui.requestRedraw();
    }

    bool changed = false;
    f32 popAnim = ui.anim(hashCombine(id, hashId("cp_anim")), memo.open ? 1.0f : 0.0f, AnimSpec::timed(0.11f, Ease::OutCubic));
    if (memo.open || popAnim > 0.03f) {
        Rect ar = ui.prevRect(id);
        Vec2 vp = ui.viewport();
        f32 popW = 238.0f;
        f32 popH = showAlpha ? 302.0f : 280.0f;
        f32 px = clampf(ar.right() - popW, 6.0f, vp.x - popW - 6.0f);
        f32 py = (ar.bottom() + popH + 6.0f < vp.y) ? ar.bottom() + 5.0f : clampf(ar.y - popH - 5.0f, 6.0f, vp.y - popH - 6.0f);
        f32 offY = (1.0f - popAnim) * -4.0f;

        if (memo.open && ui.keyPressed(Key::Escape, ModNone)) {
            memo.open = false;
            activePickerPopup() = kNoId;
        }

        bool dismiss = false;
        ui.overlay(4, Color::transparent(), [&] {
            ui.col(hashCombine(id, hashId("cp_pop")), Style{}.width(popW).padAll(10.0f)
                .absolute(px, py + offY, 4)
                .fill(t.elevated.withAlpha(t.dark ? 0.96f : 0.98f)).round(9.0f)
                .bdr(1.0f, t.borderStrong)
                .shd(Shadow::drop(0.0f, 12.0f, 32.0f, -4.0f, Color::black(t.dark ? 0.62f : 0.16f)))
                .rim(t.rim).glassBlur(16.0f).clipped()
                .alpha(clampf(popAnim, 0.0f, 1.0f))
                .clickable(Cursor::Arrow), [&] {
                drawPickerSurface(ui, id, color, showAlpha, true, changed);
            });
        }, &dismiss);
        if (memo.open && dismiss) {
            memo.open = false;
            activePickerPopup() = kNoId;
        }
    }
    return changed;
}

bool colorEdit(Context& ui, Str key, Color& color, bool showAlpha) {
    return colorEdit(ui, ui.makeId(key), color, showAlpha);
}

}

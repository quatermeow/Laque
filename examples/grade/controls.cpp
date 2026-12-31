#include "grade.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace grd {

namespace {

Color kBg = Color::hex(0x0B0C0E);
Color kWell = Color::hex(0x0E1013);
Color kBorder = Color::hex(0x23272E);
Color kText = Color::hex(0xECEFF3);
Color kMuted = Color::hex(0x8B93A0);
Color kSubtle = Color::hex(0x5B626E);
Color kAccent = Color::hex(0xE09B4B);

u8 toByte(f32 v) {
    return static_cast<u8>(clampf(v * 255.0f + 0.5f, 0.0f, 255.0f));
}

}


void ensureWheelTex(Context& ui, GradeState& st) {
    if (st.wheelTex != kNoTexture) return;
    constexpr u32 kS = 256;
    std::vector<u8> px(kS * kS * 4u, 0u);
    f32 rad = static_cast<f32>(kS) * 0.48f;
    f32 cx = static_cast<f32>(kS) * 0.5f;
    for (u32 y = 0; y < kS; ++y) {
        for (u32 x = 0; x < kS; ++x) {
            f32 dx = (static_cast<f32>(x) + 0.5f - cx) / rad;
            f32 dy = (static_cast<f32>(y) + 0.5f - cx) / rad;
            f32 d = std::sqrt(dx * dx + dy * dy);
            if (d > 1.02f) continue;
            f32 aa = clampf((1.0f - d) * (rad * 0.65f), 0.0f, 1.0f);
            f32 hue = std::atan2(dy, dx) * 57.2957795f;
            if (hue < 0.0f) hue += 360.0f;
            f32 sat = clampf(d, 0.0f, 1.0f);
            Color base = Color::fromHsv(hue, sat * 0.85f, lerpf(0.14f, 0.72f, sat * sat), 1.0f);
            size_t i = (static_cast<size_t>(y) * kS + x) * 4u;
            px[i + 0] = toByte(base.r);
            px[i + 1] = toByte(base.g);
            px[i + 2] = toByte(base.b);
            px[i + 3] = toByte(aa);
        }
    }
    st.wheelTex = ui.createTextureRgba(kS, kS, px.data());
}

u64 hashScope(const ShotGrade& g, i32 mode) {
    u64 h = 14695981039346656037ull;
    auto mix = [&](const void* p, size_t n) {
        const auto* b = static_cast<const unsigned char*>(p);
        for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
    };
    mix(&mode, sizeof(mode)); mix(&g.sceneKind, sizeof(g.sceneKind));
    mix(&g.exposure, sizeof(g.exposure)); mix(&g.contrast, sizeof(g.contrast));
    mix(&g.temp, sizeof(g.temp)); mix(&g.tint, sizeof(g.tint));
    mix(&g.sat, sizeof(g.sat)); mix(&g.lift, sizeof(g.lift));
    mix(&g.gamma, sizeof(g.gamma));
    return h;
}

void wheelToRgb(const ColorWheel& w, f32 gain, f32& r, f32& g, f32& b) {
    r = (w.x * 0.85f - w.y * 0.25f) * gain + w.lum * 0.55f;
    g = (-w.x * 0.30f - w.y * 0.75f) * gain + w.lum * 0.55f;
    b = (-w.x * 0.45f + w.y * 0.88f) * gain + w.lum * 0.55f;
}

void ensureScopeTex(Context& ui, GradeState& st) {
    const ShotGrade& sg = st.cur();
    u64 h = hashScope(sg, st.scopeMode);
    if (st.scopeTex != kNoTexture && st.scopeHash == h) return;

    constexpr int kW = 552;
    constexpr int kH = 288;
    st.scopePixels.assign(static_cast<size_t>(kW) * kH * 4u, 0u);
    auto setPx = [&](int x, int y, u8 r, u8 g, u8 b, u8 a) {
        if (x < 0 || y < 0 || x >= kW || y >= kH) return;
        size_t i = (static_cast<size_t>(y) * kW + x) * 4u;
        st.scopePixels[i + 0] = static_cast<u8>(std::min(255, static_cast<int>(st.scopePixels[i + 0]) + r));
        st.scopePixels[i + 1] = static_cast<u8>(std::min(255, static_cast<int>(st.scopePixels[i + 1]) + g));
        st.scopePixels[i + 2] = static_cast<u8>(std::min(255, static_cast<int>(st.scopePixels[i + 2]) + b));
        st.scopePixels[i + 3] = std::max(st.scopePixels[i + 3], a);
    };

    for (int gy = 1; gy < 4; ++gy) {
        int y = (kH * gy) / 4;
        for (int x = 0; x < kW; ++x) {
            setPx(x, y, 22, 26, 32, 255);
            setPx(x, y + 1, 14, 16, 20, 255);
        }
    }

    f32 lr, lg, lb, gr, gg, gb;
    wheelToRgb(sg.lift, 0.25f, lr, lg, lb);
    wheelToRgb(sg.gamma, 0.35f, gr, gg, gb);
    f32 expMul = std::pow(2.0f, sg.exposure * 0.7f);

    if (st.scopeMode == 2) {
        int cx = kW / 2, cy = kH / 2, rad = 116;
        for (int a = 0; a < 720; ++a) {
            f32 th = static_cast<f32>(a) * 0.00872665f;
            setPx(cx + static_cast<int>(std::cos(th) * rad), cy + static_cast<int>(std::sin(th) * rad), 34, 38, 44, 255);
            setPx(cx + static_cast<int>(std::cos(th) * rad * 0.5f), cy + static_cast<int>(std::sin(th) * rad * 0.5f), 22, 25, 30, 255);
        }
        for (int i = 0; i < 840; ++i) {
            f32 fi = static_cast<f32>(i) * 0.095f;
            f32 r = clampf((0.45f + sg.temp * 0.28f + std::sin(fi) * 0.24f) * sg.sat, 0.0f, 1.0f);
            f32 g = clampf((0.36f - sg.tint * 0.20f + std::cos(fi * 1.4f) * 0.18f) * sg.sat, 0.0f, 1.0f);
            f32 b = clampf((0.42f - sg.temp * 0.28f + std::sin(fi * 0.7f + 1.2f) * 0.22f) * sg.sat, 0.0f, 1.0f);
            f32 cr = (r - g) * 0.9f;
            f32 cb = (b - (r + g) * 0.5f) * 0.9f;
            int px = cx + static_cast<int>((cr + gr * 0.4f) * rad);
            int py = cy - static_cast<int>((cb - gb * 0.4f) * rad);
            setPx(px, py, 95, 165, 195, 255);
            setPx(px + 1, py, 48, 86, 102, 255);
            setPx(px, py + 1, 48, 86, 102, 255);
        }
    } else {
        int colW = kW / 3;
        for (int sx = 0; sx < kW; ++sx) {
            f32 nx = static_cast<f32>(sx) / static_cast<f32>(kW);
            int ch = st.scopeMode == 0 ? std::min(2, sx / colW) : -1;
            f32 cx = st.scopeMode == 0 ? static_cast<f32>(sx % colW) / colW : nx;
            for (int k = 0; k < 7; ++k) {
                f32 fk = static_cast<f32>(k) * 0.16f;
                f32 base = 0.16f + 0.58f * (0.5f + 0.5f * std::sin(cx * 6.283f + fk + static_cast<f32>(sg.sceneKind) * 1.7f));
                f32 band = 0.5f + 0.5f * std::cos(cx * 15.0f - fk * 2.1f);
                f32 val = (base * 0.7f + band * 0.3f) * expMul;
                if (ch == 0) val = (val * (1.0f + sg.temp * 0.35f) + lr + gr * 0.5f - 0.5f) * sg.contrast + 0.5f;
                else if (ch == 1) val = (val * (1.0f - sg.tint * 0.25f) + lg + gg * 0.5f - 0.5f) * sg.contrast + 0.5f;
                else if (ch == 2) val = (val * (1.0f - sg.temp * 0.35f) + lb + gb * 0.5f - 0.5f) * sg.contrast + 0.5f;
                else val = (val + (lr + lg + lb) * 0.33f - 0.5f) * sg.contrast + 0.5f;
                int py = kH - 12 - static_cast<int>(clampf(val, 0.0f, 1.0f) * static_cast<f32>(kH - 24));
                if (ch == 0) { setPx(sx, py, 200, 72, 62, 255); setPx(sx, py + 1, 110, 38, 32, 255); }
                else if (ch == 1) { setPx(sx, py, 68, 178, 98, 255); setPx(sx, py + 1, 36, 94, 52, 255); }
                else if (ch == 2) { setPx(sx, py, 68, 128, 215, 255); setPx(sx, py + 1, 36, 68, 114, 255); }
                else { setPx(sx, py, 165, 178, 195, 255); setPx(sx, py + 1, 88, 96, 108, 255); }
            }
        }
    }

    if (st.scopeTex != kNoTexture) ui.destroyTexture(st.scopeTex);
    st.scopeTex = ui.createTextureRgba(kW, kH, st.scopePixels.data());
    st.scopeHash = h;
}

void emitTextV(Context& dui, Str s, f32 x, f32 y, f32 h, const TextStyle& ts, Rect clip, u8 layer) {
    TextMetrics tm = dui.measureText(s, ts);
    f32 ty = std::floor(y + (h - tm.capHeight) * 0.5f - tm.ascent + tm.capHeight + 0.5f);
    dui.emitText(s, { x, ty }, ts, clip, Vec4{}, layer);
}

void drawHairSlider(Context& ui, Str key, Str label, f32& val, f32 minV, f32 maxV, const char* fmt, bool bipolar) {
    Id id = ui.makeId(key);
    Response resp = ui.queryResponse(id);
    if (resp.rect.w > 8.0f && resp.pressed && ui.mouseDown(MouseBtn::Left)) {
        f32 t = clampf((ui.mousePos().x - (resp.rect.x + 88.0f)) / std::max(24.0f, resp.rect.w - 138.0f), 0.0f, 1.0f);
        val = lerpf(minV, maxV, t);
        ui.requestRedraw();
    }
    char buf[24];
    std::snprintf(buf, sizeof(buf), fmt, val);
    ui.addCustomNode(id, Style{}.growW().height(23.0f).clickable(Cursor::ResizeEW),
        [label, val, minV, maxV, bipolar, buf](Context& dui, Rect r, Rect clip, Vec4, u8 layer) {
            Rect c = intersectRect(clip, r);
            emitTextV(dui, label, r.x, r.y, r.h, TextStyle{}.sz(11.5f).col(kMuted), c, layer);
            f32 tx = r.x + 88.0f;
            f32 tw = std::max(24.0f, r.w - 138.0f);
            f32 ty = std::floor(r.cy() - 1.0f);
            QuadInst tr{};
            tr.x = tx; tr.y = ty; tr.w = tw; tr.h = 2.0f;
            tr.bg0 = Color::hex(0x282C33).pack(); tr.bg1 = tr.bg0; tr.opacity = 1.0f;
            tr.radTL = tr.radTR = tr.radBR = tr.radBL = 1.0f;
            tr.clipX = c.x; tr.clipY = c.y; tr.clipW = c.w; tr.clipH = c.h;
            dui.emitQuad(tr, layer);

            f32 norm = clampf((val - minV) / std::max(0.0001f, maxV - minV), 0.0f, 1.0f);
            f32 f0 = bipolar ? tx + tw * 0.5f : tx;
            f32 fx = tx + tw * norm;
            QuadInst fl = tr;
            fl.x = std::min(f0, fx); fl.w = std::max(1.0f, std::fabs(fx - f0));
            fl.bg0 = kAccent.pack(); fl.bg1 = fl.bg0;
            dui.emitQuad(fl, layer);

            dui.emitCircle({ fx, r.cy() }, 4.5f, kText, 12, c, {}, layer);
            emitTextV(dui, buf, r.right() - 42.0f, r.y, r.h, TextStyle{}.mono().sz(10.8f).col(kText), c, layer);
        });
    ui.endNode();
}

void drawColorWheelWidget(Context& ui, GradeState& st, Str key, Str title, ColorWheel& wheel) {
    Id wid = ui.makeId(key);
    Response wr = ui.queryResponse(wid);
    Rect cr = wr.rect;
    if (!cr.empty()) {
        f32 size = std::min(cr.w, cr.h);
        f32 cx = cr.cx(), cy = cr.cy();
        f32 rad = size * 0.48f;
        if (wr.hovered && ui.mouseClicked(MouseBtn::Left)) wheel.dragging = true;
        if (wheel.dragging) {
            if (ui.mouseDown(MouseBtn::Left)) {
                f32 dx = (ui.mousePos().x - cx) / std::max(1.0f, rad);
                f32 dy = (ui.mousePos().y - cy) / std::max(1.0f, rad);
                f32 d = std::sqrt(dx * dx + dy * dy);
                if (d > 1.0f) { dx /= d; dy /= d; }
                wheel.x = dx;
                wheel.y = dy;
                ui.requestRedraw();
            } else {
                wheel.dragging = false;
            }
        }
        if (wr.doubleClicked) { wheel.x = 0.0f; wheel.y = 0.0f; wheel.lum = 0.0f; }
    }

    TextureId tex = st.wheelTex;
    f32 rr, gg, bb;
    wheelToRgb(wheel, 1.0f, rr, gg, bb);
    char readout[48];
    std::snprintf(readout, sizeof(readout), "%+.2f  %+.2f  %+.2f", rr, gg, bb);

    ui.col(Style{}.growW().growH().alignMid().spaced(6.0f), [&] {
        ui.text(title, TextStyle{}.sz(11.5f).wt(Weight::Medium).col(kMuted));
        ui.addCustomNode(wid, Style{}.size(116.0f, 116.0f).clickable(Cursor::Hand),
            [tex, wheel](Context& dui, Rect r, Rect clip, Vec4, u8 layer) {
                Rect c = intersectRect(clip, r);
                if (tex != kNoTexture) {
                    dui.emitImage(tex, r, c, Vec4{}, Radius{}, ImageFit::Fill, Color::white(), 0.0f, layer);
                }
                Vec2 ctr{ r.cx(), r.cy() };
                f32 rad = std::min(r.w, r.h) * 0.48f;
                dui.emitRing(ctr, rad, 1.0f, Color::rgba(255, 255, 255, 42), 72, c, {}, layer, 1.0f);
                dui.emitLine({ ctr.x - 5.0f, ctr.y }, { ctr.x + 5.0f, ctr.y }, 1.0f, Color::rgba(255, 255, 255, 65), c, {}, layer);
                dui.emitLine({ ctr.x, ctr.y - 5.0f }, { ctr.x, ctr.y + 5.0f }, 1.0f, Color::rgba(255, 255, 255, 65), c, {}, layer);
                Vec2 puck{ ctr.x + wheel.x * rad, ctr.y + wheel.y * rad };
                dui.emitCircle(puck, 5.5f, Color::rgba(0, 0, 0, 140), 28, c, {}, layer, 1.0f);
                dui.emitRing(puck, 5.5f, 1.5f, kText, 28, c, {}, layer, 1.0f);
            });
        ui.endNode();
        ui.text(readout, TextStyle{}.mono().sz(10.0f).col(kSubtle));
    });
}

void drawToneCurve(Context& ui, GradeState& st) {
    ShotGrade& sg = st.cur();
    Id cid = ui.makeId("tone-curve");
    Response cr = ui.queryResponse(cid);
    Rect r = cr.rect;
    if (!r.empty()) {
        f32 px[3] = { r.x + r.w * 0.25f, r.x + r.w * 0.50f, r.x + r.w * 0.75f };
        f32 py[3] = { r.bottom() - sg.curve[0] * r.h, r.bottom() - sg.curve[1] * r.h, r.bottom() - sg.curve[2] * r.h };
        if (cr.hovered && ui.mouseClicked(MouseBtn::Left)) {
            int best = -1; f32 bd = 18.0f;
            for (int i = 0; i < 3; ++i) {
                f32 dx = ui.mousePos().x - px[i], dy = ui.mousePos().y - py[i];
                f32 d = std::sqrt(dx * dx + dy * dy);
                if (d < bd) { bd = d; best = i; }
            }
            st.dragCurvePt = best;
        }
        if (st.dragCurvePt >= 0) {
            if (ui.mouseDown(MouseBtn::Left)) {
                sg.curve[st.dragCurvePt] = clampf((r.bottom() - ui.mousePos().y) / std::max(1.0f, r.h), 0.05f, 0.95f);
                ui.requestRedraw();
            } else {
                st.dragCurvePt = -1;
            }
        }
    }

    f32 c0 = sg.curve[0], c1 = sg.curve[1], c2 = sg.curve[2];
    ui.addCustomNode(cid, Style{}.growW().height(106.0f).round(6.0f).fill(kWell).bdr(1.0f, kBorder).clickable(Cursor::Hand),
        [c0, c1, c2](Context& dui, Rect dr, Rect clip, Vec4, u8 layer) {
            Rect c = intersectRect(clip, dr);
            for (int i = 1; i < 4; ++i) {
                f32 gx = dr.x + dr.w * (static_cast<f32>(i) * 0.25f);
                f32 gy = dr.y + dr.h * (static_cast<f32>(i) * 0.25f);
                dui.emitLine({ gx, dr.y }, { gx, dr.bottom() }, 1.0f, Color::hex(0x1B1F25), c, {}, layer);
                dui.emitLine({ dr.x, gy }, { dr.right(), gy }, 1.0f, Color::hex(0x1B1F25), c, {}, layer);
            }
            dui.emitLine({ dr.x, dr.bottom() }, { dr.right(), dr.y }, 1.0f, Color::hex(0x2A3038), c, {}, layer);
            Vec2 pts[5] = {
                { dr.x, dr.bottom() },
                { dr.x + dr.w * 0.25f, dr.bottom() - c0 * dr.h },
                { dr.x + dr.w * 0.50f, dr.bottom() - c1 * dr.h },
                { dr.x + dr.w * 0.75f, dr.bottom() - c2 * dr.h },
                { dr.right(), dr.y },
            };
            Vec2 curvePts[65];
            u32 cnt = 0;
            curvePts[cnt++] = pts[0];
            for (int i = 0; i < 4; ++i) {
                Vec2 p0 = pts[i], p3 = pts[i + 1];
                for (int s = 1; s <= 16; ++s) {
                    f32 t = static_cast<f32>(s) / 16.0f;
                    f32 mt = 1.0f - t;
                    Vec2 c1p{ lerpf(p0.x, p3.x, 0.45f), p0.y };
                    Vec2 c2p{ lerpf(p0.x, p3.x, 0.55f), p3.y };
                    curvePts[cnt++] = {
                        mt * mt * mt * p0.x + 3 * mt * mt * t * c1p.x + 3 * mt * t * t * c2p.x + t * t * t * p3.x,
                        mt * mt * mt * p0.y + 3 * mt * mt * t * c1p.y + 3 * mt * t * t * c2p.y + t * t * t * p3.y,
                    };
                }
            }
            dui.emitPolyline({ curvePts, cnt }, 1.6f, kText, false, c, {}, layer, 1.0f);
            for (int i = 1; i <= 3; ++i) {
                dui.emitCircle(pts[i], 4.2f, kAccent, 12, c, {}, layer);
                dui.emitRing(pts[i], 4.2f, 1.2f, kBg, 12, c, {}, layer);
            }
        });
    ui.endNode();
}

}

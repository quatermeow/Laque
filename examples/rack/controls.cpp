#include "rack.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace rck {

namespace {

Color kSurface = Color::hex(0xF3F1EC);
Color kRecessed = Color::hex(0xDFDBD2);
Color kLine = Color::hex(0xC9C5BC);
Color kInk = Color::hex(0x18191B);
Color kMuted = Color::hex(0x5E5D59);
Color kVermilion = Color::hex(0xD84326);
Color kLcdBg = Color::hex(0x111417);
Color kLcdGrid = Color::hex(0x1F252B);
Color kTraceA = Color::hex(0x5BC4C8);
Color kTraceB = Color::hex(0xE5A048);

}


f32 evalWave(i32 kind, f32 phase) {
    f32 p = phase - std::floor(phase);
    if (kind == 0) return std::sin(p * 6.2831853f);
    if (kind == 1) return p * 2.0f - 1.0f;
    if (kind == 2) return 1.0f - 4.0f * std::fabs(p - 0.5f);
    return p < 0.5f ? 0.9f : -0.9f;
}

void drawDial(Context& ui, Str key, Str label, f32& val, f32 minV, f32 maxV, const char* fmt, Color arcCol) {
    Id id = ui.makeId(key);
    Response r = ui.queryResponse(id);
    if (r.pressed && ui.mouseDown(MouseBtn::Left)) {
        f32 range = std::max(0.0001f, maxV - minV);
        val = clampf(val - ui.mouseDelta().y * (range * 0.0055f), minV, maxV);
        ui.requestRedraw();
    }
    if (r.doubleClicked) val = (minV + maxV) * 0.5f;

    char vbuf[24];
    std::snprintf(vbuf, sizeof(vbuf), fmt, val);
    f32 norm = clampf((val - minV) / std::max(0.0001f, maxV - minV), 0.0f, 1.0f);

    ui.col(Style{}.growW().alignMid().spaced(4.0f), [&] {
        ui.addCustomNode(id, Style{}.size(54.0f, 54.0f).clickable(Cursor::ResizeNS),
            [norm, arcCol](Context& dui, Rect dr, Rect clip, Vec4, u8 layer) {
                Rect c = intersectRect(clip, dr);
                Vec2 ctr{ dr.cx(), dr.cy() };
                f32 rad = 22.0f;
                f32 start = 135.0f * 0.01745329f;
                f32 sweep = 270.0f * 0.01745329f;
                f32 curAng = start + sweep * norm;
                dui.emitArc(ctr, rad, start, start + sweep, 2.4f, kLine, 28, c, {}, layer);
                dui.emitArc(ctr, rad, start, curAng, 2.4f, arcCol, 28, c, {}, layer);
                dui.emitCircle({ ctr.x, ctr.y + 1.5f }, 16.0f, Color::rgba(0, 0, 0, 26), 24, c, {}, layer);
                dui.emitCircle(ctr, 15.5f, Color::hex(0x232528), 24, c, {}, layer);
                dui.emitRing(ctr, 15.5f, 1.0f, Color::hex(0x3A3D42), 24, c, {}, layer);
                Vec2 p0{ ctr.x + std::cos(curAng) * 6.0f, ctr.y + std::sin(curAng) * 6.0f };
                Vec2 p1{ ctr.x + std::cos(curAng) * 13.5f, ctr.y + std::sin(curAng) * 13.5f };
                dui.emitLine(p0, p1, 2.0f, kSurface, c, {}, layer);
            });
        ui.endNode();
        ui.text(label, TextStyle{}.sz(10.5f).wt(Weight::Medium).col(kMuted));
        ui.text(vbuf, TextStyle{}.mono().sz(10.0f).col(kInk));
    });
}

void drawLcdScope(Context& ui, RackState& st) {
    Patch p = st.cur();
    f32 tPhase = static_cast<f32>(ui.time()) * (st.playing ? 3.0f : 0.0f);
    i32 view = st.scopeView;

    ui.addCustomNode(ui.makeId("rck-lcd"), Style{}.grow().minSize(0.0f, 146.0f).round(6.0f)
        .fill(kLcdBg).bdr(1.0f, Color::hex(0x282C30)).clipped(),
        [p, tPhase, view](Context& dui, Rect r, Rect clip, Vec4, u8 layer) {
            Rect c = intersectRect(clip, r);
            for (int i = 1; i < 8; ++i) {
                f32 gx = r.x + r.w * (static_cast<f32>(i) / 8.0f);
                dui.emitLine({ gx, r.y }, { gx, r.bottom() }, 1.0f, kLcdGrid, c, {}, layer);
            }
            for (int j = 1; j < 4; ++j) {
                f32 gy = r.y + r.h * (static_cast<f32>(j) / 4.0f);
                dui.emitLine({ r.x, gy }, { r.right(), gy }, 1.0f, kLcdGrid, c, {}, layer);
            }
            dui.emitLine({ r.x, r.cy() }, { r.right(), r.cy() }, 1.0f, Color::hex(0x2A323A), c, {}, layer);

            if (view == 0 || view == 2) {
                constexpr int kSegs = 128;
                Vec2 ptsA[kSegs + 1];
                Vec2 ptsB[kSegs + 1];
                f32 drv = 1.0f + p.drive * 2.4f;
                for (int i = 0; i <= kSegs; ++i) {
                    f32 u = static_cast<f32>(i) / kSegs;
                    f32 x = r.x + 12.0f + u * (r.w - 24.0f);
                    f32 phA = u * 2.5f + tPhase;
                    f32 phB = u * 2.5f * (1.0f + p.detune * 0.08f) + tPhase * 1.04f + 0.15f;
                    f32 sA = std::tanh(evalWave(p.waveA, phA) * drv) * (1.0f - p.mix * 0.35f);
                    f32 sB = std::tanh(evalWave(p.waveB, phB) * drv) * (0.45f + p.mix * 0.55f);
                    f32 mixS = (sA * (1.0f - p.mix) + sB * p.mix) + std::sin(phA * 3.14159f) * p.sub * 0.35f;
                    f32 filt = 0.32f + p.cutoff * 0.68f;
                    ptsA[i] = { x, r.cy() - sA * r.h * 0.30f * filt };
                    ptsB[i] = { x, r.cy() - mixS * r.h * 0.33f * filt };
                }
                dui.emitPolyline({ ptsA, static_cast<u32>(kSegs + 1) }, 1.3f, kTraceB.withAlpha(0.55f), false, c, {}, layer, 1.0f);
                dui.emitPolyline({ ptsB, static_cast<u32>(kSegs + 1) }, 1.9f, kTraceA, false, c, {}, layer, 1.0f);
            }

            if (view == 1 || view == 2) {
                constexpr int kBars = 28;
                f32 pad = 16.0f;
                f32 areaW = r.w - pad * 2.0f;
                f32 barW = std::max(3.0f, areaW / kBars - 3.0f);
                f32 cutIdx = p.cutoff * static_cast<f32>(kBars - 1);
                for (int i = 0; i < kBars; ++i) {
                    f32 fi = static_cast<f32>(i);
                    f32 distCut = fi - cutIdx;
                    f32 lp = 1.0f / (1.0f + std::exp(distCut * 0.72f));
                    f32 peak = std::exp(-distCut * distCut * 0.14f) * p.reso * 0.55f;
                    f32 harm = 0.25f + 0.55f * std::pow(0.89f, fi) + 0.15f * std::fabs(std::sin(fi * 0.8f + tPhase));
                    f32 hNorm = clampf((harm * lp + peak) * (0.65f + p.drive * 0.35f), 0.04f, 0.92f);
                    f32 bh = hNorm * (r.h - (view == 2 ? 64.0f : 34.0f));
                    f32 bx = r.x + pad + (areaW / kBars) * fi;
                    QuadInst q{};
                    q.x = bx; q.y = r.bottom() - 16.0f - bh; q.w = barW; q.h = bh;
                    Color bc = (std::fabs(distCut) < 1.6f && p.reso > 0.35f) ? kVermilion : kTraceA;
                    q.bg0 = bc.withAlpha(view == 2 ? 0.34f : 0.78f).pack();
                    q.bg1 = bc.withAlpha(view == 2 ? 0.08f : 0.22f).pack();
                    q.gradY = 1.0f; q.gradMode = 1.0f; q.opacity = 1.0f;
                    q.radTL = q.radTR = 1.5f;
                    q.clipX = c.x; q.clipY = c.y; q.clipW = c.w; q.clipH = c.h;
                    dui.emitQuad(q, layer);
                }
            }

            dui.emitText("CH A  OSC MIX", { r.x + 12.0f, r.y + 9.0f }, TextStyle{}.mono().sz(9.5f).col(kTraceA), c, 0.0f, layer);
            dui.emitText("CH B  DRY", { r.x + 114.0f, r.y + 9.0f }, TextStyle{}.mono().sz(9.5f).col(kTraceB.withAlpha(0.75f)), c, 0.0f, layer);
            char fc[32];
            std::snprintf(fc, sizeof(fc), "LPF %.0f Hz", 80.0f + p.cutoff * p.cutoff * 15920.0f);
            dui.emitText(fc, { r.right() - 86.0f, r.y + 9.0f }, TextStyle{}.mono().sz(9.5f).col(Color::hex(0x9BA6B2)), c, 0.0f, layer);
            dui.emitText("20 Hz", { r.x + 12.0f, r.bottom() - 16.0f }, TextStyle{}.mono().sz(8.8f).col(Color::hex(0x5B6570)), c, 0.0f, layer);
            dui.emitText("20 kHz", { r.right() - 44.0f, r.bottom() - 16.0f }, TextStyle{}.mono().sz(8.8f).col(Color::hex(0x5B6570)), c, 0.0f, layer);
        });
    ui.endNode();
}

void drawAdsrAndFilter(Context& ui, RackState& st) {
    Patch& p = st.cur();
    Id eid = ui.makeId("rck-adsr");
    Response er = ui.queryResponse(eid);
    if (!er.rect.empty() && er.hovered && ui.mouseClicked(MouseBtn::Left)) {
        f32 ax = er.rect.x + 12.0f + p.attack * (er.rect.w * 0.24f);
        f32 dx = ax + 12.0f + p.decay * (er.rect.w * 0.24f);
        f32 sx = er.rect.right() - 12.0f - p.release * (er.rect.w * 0.28f);
        f32 sy = er.rect.bottom() - 12.0f - p.sustain * (er.rect.h - 24.0f);
        Vec2 m = ui.mousePos();
        f32 da = std::fabs(m.x - ax), dd = std::hypot(m.x - dx, m.y - sy), dr = std::fabs(m.x - sx);
        if (da <= dd && da <= dr && da < 20.0f) st.dragEnvPt = 0;
        else if (dd <= dr && dd < 24.0f) st.dragEnvPt = 1;
        else if (dr < 20.0f) st.dragEnvPt = 2;
    }
    if (st.dragEnvPt >= 0) {
        if (ui.mouseDown(MouseBtn::Left) && !er.rect.empty()) {
            Vec2 m = ui.mousePos();
            if (st.dragEnvPt == 0) p.attack = clampf((m.x - (er.rect.x + 12.0f)) / (er.rect.w * 0.24f), 0.04f, 1.0f);
            if (st.dragEnvPt == 1) {
                f32 ax = er.rect.x + 12.0f + p.attack * (er.rect.w * 0.24f);
                p.decay = clampf((m.x - ax - 12.0f) / (er.rect.w * 0.24f), 0.04f, 1.0f);
                p.sustain = clampf((er.rect.bottom() - 12.0f - m.y) / (er.rect.h - 24.0f), 0.05f, 1.0f);
            }
            if (st.dragEnvPt == 2) p.release = clampf((er.rect.right() - 12.0f - m.x) / (er.rect.w * 0.28f), 0.05f, 1.0f);
            ui.requestRedraw();
        } else {
            st.dragEnvPt = -1;
        }
    }

    Patch cp = p;
    ui.addCustomNode(eid, Style{}.growW().height(104.0f).round(6.0f).fill(kLcdBg).bdr(1.0f, Color::hex(0x282C30)).clickable(Cursor::Hand),
        [cp](Context& dui, Rect r, Rect clip, Vec4, u8 layer) {
            Rect c = intersectRect(clip, r);
            f32 x0 = r.x + 12.0f, y0 = r.bottom() - 12.0f, yTop = r.y + 12.0f;
            f32 h = y0 - yTop;
            Vec2 pA{ x0 + cp.attack * r.w * 0.24f, yTop };
            Vec2 pD{ pA.x + 12.0f + cp.decay * r.w * 0.24f, y0 - cp.sustain * h };
            Vec2 pS{ r.right() - 12.0f - cp.release * r.w * 0.28f, pD.y };
            if (pS.x < pD.x + 10.0f) pS.x = pD.x + 10.0f;
            Vec2 pR{ r.right() - 12.0f, y0 };
            Vec2 st0{ x0, y0 };

            Color fill = kVermilion.withAlpha(0.18f);
            auto triFill = [&](Vec2 a, Vec2 b) {
                u32 pc = fill.pack();
                dui.emitTri({ a.x, y0, pc, c.x, c.y, c.w, c.h },
                            { a.x, a.y, pc, c.x, c.y, c.w, c.h },
                            { b.x, b.y, pc, c.x, c.y, c.w, c.h }, layer);
                dui.emitTri({ a.x, y0, pc, c.x, c.y, c.w, c.h },
                            { b.x, b.y, pc, c.x, c.y, c.w, c.h },
                            { b.x, y0, pc, c.x, c.y, c.w, c.h }, layer);
            };
            triFill(st0, pA); triFill(pA, pD); triFill(pD, pS); triFill(pS, pR);

            Vec2 envPts[5] = { st0, pA, pD, pS, pR };
            dui.emitPolyline({ envPts, 5 }, 2.0f, kVermilion, false, c, {}, layer, 1.0f);
            dui.emitCircle(pA, 4.0f, kSurface, 12, c, {}, layer);
            dui.emitCircle(pD, 4.0f, kSurface, 12, c, {}, layer);
            dui.emitCircle(pS, 4.0f, kSurface, 12, c, {}, layer);
            dui.emitText("ADSR", { r.right() - 38.0f, r.y + 8.0f }, TextStyle{}.mono().sz(9.0f).col(Color::hex(0x6D7782)), c, 0.0f, layer);
        });
    ui.endNode();
}

void drawVuMeter(Context& ui, f32 level, f32 phase) {
    ui.addCustomNode(ui.makeId("rck-vu"), Style{}.width(56.0f).growH().round(6.0f).fill(kLcdBg).bdr(1.0f, Color::hex(0x282C30)),
        [level, phase](Context& dui, Rect r, Rect clip, Vec4, u8 layer) {
            Rect c = intersectRect(clip, r);
            f32 lvL = clampf(level * (0.76f + 0.14f * std::sin(phase * 3.1f)), 0.0f, 1.0f);
            f32 lvR = clampf(level * (0.72f + 0.16f * std::cos(phase * 2.7f)), 0.0f, 1.0f);
            constexpr int kSegs = 16;
            f32 segH = std::max(3.0f, (r.h - 46.0f) / kSegs - 2.0f);
            for (int ch = 0; ch < 2; ++ch) {
                f32 x = r.x + 11.0f + static_cast<f32>(ch) * 20.0f;
                f32 lv = ch == 0 ? lvL : lvR;
                for (int i = 0; i < kSegs; ++i) {
                    f32 t = static_cast<f32>(i) / static_cast<f32>(kSegs - 1);
                    bool lit = t <= lv;
                    Color col = t > 0.85f ? kVermilion : (t > 0.65f ? kTraceB : Color::hex(0x55B87A));
                    QuadInst q{};
                    q.x = x; q.y = r.bottom() - 26.0f - static_cast<f32>(i) * (segH + 2.0f) - segH;
                    q.w = 14.0f; q.h = segH; q.radTL = q.radTR = q.radBR = q.radBL = 1.0f;
                    q.bg0 = col.withAlpha(lit ? 0.95f : 0.14f).pack(); q.bg1 = q.bg0; q.opacity = 1.0f;
                    q.clipX = c.x; q.clipY = c.y; q.clipW = c.w; q.clipH = c.h;
                    dui.emitQuad(q, layer);
                }
            }
            dui.emitText("L   R", { r.x + 14.0f, r.bottom() - 18.0f }, TextStyle{}.mono().sz(9.0f).col(Color::hex(0x7E8790)), c, 0.0f, layer);
        });
    ui.endNode();
}

void drawRackSlider(Context& ui, Str key, Str label, f32& val, f32 minV, f32 maxV, const char* fmt, Color fillCol) {
    Id id = ui.makeId(key);
    Response resp = ui.queryResponse(id);
    if (resp.rect.w > 12.0f && resp.pressed && ui.mouseDown(MouseBtn::Left)) {
        f32 t = clampf((ui.mousePos().x - resp.rect.x) / resp.rect.w, 0.0f, 1.0f);
        val = lerpf(minV, maxV, t);
        ui.requestRedraw();
    }
    char buf[24];
    std::snprintf(buf, sizeof(buf), fmt, val);
    f32 norm = clampf((val - minV) / std::max(0.0001f, maxV - minV), 0.0f, 1.0f);
    ui.col(Style{}.growW().spaced(5.0f), [&] {
        ui.row(Style{}.growW().between().alignMid(), [&] {
            ui.text(label, TextStyle{}.sz(10.5f).wt(Weight::Medium).col(kMuted));
            ui.text(buf, TextStyle{}.mono().sz(10.0f).col(kInk));
        });
        ui.addCustomNode(id, Style{}.growW().height(16.0f).clickable(Cursor::ResizeEW),
            [norm, fillCol](Context& dui, Rect r, Rect clip, Vec4, u8 layer) {
                Rect c = intersectRect(clip, r);
                f32 ty = std::floor(r.cy() - 2.0f);
                QuadInst tr{};
                tr.x = r.x; tr.y = ty; tr.w = r.w; tr.h = 4.0f;
                tr.bg0 = kRecessed.pack(); tr.bg1 = tr.bg0;
                tr.bdrT = tr.bdrB = tr.bdrL = tr.bdrR = 1.0f; tr.borderColor = kLine.pack();
                tr.radTL = tr.radTR = tr.radBR = tr.radBL = 2.0f; tr.opacity = 1.0f;
                tr.clipX = c.x; tr.clipY = c.y; tr.clipW = c.w; tr.clipH = c.h;
                dui.emitQuad(tr, layer);

                f32 fw = std::max(2.0f, r.w * norm);
                QuadInst fl{};
                fl.x = r.x; fl.y = ty; fl.w = fw; fl.h = 4.0f;
                fl.bg0 = fillCol.pack(); fl.bg1 = fl.bg0;
                fl.radTL = fl.radTR = fl.radBR = fl.radBL = 2.0f; fl.opacity = 1.0f;
                fl.clipX = c.x; fl.clipY = c.y; fl.clipW = c.w; fl.clipH = c.h;
                dui.emitQuad(fl, layer);

                f32 kx = clampf(r.x + r.w * norm, r.x + 6.0f, r.right() - 6.0f);
                dui.emitCircle({ kx, r.cy() + 1.0f }, 5.8f, Color::rgba(0, 0, 0, 32), 14, c, {}, layer);
                dui.emitCircle({ kx, r.cy() }, 5.8f, Color::hex(0x232528), 14, c, {}, layer);
                dui.emitCircle({ kx, r.cy() }, 2.0f, kSurface, 10, c, {}, layer);
            });
        ui.endNode();
    });
}

void drawKeyboard(Context& ui, RackState& st) {
    static const bool kIsBlack[12] = { false, true, false, true, false, false, true, false, true, false, true, false };
    ui.addCustomNode(ui.makeId("rck-kbd"), Style{}.growW().height(72.0f).round(6.0f).fill(Color::hex(0x232528)).padAll(2.0f).clipped().clickable(Cursor::Hand),
        [&st](Context& dui, Rect r, Rect clip, Vec4, u8 layer) {
            Rect c = intersectRect(clip, r);
            constexpr int kWhites = 14;
            int wIdx = 0;
            for (int n = 0; n < 24; ++n) {
                if (kIsBlack[n % 12]) continue;
                bool active = st.keyHeld[n] || n == st.activeKey;
                f32 x0 = std::floor(r.x + (r.w * wIdx) / kWhites);
                f32 x1 = std::floor(r.x + (r.w * (wIdx + 1)) / kWhites);
                QuadInst q{};
                q.x = x0 + 1.0f; q.y = r.y; q.w = std::max(4.0f, (x1 - x0) - 2.0f); q.h = r.h;
                q.bg0 = (active ? Color::hex(0xF6D9D0) : Color::hex(0xFAF8F3)).pack();
                q.bg1 = (active ? Color::hex(0xE8B9AA) : Color::hex(0xE6E2DA)).pack();
                q.gradY = 1.0f; q.gradMode = 1.0f; q.opacity = 1.0f;
                q.radBL = q.radBR = 3.0f;
                q.clipX = c.x; q.clipY = c.y; q.clipW = c.w; q.clipH = c.h;
                dui.emitQuad(q, layer);
                if (active) {
                    dui.emitCircle({ q.x + q.w * 0.5f, q.y + q.h - 10.0f }, 3.2f, kVermilion, 10, c, {}, layer);
                }
                ++wIdx;
            }
            wIdx = 0;
            for (int n = 0; n < 24; ++n) {
                if (!kIsBlack[n % 12]) { ++wIdx; continue; }
                bool active = st.keyHeld[n] || n == st.activeKey;
                f32 xEdge = std::floor(r.x + (r.w * wIdx) / kWhites);
                f32 bw = std::floor((r.w / kWhites) * 0.58f);
                QuadInst q{};
                q.x = xEdge - std::floor(bw * 0.5f); q.y = r.y; q.w = bw; q.h = std::floor(r.h * 0.58f);
                q.bg0 = (active ? kVermilion : Color::hex(0x282A2E)).pack();
                q.bg1 = (active ? kVermilion.darken(0.15f) : Color::hex(0x16181A)).pack();
                q.gradY = 1.0f; q.gradMode = 1.0f; q.opacity = 1.0f;
                q.radBL = q.radBR = 2.5f;
                q.clipX = c.x; q.clipY = c.y; q.clipW = c.w; q.clipH = c.h;
                dui.emitQuad(q, layer);
            }
        });
    ui.endNode();
}

}

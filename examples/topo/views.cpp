#include "topo.h"
#include "shader.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace tp {

namespace {

Color kBg = Color::hex(0xEFEFEA);
Color kChrome = Color::hex(0xF6F6F2);
Color kPanel = Color::hex(0xF4F4F0);
Color kWell = Color::hex(0xE8E8E2);
Color kBorder = Color::hex(0xD2D2CA);
Color kText = Color::hex(0x181A1D);
Color kMuted = Color::hex(0x5B6068);
Color kSubtle = Color::hex(0x828790);
Color kInkBlue = Color::hex(0x1F4E9E);
Color kSurveyRed = Color::hex(0xB83227);

f32 hashCpu(f32 x, f32 y) {
    f32 s = std::sin(x * 127.1f + y * 311.7f) * 43758.5453f;
    return s - std::floor(s);
}

f32 noiseCpu(f32 x, f32 y) {
    f32 ix = std::floor(x), iy = std::floor(y);
    f32 fx = x - ix, fy = y - iy;
    f32 ux = fx * fx * (3.0f - 2.0f * fx);
    f32 uy = fy * fy * (3.0f - 2.0f * fy);
    return lerpf(lerpf(hashCpu(ix, iy), hashCpu(ix + 1.0f, iy), ux),
                 lerpf(hashCpu(ix, iy + 1.0f), hashCpu(ix + 1.0f, iy + 1.0f), ux), uy);
}

f32 fbmCpu(f32 x, f32 y) {
    f32 v = 0.0f, a = 0.52f;
    for (int i = 0; i < 6; ++i) {
        v += a * noiseCpu(x, y);
        f32 nx = 0.80f * x + 0.60f * y;
        f32 ny = -0.60f * x + 0.80f * y;
        x = nx * 2.06f + 1.7f;
        y = ny * 2.06f + 9.2f;
        a *= 0.49f;
    }
    return v;
}

Vec2 worldToScreen(Vec2 w, const TopoState& st, Rect vr) {
    f32 aspect = vr.w / std::max(vr.h, 1.0f);
    f32 spanX = aspect * (2.6f / std::max(st.zoom, 0.35f));
    f32 spanY = 2.6f / std::max(st.zoom, 0.35f);
    return { vr.x + ((w.x - st.panX) / spanX + 0.5f) * vr.w, vr.y + ((w.y - st.panY) / spanY + 0.5f) * vr.h };
}

void emitHaloLabel(Context& dui, Str text, Vec2 pos, const TextStyle& ts, Rect c, u8 layer, f32 haloAlpha = 0.82f) {
    f32 px = std::floor(pos.x + 0.5f);
    f32 py = std::floor(pos.y + 0.5f);
    TextStyle hts = ts;
    hts.color = Color::rgba(246, 246, 241, static_cast<u8>(clampf(haloAlpha * 0.72f, 0.0f, 1.0f) * 255.0f));
    dui.emitText(text, { px - 0.75f, py - 0.75f }, hts, c, Vec4{}, layer);
    dui.emitText(text, { px + 0.75f, py - 0.75f }, hts, c, Vec4{}, layer);
    dui.emitText(text, { px - 0.75f, py + 0.75f }, hts, c, Vec4{}, layer);
    dui.emitText(text, { px + 0.75f, py + 0.75f }, hts, c, Vec4{}, layer);
    dui.emitText(text, { px, py }, ts, c, Vec4{}, layer);
}

void drawSwissToggle(Context& ui, Str key, bool& val, Str label) {
    Id id = ui.makeId(key);
    Response r = ui.queryResponse(id);
    if (r.clicked) {
        val = !val;
        ui.requestRedraw();
    }
    f32 t = ui.anim(hashCombine(id, 0x7096u), val ? 1.0f : 0.0f, AnimSpec::timed(0.18f));
    TextMetrics lm = ui.measureText(label, TextStyle{}.sz(11.5f));
    f32 totalW = 30.0f + 8.0f + lm.width;
    ui.addCustomNode(id, Style{}.size(totalW, 20.0f).clickable(),
        [t, label](Context& dui, Rect dr, Rect clip, Vec4, u8 layer) {
            Rect c = intersectRect(clip, dr);
            Rect pill{ dr.x, std::floor(dr.cy() - 8.0f), 30.0f, 16.0f };
            Color bg = Color::lerpOklab(Color::hex(0xDFDFD8), Color::hex(0x2F353D), t);
            Color bdr = Color::lerpOklab(Color::hex(0xC2C2B8), Color::hex(0x2F353D), t);
            dui.emitRect(pill, bg, Radius::all(8.0f), Border::all(1.0f, bdr), layer);
            f32 kx = lerpf(pill.x + 8.0f, pill.right() - 8.0f, t);
            Color knob = Color::lerpOklab(Color::hex(0x757A82), Color::hex(0xF6F6F2), t);
            dui.emitCircle({ kx, pill.cy() }, 5.5f, knob, 24, c, {}, layer, 1.0f);
            TextMetrics tm = dui.measureText(label, TextStyle{}.sz(11.5f));
            f32 ly = std::floor(dr.y + (dr.h - tm.capHeight) * 0.5f - tm.ascent + tm.capHeight + 0.5f);
            dui.emitText(label, { pill.right() + 8.0f, ly }, TextStyle{}.sz(11.5f).col(Color::lerpOklab(kMuted, kText, t)), c, Vec4{}, layer);
        });
    ui.endNode();
}

void drawHairSlider(Context& ui, Str key, Str label, f32& val, f32 minV, f32 maxV, const char* fmt) {
    Id id = ui.makeId(key);
    Response r = ui.queryResponse(id);
    if (r.rect.w > 12.0f && r.pressed && ui.mouseDown(MouseBtn::Left)) {
        f32 tx = r.rect.x + 86.0f;
        f32 tw = std::max(24.0f, r.rect.w - 134.0f);
        val = lerpf(minV, maxV, clampf((ui.mousePos().x - tx) / tw, 0.0f, 1.0f));
        ui.requestRedraw();
    }
    char buf[24];
    std::snprintf(buf, sizeof(buf), fmt, val);
    ui.addCustomNode(id, Style{}.growW().height(23.0f).clickable(Cursor::ResizeEW),
        [label, val, minV, maxV, buf](Context& dui, Rect dr, Rect clip, Vec4, u8 layer) {
            Rect c = intersectRect(clip, dr);
            TextMetrics lm = dui.measureText(label, TextStyle{}.sz(11.5f));
            f32 ly = std::floor(dr.y + (dr.h - lm.capHeight) * 0.5f - lm.ascent + lm.capHeight + 0.5f);
            dui.emitText(label, { dr.x, ly }, TextStyle{}.sz(11.5f).col(kMuted), c, Vec4{}, layer);
            f32 tx = dr.x + 86.0f;
            f32 tw = std::max(24.0f, dr.w - 134.0f);
            f32 ty = std::floor(dr.cy() - 1.0f);
            QuadInst tr{};
            tr.x = tx; tr.y = ty; tr.w = tw; tr.h = 2.0f;
            tr.radTL = tr.radTR = tr.radBR = tr.radBL = 1.0f; tr.opacity = 1.0f;
            tr.bg0 = Color::hex(0xCACAC0).pack(); tr.bg1 = tr.bg0;
            tr.clipX = c.x; tr.clipY = c.y; tr.clipW = c.w; tr.clipH = c.h;
            dui.emitQuad(tr, layer);

            f32 norm = clampf((val - minV) / std::max(0.0001f, maxV - minV), 0.0f, 1.0f);
            Color ink = Color::hex(0x2F353D);
            QuadInst fl = tr;
            fl.w = std::max(2.0f, tw * norm);
            fl.bg0 = ink.pack(); fl.bg1 = fl.bg0;
            dui.emitQuad(fl, layer);

            dui.emitCircle({ tx + tw * norm, dr.cy() }, 4.2f, ink, 24, c, {}, layer, 1.0f);
            dui.emitText(buf, { dr.right() - 40.0f, ly }, TextStyle{}.mono().sz(10.5f).col(kText), c, Vec4{}, layer);
        });
    ui.endNode();
}

void drawElevationProfile(Context& ui, TopoState& st) {
    Id pid = ui.makeId("tp-prof");
    Response pr = ui.queryResponse(pid);
    if (!pr.rect.empty() && pr.hovered) {
        st.profileHover = clampf((ui.mousePos().x - pr.rect.x) / std::max(1.0f, pr.rect.w), 0.0f, 1.0f);
    } else if (!pr.hovered) {
        st.profileHover = -1.0f;
    }

    const auto& prof = st.profileSamples;
    f32 hoverT = st.profileHover;
    f32 sea = st.seaLevel;

    ui.addCustomNode(pid, Style{}.growW().height(108.0f).fill(kWell).bdr(1.0f, kBorder).clipped(),
        [prof, hoverT, sea](Context& dui, Rect r, Rect clip, Vec4, u8 layer) {
            Rect c = intersectRect(clip, r);
            if (prof.size() < 2) return;
            f32 padTop = 18.0f;
            f32 padBot = 14.0f;
            f32 plotH = std::max(24.0f, r.h - padTop - padBot);
            f32 minH = std::min(sea - 0.04f, 0.28f);
            f32 maxH = 1.04f;
            auto toY = [&](f32 v) {
                f32 t = clampf((v - minH) / std::max(0.01f, maxH - minH), 0.0f, 1.0f);
                return r.bottom() - padBot - t * plotH;
            };
            for (int g = 1; g < 4; ++g) {
                f32 gy = std::floor(r.y + padTop + plotH * (static_cast<f32>(g) / 4.0f)) + 0.5f;
                dui.emitLine({ r.x, gy }, { r.right(), gy }, 1.0f, Color::hex(0xD8D8D0), c, {}, layer);
            }
            f32 seaY = std::floor(toY(sea)) + 0.5f;
            dui.emitLineDashed({ r.x, seaY }, { r.right(), seaY }, 1.0f, kInkBlue.withAlpha(0.45f), 3.0f, 3.0f, c, {}, layer);

            f32 baseY = r.bottom() - padBot;
            u32 fillC = Color::rgba(47, 53, 61, 22).pack();
            size_t n = prof.size();
            std::vector<Vec2> linePts(n);
            for (size_t i = 0; i < n; ++i) {
                f32 u = static_cast<f32>(i) / static_cast<f32>(n - 1);
                Vec2 p{ r.x + u * r.w, toY(prof[i]) };
                linePts[i] = p;
                if (i > 0) {
                    Vec2 prev = linePts[i - 1];
                    dui.emitTri({ prev.x, baseY, fillC, c.x, c.y, c.w, c.h },
                                { prev.x, prev.y, fillC, c.x, c.y, c.w, c.h },
                                { p.x, p.y, fillC, c.x, c.y, c.w, c.h }, layer);
                    dui.emitTri({ prev.x, baseY, fillC, c.x, c.y, c.w, c.h },
                                { p.x, p.y, fillC, c.x, c.y, c.w, c.h },
                                { p.x, baseY, fillC, c.x, c.y, c.w, c.h }, layer);
                }
            }
            dui.emitPolyline({ linePts.data(), static_cast<u32>(linePts.size()) }, 1.6f, kText, false, c, {}, layer, 1.0f);
            if (hoverT >= 0.0f) {
                size_t idx = std::min(n - 1, static_cast<size_t>(hoverT * static_cast<f32>(n - 1)));
                f32 hx = r.x + hoverT * r.w;
                f32 hy = toY(prof[idx]);
                dui.emitLine({ hx, r.y }, { hx, r.bottom() }, 1.0f, kSurveyRed.withAlpha(0.75f), c, {}, layer);
                dui.emitCircle({ hx, hy }, 3.2f, kSurveyRed, 10, c, {}, layer);
            }
            dui.emitText("2,800 m", { r.x + 7.0f, r.y + 4.0f }, TextStyle{}.mono().sz(8.8f).col(kSubtle), c, Vec4{}, layer);
            f32 zeroLabelY = std::min(r.bottom() - 12.0f, seaY + 2.0f);
            dui.emitText("0 m", { r.x + 7.0f, zeroLabelY }, TextStyle{}.mono().sz(8.8f).col(kInkBlue.withAlpha(0.85f)), c, Vec4{}, layer);
        });
    ui.endNode();
}

}

f32 TopoState::sampleElevation(f32 wx, f32 wy) const {
    f32 qx = fbmCpu(wx * 0.85f + 1.2f, wy * 0.85f + 3.4f) - 0.5f;
    f32 qy = fbmCpu(wx * 0.85f + 6.8f, wy * 0.85f + 2.1f) - 0.5f;
    f32 base = fbmCpu(wx * 0.92f + qx * 0.58f, wy * 0.92f + qy * 0.58f);
    f32 a1 = noiseCpu(wx * 1.45f + qx * 0.35f + 4.0f, wy * 1.45f + qy * 0.35f + 4.0f) * 2.0f - 1.0f;
    f32 a2 = noiseCpu(wx * 2.90f - qx * 0.25f + 1.5f, wy * 2.90f - qy * 0.25f + 1.5f) * 2.0f - 1.0f;
    f32 r1 = 1.0f - std::sqrt(a1 * a1 + 0.008f);
    f32 r2 = 1.0f - std::sqrt(a2 * a2 + 0.008f);
    f32 ridge = r1 * r1 * 0.58f + r2 * r2 * 0.26f;
    f32 dx = wx * 0.72f - 0.10f, dy = wy * 0.95f + 0.05f;
    f32 dist = std::sqrt(dx * dx + dy * dy);
    f32 island = clampf((1.95f - dist) / (1.95f - 0.35f), 0.0f, 1.0f);
    island = island * island * (3.0f - 2.0f * island);
    f32 h = (base * 0.74f + ridge * 0.34f) * (0.34f + 0.78f * island);
    f32 d1 = (wx + 0.34f) * (wx + 0.34f) + (wy + 0.18f) * (wy + 0.18f);
    f32 d2 = (wx - 0.56f) * (wx - 0.56f) + (wy - 0.22f) * (wy - 0.22f);
    return clampf(h + std::exp(-d1 * 2.4f) * 0.28f + std::exp(-d2 * 3.1f) * 0.22f, 0.0f, 1.0f);
}

void TopoState::rebuildProfile() {
    profileSamples.clear();
    if (waypoints.size() < 2) return;
    constexpr int kSteps = 72;
    profileSamples.reserve(kSteps);
    for (int i = 0; i < kSteps; ++i) {
        f32 t = static_cast<f32>(i) / static_cast<f32>(kSteps - 1);
        f32 segF = t * static_cast<f32>(waypoints.size() - 1);
        size_t s = std::min(waypoints.size() - 2, static_cast<size_t>(segF));
        f32 lt = segF - static_cast<f32>(s);
        profileSamples.push_back(sampleElevation(
            lerpf(waypoints[s].x, waypoints[s + 1].x, lt),
            lerpf(waypoints[s].y, waypoints[s + 1].y, lt)));
    }
}

void TopoState::init() {
    waypoints = {
        { "Point A · Landing", "48°07'N  123°28'W", -0.82f,  0.42f,  112.0f, 0.0f },
        { "Mt. Elinor",        "48°11'N  123°24'W", -0.34f, -0.18f, 2460.0f, 8.4f },
        { "West Pass",         "48°09'N  123°19'W",  0.14f,  0.08f, 1680.0f, 6.2f },
        { "East Dome",         "48°12'N  123°15'W",  0.56f,  0.22f, 2140.0f, 5.8f },
        { "Port Dock",         "48°06'N  123°11'W",  0.94f, -0.28f,   84.0f, 9.1f },
    };
    rebuildProfile();
}

void TopoState::release(Context& ui) {
    if (mapShader != kNoShader) {
        ui.destroyShader(mapShader);
        mapShader = kNoShader;
    }
}

void buildTopoFrame(Context& ui, TopoState& st) {
    if (st.mapShader == kNoShader) {
        st.mapShader = ui.createShader(kTopoShaderSrc);
    }

    Theme th = paperLight();
    th.bg = kBg; th.chrome = kChrome; th.surface = kPanel; th.surfaceAlt = kWell;
    th.border = kBorder; th.text = kText; th.muted = kMuted; th.subtle = kSubtle;
    th.accent = kText; th.accentHover = Color::hex(0x2D3138); th.accentSoft = kText.withAlpha(0.10f);
    th.accentText = Color::hex(0xF6F6F2);
    ui.setTheme(th);

    f32 dt = ui.deltaTime();
    f32 mk = 1.0f - std::exp(-dt * 9.0f);
    bool animMode = false;
    for (int i = 0; i < 3; ++i) {
        f32 tgt = (i == st.mapMode) ? 1.0f : 0.0f;
            if (st.modeW[i] != tgt) {
                f32 next = lerpf(st.modeW[i], tgt, mk);
                st.modeW[i] = std::fabs(next - tgt) > 0.002f ? next : tgt;
                if (st.modeW[i] != tgt) animMode = true;
            }
    }
    if (!st.panning) {
        f32 pk = 1.0f - std::exp(-dt * 10.0f);
        if (std::fabs(st.panX - st.targetPanX) > 0.0008f || std::fabs(st.panY - st.targetPanY) > 0.0008f) {
            st.panX = lerpf(st.panX, st.targetPanX, pk);
            st.panY = lerpf(st.panY, st.targetPanY, pk);
            animMode = true;
        } else {
            st.panX = st.targetPanX;
            st.panY = st.targetPanY;
        }
    }
    if (animMode) ui.requestRedraw();

    ShaderParams sp{};
    sp.p0 = { st.panX, st.panY, st.zoom, st.seaLevel };
    sp.p1 = { st.sunAzimuth, st.relief, st.contourDensity, static_cast<f32>(st.mapMode) };
    sp.p2 = { st.modeW[0], st.modeW[1], st.modeW[2], 0.0f };

    ui.col("tp-root", Style{}.grow().fill(kBg), [&] {
        ui.row(Style{}.growW().height(40.0f).padTRBL(0.0f, 10.0f, 0.0f, 16.0f).between().alignMid()
            .fill(kChrome).bdr(Border::bottom(1.0f, kBorder)).dragCaption(), [&] {
            ui.row(Style{}.spaced(12.0f).alignMid(), [&] {
                ui.text("Strata", TextStyle{}.sz(14.0f).wt(Weight::SemiBold).col(kText).track(-0.2f));
                ui.box(Style{}.size(1.0f, 14.0f).fill(kBorder));
                ui.text("Olympic Peninsula · 1:50,000", TextStyle{}.sz(12.0f).col(kMuted));
            });

            Str modes[] = { "Relief", "Contour", "Slope" };
            segmented(ui, "tp-modes", st.mapMode, { modes, 3 }, 25.0f);

            ui.row(Style{}.spaced(6.0f).alignMid(), [&] {
                if (iconButton(ui, "tp-rst", Icon::Reset, 26.0f, 12.0f, false, kMuted).clicked) {
                    st.targetPanX = 0.0f; st.targetPanY = 0.0f; st.zoom = 1.0f;
                }
                ui.box(Style{}.size(4.0f, 1.0f));
                if (iconButton(ui, "t-min", Icon::Minus, 26.0f, 12.0f, false, kMuted, 4.0f).clicked) st.requestMin = true;
                if (iconButton(ui, "t-max", st.isMaximized ? Icon::Restore : Icon::Maximize, 26.0f, 11.0f, false, kMuted, 4.0f).clicked) st.requestMax = true;
                if (iconButton(ui, "t-cls", Icon::Close, 26.0f, 12.0f, false, kMuted, 4.0f).clicked) st.requestQuit = true;
            });
        });

        ui.row(Style{}.grow().minSize(0.0f, 0.0f), [&] {
            Id mapId = ui.makeId("tp-map");
            Response mr = ui.queryResponse(mapId);
            if (!mr.rect.empty() && mr.hovered && std::fabs(ui.wheelDelta().y) > 0.001f) {
                st.zoom = clampf(st.zoom * (1.0f + ui.wheelDelta().y * 0.14f), 0.55f, 4.0f);
                ui.requestRedraw();
            }
            if (!mr.rect.empty() && mr.hovered && ui.mouseClicked(MouseBtn::Left)) {
                st.panning = true;
                st.panStartMouse = ui.mousePos();
                st.panStartOffset = { st.panX, st.panY };
            }
            if (st.panning) {
                if (ui.mouseDown(MouseBtn::Left) && !mr.rect.empty()) {
                    f32 spanY = 2.6f / std::max(st.zoom, 0.35f);
                    f32 scale = spanY / std::max(mr.rect.h, 1.0f);
                    st.panX = st.panStartOffset.x - (ui.mousePos().x - st.panStartMouse.x) * scale;
                    st.panY = st.panStartOffset.y - (ui.mousePos().y - st.panStartMouse.y) * scale;
                    st.targetPanX = st.panX;
                    st.targetPanY = st.panY;
                    ui.requestRedraw();
                } else {
                    st.panning = false;
                }
            }

            TopoState* stPtr = &st;
            ShaderId sh = st.mapShader;
            f32 gridAlpha = ui.anim(ui.makeId("tp-grid-a"), st.showGrid ? 1.0f : 0.0f, AnimSpec::timed(0.22f));
            f32 lblAlpha = ui.anim(ui.makeId("tp-lbl-a"), st.showLabels ? 1.0f : 0.0f, AnimSpec::timed(0.22f));
            f32 pulseT = static_cast<f32>(ui.time());
            ui.addCustomNode(mapId, Style{}.grow().minSize(0.0f, 0.0f).fill(kBg).clipped().clickable(Cursor::Hand),
                [stPtr, sh, sp, gridAlpha, lblAlpha, pulseT](Context& dui, Rect vr, Rect clip, Vec4, u8 layer) {
                    if (vr.empty()) return;
                    Rect c = intersectRect(clip, vr);
                    if (sh != kNoShader) {
                        dui.emitShader(sh, vr, c, Vec4{}, Radius{}, sp, 1.0f, 0.0f, layer);
                    }
                    if (gridAlpha > 0.01f) {
                        u8 ga = static_cast<u8>(gridAlpha * 28.0f);
                        u8 ta = static_cast<u8>(gridAlpha * 175.0f);
                        for (int i = 1; i < 6; ++i) {
                            f32 fx = std::floor(vr.x + vr.w * (static_cast<f32>(i) / 6.0f)) + 0.5f;
                            dui.emitLine({ fx, vr.y }, { fx, vr.bottom() }, 1.0f, Color::rgba(24, 30, 38, ga), c, {}, layer);
                        }
                        for (int j = 1; j < 4; ++j) {
                            f32 fy = std::floor(vr.y + vr.h * (static_cast<f32>(j) / 4.0f)) + 0.5f;
                            dui.emitLine({ vr.x, fy }, { vr.right(), fy }, 1.0f, Color::rgba(24, 30, 38, ga), c, {}, layer);
                        }
                        for (int i = 1; i < 6; ++i) {
                            char lon[16];
                            std::snprintf(lon, sizeof(lon), "123°%d'W", 32 - i * 4);
                            emitHaloLabel(dui, lon, { vr.x + vr.w * (static_cast<f32>(i) / 6.0f) + 5.0f, vr.bottom() - 18.0f },
                                TextStyle{}.mono().sz(8.8f).col(Color::rgba(30, 40, 52, ta)), c, layer, 0.35f * gridAlpha);
                        }
                        for (int j = 1; j < 4; ++j) {
                            char lat[16];
                            std::snprintf(lat, sizeof(lat), "48°%02d'N", 16 - j * 3);
                            emitHaloLabel(dui, lat, { vr.x + 10.0f, vr.y + vr.h * (static_cast<f32>(j) / 4.0f) + 4.0f },
                                TextStyle{}.mono().sz(8.8f).col(Color::rgba(30, 40, 52, ta)), c, layer, 0.35f * gridAlpha);
                        }
                    }

                    if (stPtr->showRoute && stPtr->waypoints.size() >= 2) {
                        for (size_t i = 0; i + 1 < stPtr->waypoints.size(); ++i) {
                            Vec2 p0 = worldToScreen({ stPtr->waypoints[i].x, stPtr->waypoints[i].y }, *stPtr, vr);
                            Vec2 p1 = worldToScreen({ stPtr->waypoints[i + 1].x, stPtr->waypoints[i + 1].y }, *stPtr, vr);
                            dui.emitLineDashed(p0, p1, 1.8f, kSurveyRed, 7.0f, 4.0f, c, {}, layer);
                        }
                        for (size_t i = 0; i < stPtr->waypoints.size(); ++i) {
                            const auto& wp = stPtr->waypoints[i];
                            Vec2 p = worldToScreen({ wp.x, wp.y }, *stPtr, vr);
                            bool sel = (static_cast<i32>(i) == stPtr->activeWp);
                            if (sel) {
                                f32 ph = std::fmod(pulseT * 0.55f, 1.0f);
                                f32 pr = 6.0f + ph * 16.0f;
                                f32 pa = (1.0f - ph) * (1.0f - ph) * 0.48f;
                                dui.emitRing(p, pr, 1.5f, kSurveyRed.withAlpha(pa), 28, c, {}, layer, 1.0f);
                            }
                            dui.emitCircle(p, sel ? 5.5f : 3.8f, kBg, 24, c, {}, layer, 1.0f);
                            dui.emitRing(p, sel ? 5.5f : 3.8f, sel ? 2.0f : 1.4f, sel ? kSurveyRed : kText, 24, c, {}, layer, 1.0f);
                            if (sel) dui.emitCircle(p, 2.0f, kSurveyRed, 16, c, {}, layer, 1.0f);
                            if (lblAlpha > 0.01f) {
                                char elev[24];
                                std::snprintf(elev, sizeof(elev), "%.0f m", wp.elevM);
                                f32 lx = p.x + 11.0f;
                                f32 ly = (i == 1) ? (p.y - 24.0f) : (i == 2 || i == 3) ? (p.y - 17.0f) : (p.y - 12.0f);
                                if (i == 3) {
                                    lx = p.x + 11.0f;
                                    ly = p.y + 4.0f;
                                }
                                emitHaloLabel(dui, wp.name, { lx, ly },
                                    TextStyle{}.sz(11.8f).wt(sel ? Weight::Bold : Weight::SemiBold).col(Color::hex(0x14161A).withAlpha(lblAlpha)), c, layer, 0.58f * lblAlpha);
                                emitHaloLabel(dui, elev, { lx, ly + 14.0f },
                                    TextStyle{}.mono().sz(9.3f).wt(sel ? Weight::SemiBold : Weight::Regular).col((sel ? kSurveyRed : Color::hex(0x30353D)).withAlpha(lblAlpha)), c, layer, 0.50f * lblAlpha);
                            }
                        }
                    }

                    Rect barBg{ vr.x + 16.0f, vr.bottom() - 48.0f, 126.0f, 28.0f };
                    dui.emitRect(barBg, Color::rgba(246, 246, 242, 230), Radius::all(2.0f), Border::all(1.0f, kBorder), layer);
                    f32 bx0 = std::floor(barBg.x + 14.0f) + 0.5f;
                    f32 bx1 = std::floor(barBg.x + 56.0f) + 0.5f;
                    f32 bx2 = std::floor(barBg.x + 98.0f) + 0.5f;
                    f32 by = std::floor(barBg.bottom() - 8.0f) + 0.5f;
                    dui.emitLine({ bx0, by }, { bx2, by }, 1.5f, kText, c, {}, layer);
                    dui.emitLine({ bx0, by - 4.0f }, { bx0, by + 3.0f }, 1.2f, kText, c, {}, layer);
                    dui.emitLine({ bx1, by - 3.0f }, { bx1, by + 3.0f }, 1.0f, kText, c, {}, layer);
                    dui.emitLine({ bx2, by - 4.0f }, { bx2, by + 3.0f }, 1.2f, kText, c, {}, layer);
                    char scMid[16], scMax[16];
                    std::snprintf(scMid, sizeof(scMid), "%.1f", 2.5f / std::max(stPtr->zoom, 0.25f));
                    std::snprintf(scMax, sizeof(scMax), "%.1f km", 5.0f / std::max(stPtr->zoom, 0.25f));
                    TextStyle sts = TextStyle{}.mono().sz(8.5f).col(kText);
                    dui.emitText("0", { bx0 - 2.5f, barBg.y + 4.0f }, sts, c, Vec4{}, layer);
                    TextMetrics mm = dui.measureText(scMid, sts);
                    dui.emitText(scMid, { bx1 - mm.width * 0.5f, barBg.y + 4.0f }, sts, c, Vec4{}, layer);
                    TextMetrics mx = dui.measureText(scMax, sts);
                    dui.emitText(scMax, { bx2 - mx.width * 0.35f, barBg.y + 4.0f }, sts, c, Vec4{}, layer);
                });
            ui.endNode();

            ui.col(Style{}.width(292.0f).growH().fixed().fill(kPanel).bdr(Border::left(1.0f, kBorder)).padAll(16.0f).spaced(14.0f), [&] {
                ui.text("Elevation profile", TextStyle{}.sz(12.5f).wt(Weight::SemiBold).col(kText));
                drawElevationProfile(ui, st);
                ui.row(Style{}.growW().between(), [&] {
                    ui.text("Total distance", TextStyle{}.sz(11.0f).col(kMuted));
                    ui.text("29.5 km", TextStyle{}.mono().sz(11.0f).wt(Weight::SemiBold).col(kText));
                });
                ui.row(Style{}.growW().between(), [&] {
                    ui.text("Cumulative climb", TextStyle{}.sz(11.0f).col(kMuted));
                    ui.text("+2,348 m", TextStyle{}.mono().sz(11.0f).wt(Weight::SemiBold).col(kText));
                });

                ui.box(Style{}.growW().height(1.0f).fill(kBorder));

                ui.text("Survey stations", TextStyle{}.sz(12.5f).wt(Weight::SemiBold).col(kText));
                ui.col(Style{}.growW().spaced(2.0f), [&] {
                    for (i32 i = 0; i < static_cast<i32>(st.waypoints.size()); ++i) {
                        const auto& wp = st.waypoints[static_cast<size_t>(i)];
                        bool sel = (i == st.activeWp);
                        Id wid = hashInt(hashId("tp-wp"), static_cast<u64>(i));
                        f32 whv = ui.hoverAnim(wid);
                        f32 wsel = ui.anim(hashCombine(wid, 0x3A1u), sel ? 1.0f : 0.0f, AnimSpec::timed(0.18f));
                        Color rowBg = Color::lerpOklab(Color::transparent(), kWell, std::max(wsel, whv * 0.55f));
                        Response wr = ui.row(wid, Style{}.growW().padXY(8.0f, 6.0f).between().alignMid()
                            .fill(rowBg)
                            .bdr(wsel > 0.05f ? Border::left(2.0f, kSurveyRed.withAlpha(wsel)) : Border{}).clickable(), [&] {
                            ui.col(Style{}.spaced(1.0f), [&] {
                                ui.text(wp.name, TextStyle{}.sz(11.6f).wt(sel ? Weight::SemiBold : Weight::Regular).col(kText));
                                ui.text(wp.coord, TextStyle{}.mono().sz(9.3f).col(kSubtle));
                            });
                            ui.textf(TextStyle{}.mono().sz(10.5f).col(sel ? kSurveyRed : kMuted), "%.0f m", wp.elevM);
                        });
                        if (wr.clicked) {
                            st.activeWp = i;
                            st.targetPanX = wp.x * 0.65f;
                            st.targetPanY = wp.y * 0.65f;
                        }
                    }
                });

                ui.box(Style{}.growW().height(1.0f).fill(kBorder));

                ui.text("Display", TextStyle{}.sz(12.5f).wt(Weight::SemiBold).col(kText));
                ui.col(Style{}.growW().spaced(3.0f), [&] {
                    drawHairSlider(ui, "sl-sun", "Azimuth", st.sunAzimuth, 0.0f, 360.0f, "%.0f°");
                    drawHairSlider(ui, "sl-rel", "Relief", st.relief, 0.3f, 2.4f, "%.2f");
                    drawHairSlider(ui, "sl-con", "Contours", st.contourDensity, 0.5f, 2.0f, "%.2f");
                    drawHairSlider(ui, "sl-sea", "Datum", st.seaLevel, 0.15f, 0.55f, "%.2f");
                });
                ui.row(Style{}.growW().spaced(18.0f).alignMid().padXY(0.0f, 4.0f), [&] {
                    drawSwissToggle(ui, "tg-grid", st.showGrid, "Grid");
                    drawSwissToggle(ui, "tg-lbl", st.showLabels, "Labels");
                });
            });
        });
    });
}

}

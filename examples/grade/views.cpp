#include "grade.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace grd {

namespace {

Color kBg = Color::hex(0x0B0C0E);
Color kChrome = Color::hex(0x111316);
Color kPanel = Color::hex(0x13161A);
Color kWell = Color::hex(0x0E1013);
Color kBorder = Color::hex(0x23272E);
Color kText = Color::hex(0xECEFF3);
Color kMuted = Color::hex(0x8B93A0);
Color kSubtle = Color::hex(0x5B626E);
Color kAccent = Color::hex(0xE09B4B);

}

void GradeState::init() {
    shots = {
        { "Pacific Dusk", "01:04:18:09", "ARRI LogC4 · 35mm", 0, 0.26f, 1.24f, 0.22f, -0.05f, 1.20f, -0.10f, 0.08f, 0.0f,
          { -0.10f, 0.14f, -0.06f }, { 0.10f, -0.06f, 0.04f }, { 0.18f, -0.04f, 0.06f }, { 0.20f, 0.52f, 0.82f } },
        { "Alpine Ridge", "01:06:02:14", "RED IPP2 · 50mm", 1, 0.16f, 1.30f, -0.20f, 0.04f, 1.24f, -0.15f, 0.04f, 0.0f,
          { -0.18f, 0.18f, -0.04f }, { 0.04f, 0.06f, 0.02f }, { 0.20f, -0.10f, 0.08f }, { 0.18f, 0.49f, 0.83f } },
        { "High Desert", "01:09:44:21", "S-Log3 · 24mm", 2, 0.28f, 1.18f, 0.30f, -0.06f, 1.16f, -0.18f, 0.12f, 0.0f,
          { 0.08f, 0.08f, -0.04f }, { 0.14f, -0.04f, 0.04f }, { 0.22f, -0.02f, 0.06f }, { 0.24f, 0.54f, 0.80f } },
        { "Studio Sphere", "01:12:11:03", "ARRI LogC4 · 85mm", 3, 0.14f, 1.26f, 0.08f, -0.02f, 1.14f, -0.08f, 0.06f, 0.0f,
          { -0.08f, 0.06f, -0.03f }, { 0.06f, -0.02f, 0.02f }, { 0.14f, -0.04f, 0.05f }, { 0.21f, 0.51f, 0.81f } },
    };
}

ShotGrade& GradeState::cur() { return shots[static_cast<size_t>(std::clamp(activeShot, 0, static_cast<int>(shots.size()) - 1))]; }
const ShotGrade& GradeState::cur() const { return shots[static_cast<size_t>(std::clamp(activeShot, 0, static_cast<int>(shots.size()) - 1))]; }

void GradeState::resetGrade() {
    ShotGrade& g = cur();
    g.exposure = 0.0f; g.contrast = 1.0f; g.temp = 0.0f; g.tint = 0.0f;
    g.sat = 1.0f; g.highlights = 0.0f; g.shadows = 0.0f; g.grain = 0.0f;
    g.lift = {}; g.gamma = {}; g.gain = {};
    g.curve[0] = 0.25f; g.curve[1] = 0.50f; g.curve[2] = 0.75f;
}

void GradeState::release(Context& ui) {
    if (viewerShader != kNoShader) { ui.destroyShader(viewerShader); viewerShader = kNoShader; }
    if (wheelTex != kNoTexture) { ui.destroyTexture(wheelTex); wheelTex = kNoTexture; }
    if (scopeTex != kNoTexture) { ui.destroyTexture(scopeTex); scopeTex = kNoTexture; }
}

void buildGradeFrame(Context& ui, GradeState& st) {
    ensureWheelTex(ui, st);
    ensureScopeTex(ui, st);

    Theme th = obsidianDark();
    th.bg = kBg; th.chrome = kChrome; th.surface = kPanel; th.surfaceAlt = kWell;
    th.border = kBorder; th.text = kText; th.muted = kMuted; th.subtle = kSubtle;
    th.accent = kAccent; th.accentHover = kAccent.lighten(0.12f); th.accentSoft = kAccent.withAlpha(0.16f);
    th.accentText = Color::hex(0x0B0C0E);
    ui.setTheme(th);

    ShotGrade& sg = st.cur();
    f32 lr, lg, lb, gr, gg, gb;
    wheelToRgb(sg.lift, 0.22f, lr, lg, lb);
    wheelToRgb(sg.gamma, 0.30f, gr, gg, gb);

    ShaderParams sp{};
    sp.p0 = { static_cast<f32>(sg.sceneKind), sg.exposure, sg.contrast, sg.temp };
    sp.p1 = { sg.tint, sg.sat, sg.grain, st.compareWipe ? st.wipePos : 0.0f };
    sp.p2 = { lr, lg, lb, 0.0f };
    sp.p3 = { gr, gg, gb, 0.0f };

    ui.col("grd-root", Style{}.grow().fill(kBg), [&] {
        ui.row(Style{}.growW().height(40.0f).padTRBL(0.0f, 10.0f, 0.0f, 16.0f).between().alignMid()
            .fill(kChrome).bdr(Border::bottom(1.0f, kBorder)).dragCaption(), [&] {
            ui.row(Style{}.spaced(12.0f).alignMid(), [&] {
                ui.text("HALIDE", TextStyle{}.sz(13.5f).wt(Weight::Bold).col(kText).track(2.2f));
                ui.box(Style{}.size(1.0f, 14.0f).fill(kBorder));
                ui.text(sg.name, TextStyle{}.sz(12.0f).col(kMuted));
            });

            ui.row(Style{}.spaced(8.0f).alignMid(), [&] {
                toggle(ui, ui.makeId("grd-wipe"), st.compareWipe, "A/B Wipe");
                if (iconButton(ui, "grd-rst", Icon::Reset, 26.0f, 12.0f).clicked) st.resetGrade();
                ui.box(Style{}.size(4.0f, 1.0f));
                if (iconButton(ui, "g-min", Icon::Minus, 26.0f, 12.0f, false, Color::transparent(), 4.0f).clicked) st.requestMin = true;
                if (iconButton(ui, "g-max", st.isMaximized ? Icon::Restore : Icon::Maximize, 26.0f, 11.0f, false, Color::transparent(), 4.0f).clicked) st.requestMax = true;
                if (iconButton(ui, "g-cls", Icon::Close, 26.0f, 12.0f, false, Color::transparent(), 4.0f).clicked) st.requestQuit = true;
            });
        });

        ui.row(Style{}.grow().minSize(0.0f, 0.0f), [&] {
            ui.col(Style{}.grow().minSize(0.0f, 0.0f).padTRBL(18.0f, 18.0f, 14.0f, 18.0f).spaced(10.0f).fill(kBg), [&] {
                Id vwId = ui.makeId("grd-viewer");
                Response vrResp = ui.queryResponse(vwId);
                if (st.compareWipe && !vrResp.rect.empty()) {
                    f32 wx = vrResp.rect.x + vrResp.rect.w * st.wipePos;
                    if (vrResp.hovered && ui.mouseClicked(MouseBtn::Left) && std::fabs(ui.mousePos().x - wx) < 16.0f) {
                        st.draggingWipe = true;
                    }
                    if (st.draggingWipe) {
                        if (ui.mouseDown(MouseBtn::Left)) {
                            st.wipePos = clampf((ui.mousePos().x - vrResp.rect.x) / std::max(1.0f, vrResp.rect.w), 0.05f, 0.95f);
                            ui.requestRedraw();
                        } else {
                            st.draggingWipe = false;
                        }
                    }
                }

                ui.box(vwId, Style{}.grow().minSize(0.0f, 0.0f).round(6.0f).fill(Color::hex(0x060708))
                    .bdr(1.0f, kBorder).clipped(), [&] {
                    if (st.viewerShader != kNoShader) {
                        ui.shaderSurface(ui.makeId("grd-sh"), st.viewerShader, Style{}.absolute(0, 0, 0).insetAll(0, 0), sp);
                    }
                    if (st.compareWipe) {
                        f32 wp = st.wipePos;
                        ui.addCustomNode(ui.makeId("grd-wipe-line"), Style{}.absolute(0, 0, 1).grow().clickable(Cursor::ResizeEW),
                            [wp](Context& dui, Rect r, Rect clip, Vec4, u8 layer) {
                                Rect c = intersectRect(clip, r);
                                f32 x = std::floor(r.x + r.w * wp);
                                dui.emitLine({ x, r.y }, { x, r.bottom() }, 1.4f, kText.withAlpha(0.85f), c, {}, layer);
                                dui.emitCircle({ x, r.cy() }, 10.0f, Color::rgba(14, 16, 19, 210), 18, c, {}, layer);
                                dui.emitRing({ x, r.cy() }, 10.0f, 1.2f, kText.withAlpha(0.85f), 18, c, {}, layer);
                                dui.emitText("LOG", { r.x + 12.0f, r.y + 10.0f }, TextStyle{}.mono().sz(10.0f).col(Color::rgba(255, 255, 255, 190)), c, 0.0f, layer);
                                dui.emitText("GRADE", { r.right() - 48.0f, r.y + 10.0f }, TextStyle{}.mono().sz(10.0f).col(kAccent), c, 0.0f, layer);
                            });
                        ui.endNode();
                    }
                });

                ui.row(Style{}.growW().height(22.0f).between().alignMid().padXY(2.0f, 0.0f), [&] {
                    ui.text(sg.cam, TextStyle{}.mono().sz(10.5f).col(kSubtle));
                    ui.text(sg.tc, TextStyle{}.mono().sz(11.5f).wt(Weight::Medium).col(kText));
                    ui.text("Rec.709", TextStyle{}.mono().sz(10.5f).col(kSubtle));
                });
            });

            ui.col(Style{}.width(316.0f).growH().fixed().fill(kPanel).bdr(Border::left(1.0f, kBorder)).padAll(16.0f).spaced(14.0f), [&] {
                ui.row(Style{}.growW().between().alignMid(), [&] {
                    ui.text("Scopes", TextStyle{}.sz(12.5f).wt(Weight::SemiBold).col(kText));
                    Str sm[] = { "Parade", "Wave", "Vector" };
                    ui.box(Style{}.width(172.0f), [&] {
                        segmented(ui, "grd-sm", st.scopeMode, { sm, 3 }, 22.0f);
                    });
                });
                ui.box(Style{}.growW().height(144.0f).round(6.0f).fill(kWell).bdr(1.0f, kBorder).clipped(), [&] {
                    if (st.scopeTex != kNoTexture) {
                        ui.image(st.scopeTex, Style{}.grow(), ImageFit::Fill);
                    }
                });

                ui.box(Style{}.growW().height(1.0f).fill(kBorder));

                ui.row(Style{}.growW().between().alignMid(), [&] {
                    ui.text("Tone curve", TextStyle{}.sz(12.5f).wt(Weight::SemiBold).col(kText));
                });
                drawToneCurve(ui, st);

                ui.box(Style{}.growW().height(1.0f).fill(kBorder));

                ui.text("Primary", TextStyle{}.sz(12.5f).wt(Weight::SemiBold).col(kText));
                ui.col(Style{}.growW().spaced(3.0f), [&] {
                    drawHairSlider(ui, "sl-exp", "Exposure", sg.exposure, -1.5f, 1.5f, "%+.2f", true);
                    drawHairSlider(ui, "sl-con", "Contrast", sg.contrast, 0.6f, 1.6f, "%.2f", false);
                    drawHairSlider(ui, "sl-tmp", "Temp", sg.temp, -1.0f, 1.0f, "%+.2f", true);
                    drawHairSlider(ui, "sl-tnt", "Tint", sg.tint, -1.0f, 1.0f, "%+.2f", true);
                    drawHairSlider(ui, "sl-sat", "Saturation", sg.sat, 0.0f, 1.8f, "%.2f", false);
                    drawHairSlider(ui, "sl-grn", "Grain", sg.grain, 0.0f, 0.6f, "%.2f", false);
                });
            });
        });

        ui.row(Style{}.growW().height(194.0f).fixed().fill(kChrome).bdr(Border::top(1.0f, kBorder)).padXY(22.0f, 14.0f).spaced(24.0f).alignMid(), [&] {
            ui.row(Style{}.grow().spaced(18.0f).alignMid(), [&] {
                drawColorWheelWidget(ui, st, "wh-lift", "Lift", sg.lift);
                ui.box(Style{}.size(1.0f, 128.0f).fill(kBorder));
                drawColorWheelWidget(ui, st, "wh-gamma", "Gamma", sg.gamma);
                ui.box(Style{}.size(1.0f, 128.0f).fill(kBorder));
                drawColorWheelWidget(ui, st, "wh-gain", "Gain", sg.gain);
            });

            ui.box(Style{}.size(1.0f, 148.0f).fill(kBorder));

            ui.col(Style{}.width(390.0f).growH().padTRBL(0.0f, 0.0f, 0.0f, 2.0f).spaced(8.0f), [&] {
                ui.text("Timeline", TextStyle{}.sz(12.0f).wt(Weight::SemiBold).col(kText));
                ui.box(Style{}.grow().grid(2, 2).spaced(8.0f), [&] {
                    static const Color c0[4] = { Color::hex(0x46526A), Color::hex(0x16394A), Color::hex(0x8D7B68), Color::hex(0x28292D) };
                    static const Color c1[4] = { Color::hex(0xC97D4C), Color::hex(0x9C5528), Color::hex(0x3D2A20), Color::hex(0x6D635B) };
                    for (int i = 0; i < static_cast<int>(st.shots.size()); ++i) {
                        bool sel = (i == st.activeShot);
                        Id sid = hashInt(hashId("shot"), static_cast<u64>(i));
                        f32 shv = ui.hoverAnim(sid);
                        f32 ssel = ui.anim(hashCombine(sid, 0x511u), sel ? 1.0f : 0.0f, AnimSpec::timed(0.18f));
                        Color cardFill = Color::lerpOklab(kWell, Color::hex(0x1A1E24), std::max(ssel, shv * 0.65f));
                        Color cardBdr = Color::lerpOklab(Color::lerpOklab(kBorder, kBorder.lighten(0.18f), shv), kAccent, ssel);
                        Response sr = ui.row(sid, Style{}.grow().padXY(10.0f, 8.0f).spaced(10.0f).alignMid().round(6.0f)
                            .fill(cardFill)
                            .bdr(1.0f, cardBdr).clickable(), [&] {
                            ui.box(Style{}.size(42.0f, 28.0f).round(4.0f).gradient(Gradient::linear(135.0f, c0[i], c1[i])));
                            ui.col(Style{}.grow().spaced(2.0f), [&] {
                                ui.text(st.shots[i].name, TextStyle{}.sz(11.2f).wt(sel ? Weight::SemiBold : Weight::Regular).col(Color::lerpOklab(kMuted, kText, std::max(ssel, shv * 0.5f))).trim());
                                ui.text(st.shots[i].tc, TextStyle{}.mono().sz(9.8f).col(kSubtle));
                            });
                        });
                        if (sr.clicked) st.activeShot = i;
                    }
                });
            });
        });
    });
}

}

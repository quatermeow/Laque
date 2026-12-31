#include "rack.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace rck {

namespace {

Color kChassis = Color::hex(0xE8E4DC);
Color kSurface = Color::hex(0xF3F1EC);
Color kRecessed = Color::hex(0xDFDBD2);
Color kLine = Color::hex(0xC9C5BC);
Color kInk = Color::hex(0x18191B);
Color kMuted = Color::hex(0x5E5D59);
Color kSubtle = Color::hex(0x8A8780);
Color kVermilion = Color::hex(0xD84326);

}


void RackState::init() {
    patches = {
        Patch{ "Brass Pulse", 1, 3, 0.24f, 0.42f, 0.35f, 0.28f, 0.62f, 0.44f, 0.55f, 0.14f, 0.34f, 0.58f, 0.42f, 124.0f, 0.78f, {{
            { 2,0,0,0, 2,0,0,0, 2,0,0,0, 2,0,1,0 },
            { 0,0,0,0, 2,0,0,0, 0,0,0,0, 2,0,0,1 },
            { 2,0,1,0, 0,1,0,0, 2,0,0,1, 0,0,1,0 },
            { 0,0,2,0, 0,1,0,2, 0,0,1,0, 2,0,0,1 },
        }} },
        Patch{ "Glass Pluck", 2, 0, 0.12f, 0.30f, 0.20f, 0.10f, 0.74f, 0.22f, 0.40f, 0.05f, 0.26f, 0.32f, 0.55f, 112.0f, 0.74f, {{
            { 2,0,0,0, 0,0,1,0, 2,0,0,0, 0,0,1,0 },
            { 0,0,0,0, 1,0,0,0, 0,0,0,0, 1,0,0,0 },
            { 2,0,0,2, 0,0,1,0, 2,0,0,1, 0,2,0,0 },
            { 1,0,1,0, 2,0,1,0, 0,2,0,1, 1,0,2,0 },
        }} },
        Patch{ "Sub Mono", 0, 1, 0.08f, 0.25f, 0.85f, 0.48f, 0.38f, 0.62f, 0.70f, 0.08f, 0.42f, 0.72f, 0.25f, 130.0f, 0.82f, {{
            { 2,0,0,1, 2,0,0,0, 2,0,1,0, 2,0,0,2 },
            { 0,0,0,0, 2,0,0,0, 0,0,0,0, 2,0,0,0 },
            { 0,0,0,0, 0,0,0,0, 1,0,0,0, 0,0,1,0 },
            { 2,0,0,2, 0,0,2,0, 0,1,0,2, 0,0,1,0 },
        }} },
        Patch{ "Tape Chord", 2, 1, 0.46f, 0.55f, 0.18f, 0.22f, 0.52f, 0.28f, 0.35f, 0.32f, 0.48f, 0.66f, 0.68f, 96.0f, 0.72f, {{
            { 2,0,0,0, 0,0,0,0, 2,0,0,1, 0,0,0,0 },
            { 0,0,0,0, 1,0,0,0, 0,0,0,0, 1,0,0,1 },
            { 2,0,0,0, 2,0,0,0, 2,0,0,0, 2,0,0,0 },
            { 0,1,0,0, 0,0,2,0, 0,0,1,0, 0,2,0,0 },
        }} },
    };
}

void buildRackFrame(Context& ui, RackState& st) {
    Theme th = paperLight();
    th.bg = kChassis; th.chrome = kSurface; th.surface = kSurface; th.surfaceAlt = kRecessed;
    th.border = kLine; th.text = kInk; th.muted = kMuted; th.subtle = kSubtle;
    th.accent = kVermilion; th.accentHover = kVermilion.darken(0.08f);
    th.accentSoft = kVermilion.withAlpha(0.14f); th.accentText = Color::white();
    ui.setTheme(th);

    Patch& p = st.cur();
    if (st.playing) {
        st.playhead = std::fmod(st.playhead + ui.deltaTime() * (p.bpm / 60.0f) * 4.0f, 16.0f);
        ui.requestRedraw();
    }

    ui.col("rck-root", Style{}.grow().fill(kChassis), [&] {
        ui.row(Style{}.growW().height(44.0f).padTRBL(0.0f, 10.0f, 0.0f, 18.0f).between().alignMid()
            .fill(kSurface).bdr(Border::bottom(1.0f, kLine)).dragCaption(), [&] {
            ui.row(Style{}.spaced(14.0f).alignMid(), [&] {
                ui.row(Style{}.spaced(7.0f).alignMid(), [&] {
                    f32 dotA = st.playing ? (0.55f + 0.45f * std::sin(static_cast<f32>(ui.time()) * 6.0f)) : 1.0f;
                    ui.box(Style{}.size(10.0f, 10.0f).round(5.0f).fill(kVermilion.withAlpha(dotA)));
                    ui.text("FORMA", TextStyle{}.sz(14.5f).wt(Weight::Bold).col(kInk).track(2.4f));
                });
                ui.box(Style{}.size(1.0f, 16.0f).fill(kLine));
                ui.row(Style{}.spaced(4.0f).alignMid(), [&] {
                    if (iconButton(ui, "rck-prev", Icon::CaretLeft, 24.0f, 11.0f).clicked)
                        st.activePatch = (st.activePatch + 3) % 4;
                    ui.text(p.name, TextStyle{}.sz(12.5f).wt(Weight::Medium).col(kInk));
                    if (iconButton(ui, "rck-next", Icon::CaretRight, 24.0f, 11.0f).clicked)
                        st.activePatch = (st.activePatch + 1) % 4;
                });
            });

            Str pages[] = { "Synth", "Seq", "Mixer" };
            segmented(ui, "rck-pages", st.pageTab, { pages, 3 }, 26.0f);

            ui.row(Style{}.spaced(10.0f).alignMid(), [&] {
                char bpmBuf[24];
                std::snprintf(bpmBuf, sizeof(bpmBuf), "%.0f BPM", p.bpm);
                ui.text(bpmBuf, TextStyle{}.mono().sz(11.5f).wt(Weight::SemiBold).col(kInk));
                if (button(ui, st.playing ? "Stop" : "Play", ButtonStyle{
                    .variant = st.playing ? BtnVariant::Primary : BtnVariant::Secondary,
                    .h = 26.0f, .fontSize = 11.5f, .padX = 12.0f,
                }).clicked) st.playing = !st.playing;
                ui.box(Style{}.size(4.0f, 1.0f));
                if (iconButton(ui, "rk-min", Icon::Minus, 26.0f, 12.0f, false, kMuted, 4.0f).clicked) st.requestMin = true;
                if (iconButton(ui, "rk-max", st.isMaximized ? Icon::Restore : Icon::Maximize, 26.0f, 11.0f, false, kMuted, 4.0f).clicked) st.requestMax = true;
                if (iconButton(ui, "rk-cls", Icon::Close, 26.0f, 12.0f, false, kMuted, 4.0f).clicked) st.requestQuit = true;
            });
        });

        ui.row(Style{}.grow().minSize(0.0f, 0.0f).padAll(18.0f).spaced(16.0f), [&] {
            ui.col(Style{}.width(292.0f).growH().fill(kSurface).round(8.0f).bdr(1.0f, kLine).padAll(16.0f).spaced(14.0f), [&] {
                ui.row(Style{}.growW().between().alignMid(), [&] {
                    ui.text("Oscillators", TextStyle{}.sz(13.0f).wt(Weight::SemiBold).col(kInk));
                    ui.text("A / B", TextStyle{}.mono().sz(10.5f).col(kSubtle));
                });
                Str waves[] = { "Sin", "Saw", "Tri", "Sqr" };
                ui.col(Style{}.growW().spaced(6.0f), [&] {
                    ui.text("Osc A waveform", TextStyle{}.sz(11.0f).col(kMuted));
                    segmented(ui, "rck-wa", p.waveA, { waves, 4 }, 25.0f);
                });
                ui.col(Style{}.growW().spaced(6.0f), [&] {
                    ui.text("Osc B waveform", TextStyle{}.sz(11.0f).col(kMuted));
                    segmented(ui, "rck-wb", p.waveB, { waves, 4 }, 25.0f);
                });
                ui.box(Style{}.growW().height(1.0f).fill(kLine));
                ui.box(Style{}.growW().grid(2, 2).spaced(12.0f), [&] {
                    drawDial(ui, "d-det", "Detune", p.detune, 0.0f, 1.0f, "%.2f", kInk);
                    drawDial(ui, "d-mix", "A/B Mix", p.mix, 0.0f, 1.0f, "%.2f", kVermilion);
                    drawDial(ui, "d-sub", "Sub Osc", p.sub, 0.0f, 1.0f, "%.2f", kInk);
                    drawDial(ui, "d-drv", "Drive", p.drive, 0.0f, 1.0f, "%.2f", kVermilion);
                });
                ui.box(Style{}.growW().height(1.0f).fill(kLine));
                ui.text("Voicing", TextStyle{}.sz(12.5f).wt(Weight::SemiBold).col(kInk));
                ui.col(Style{}.growW().spaced(12.0f), [&] {
                    drawRackSlider(ui, "r-spr", "Stereo Spread", p.detune, 0.0f, 1.0f, "%.2f", kInk);
                    drawRackSlider(ui, "r-gld", "Portamento", p.decay, 0.0f, 1.0f, "%.2f", kInk);
                    drawRackSlider(ui, "r-sbs", "Sub Level", p.sub, 0.0f, 1.0f, "%.2f", kVermilion);
                });
                ui.spacer();
                ui.row(Style{}.growW().padXY(10.0f, 8.0f).round(5.0f).fill(kRecessed).bdr(1.0f, kLine).between().alignMid(), [&] {
                    ui.text("Polyphony", TextStyle{}.sz(10.5f).col(kMuted));
                    ui.text("8 voices · 48 kHz", TextStyle{}.mono().sz(10.0f).col(kInk));
                });
            });

            ui.col(Style{}.grow().minSize(0.0f, 0.0f).spaced(16.0f), [&] {
                ui.col(Style{}.growW().grow().fill(kSurface).round(8.0f).bdr(1.0f, kLine).padAll(16.0f).spaced(10.0f), [&] {
                    ui.row(Style{}.growW().between().alignMid(), [&] {
                        ui.text("Signal Analyzer", TextStyle{}.sz(13.0f).wt(Weight::SemiBold).col(kInk));
                        Str sv[] = { "Scope", "FFT", "Both" };
                        ui.box(Style{}.width(164.0f), [&] {
                            segmented(ui, "rck-sv", st.scopeView, { sv, 3 }, 23.0f);
                        });
                    });
                    drawLcdScope(ui, st);
                });

                ui.col(Style{}.growW().fill(kSurface).round(8.0f).bdr(1.0f, kLine).padAll(16.0f).spaced(10.0f), [&] {
                    ui.row(Style{}.growW().between().alignMid(), [&] {
                        ui.text("Step Sequencer", TextStyle{}.sz(13.0f).wt(Weight::SemiBold).col(kInk));
                        ui.text("1/16", TextStyle{}.mono().sz(10.5f).col(kSubtle));
                    });
                    static const char* kTracks[4] = { "KICK", "SNARE", "CHORD", "LEAD" };
                    i32 head = static_cast<i32>(st.playhead) % 16;
                    ui.col(Style{}.growW().spaced(6.0f), [&] {
                        for (int tr = 0; tr < 4; ++tr) {
                            ui.row(Style{}.growW().spaced(8.0f).alignMid(), [&] {
                                ui.box(Style{}.width(46.0f), [&] {
                                    ui.text(kTracks[tr], TextStyle{}.mono().sz(10.0f).wt(Weight::SemiBold).col(kMuted));
                                });
                                ui.box(Style{}.grow().grid(16, 1).spaced(4.0f), [&] {
                                    for (int s = 0; s < 16; ++s) {
                                        u8 v = p.steps[tr][s];
                                        bool isHead = (s == head);
                                        bool barMark = (s % 4 == 0);
                                        Id sid = hashInt(hashId("seq"), static_cast<u64>(tr * 32 + s));
                                        f32 shv = ui.hoverAnim(sid);
                                        Color baseBg = v == 2 ? kVermilion : (v == 1 ? kInk : (barMark ? Color::hex(0xD5D0C6) : kRecessed));
                                        Color bg = v == 0 ? Color::lerpOklab(baseBg, Color::hex(0xC6C0B4), shv) : Color::lerpOklab(baseBg, baseBg.lighten(0.14f), shv);
                                        Color bdr = isHead ? kInk : Color::transparent();
                                        Response sr = ui.box(sid, Style{}.growW().height(26.0f).center().round(3.5f)
                                            .fill(bg).bdr(isHead ? 1.5f : 0.0f, bdr).clickable(), [&] {
                                            if (v == 2) {
                                                ui.box(Style{}.size(5.0f, 5.0f).round(2.5f).fill(kSurface.withAlpha(0.85f)));
                                            }
                                        });
                                        if (sr.clicked) p.steps[tr][s] = static_cast<u8>((v + 1) % 3);
                                    }
                                });
                            });
                        }
                    });
                });

                drawKeyboard(ui, st);
            });

            ui.col(Style{}.width(278.0f).growH().fill(kSurface).round(8.0f).bdr(1.0f, kLine).padAll(16.0f).spaced(14.0f), [&] {
                ui.text("Filter & Envelope", TextStyle{}.sz(13.0f).wt(Weight::SemiBold).col(kInk));
                drawAdsrAndFilter(ui, st);
                ui.box(Style{}.growW().grid(3, 1).spaced(6.0f), [&] {
                    drawDial(ui, "d-cut", "Cutoff", p.cutoff, 0.0f, 1.0f, "%.2f", kVermilion);
                    drawDial(ui, "d-res", "Reso", p.reso, 0.0f, 1.0f, "%.2f", kInk);
                    drawDial(ui, "d-env", "Env Amt", p.envAmt, 0.0f, 1.0f, "%.2f", kInk);
                });
                ui.box(Style{}.growW().height(1.0f).fill(kLine));
                ui.text("Master Output", TextStyle{}.sz(13.0f).wt(Weight::SemiBold).col(kInk));
                ui.row(Style{}.grow().spaced(14.0f), [&] {
                    ui.col(Style{}.grow().spaced(12.0f), [&] {
                        drawRackSlider(ui, "r-atk", "Attack", p.attack, 0.04f, 1.0f, "%.2f", kInk);
                        drawRackSlider(ui, "r-dcy", "Decay", p.decay, 0.04f, 1.0f, "%.2f", kInk);
                        drawRackSlider(ui, "r-sus", "Sustain", p.sustain, 0.05f, 1.0f, "%.2f", kInk);
                        drawRackSlider(ui, "r-rel", "Release", p.release, 0.05f, 1.0f, "%.2f", kInk);
                        ui.box(Style{}.growW().height(1.0f).fill(kLine));
                        drawRackSlider(ui, "r-mst", "Output Gain", p.master, 0.0f, 1.0f, "%.2f", kVermilion);
                        ui.spacer();
                        ui.row(Style{}.growW().padXY(9.0f, 7.0f).round(5.0f).fill(kRecessed).bdr(1.0f, kLine).between().alignMid(), [&] {
                            ui.text("Limiter", TextStyle{}.sz(10.5f).col(kMuted));
                            ui.text("−0.3 dBFS", TextStyle{}.mono().sz(10.0f).col(kInk));
                        });
                    });
                    drawVuMeter(ui, p.master, static_cast<f32>(ui.time()) * (st.playing ? 2.6f : 0.4f));
                });
            });
        });
    });
}

}

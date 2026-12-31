#include "chrome.h"
#include <cstdio>

namespace ide {

using namespace laque;

namespace {

std::vector<f32>& frameHistory() {
    static std::vector<f32> hist(48, 2.4f);
    return hist;
}

void drawPerfBlock(Context& ui, Str label, Str value) {
    const Theme& t = ui.theme();
    ui.col(Style{}.growW().spaced(3.0f), [&] {
        ui.text(label, TextStyle{}.sz(11.5f).col(t.muted));
        ui.text(value, TextStyle{}.mono().sz(18.0f).wt(Weight::SemiBold).col(t.text));
    });
}

}

void drawBottomPanel(Context& ui, IdeState& st) {
    const Theme& t = ui.theme();
    if (!st.bottomOpen) return;

    auto& hist = frameHistory();
    hist.erase(hist.begin());
    hist.push_back(clampf(ui.stats().frameMs, 0.4f, 16.0f));

    splitPane(ui, ui.makeId("split-bottom"), true, st.bottomHeight, 100.0f, 380.0f, 4.0f, true);

    ui.col("bottom-panel", Style{}.growW().height(st.bottomHeight).minSize(0.0f, 100.0f).fixed()
        .fill(t.surfaceAlt).clipped(), [&] {
        ui.row(Style{}.growW().height(38.0f).padTRBL(0.0f, 12.0f, 1.0f, 12.0f).between().alignMid().fixed()
            .fill(t.chrome).bdr(Border::bottom(1.0f, t.border)), [&] {
            Str tabs[] = { "Terminal", "Problems (3)", "Output" };
            i32 cur = static_cast<i32>(st.bottomTab);
            if (cur > 2) cur = 0;
            if (segmented(ui, "bp-tabs", cur, { tabs, 3 }, 26.0f)) {
                st.bottomTab = static_cast<BottomTab>(cur);
            }
            if (iconButton(ui, "bp-close", Icon::Close, 22.0f, 12.0f).clicked) {
                st.bottomOpen = false;
            }
        });

        if (st.bottomTab == BottomTab::Terminal) {
            ui.col(Style{}.grow().padXY(14.0f, 10.0f).spaced(4.0f), [&] {
                ui.scroll("term-scroll", Style{}.grow().spaced(3.0f), [&] {
                    for (const auto& ln : st.terminal) {
                        if (ln.isPrompt) {
                            TextSpan sp[2] = {
                                { "laque > ", t.accent, Weight::SemiBold },
                                { ln.text, ln.color, Weight::Regular },
                            };
                            ui.richText({ sp, 2 }, TextStyle{}.mono().sz(12.0f));
                        } else {
                            ui.text(ln.text, TextStyle{}.mono().sz(12.0f).col(ln.color));
                        }
                    }
                });
                ui.row(Style{}.growW().spaced(8.0f).alignMid(), [&] {
                    ui.text("laque >", TextStyle{}.mono().sz(12.0f).wt(Weight::SemiBold).col(t.accent));
                    Id ti = ui.makeId("term-in");
                    input(ui, ti, st.termInput, InputStyle{
                        .placeholder = "help, ls, build, theme, stats, clear",
                        .h = 26.0f,
                        .fontSize = 12.0f,
                        .radius = 5.0f,
                        .padX = 8.0f,
                        .bg = Color::transparent(),
                        .border = Color::transparent(),
                    });
                    if (ui.focused(ti) && ui.keyPressed(Key::Enter, ModNone)) {
                        st.runTermCmd(ui, st.termInput);
                        st.termInput.clear();
                    }
                });
            });
        } else if (st.bottomTab == BottomTab::Problems) {
            ui.scroll("prob-scroll", Style{}.grow().padXY(12.0f, 8.0f).spaced(2.0f), [&] {
                for (int i = 0; i < static_cast<int>(st.problems.size()); ++i) {
                    const auto& pr = st.problems[i];
                    Id pid = hashInt(hashId("prob"), static_cast<u64>(i));
                    bool isWarn = pr.severity == "warn";
                    Color sc = isWarn ? t.warn : t.info;
                    if (ui.row(pid, Style{}.growW().padXY(10.0f, 8.0f).spaced(10.0f).alignMid().round(6.0f)
                        .fill(Color::lerpOklab(Color::transparent(), t.hoverBg, ui.hoverAnim(pid)))
                        .clickable(), [&] {
                        ui.icon(isWarn ? Icon::Warn : Icon::Info, 13.5f, sc);
                        ui.text(pr.message, TextStyle{}.sz(12.5f).col(t.text));
                        ui.spacer();
                        ui.text(pr.code, TextStyle{}.mono().sz(11.0f).col(t.subtle));
                        ui.text(st.files[pr.fileIdx].name + ":" + std::to_string(pr.line + 1),
                            TextStyle{}.mono().sz(11.0f).col(t.muted));
                    }).clicked) {
                        st.openFile(pr.fileIdx);
                        st.files[pr.fileIdx].editor.jumpToLine(pr.line);
                    }
                }
            });
        } else if (st.bottomTab == BottomTab::Output) {
            ui.scroll("out-scroll", Style{}.grow().padXY(14.0f, 10.0f).spaced(4.0f), [&] {
                for (const auto& ln : st.buildLog) {
                    ui.text(ln, TextStyle{}.mono().sz(12.0f).col(t.muted));
                }
            });
        } else {
            auto fs = ui.stats();
            char buf1[32], buf2[32], buf3[32], buf4[32];
            std::snprintf(buf1, sizeof(buf1), "%.2f ms", fs.frameMs);
            std::snprintf(buf2, sizeof(buf2), "%u", fs.nodes);
            std::snprintf(buf3, sizeof(buf3), "%u", fs.quads);
            std::snprintf(buf4, sizeof(buf4), "%u", fs.glyphs);
            ui.col(Style{}.grow().padXY(16.0f, 12.0f).spaced(12.0f), [&] {
                ui.row(Style{}.growW().spaced(24.0f).alignMid(), [&] {
                    drawPerfBlock(ui, "Frame time", buf1);
                    drawPerfBlock(ui, "Layout nodes", buf2);
                    drawPerfBlock(ui, "SDF quads", buf3);
                    drawPerfBlock(ui, "Glyph instances", buf4);
                });
                sparkline(ui, { hist.data(), static_cast<u32>(hist.size()) }, 0.0f, 16.6f, 52.0f, t.accent);
            });
        }
    });
}

void drawStatusBar(Context& ui, IdeState& st) {
    const Theme& t = ui.theme();
    IdeFile* cur = st.activeFile();

    ui.row("statusbar", Style{}.growW().height(24.0f).padXY(12.0f, 0.0f).between().alignMid().fixed()
        .fill(t.chrome).bdr(Border::top(1.0f, t.border)), [&] {
        ui.row(Style{}.spaced(14.0f).alignMid(), [&] {
            ui.row(Style{}.spaced(5.0f).alignMid(), [&] {
                ui.icon(Icon::GitBranch, 11.5f, t.muted);
                ui.text("main", TextStyle{}.sz(11.5f).wt(Weight::Medium).col(t.text));
            });
            ui.text("0 errors, 1 warning", TextStyle{}.sz(11.0f).col(t.muted));
        });

        ui.row(Style{}.spaced(14.0f).alignMid(), [&] {
            if (cur) {
                char pos[32];
                std::snprintf(pos, sizeof(pos), "Ln %d, Col %d", cur->editor.caret.line + 1, cur->editor.caret.col + 1);
                ui.text(pos, TextStyle{}.mono().sz(11.0f).col(t.muted));
            }
            ui.text("UTF-8", TextStyle{}.sz(11.0f).col(t.subtle));
        });
    });
}

}

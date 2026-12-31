#include "chrome.h"

namespace ide {

using namespace laque;

void drawTitlebar(Context& ui, IdeState& st) {
    const Theme& t = ui.theme();
    ui.row("titlebar", Style{}.growW().height(40.0f).padTRBL(0.0f, 8.0f, 0.0f, 14.0f)
        .spaced(10.0f).between().alignMid().fill(t.chrome).bdr(Border::bottom(1.0f, t.border)).dragCaption(), [&] {
        ui.row(Style{}.spaced(12.0f).alignMid(), [&] {
            ui.row(Style{}.spaced(8.0f).alignMid(), [&] {
                ui.icon(Icon::Logo, 17.0f, t.text);
                ui.text("Laque", TextStyle{}.sz(15.0f).wt(Weight::SemiBold).col(t.text).track(-0.3f));
            });
            ui.box(Style{}.size(1.0f, 16.0f).fill(t.border));
            ui.row(Style{}.spaced(2.0f).alignMid(), [&] {
                if (iconButton(ui, "tb-side", Icon::Sidebar, 26.0f, 14.0f, st.sidebarOpen).clicked) {
                    st.sidebarOpen = !st.sidebarOpen;
                }
                if (iconButton(ui, "tb-panel", Icon::PanelBottom, 26.0f, 14.0f, st.bottomOpen).clicked) {
                    st.bottomOpen = !st.bottomOpen;
                }
                if (iconButton(ui, "tb-split", Icon::SplitH, 26.0f, 14.0f, st.splitOpen).clicked) {
                    st.splitOpen = !st.splitOpen;
                }
            });
        });

        Id palId = ui.makeId("tb-palette");
        f32 phv = ui.hoverAnim(palId);
        Response pr = ui.row(palId, Style{}.width(340.0f).height(26.0f).padXY(10.0f, 0.0f)
            .between().alignMid().round(6.0f)
            .fill(Color::lerpOklab(t.dark ? Color::rgba(0, 0, 0, 72) : Color::hex(0xF6F6F3), t.hoverBg, phv))
            .bdr(1.0f, Color::lerpOklab(t.border, t.borderStrong, phv)).clickable(), [&] {
            ui.row(Style{}.spaced(7.0f).alignMid(), [&] {
                ui.icon(Icon::Search, 12.5f, t.subtle);
                ui.text("Search files and commands", TextStyle{}.sz(12.0f).col(t.muted));
            });
            ui.text("Ctrl+K", TextStyle{}.mono().sz(10.5f).col(t.subtle));
        });
        if (pr.clicked) {
            st.paletteOpen = true;
            st.paletteQuery.clear();
            st.paletteIndex = 0;
        }

        ui.row(Style{}.spaced(8.0f).alignMid(), [&] {
            Icon themeIcon = st.themeIdx == 2 ? Icon::Sun : (st.themeIdx == 1 ? Icon::Sparkle : Icon::Moon);
            if (button(ui, ui.makeId("tb-theme"), t.name, ButtonStyle{
                .variant = BtnVariant::Ghost,
                .icon = themeIcon,
                .h = 26.0f,
                .fontSize = 12.0f,
                .iconSize = 13.0f,
                .padX = 8.0f,
                .radius = 6.0f,
            }).clicked) {
                st.applyTheme(ui, st.themeIdx + 1);
            }

            if (button(ui, ui.makeId("tb-run"), "Build", ButtonStyle{
                .variant = BtnVariant::Primary,
                .icon = Icon::Play,
                .h = 26.0f,
                .fontSize = 12.0f,
                .iconSize = 10.5f,
                .padX = 11.0f,
                .gap = 5.0f,
                .radius = 6.0f,
            }).clicked) {
                st.bottomOpen = true;
                st.bottomTab = BottomTab::Terminal;
                st.runTermCmd(ui, "build");
            }

            ui.box(Style{}.size(4.0f, 1.0f));
            if (iconButton(ui, "win-min", Icon::Minus, 26.0f, 12.0f, false, Color::transparent(), 5.0f).clicked) {
                st.requestMin = true;
            }
            if (iconButton(ui, "win-max", st.isMaximized ? Icon::Restore : Icon::Maximize, 26.0f, 11.0f, false, Color::transparent(), 5.0f).clicked) {
                st.requestMax = true;
            }
            Id clsId = ui.makeId("win-cls");
            f32 chv = ui.hoverAnim(clsId);
            if (ui.row(clsId, Style{}.size(26.0f, 26.0f).center().round(5.0f)
                .fill(Color::lerpOklab(Color::transparent(), t.err, chv)).clickable(), [&] {
                ui.icon(Icon::Close, 12.0f, chv > 0.2f ? Color::white() : t.muted);
            }).clicked) {
                st.requestQuit = true;
            }
        });
    });
}

}

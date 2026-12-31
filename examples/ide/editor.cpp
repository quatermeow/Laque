#include "chrome.h"

namespace ide {

using namespace laque;

void drawEditorArea(Context& ui, IdeState& st) {
    const Theme& t = ui.theme();
    ui.col("editor-shell", Style{
        .w = Size::grow(),
        .h = Size::grow(),
        .minW = 0.0f,
        .minH = 0.0f,
        .bg = t.codeBg,
        .clip = true,
    }, [&] {
        ui.row("tabbar", Style{
            .w = Size::grow(),
            .h = Size::px(34.0f),
            .shrink = 0.0f,
            .justify = Justify::Between,
            .align = Align::Center,
            .bg = t.surfaceAlt,
            .border = Border::bottom(1.0f, t.border),
        }, [&] {
            ui.row(Style{ .h = Size::grow(), .align = Align::Center, .clip = true }, [&] {
                int closeIdx = -1;
                for (int i = 0; i < static_cast<int>(st.openTabs.size()); ++i) {
                    const IdeFile& f = st.files[st.openTabs[i]];
                    Id tid = hashInt(hashId("tab"), static_cast<u64>(st.openTabs[i]));
                    TabResult tr = tab(ui, tid, f.name, TabStyle{
                        .icon = f.icon,
                        .iconColor = f.iconTint,
                        .active = (i == st.activeTab),
                        .modified = f.editor.buf.modified,
                        .closable = st.openTabs.size() > 1,
                        .h = 34.0f,
                    });
                    if (tr.clicked) st.activeTab = i;
                    if (tr.closed) closeIdx = i;
                }
                if (closeIdx >= 0) st.closeTab(closeIdx);
            });
            ui.row(Style{ .pad = Pad::xy(8.0f, 0.0f), .gap = 4.0f, .align = Align::Center }, [&] {
                if (iconButton(ui, "ed-mini", Icon::Layers, 24.0f, 13.5f, st.showMinimap).clicked) {
                    st.showMinimap = !st.showMinimap;
                }
                if (iconButton(ui, "ed-split", Icon::SplitH, 24.0f, 13.5f, st.splitOpen).clicked) {
                    st.splitOpen = !st.splitOpen;
                }
            });
        });

        IdeFile* cur = st.activeFile();
        if (cur) {
            ui.row(Style{
                .w = Size::grow(),
                .h = Size::px(26.0f),
                .shrink = 0.0f,
                .pad = Pad::xy(14.0f, 0.0f),
                .gap = 5.0f,
                .align = Align::Center,
                .bg = t.codeBg,
                .border = Border::bottom(1.0f, t.border.mulAlpha(0.55f)),
            }, [&] {
                ui.text("laque", TextStyle{ .size = 11.5f, .color = t.subtle });
                ui.icon(Icon::ChevronRight, 10.5f, t.subtle);
                if (!cur->folder.empty()) {
                    ui.text(cur->folder, TextStyle{ .size = 11.5f, .color = t.muted });
                    ui.icon(Icon::ChevronRight, 10.5f, t.subtle);
                }
                ui.icon(cur->icon, 12.5f, cur->iconTint);
                ui.text(cur->name, TextStyle{ .size = 11.5f, .weight = Weight::Medium, .color = t.text });
                ui.spacer();
                ui.text(cur->isCpp ? "C++20" : "Text", TextStyle{ .family = TextFamily::Mono, .size = 10.5f, .color = t.subtle });
            });
        }

        ui.row(Style{ .w = Size::grow(), .h = Size::grow(), .minW = 0.0f, .minH = 0.0f }, [&] {
            if (cur) {
                ui.col(Style{ .w = Size::grow(), .h = Size::grow(), .minW = 0.0f, .minH = 0.0f }, [&] {
                    editor(ui, hashInt(hashId("main-ed"), static_cast<u64>(st.openTabs[st.activeTab])), cur->editor, EditorStyle{
                        .fontSize = 13.0f,
                        .lineHeight = 1.56f,
                        .gutterWidth = 50.0f,
                        .minimapWidth = 84.0f,
                        .showGutter = st.showGutter,
                        .showMinimap = st.showMinimap,
                        .syntax = cur->isCpp ? &syntaxCpp : nullptr,
                    });
                });
            }

            if (st.splitOpen && st.files.size() > 1) {
                splitPane(ui, ui.makeId("split-editor"), false, st.splitWidth, 260.0f, 760.0f, 4.0f);
                int sIdx = st.splitFile % static_cast<int>(st.files.size());
                if (cur && &st.files[sIdx] == cur) sIdx = (sIdx + 1) % static_cast<int>(st.files.size());
                IdeFile& sf = st.files[sIdx];
                ui.col(Style{
                    .w = Size::px(st.splitWidth),
                    .h = Size::grow(),
                    .minW = 240.0f,
                    .minH = 0.0f,
                    .shrink = 0.0f,
                    .bg = t.codeBg,
                }, [&] {
                    ui.row(Style{
                        .w = Size::grow(),
                        .h = Size::px(24.0f),
                        .pad = Pad::xy(10.0f, 0.0f),
                        .justify = Justify::Between,
                        .align = Align::Center,
                        .bg = t.surfaceAlt,
                        .border = Border::bottom(1.0f, t.border),
                    }, [&] {
                        ui.row(Style{ .gap = 6.0f, .align = Align::Center }, [&] {
                            ui.icon(sf.icon, 12.0f, sf.iconTint);
                            ui.text(sf.name, TextStyle{ .size = 11.5f, .weight = Weight::Medium, .color = t.text });
                        });
                        if (iconButton(ui, "split-cls", Icon::Close, 20.0f, 11.0f).clicked) {
                            st.splitOpen = false;
                        }
                    });
                    editor(ui, ui.makeId("split-ed"), sf.editor, EditorStyle{
                        .fontSize = 12.5f,
                        .lineHeight = 1.54f,
                        .gutterWidth = 44.0f,
                        .showGutter = st.showGutter,
                        .showMinimap = false,
                        .syntax = sf.isCpp ? &syntaxCpp : nullptr,
                    });
                });
            }
        });
    });
}

}

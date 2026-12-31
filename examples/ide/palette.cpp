#include "chrome.h"
#include <algorithm>
#include <cctype>

namespace ide {

using namespace laque;

namespace {

struct PalItem {
    std::string label;
    std::string detail;
    std::string shortcut;
    Icon icon;
    Color tint;
    int kind;
    int payload;
};

bool matchesQuery(Str hay, Str needle) {
    if (needle.empty()) return true;
    auto it = std::search(hay.begin(), hay.end(), needle.begin(), needle.end(),
        [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
        });
    return it != hay.end();
}

}

void drawPalette(Context& ui, IdeState& st) {
    f32 openAnim = ui.anim(hashId("pal-anim"), st.paletteOpen ? 1.0f : 0.0f, AnimSpec::snappy());
    if (!st.paletteOpen && openAnim < 0.02f) return;

    const Theme& t = ui.theme();
    std::vector<PalItem> items;
    auto pushIf = [&](PalItem it) {
        if (matchesQuery(it.label, st.paletteQuery) || matchesQuery(it.detail, st.paletteQuery)) {
            items.push_back(std::move(it));
        }
    };

    pushIf({ "Switch Theme: Obsidian Dark", "Appearance", "", Icon::Moon, t.accent, 1, 0 });
    pushIf({ "Switch Theme: Midnight Indigo", "Appearance", "", Icon::Sparkle, Color::hex(0x8B7BFF), 1, 1 });
    pushIf({ "Switch Theme: Paper Light", "Appearance", "", Icon::Sun, t.warn, 1, 2 });
    pushIf({ "Toggle Sidebar", "View", "Ctrl+B", Icon::Sidebar, t.muted, 2, 0 });
    pushIf({ "Toggle Bottom Panel", "View", "Ctrl+J", Icon::PanelBottom, t.muted, 2, 1 });
    pushIf({ "Toggle Split Editor", "View", "Ctrl+\\", Icon::SplitH, t.muted, 2, 2 });
    pushIf({ "Run Build", "Tasks", "Ctrl+Shift+B", Icon::Play, t.ok, 2, 3 });

    for (int i = 0; i < static_cast<int>(st.files.size()); ++i) {
        pushIf({ st.files[i].name, st.files[i].path, "", st.files[i].icon, st.files[i].iconTint, 0, i });
    }

    if (items.empty()) st.paletteIndex = 0;
    else st.paletteIndex = std::clamp(st.paletteIndex, 0, static_cast<int>(items.size()) - 1);

    auto execute = [&](const PalItem& it) {
        if (it.kind == 0) st.openFile(it.payload);
        else if (it.kind == 1) st.applyTheme(ui, it.payload);
        else if (it.payload == 0) st.sidebarOpen = !st.sidebarOpen;
        else if (it.payload == 1) st.bottomOpen = !st.bottomOpen;
        else if (it.payload == 2) st.splitOpen = !st.splitOpen;
        else if (it.payload == 3) {
            st.bottomOpen = true;
            st.bottomTab = BottomTab::Terminal;
            st.runTermCmd(ui, "build");
        }
        st.paletteOpen = false;
    };

    if (st.paletteOpen) {
        if (ui.keyPressed(Key::Escape, ModNone)) st.paletteOpen = false;
        if (ui.keyPressed(Key::Down, ModNone) && !items.empty()) {
            st.paletteIndex = (st.paletteIndex + 1) % static_cast<int>(items.size());
        }
        if (ui.keyPressed(Key::Up, ModNone) && !items.empty()) {
            st.paletteIndex = (st.paletteIndex - 1 + static_cast<int>(items.size())) % static_cast<int>(items.size());
        }
        if (ui.keyPressed(Key::Enter, ModNone) && !items.empty()) {
            execute(items[st.paletteIndex]);
        }
    }

    bool dismiss = false;
    ui.overlay(3, Color::rgba(0, 0, 0, static_cast<u8>(115.0f * openAnim)), [&] {
        f32 yOff = 68.0f + (1.0f - openAnim) * -18.0f;
        ui.col("palette-card", Style{
            .w = Size::px(580.0f),
            .pad = Pad::all(10.0f),
            .gap = 8.0f,
            .pos = Position::Absolute,
            .x = (ui.viewport().x - 580.0f) * 0.5f,
            .y = yOff,
            .layer = 3,
            .bg = t.glass,
            .radius = Radius::all(14.0f),
            .border = Border::all(1.0f, t.borderStrong),
            .shadow = Shadow::drop(0.0f, 26.0f, 54.0f, 0.0f, Color::black(t.dark ? 0.68f : 0.28f)),
            .insetShadow = Shadow::inset(0.0f, 1.0f, 0.0f, 0.0f, t.rim),
            .blur = st.enableGlass ? 22.0f : 0.0f,
            .clip = true,
            .interactive = true,
            .opacity = clampf(openAnim, 0.0f, 1.0f),
        }, [&] {
            input(ui, ui.makeId("pal-input"), st.paletteQuery, InputStyle{
                .placeholder = "Type a file name or command...",
                .icon = Icon::Command,
                .h = 38.0f,
                .fontSize = 14.0f,
                .radius = 9.0f,
                .padX = 12.0f,
                .bg = t.dark ? Color::rgba(0, 0, 0, 72) : Color::rgba(15, 23, 42, 10),
                .focusOnMount = true,
            });

            ui.col(Style{ .w = Size::grow(), .gap = 2.0f }, [&] {
                int showCount = std::min(static_cast<int>(items.size()), 9);
                for (int i = 0; i < showCount; ++i) {
                    const PalItem& it = items[i];
                    bool sel = (i == st.paletteIndex);
                    Id iid = hashInt(hashId("palitem"), static_cast<u64>(i));
                    Response r = ui.row(iid, Style{
                        .w = Size::grow(),
                        .h = Size::px(34.0f),
                        .pad = Pad::xy(10.0f, 0.0f),
                        .gap = 10.0f,
                        .justify = Justify::Between,
                        .align = Align::Center,
                        .bg = sel ? t.activeBg : Color::lerpOklab(Color::transparent(), t.hoverBg, ui.hoverAnim(iid)),
                        .radius = Radius::all(7.0f),
                        .interactive = true,
                        .cursor = Cursor::Hand,
                    }, [&] {
                        ui.row(Style{ .gap = 10.0f, .align = Align::Center }, [&] {
                            ui.row(Style{ .w = Size::px(16.0f), .h = Size::px(16.0f), .shrink = 0.0f, .justify = Justify::Center, .align = Align::Center }, [&] {
                                ui.icon(it.icon, 14.0f, it.tint);
                            });
                            ui.text(it.label, TextStyle{
                                .size = 13.0f,
                                .weight = sel ? Weight::Medium : Weight::Regular,
                                .color = sel ? t.text : t.muted,
                            });
                            ui.box(Style{ .w = Size::px(2.0f), .h = Size::px(1.0f) });
                            ui.text(it.detail, TextStyle{ .size = 11.5f, .color = t.subtle });
                        });
                        if (!it.shortcut.empty()) kbd(ui, it.shortcut);
                    });
                    if (r.hovered) st.paletteIndex = i;
                    if (r.clicked) execute(it);
                }
            });

            ui.row(Style{
                .w = Size::grow(),
                .pad = Pad::trbl(6.0f, 6.0f, 2.0f, 6.0f),
                .justify = Justify::Between,
                .align = Align::Center,
                .border = Border::top(1.0f, t.border),
            }, [&] {
                ui.row(Style{ .gap = 10.0f, .align = Align::Center }, [&] {
                    ui.row(Style{ .gap = 4.0f, .align = Align::Center }, [&] {
                        kbd(ui, "↑↓");
                        ui.text("navigate", TextStyle{ .size = 11.0f, .color = t.subtle });
                    });
                    ui.row(Style{ .gap = 4.0f, .align = Align::Center }, [&] {
                        kbd(ui, "Enter");
                        ui.text("open", TextStyle{ .size = 11.0f, .color = t.subtle });
                    });
                    ui.row(Style{ .gap = 4.0f, .align = Align::Center }, [&] {
                        kbd(ui, "Esc");
                        ui.text("close", TextStyle{ .size = 11.0f, .color = t.subtle });
                    });
                });
                ui.text("Laque Glass Blur", TextStyle{ .size = 10.5f, .color = t.subtle });
            });
        });
    }, &dismiss);

    if (dismiss) st.paletteOpen = false;
}

}

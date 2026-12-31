#include "chrome.h"
#include <algorithm>
#include <cctype>

namespace ide {

using namespace laque;

namespace {

bool containsNoCase(Str hay, Str needle) {
    if (needle.empty()) return true;
    auto it = std::search(hay.begin(), hay.end(), needle.begin(), needle.end(),
        [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
        });
    return it != hay.end();
}

void drawRailItem(Context& ui, IdeState& st, SideTab tab, Icon icon, Str tip) {
    const Theme& t = ui.theme();
    bool active = st.sidebarOpen && st.sideTab == tab;
    Id id = ui.makeId(tip);
    f32 hv = ui.hoverAnim(id);
    Color col = active ? t.text : Color::lerpOklab(t.subtle, t.text, hv);
    Color bg = active ? t.activeBg : Color::lerpOklab(Color::transparent(), t.hoverBg, hv);

    Response r = ui.row(id, Style{}.size(34.0f, 34.0f).center().round(7.0f).fill(bg).clickable(), [&] {
        ui.icon(icon, 17.0f, col);
        if (active) {
            ui.box(Style{}.size(2.0f, 16.0f).absolute(-6.0f, 9.0f).fill(t.accent).pill());
        }
    });
    if (r.clicked) {
        if (st.sidebarOpen && st.sideTab == tab) st.sidebarOpen = false;
        else { st.sidebarOpen = true; st.sideTab = tab; }
    }
    if (r.hovered) tooltip(ui, tip, ui.prevRect(id));
}

void drawExplorer(Context& ui, IdeState& st) {
    const Theme& t = ui.theme();
    IdeFile* cur = st.activeFile();
    const char* folders[] = { "include/laque", "src/layout", "src/render/d3d11", "src/ui", "docs/specs" };
    const char* labels[] = { "include/laque", "src/layout", "src/render/d3d11", "src/ui", "docs/specs" };

    ui.scroll("explorer-scroll", Style{}.grow().padXY(8.0f, 8.0f).spaced(2.0f), [&] {
        for (int fi = 0; fi < 5; ++fi) {
            Id did = hashInt(hashId("dir"), static_cast<u64>(fi));
            if (treeRow(ui, did, labels[fi], TreeRowStyle{
                .depth = 0,
                .isDir = true,
                .expanded = st.dirOpen[fi],
                .icon = st.dirOpen[fi] ? Icon::FolderOpen : Icon::Folder,
                .iconColor = t.muted,
            }).clicked) {
                st.dirOpen[fi] = !st.dirOpen[fi];
            }
            if (st.dirOpen[fi]) {
                for (int i = 0; i < static_cast<int>(st.files.size()); ++i) {
                    if (st.files[i].folder != folders[fi]) continue;
                    const IdeFile& f = st.files[i];
                    bool sel = (cur && cur->path == f.path);
                    Color bc = f.gitStatus == "A" ? t.ok : t.warn;
                    if (treeRow(ui, hashInt(hashId("file"), static_cast<u64>(i)), f.name, TreeRowStyle{
                        .depth = 1,
                        .selected = sel,
                        .icon = f.icon,
                        .iconColor = f.iconTint,
                        .badge = f.gitStatus,
                        .badgeColor = bc,
                    }).clicked) {
                        st.openFile(i);
                    }
                }
            }
        }
        ui.box(Style{}.height(4.0f));
        for (int i = 0; i < static_cast<int>(st.files.size()); ++i) {
            if (!st.files[i].folder.empty()) continue;
            const IdeFile& f = st.files[i];
            bool sel = (cur && cur->path == f.path);
            if (treeRow(ui, hashInt(hashId("rfile"), static_cast<u64>(i)), f.name, TreeRowStyle{
                .depth = 0,
                .selected = sel,
                .icon = f.icon,
                .iconColor = f.iconTint,
            }).clicked) {
                st.openFile(i);
            }
        }
    });
}

void drawSearchSide(Context& ui, IdeState& st) {
    const Theme& t = ui.theme();
    ui.col(Style{}.grow().padAll(10.0f).spaced(10.0f), [&] {
        input(ui, "side-search", st.searchQuery, InputStyle{
            .placeholder = "Search workspace...",
            .icon = Icon::Search,
            .h = 30.0f,
            .fontSize = 12.5f,
        });
        ui.scroll("search-results", Style{}.grow().spaced(2.0f), [&] {
            int hits = 0;
            for (int fi = 0; fi < static_cast<int>(st.files.size()); ++fi) {
                const auto& f = st.files[fi];
                for (int li = 0; li < f.editor.buf.lineCount(); ++li) {
                    const std::string& ln = f.editor.buf.lines[li];
                    if (!containsNoCase(ln, st.searchQuery)) continue;
                    if (++hits > 24) break;
                    Id hid = hashInt(hashId("srch"), static_cast<u64>(fi * 1000 + li));
                    f32 hv = ui.hoverAnim(hid);
                    if (ui.col(hid, Style{}.growW().padXY(8.0f, 6.0f).spaced(2.0f).round(5.0f)
                        .fill(Color::lerpOklab(Color::transparent(), t.hoverBg, hv)).clickable(), [&] {
                        ui.row(Style{}.growW().between(), [&] {
                            ui.text(f.name, TextStyle{}.sz(12.0f).wt(Weight::Medium).col(t.text));
                            ui.text(":" + std::to_string(li + 1), TextStyle{}.mono().sz(11.0f).col(t.subtle));
                        });
                        ui.text(ln, TextStyle{}.mono().sz(11.0f).col(t.muted).trim());
                    }).clicked) {
                        st.openFile(fi);
                        st.files[fi].editor.jumpToLine(li);
                    }
                }
            }
        });
    });
}

void drawGitSide(Context& ui, IdeState& st) {
    const Theme& t = ui.theme();
    ui.col(Style{}.grow().padAll(12.0f).spaced(10.0f), [&] {
        input(ui, "git-msg", st.commitMsg, InputStyle{
            .placeholder = "Commit message",
            .h = 30.0f,
            .fontSize = 12.0f,
        });
        if (button(ui, ui.makeId("git-commit"), "Commit changes", ButtonStyle{
            .variant = BtnVariant::Primary,
            .h = 28.0f,
            .fontSize = 12.0f,
            .w = Size::grow(),
        }).clicked) {
            st.showToast("Committed to main", st.commitMsg.empty() ? "v0.3: unified render core and glass blur" : st.commitMsg, Icon::GitBranch, t.ok);
            st.commitMsg.clear();
        }
        separatorText(ui, "Changed files");
        ui.col(Style{}.growW().spaced(2.0f), [&] {
            for (int i = 0; i < static_cast<int>(st.files.size()); ++i) {
                const auto& f = st.files[i];
                if (f.gitStatus.empty()) continue;
                Id cid = hashInt(hashId("gchg"), static_cast<u64>(i));
                f32 hv = ui.hoverAnim(cid);
                if (ui.row(cid, Style{}.growW().padXY(8.0f, 7.0f).between().alignMid().round(6.0f)
                    .fill(Color::lerpOklab(Color::transparent(), t.hoverBg, hv)).clickable(), [&] {
                    ui.row(Style{}.spaced(8.0f).alignMid(), [&] {
                        ui.icon(f.icon, 14.0f, f.iconTint);
                        ui.col(Style{}.spaced(1.0f), [&] {
                            ui.text(f.name, TextStyle{}.sz(12.5f).wt(Weight::Medium).col(t.text));
                            ui.text(f.folder, TextStyle{}.sz(11.0f).col(t.subtle));
                        });
                    });
                    ui.row(Style{}.spaced(6.0f).alignMid(), [&] {
                        ui.text("+" + std::to_string(f.added), TextStyle{}.mono().sz(11.0f).col(t.ok));
                        if (f.removed > 0) {
                            ui.text("-" + std::to_string(f.removed), TextStyle{}.mono().sz(11.0f).col(t.err));
                        }
                    });
                }).clicked) {
                    st.openFile(i);
                }
            }
        });
    });
}

void drawSettingsSide(Context& ui, IdeState& st) {
    const Theme& t = ui.theme();
    ui.col(Style{}.grow().padAll(12.0f).spaced(14.0f), [&] {
        Str themes[] = { "Obsidian", "Indigo", "Paper" };
        prop(ui, "Theme", [&] {
            if (combo(ui, "ide-theme-cb", st.themeIdx, { themes, 3 })) {
                st.applyTheme(ui, st.themeIdx);
            }
        }, 64.0f);
        ui.divider(false, 1.0f, t.border);
        toggle(ui, "Code minimap", st.showMinimap);
        toggle(ui, "Line numbers", st.showGutter);
        toggle(ui, "Backdrop blur", st.enableGlass);
        toggle(ui, "VSync", st.vsync);
    });
}

}

void drawActivityAndSidebar(Context& ui, IdeState& st) {
    const Theme& t = ui.theme();
    ui.col("activity-rail", Style{}.width(46.0f).growH().padXY(0.0f, 10.0f).between().alignMid().fixed()
        .fill(t.chrome).bdr(Border::right(1.0f, t.border)), [&] {
        ui.col(Style{}.spaced(6.0f).alignMid(), [&] {
            drawRailItem(ui, st, SideTab::Explorer, Icon::Folder, "Explorer");
            drawRailItem(ui, st, SideTab::Search, Icon::Search, "Search");
            drawRailItem(ui, st, SideTab::Git, Icon::GitBranch, "Source control");
            drawRailItem(ui, st, SideTab::Run, Icon::Play, "Run");
            drawRailItem(ui, st, SideTab::Extensions, Icon::Extensions, "Modules");
        });
        ui.col(Style{}.spaced(6.0f).alignMid(), [&] {
            drawRailItem(ui, st, SideTab::Settings, Icon::Settings, "Settings");
        });
    });

    if (!st.sidebarOpen) return;

    ui.col("sidebar", Style{}.width(st.sidebarWidth).growH().minSize(180.0f, 0.0f).fixed()
        .fill(t.surfaceAlt).clipped(), [&] {
        const char* heading =
            st.sideTab == SideTab::Explorer ? "Explorer" :
            st.sideTab == SideTab::Search ? "Search" :
            st.sideTab == SideTab::Git ? "Source control (3)" :
            st.sideTab == SideTab::Run ? "Run" :
            st.sideTab == SideTab::Extensions ? "Modules" : "Settings";

        ui.row(Style{}.growW().height(34.0f).padXY(14.0f, 0.0f).between().alignMid()
            .bdr(Border::bottom(1.0f, t.border)), [&] {
            ui.text(heading, TextStyle{}.sz(12.5f).wt(Weight::SemiBold).col(t.text));
            if (st.sideTab == SideTab::Explorer) {
                if (iconButton(ui, "sb-new", Icon::Plus, 22.0f, 13.0f).clicked) {
                    st.showToast("New file", "Created scratch buffer", Icon::FileCode, t.info);
                }
            }
        });

        if (st.sideTab == SideTab::Explorer) drawExplorer(ui, st);
        else if (st.sideTab == SideTab::Search) drawSearchSide(ui, st);
        else if (st.sideTab == SideTab::Git) drawGitSide(ui, st);
        else drawSettingsSide(ui, st);
    });

    splitPane(ui, ui.makeId("split-sidebar"), false, st.sidebarWidth, 180.0f, 420.0f, 4.0f);
}

}

#include "engine.h"
#include <algorithm>
#include <cctype>
#include <cstdio>

namespace eng {

using namespace laque;

namespace {

bool icontains(Str hay, Str needle) {
    if (needle.empty()) return true;
    auto it = std::search(hay.begin(), hay.end(), needle.begin(), needle.end(),
        [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
        });
    return it != hay.end();
}

}

void drawTopBar(Context& ui, EngineState& st) {
    const Theme& t = ui.theme();
    ui.row("eng-topbar", Style{}.growW().height(38.0f).padTRBL(0.0f, 8.0f, 0.0f, 14.0f)
        .between().alignMid().fixed().fill(t.chrome).bdr(Border::bottom(1.0f, t.border)).dragCaption(), [&] {
        ui.row(Style{}.spaced(14.0f).alignMid(), [&] {
            ui.row(Style{}.spaced(7.0f).alignMid(), [&] {
                ui.icon(Icon::Cube, 15.0f, t.text);
                ui.text("Monolith", TextStyle{}.sz(14.0f).wt(Weight::SemiBold).col(t.text).track(-0.2f));
            });
            menuBar(ui, [&] {
                menuTrigger(ui, ui.makeId("m-file"), "File", st.menuFile, [&] {
                    if (menuItem(ui, "New scene", "Ctrl+N", Icon::Plus)) st.menuFile = false;
                    if (menuItem(ui, "Save scene", "Ctrl+S", Icon::Save)) {
                        st.menuFile = false;
                        st.log("info", "Saved main.scene");
                    }
                    menuSeparator(ui);
                    if (menuItem(ui, "Quit", "Alt+F4", Icon::Close, true)) st.requestQuit = true;
                });
                menuTrigger(ui, ui.makeId("m-scene"), "Scene", st.menuScene, [&] {
                    if (menuItem(ui, "Add mesh", "", Icon::Cube)) st.menuScene = false;
                    if (menuItem(ui, "Add light", "", Icon::Light)) st.menuScene = false;
                    if (menuItem(ui, "Add camera", "", Icon::Camera)) st.menuScene = false;
                });
                menuTrigger(ui, ui.makeId("m-view"), "View", st.menuView, [&] {
                    if (menuItem(ui, "Toggle grid", "G", Icon::Grid)) {
                        st.showGrid = !st.showGrid;
                        st.menuView = false;
                    }
                    if (menuItem(ui, "Reset camera", "F", Icon::Reset)) {
                        st.camYaw = 0.58f; st.camPitch = 0.34f; st.camDist = 7.6f; st.camTarget = { 0, 1.35f, 0 };
                        st.menuView = false;
                    }
                });
            });
        });

        ui.row(Style{}.spaced(8.0f).alignMid(), [&] {
            Str tools[] = { "Select", "Move", "Rotate", "Scale" };
            segmented(ui, "tool-seg", st.toolMode, { tools, 4 }, 26.0f);
            ui.box(Style{}.size(1.0f, 16.0f).fill(t.border));
            if (iconButton(ui, "eng-play", st.playing ? Icon::Pause : Icon::Play, 26.0f, 11.5f, st.playing).clicked) {
                st.playing = !st.playing;
                st.log("info", st.playing ? "Simulation started" : "Simulation paused");
            }
            if (iconButton(ui, "eng-step", Icon::Step, 26.0f, 11.5f).clicked) {
                st.log("info", "Stepped 1 simulation frame");
            }
        });

        ui.row(Style{}.spaced(8.0f).alignMid(), [&] {
            Str modes[] = { "Lit", "Wire", "Unlit" };
            segmented(ui, "view-seg", st.viewMode, { modes, 3 }, 26.0f);
            ui.box(Style{}.size(4.0f, 1.0f));
            if (iconButton(ui, "e-min", Icon::Minus, 26.0f, 12.0f, false, Color::transparent(), 5.0f).clicked) st.requestMin = true;
            if (iconButton(ui, "e-max", st.isMaximized ? Icon::Restore : Icon::Maximize, 26.0f, 11.0f, false, Color::transparent(), 5.0f).clicked) st.requestMax = true;
            if (iconButton(ui, "e-cls", Icon::Close, 26.0f, 12.0f, false, Color::transparent(), 5.0f).clicked) st.requestQuit = true;
        });
    });
}

void drawOutliner(Context& ui, EngineState& st) {
    const Theme& t = ui.theme();
    ui.col("eng-outliner", Style{}.width(st.leftWidth).growH().minSize(180.0f, 0.0f).fixed()
        .fill(t.surfaceAlt).bdr(Border::right(1.0f, t.border)).clipped(), [&] {
        ui.row(Style{}.growW().height(32.0f).padXY(12.0f, 0.0f).between().alignMid()
            .bdr(Border::bottom(1.0f, t.border)), [&] {
            ui.text("Outliner", TextStyle{}.sz(12.5f).wt(Weight::SemiBold).col(t.text));
            if (iconButton(ui, "out-add", Icon::Plus, 20.0f, 12.0f).clicked) {
                st.log("info", "Created empty entity");
            }
        });
        ui.row(Style{}.growW().padXY(8.0f, 8.0f), [&] {
            input(ui, "out-filter", st.outlinerFilter, InputStyle{
                .placeholder = "Filter entities",
                .icon = Icon::Search,
                .h = 26.0f,
                .fontSize = 12.0f,
                .radius = 5.0f,
            });
        });
        ui.scroll("out-scroll", Style{}.grow().padXY(6.0f, 2.0f).spaced(1.0f), [&] {
            for (int i = 0; i < static_cast<int>(st.entities.size()); ++i) {
                auto& e = st.entities[i];
                if (!icontains(e.name, st.outlinerFilter)) continue;
                Id eid = hashInt(hashId("ent"), static_cast<u64>(i));
                Response r = treeRow(ui, eid, e.name, TreeRowStyle{
                    .depth = e.depth,
                    .isDir = e.isGroup,
                    .expanded = e.expanded,
                    .selected = (i == st.selected),
                    .icon = e.icon,
                    .iconColor = (i == st.selected) ? t.text : t.muted,
                    .h = 24.0f,
                });
                if (r.clicked) {
                    st.selected = i;
                    if (e.isGroup) e.expanded = !e.expanded;
                }
                if (r.rightClicked) {
                    st.selected = i;
                    st.ctxOpen = true;
                    st.ctxPos = ui.mousePos();
                }
            }
        });
        ui.row(Style{}.growW().padXY(12.0f, 8.0f).between().alignMid().bdr(Border::top(1.0f, t.border)), [&] {
            char ecnt[32];
            std::snprintf(ecnt, sizeof(ecnt), "%zu entities", st.entities.size());
            ui.text(ecnt, TextStyle{}.sz(11.0f).col(t.subtle));
            ui.text("main.scene", TextStyle{}.mono().sz(11.0f).col(t.muted));
        });
    });

    splitPane(ui, ui.makeId("e-split-l"), false, st.leftWidth, 180.0f, 380.0f, 4.0f);

    contextMenu(ui, ui.makeId("ent-ctx"), st.ctxOpen, st.ctxPos, [&] {
        if (menuItem(ui, "Focus camera", "F", Icon::Camera)) {
            st.focusSelected();
            st.ctxOpen = false;
        }
        if (menuItem(ui, "Duplicate", "Ctrl+D", Icon::Copy)) {
            st.log("info", "Duplicated " + st.current().name);
            st.ctxOpen = false;
        }
        if (menuItem(ui, "Reset transform", "", Icon::Reset)) {
            st.current().pos = { 0, 1.0f, 0 };
            st.current().rot = { 0, 0, 0 };
            st.current().scale = { 1, 1, 1 };
            st.ctxOpen = false;
        }
        menuSeparator(ui);
        if (menuItem(ui, "Delete entity", "Del", Icon::Trash, true)) {
            st.ctxOpen = false;
        }
    });
}

void drawInspector(Context& ui, EngineState& st) {
    const Theme& t = ui.theme();
    splitPane(ui, ui.makeId("e-split-r"), false, st.rightWidth, 240.0f, 440.0f, 4.0f, true);

    Entity& e = st.current();
    ui.col("eng-inspector", Style{}.width(st.rightWidth).growH().minSize(240.0f, 0.0f).fixed()
        .fill(t.surfaceAlt).bdr(Border::left(1.0f, t.border)).clipped(), [&] {
        ui.row(Style{}.growW().height(40.0f).padXY(12.0f, 0.0f).between().alignMid()
            .bdr(Border::bottom(1.0f, t.border)), [&] {
            ui.row(Style{}.spaced(8.0f).alignMid(), [&] {
                ui.icon(e.icon, 14.0f, t.text);
                ui.text(e.name, TextStyle{}.sz(13.0f).wt(Weight::SemiBold).col(t.text));
            });
            ui.row(Style{}.spaced(2.0f).alignMid(), [&] {
                if (iconButton(ui, "ins-vis", e.visible ? Icon::Eye : Icon::EyeOff, 22.0f, 13.0f, !e.visible).clicked) {
                    e.visible = !e.visible;
                }
                if (iconButton(ui, "ins-lock", e.locked ? Icon::Lock : Icon::Unlock, 22.0f, 12.5f, e.locked).clicked) {
                    e.locked = !e.locked;
                }
            });
        });

        ui.scroll("ins-scroll", Style{}.grow(), [&] {
            section(ui, "Transform", st.secTransform, [&] {
                prop(ui, "Position", [&] { dragVec3(ui, "e-pos", e.pos, 0.02f, "%.2f", false); }, 72.0f);
                prop(ui, "Rotation", [&] { dragVec3(ui, "e-rot", e.rot, 0.5f, "%.1f", false); }, 72.0f);
                prop(ui, "Scale", [&] { dragVec3(ui, "e-scl", e.scale, 0.01f, "%.2f", false); }, 72.0f);
            });

            section(ui, "Mesh renderer", st.secMesh, [&] {
                Str meshes[] = { "Box", "Monolith", "Column", "Plane" };
                prop(ui, "Mesh", [&] { combo(ui, "e-mesh", e.meshType, { meshes, 4 }); }, 72.0f);
                prop(ui, "Shadows", [&] { toggle(ui, ui.makeId("e-cs"), e.castShadows, "Cast"); }, 72.0f);
                prop(ui, "LOD bias", [&] { slider(ui, "e-lod", e.lodBias, 0.0f, 4.0f, 168.0f); }, 72.0f);
            });

            section(ui, "Material", st.secMaterial, [&] {
                Str shaders[] = { "Standard PBR", "Unlit", "Wireframe", "Normals" };
                prop(ui, "Shader", [&] { combo(ui, "e-shd", e.shaderType, { shaders, 4 }); }, 72.0f);
                prop(ui, "Albedo", [&] { colorEdit(ui, "e-alb", e.albedo, true); }, 72.0f);
                prop(ui, "Roughness", [&] { dragFloat(ui, "e-rgh", e.roughness, 0.01f, 0.0f, 1.0f, "%.2f"); }, 72.0f);
                prop(ui, "Metallic", [&] { dragFloat(ui, "e-met", e.metallic, 0.01f, 0.0f, 1.0f, "%.2f"); }, 72.0f);
            });

            section(ui, "Physics", st.secPhysics, [&] {
                Str cols[] = { "Box", "Capsule", "Mesh" };
                prop(ui, "Collider", [&] { combo(ui, "e-col", e.colliderType, { cols, 3 }); }, 72.0f);
                prop(ui, "Static", [&] { checkbox(ui, ui.makeId("e-st"), e.isStatic, "Lock body"); }, 72.0f);
                prop(ui, "Mass", [&] { dragFloat(ui, "e-mass", e.mass, 0.2f, 0.1f, 1000.0f, "%.1f"); }, 72.0f);
            });

            section(ui, "Scene stats", st.secPerf, [&] {
                char dbuf[16], tbuf[16];
                std::snprintf(dbuf, sizeof(dbuf), "%d", st.renderedMeshes);
                std::snprintf(tbuf, sizeof(tbuf), "%d", st.renderedTris);
                prop(ui, "Meshes", [&] { ui.text(dbuf, TextStyle{}.mono().sz(11.5f).col(t.text)); }, 72.0f);
                prop(ui, "Triangles", [&] { ui.text(tbuf, TextStyle{}.mono().sz(11.5f).col(t.text)); }, 72.0f);
            });
        });
    });
}

void drawBottomDock(Context& ui, EngineState& st) {
    const Theme& t = ui.theme();
    splitPane(ui, ui.makeId("e-split-b"), true, st.bottomHeight, 110.0f, 320.0f, 4.0f, true);

    ui.col("eng-bottom", Style{}.growW().height(st.bottomHeight).minSize(0.0f, 110.0f).fixed()
        .fill(t.surfaceAlt).clipped(), [&] {
        ui.row(Style{}.growW().height(38.0f).padTRBL(0.0f, 12.0f, 1.0f, 12.0f).between().alignMid()
            .fill(t.chrome).bdr(Border::bottom(1.0f, t.border)), [&] {
            Str tabs[] = { "Assets", "Console", "Profiler" };
            segmented(ui, "e-btabs", st.bottomTab, { tabs, 3 }, 26.0f);
            ui.text("content/main.scene", TextStyle{}.mono().sz(11.0f).col(t.subtle));
        });

        if (st.bottomTab == 0) {
            ui.scroll("asset-scroll", Style{}.grow().padXY(12.0f, 12.0f), [&] {
                ui.row(Style{}.growW().spaced(8.0f), [&] {
                    for (int i = 0; i < static_cast<int>(st.assets.size()); ++i) {
                        const auto& a = st.assets[i];
                        Id aid = hashInt(hashId("asset"), static_cast<u64>(i));
                        f32 hv = ui.hoverAnim(aid);
                        ui.col(aid, Style{}.width(72.0f).padAll(5.0f).spaced(6.0f).alignMid().round(6.0f).fixed()
                            .fill(Color::lerpOklab(Color::transparent(), t.hoverBg, hv)).clickable(), [&] {
                            u8 sv = static_cast<u8>(48 + a.shade * 120);
                            ui.row(Style{}.size(48.0f, 48.0f).center().round(6.0f)
                                .fill(Color::rgba(sv, sv, sv, 68)).bdr(1.0f, t.border), [&] {
                                ui.icon(a.icon, 18.0f, t.text.mulAlpha(0.88f));
                            });
                            ui.text(a.name, TextStyle{}.sz(10.5f).col(t.muted).trim());
                        });
                    }
                });
            });
        } else if (st.bottomTab == 1) {
            ui.scroll("con-scroll", Style{}.grow().padXY(14.0f, 8.0f).spaced(4.0f), [&] {
                for (const auto& l : st.logs) {
                    std::string ts = l.time + "  ";
                    std::string ls = l.level + "  ";
                    TextSpan sp[3] = {
                        { ts, t.subtle, Weight::Regular },
                        { ls, l.level == "warn" ? t.text : t.muted, Weight::SemiBold },
                        { l.text, t.text, Weight::Regular },
                    };
                    ui.richText({ sp, 3 }, TextStyle{}.mono().sz(11.5f));
                }
            });
        } else {
            ui.col(Style{}.grow().padXY(16.0f, 12.0f).spaced(8.0f), [&] {
                ui.text("Frame duration (ms)", TextStyle{}.sz(12.0f).col(t.muted));
                sparkline(ui, { st.frameHist.data(), static_cast<u32>(st.frameHist.size()) }, 0.0f, 5.0f, 72.0f, t.text, Color::rgba(140, 140, 140, 22));
            });
        }
    });
}

void drawStatusBar(Context& ui, EngineState& st) {
    const Theme& t = ui.theme();
    ui.row("eng-status", Style{}.growW().height(22.0f).padXY(12.0f, 0.0f).between().alignMid().fixed()
        .fill(t.chrome).bdr(Border::top(1.0f, t.border)), [&] {
        ui.text(st.playing ? "Playing" : "Ready", TextStyle{}.sz(11.0f).col(t.muted));
        ui.text("content/main.scene", TextStyle{}.mono().sz(10.5f).col(t.subtle));
    });
}

}

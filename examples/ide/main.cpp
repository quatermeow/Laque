#include "chrome.h"
#include <cstdio>
#include <filesystem>
#include <string>

using namespace laque;
using namespace ide;

static void buildIdeFrame(Context& ui, IdeState& st) {
    if (ui.keyPressed(Key::K, ModCtrl) || ui.keyPressed(Key::P, ModCtrl)) {
        st.paletteOpen = !st.paletteOpen;
        st.paletteQuery.clear();
        st.paletteIndex = 0;
    }
    if (ui.keyPressed(Key::B, ModCtrl)) st.sidebarOpen = !st.sidebarOpen;
    if (ui.keyPressed(Key::J, ModCtrl)) st.bottomOpen = !st.bottomOpen;
    if (ui.keyPressed(Key::Backslash, ModCtrl)) st.splitOpen = !st.splitOpen;
    if (ui.keyPressed(Key::S, ModCtrl)) {
        if (IdeFile* cur = st.activeFile()) {
            cur->editor.buf.modified = false;
            st.showToast("Saved", cur->path, Icon::Save, ui.theme().ok);
        }
    }

    if (st.toast.timer > 0.0f) {
        st.toast.timer -= ui.deltaTime();
        if (st.toast.timer < 0.0f) st.toast.timer = 0.0f;
        ui.requestRedraw();
    }

    ui.col("ide-root", Style{
        .w = Size::grow(),
        .h = Size::grow(),
        .bg = ui.theme().bg,
    }, [&] {
        drawTitlebar(ui, st);
        ui.row(Style{ .w = Size::grow(), .h = Size::grow(), .minH = 0.0f }, [&] {
            drawActivityAndSidebar(ui, st);
            ui.col(Style{ .w = Size::grow(), .h = Size::grow(), .minW = 0.0f, .minH = 0.0f }, [&] {
                drawEditorArea(ui, st);
                drawBottomPanel(ui, st);
            });
        });
        drawStatusBar(ui, st);
    });

    drawPalette(ui, st);

    if (st.toast.timer > 0.0f) {
        toast(ui, st.toast.title, st.toast.detail, ToastStyle{
            .icon = st.toast.icon,
            .accent = st.toast.accent,
            .progress = st.toast.timer / st.toast.duration,
        });
    }
}

int main(int argc, char** argv) {
    std::string snapshotDir;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string(argv[i]) == "--snapshot") {
            snapshotDir = argv[i + 1];
        }
    }

    AppConfig cfg{};
    cfg.title = "Laque IDE";
    cfg.width = 1360;
    cfg.height = 840;
    cfg.minWidth = 860;
    cfg.minHeight = 520;
    cfg.frameless = true;
    cfg.vsync = true;

    App app;
    if (!app.init(cfg)) {
        std::fprintf(stderr, "Failed to initialize Laque app\n");
        return 1;
    }

#if defined(__EMSCRIPTEN__)
    app.context().loadFont("/fonts/sans.ttf", TextFamily::Sans);
    app.context().loadFont("/fonts/mono.ttf", TextFamily::Mono);
#endif

    IdeState st;
    st.init();
    st.applyTheme(app.context(), 0);

    if (!snapshotDir.empty()) {
        std::filesystem::create_directories(snapshotDir);
        auto pump = [&](int frames) {
            for (int i = 0; i < frames; ++i) {
                app.platform().pollEvents();
                app.renderFrame([&](Context& ui) { buildIdeFrame(ui, st); });
            }
        };

        auto snap = [&](const char* file) {
            std::string full = snapshotDir + "/" + file;
            bool ok = app.captureFrame([&](Context& ui) { buildIdeFrame(ui, st); }, full);
            std::printf("SNAPSHOT %s -> %s\n", file, ok ? "OK" : "FAIL");
            return ok;
        };

        pump(4);
        snap("obsidian.png");

        st.paletteOpen = true;
        st.paletteQuery.clear();
        st.paletteIndex = 1;
        pump(25);
        snap("palette.png");

        st.paletteOpen = false;
        st.toast.timer = 0.0f;
        st.applyTheme(app.context(), 1);
        st.splitOpen = true;
        st.bottomTab = BottomTab::Metrics;
        pump(45);
        snap("indigo.png");

        st.splitOpen = false;
        st.applyTheme(app.context(), 2);
        st.sideTab = SideTab::Git;
        st.bottomTab = BottomTab::Problems;
        pump(20);
        snap("paper.png");

        st.applyTheme(app.context(), 1);
        st.sideTab = SideTab::Settings;
        st.bottomTab = BottomTab::Terminal;
        pump(4);
        Rect cb = app.context().prevRect(app.context().makeId("ide-theme-cb"));
        auto clickAt = [&](Vec2 p) {
            Event mv{}; mv.kind = EventKind::MouseMove; mv.x = p.x; mv.y = p.y;
            Event dn{}; dn.kind = EventKind::MouseDown; dn.x = p.x; dn.y = p.y; dn.button = MouseBtn::Left;
            Event up{}; up.kind = EventKind::MouseUp; up.x = p.x; up.y = p.y; up.button = MouseBtn::Left;
            app.context().pushEvent(mv);
            pump(1);
            app.context().pushEvent(dn);
            pump(1);
            app.context().pushEvent(up);
            pump(1);
        };
        if (!cb.empty()) clickAt({ cb.cx(), cb.cy() });
        pump(20);
        snap("idecombo.png");

        app.shutdown();
        return 0;
    }

    app.run([&](Context& ui) {
        buildIdeFrame(ui, st);
        st.isMaximized = app.platform().isMaximized();
        if (st.requestMin) {
            st.requestMin = false;
            app.platform().minimize();
        }
        if (st.requestMax) {
            st.requestMax = false;
            app.platform().toggleMaximize();
        }
        if (st.requestQuit) {
            st.requestQuit = false;
            app.platform().requestClose();
        }
    });

    app.shutdown();
    return 0;
}

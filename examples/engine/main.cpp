#include "engine.h"
#include <cstdio>
#include <filesystem>
#include <string>

using namespace laque;
using namespace eng;

static void buildEngineFrame(Context& ui, EngineState& st) {
    if (st.playing) {
        st.entities[4].rot.y += ui.deltaTime() * 18.0f;
        ui.requestRedraw();
    }
    if (!st.frameHist.empty()) {
        st.frameHist.erase(st.frameHist.begin());
        st.frameHist.push_back(clampf(ui.stats().frameMs, 0.4f, 5.0f));
    }
    if (ui.keyPressed(Key::G, ModNone)) st.showGrid = !st.showGrid;
    if (ui.keyPressed(Key::F, ModNone)) st.focusSelected();

    ui.col("eng-root", Style{}.grow().fill(ui.theme().bg), [&] {
        drawTopBar(ui, st);
        ui.row(Style{}.grow().minSize(0.0f, 0.0f), [&] {
            drawOutliner(ui, st);
            ui.col(Style{}.grow().minSize(0.0f, 0.0f), [&] {
                drawViewport(ui, st);
                drawBottomDock(ui, st);
            });
            drawInspector(ui, st);
        });
        drawStatusBar(ui, st);
    });
}

int main(int argc, char** argv) {
    std::string snapshotDir;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string(argv[i]) == "--snapshot") snapshotDir = argv[i + 1];
    }

    AppConfig cfg{};
    cfg.title = "Monolith Engine";
    cfg.width = 1360;
    cfg.height = 840;
    cfg.minWidth = 900;
    cfg.minHeight = 560;
    cfg.frameless = true;
    cfg.vsync = true;

    App app;
    if (!app.init(cfg)) {
        std::fprintf(stderr, "Failed to initialize engine editor\n");
        return 1;
    }

#if defined(__EMSCRIPTEN__)
    app.context().loadFont("/fonts/sans.ttf", TextFamily::Sans);
    app.context().loadFont("/fonts/mono.ttf", TextFamily::Mono);
#endif

    EngineState st;
    st.init();
    app.context().setTheme(slateGray());

    if (!snapshotDir.empty()) {
        std::filesystem::create_directories(snapshotDir);
        auto pump = [&](int n) {
            for (int i = 0; i < n; ++i) {
                app.platform().pollEvents();
                app.renderFrame([&](Context& ui) { buildEngineFrame(ui, st); });
            }
        };
        auto snap = [&](const char* name) {
            std::string full = snapshotDir + "/" + name;
            bool ok = app.captureFrame([&](Context& ui) { buildEngineFrame(ui, st); }, full);
            std::printf("SNAPSHOT %s -> %s\n", name, ok ? "OK" : "FAIL");
        };

        pump(8);
        snap("engine.png");

        st.viewMode = 1;
        st.camYaw = 1.05f;
        st.entities[4].rot.y = 42.0f;
        st.bottomTab = 1;
        pump(8);
        snap("enginewire.png");

        st.viewMode = 0;
        st.camYaw = 0.42f;
        st.bottomTab = 2;
        st.ctxOpen = false;
        pump(4);
        Rect mf = app.context().prevRect(app.context().makeId("m-file"));
        if (!mf.empty()) {
            Event mv{}; mv.kind = EventKind::MouseMove; mv.x = mf.cx(); mv.y = mf.cy();
            Event dn{}; dn.kind = EventKind::MouseDown; dn.x = mf.cx(); dn.y = mf.cy(); dn.button = MouseBtn::Left;
            Event up{}; up.kind = EventKind::MouseUp; up.x = mf.cx(); up.y = mf.cy(); up.button = MouseBtn::Left;
            app.context().pushEvent(mv); pump(1);
            app.context().pushEvent(dn); pump(1);
            app.context().pushEvent(up); pump(1);
        }
        pump(20);
        snap("enginemenu.png");

        Event esc{}; esc.kind = EventKind::KeyDown; esc.key = Key::Escape;
        app.context().pushEvent(esc);
        pump(4);
        st.entities[4].albedo = Color::hex(0x4C8DF6).withAlpha(0.82f);
        pump(4);
        Rect alb = app.context().prevRect(app.context().makeId("e-alb"));
        if (!alb.empty()) {
            Event mv{}; mv.kind = EventKind::MouseMove; mv.x = alb.cx(); mv.y = alb.cy();
            Event dn{}; dn.kind = EventKind::MouseDown; dn.x = alb.cx(); dn.y = alb.cy(); dn.button = MouseBtn::Left;
            Event up{}; up.kind = EventKind::MouseUp; up.x = alb.cx(); up.y = alb.cy(); up.button = MouseBtn::Left;
            app.context().pushEvent(mv); pump(1);
            app.context().pushEvent(dn); pump(1);
            app.context().pushEvent(up); pump(1);
        }
        pump(20);
        snap("enginepicker.png");

        st.releaseViewport(app.context());
        app.shutdown();
        return 0;
    }

    app.run([&](Context& ui) {
        buildEngineFrame(ui, st);
        st.isMaximized = app.platform().isMaximized();
        if (st.requestMin) { st.requestMin = false; app.platform().minimize(); }
        if (st.requestMax) { st.requestMax = false; app.platform().toggleMaximize(); }
        if (st.requestQuit) { st.requestQuit = false; app.platform().requestClose(); }
    });

    st.releaseViewport(app.context());
    app.shutdown();
    return 0;
}

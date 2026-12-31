#include "topo.h"
#include <cstdio>
#include <filesystem>
#include <string>

using namespace laque;
using namespace tp;

int main(int argc, char** argv) {
    std::string snapDir;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string(argv[i]) == "--snapshot") snapDir = argv[i + 1];
    }

    AppConfig cfg{};
    cfg.title = "Strata";
    cfg.width = 1360;
    cfg.height = 820;
    cfg.minWidth = 960;
    cfg.minHeight = 620;
    cfg.frameless = true;
    cfg.vsync = true;

    App app;
    if (!app.init(cfg)) {
        std::fprintf(stderr, "Failed to initialize Strata\n");
        return 1;
    }

#if defined(__EMSCRIPTEN__)
    app.context().loadFont("/fonts/sans.ttf", TextFamily::Sans);
    app.context().loadFont("/fonts/mono.ttf", TextFamily::Mono);
#endif

    TopoState st{};
    st.init();

    if (!snapDir.empty()) {
        std::filesystem::create_directories(snapDir);
        auto snap = [&](const char* name) {
            for (int i = 0; i < 10; ++i) {
                app.renderFrame([&](Context& ui) { buildTopoFrame(ui, st); });
            }
            std::string full = snapDir + "/" + name;
            bool ok = app.captureFrame([&](Context& ui) { buildTopoFrame(ui, st); }, full);
            std::printf("SNAPSHOT %s -> %s\n", name, ok ? "OK" : "FAIL");
        };

        st.mapMode = 0;
        st.modeW[0] = 1.0f; st.modeW[1] = 0.0f; st.modeW[2] = 0.0f;
        st.profileHover = 0.32f;
        snap("strata_relief.png");

        st.mapMode = 2;
        st.modeW[0] = 0.0f; st.modeW[1] = 0.0f; st.modeW[2] = 1.0f;
        st.profileHover = -1.0f;
        snap("strata_slope.png");

        st.release(app.context());
        app.shutdown();
        return 0;
    }

    app.run([&](Context& ui) {
        buildTopoFrame(ui, st);
        st.isMaximized = app.platform().isMaximized();
        if (st.requestMin) { st.requestMin = false; app.platform().minimize(); }
        if (st.requestMax) { st.requestMax = false; app.platform().toggleMaximize(); }
        if (st.requestQuit) { st.requestQuit = false; app.platform().requestClose(); }
    });

    st.release(app.context());
    app.shutdown();
    return 0;
}

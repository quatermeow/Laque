#include "rack.h"
#include <cstdio>
#include <filesystem>
#include <string>

using namespace laque;
using namespace rck;

int main(int argc, char** argv) {
    std::string snapDir;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string(argv[i]) == "--snapshot") snapDir = argv[i + 1];
    }

    AppConfig cfg{};
    cfg.title = "Forma Synth";
    cfg.width = 1360;
    cfg.height = 820;
    cfg.minWidth = 1040;
    cfg.minHeight = 660;
    cfg.frameless = true;
    cfg.vsync = true;

    App app;
    if (!app.init(cfg)) {
        std::fprintf(stderr, "Failed to initialize Forma\n");
        return 1;
    }

#if defined(__EMSCRIPTEN__)
    app.context().loadFont("/fonts/sans.ttf", TextFamily::Sans);
    app.context().loadFont("/fonts/mono.ttf", TextFamily::Mono);
#endif

    RackState st{};
    st.init();

    if (!snapDir.empty()) {
        std::filesystem::create_directories(snapDir);
        auto snap = [&](const char* name) {
            for (int i = 0; i < 12; ++i) {
                app.renderFrame([&](Context& ui) { buildRackFrame(ui, st); });
            }
            std::string full = snapDir + "/" + name;
            bool ok = app.captureFrame([&](Context& ui) { buildRackFrame(ui, st); }, full);
            std::printf("SNAPSHOT %s -> %s\n", name, ok ? "OK" : "FAIL");
        };

        st.activePatch = 0;
        st.scopeView = 2;
        st.playhead = 4.0f;
        snap("forma_synth.png");

        st.activePatch = 2;
        st.scopeView = 1;
        st.playhead = 10.0f;
        snap("forma_fft.png");

        app.shutdown();
        return 0;
    }

    app.run([&](Context& ui) {
        buildRackFrame(ui, st);
        st.isMaximized = app.platform().isMaximized();
        if (st.requestMin) { st.requestMin = false; app.platform().minimize(); }
        if (st.requestMax) { st.requestMax = false; app.platform().toggleMaximize(); }
        if (st.requestQuit) { st.requestQuit = false; app.platform().requestClose(); }
    });

    app.shutdown();
    return 0;
}

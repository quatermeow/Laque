#include "grade.h"
#include "shaders.h"
#include <cstdio>
#include <filesystem>
#include <string>

using namespace laque;
using namespace grd;

int main(int argc, char** argv) {
    std::string snapDir;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string(argv[i]) == "--snapshot") snapDir = argv[i + 1];
    }

    AppConfig cfg{};
    cfg.title = "Halide Color";
    cfg.width = 1360;
    cfg.height = 840;
    cfg.minWidth = 980;
    cfg.minHeight = 640;
    cfg.frameless = true;
    cfg.vsync = true;

    App app;
    if (!app.init(cfg)) {
        std::fprintf(stderr, "Failed to initialize Halide\n");
        return 1;
    }

#if defined(__EMSCRIPTEN__)
    app.context().loadFont("/fonts/sans.ttf", TextFamily::Sans);
    app.context().loadFont("/fonts/mono.ttf", TextFamily::Mono);
#endif

    GradeState st{};
    st.init();
    st.snapshotMode = !snapDir.empty();
    st.viewerShader = app.context().createShader(kViewerShaderSrc);
    if (!st.viewerShader) {
        std::fprintf(stderr, "HALIDE_SHADER_ERR: %.*s\n",
            static_cast<int>(app.context().lastShaderError().size()),
            app.context().lastShaderError().data());
    }

    if (!snapDir.empty()) {
        std::filesystem::create_directories(snapDir);
        auto snap = [&](const char* name) {
            for (int i = 0; i < 12; ++i) {
                app.renderFrame([&](Context& ui) { buildGradeFrame(ui, st); });
            }
            std::string full = snapDir + "/" + name;
            bool ok = app.captureFrame([&](Context& ui) { buildGradeFrame(ui, st); }, full);
            std::printf("SNAPSHOT %s -> %s\n", name, ok ? "OK" : "FAIL");
        };

        st.activeShot = 0;
        st.compareWipe = false;
        st.scopeMode = 0;
        snap("halide_dusk.png");

        st.activeShot = 1;
        st.compareWipe = true;
        st.wipePos = 0.44f;
        st.scopeMode = 1;
        snap("halide_harbor_wipe.png");

        st.release(app.context());
        app.shutdown();
        return 0;
    }

    app.run([&](Context& ui) {
        buildGradeFrame(ui, st);
        st.isMaximized = app.platform().isMaximized();
        if (st.requestMin) { st.requestMin = false; app.platform().minimize(); }
        if (st.requestMax) { st.requestMax = false; app.platform().toggleMaximize(); }
        if (st.requestQuit) { st.requestQuit = false; app.platform().requestClose(); }
    });

    st.release(app.context());
    app.shutdown();
    return 0;
}

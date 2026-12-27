#pragma once

#include "context.h"
#include <functional>

namespace laque {

struct AppConfig {
    Str title = "Laque";
    i32 width = 1280;
    i32 height = 800;
    i32 minWidth = 760;
    i32 minHeight = 480;
    f32 resizeBorder = 6.0f;
    bool frameless = true;
    bool vsync = true;
    bool darkTitlebar = true;
    bool resizable = true;
    bool overlay = false;
    bool alwaysOnTop = false;
    bool clickThrough = false;
    bool startMaximized = false;
    Backend backend = Backend::Auto;
};

class App {
public:
    App();
    ~App();

    App(const App&) = delete;
    App& operator=(const App&) = delete;

    bool init(const AppConfig& config = {});
    void shutdown();

    Context& context();
    Platform& platform();
    Renderer& renderer();
    Backend activeBackend() const;

    void renderFrame(const std::function<void(Context&)>& build);
    bool captureFrame(const std::function<void(Context&)>& build, Str path);
    void run(const std::function<void(Context&)>& build);
    bool saveSnapshot(Str path);

private:
    struct Impl;
    Impl* m_impl = nullptr;
};

}

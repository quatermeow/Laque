<div align="center">

<img src="docs/other/laque.png" width="100%" alt="Laque" />

<p>
  A simple-to-use, zero-dependency C++20 graphics engine for GPU-rendered UIs.
</p>

<p>
  <img src="https://img.shields.io/badge/C%2B%2B20-4A4D55?style=for-the-badge&logo=cplusplus&logoColor=white" alt="C++20" />
  <a href="docs/specs/architecture.md#gpu-backends"><img src="https://img.shields.io/badge/D3D_%C2%B7_GL_%C2%B7_VK_%C2%B7_METAL_%C2%B7_WEB-4A4D55?style=for-the-badge&logo=data%3Aimage%2Fsvg%2Bxml%3Bbase64%2CPHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHZpZXdCb3g9IjAgMCAyNCAyNCIgZmlsbD0ibm9uZSIgc3Ryb2tlPSJ3aGl0ZSIgc3Ryb2tlLXdpZHRoPSIyLjIiIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIgc3Ryb2tlLWxpbmVqb2luPSJyb3VuZCI%2BPHJlY3QgeD0iMiIgeT0iMyIgd2lkdGg9IjIwIiBoZWlnaHQ9IjE0IiByeD0iMiIvPjxwYXRoIGQ9Ik04IDIxaDhNMTIgMTd2NCIvPjwvc3ZnPg%3D%3D" alt="Graphics backends" /></a>
  <img src="https://img.shields.io/badge/Zero_Dependencies-4A4D55?style=for-the-badge&logo=lightning&logoColor=white" alt="Zero Dependencies" />
  <a href="LICENSE"><img src="https://img.shields.io/badge/MIT-4A4D55?style=for-the-badge&logo=spdx&logoColor=white" alt="MIT License" /></a>
</p>

<p>
  <a href="#about-laque">About</a> &nbsp;·&nbsp;
  <a href="#preview">Preview</a> &nbsp;·&nbsp;
  <a href="#quick-start">Quick Start</a> &nbsp;·&nbsp;
  <a href="#features">Features</a> &nbsp;·&nbsp;
  <a href="#integration">Integration</a> &nbsp;·&nbsp;
  <a href="#documentation">Docs</a>
</p>

</div>

---

## About Laque

Laque is a C++20 UI engine with no external libraries. It renders interfaces directly on the GPU using analytical SDF quads, Dual-Kawase blur, Bezier paths, full SVG rendering, color emoji, and custom HLSL/GLSL/MSL shaders across eight graphics backends.

CSS Flexbox and Grid solvers handle sizing and alignment without per-frame heap allocations. Build custom layouts from core drawing primitives, or include the optional widgets, docking, charts, and text editor under `src/presets/`. The same core drives desktop tools, 3D editors, launchers, and transparent overlays.

## Preview

<p align="center">
  <img src="docs/other/showcase.png" width="100%" alt="Laque showcase: C++20 IDE, Halide color grading, Forma modular synth, Monolith 3D editor, and Strata topographic atlas" />
</p>

<p align="center">
  <a href="https://quatermeow.github.io/Laque/"><b>Try Live WebGL2 Demo →</b></a>
</p>

## Quick Start

```cpp
#include <laque.h>

using namespace laque;

int main() {
    App app;
    if (!app.init({ .title = "Laque", .width = 960, .height = 600 }))
        return 1;

    bool enabled = true;
    int clicks = 0;

    app.run([&](Context& ui) {
        const auto& t = ui.theme();
        auto card = Style{}.width(360).padAll(24).spaced(14).round(14)
            .squircle(0.6f).fill(t.surface).bdr(1, t.border)
            .shd(Shadow::soft(20, 0.45f)).rim(t.rim);

        ui.col(Style{}.grow().center().fill(t.bg), [&] {
            ui.col(card, [&] {
                ui.text("Welcome to Laque",
                    TextStyle{}.sz(20).wt(Weight::SemiBold).col(t.text));
                ui.text("GPU-rendered Flexbox & Grid UI in pure C++20.",
                    TextStyle{}.sz(13).col(t.muted));
                toggle(ui, "Live effects", enabled);
                ButtonStyle btn{ .variant = BtnVariant::Primary };
                if (button(ui, "Click me", btn).clicked) clicks++;
            });
        });
    });
    return 0;
}
```

## Features

- **Layout:** CSS Flexbox, CSS Grid, sticky and absolute positioning, scrollbars, and virtualized lists.
- **Rendering:** analytical SDF quads, squircles, gradients, shadows, Dual-Kawase blur, HDR bloom, and custom HLSL/GLSL shaders.
- **Text & vectors:** DirectWrite with `COLR`/`CPAL` color emoji (Windows), zero-dependency TrueType rasterizer with `.ttc` collections, `COLR`/`CPAL` color emoji, bold/italic slots, lazy Unicode fallback chain, and basic RTL/bidi ordering (Linux/macOS/Android/Web), full zero-dependency SVG parser/renderer/rasterizer (`svg.h`), in-memory fonts, Bezier paths, vector icons, and spring/OKLab animations.
- **Backends:** `D3D11`, `D3D12`, `D3D9`, `OpenGL` (WGL, GLX, Wayland EGL, `NSOpenGLContext`), `OpenGLES` (ES 3.0 + EGL), GPU `Vulkan` (SPIR-V across Win32, Xlib, Wayland, Android, and Metal/MoltenVK), native `Metal` (macOS MSL), `WebGL2` (Emscripten/WASM), and headless `Null`.
- **Platforms & input:** Windows, Linux (X11/Wayland with EGL/GLX/Vulkan, system clipboard, and `wl_cursor_theme`), macOS (Cocoa with native Metal/OpenGL/Vulkan), Android (`ANativeActivity`/GLES3/Vulkan), and Web (Emscripten WebAssembly + WebGL2) with multi-touch, pinch delta, momentum scrolling, safe-area insets, and soft-keyboard hooks.
- **Optional presets (`src/presets/`):** controls, docking, tables, trees, plots, node graph, color picker, dev tools, and a UTF-8 `TextEditor`.
- **Integration:** embed mode, scoped hotkeys, accessibility tree with JSON dump, UI audit scoring, semantic action injection, and a versioned shared-library C ABI (`laquec.h` / `laque.dll` / `liblaque.so` / `liblaque.dylib`).

For internals, layout solvers, and widget APIs, see [Architecture](docs/specs/architecture.md) and [Widgets](docs/specs/widgets.md).

## Integration

No package manager required. Run the build scripts under `build/` (or the optional `build/CMakeLists.txt`) to produce static and shared libraries in `out/`:

- **Windows (MSVC):** `build\build.bat` (supports `lib`, `static`, `dll`, `all`, `--no-presets`, `clean`).
- **Linux & macOS & WebAssembly:** `./build/build.sh` (supports `static`, `shared`, `all`, `--wasm`, `--no-presets`, `--out <dir>`, `clean`).
- **CMake (optional):** `cmake -S build -B out/cmake -DLAQUE_BUILD_EXAMPLES=ON` followed by `cmake --build out/cmake --config Release`.

Or compile the `.cpp` files directly with C++20, putting each `src/` subdirectory into its own object folder (for example, `obj/ui/` and `obj/platform-win32/`) so identically named translation units like `input.cpp` do not overwrite each other:

- **Core:** `src/core/`, `src/layout/`, `src/ui/`, `src/text/`, `src/platform/`, `src/render/`, `src/capi/`.
- **Optional:** add `src/presets/` for ready-made controls, docking, charts, and `TextEditor`.
- **Windows (MSVC, primary):** compile with `/std:c++20 /permissive- /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN` and link `d3d11 d3d12 d3d9 opengl32 dxgi d3dcompiler dcomp dwrite dwmapi windowscodecs user32 gdi32 ole32 oleaut32 oleacc imm32 comdlg32 shell32` (`.lib`). Add `/DLAQUE_BUILD_DLL` with `/DLL` to build `laque.dll` for foreign-language bindings.
- **Linux:** compile `src/platform/linux/` (X11 + Wayland), `src/text/ttf/`, `src/render/gl/linux.cpp`, `src/render/vulkan/`, and `src/platform/null/` with `-std=c++20 -Iinclude -Isrc -ldl -lpthread` (add `-DLAQUE_BUILD_SHARED -shared -fPIC` for `liblaque.so`).
- **macOS:** compile `src/platform/macos/`, `src/text/ttf/`, `src/render/metal/`, `src/render/gl/macos.cpp`, `src/render/vulkan/`, and `src/platform/null/` with `-std=c++20 -Iinclude -Isrc -framework Cocoa -framework Metal -framework OpenGL -framework QuartzCore -ldl` (add `-DLAQUE_BUILD_SHARED -dynamiclib -fPIC` for `liblaque.dylib`).
- **Web (Emscripten):** run `./build/build.sh --wasm` to build `out/liblaque.a` targeting `WebGL2` with `src/platform/web/`, `src/render/webgl/`, and `src/text/ttf/` (all five apps under `examples/{ide,grade,rack,engine,topo}/` build for both native desktop and WebGL2).
- **Android (NDK):** compile `src/platform/android/activity.cpp`, `src/text/ttf/`, `src/render/gles/`, `src/render/vulkan/`, and `src/platform/null/` with `-std=c++20 -fPIC -DLAQUE_BUILD_SHARED -Iinclude -Isrc` and link `-landroid -lEGL -lGLESv3 -llog -ldl` into `liblaque.so`.

## Documentation

<table>
  <thead>
    <tr>
      <th align="left" width="164">Document</th>
      <th align="left" width="750">Description</th>
    </tr>
  </thead>
  <tbody>
    <tr><td><a href="docs/specs/guide.md">Guide</a></td><td>Setup, Flexbox &amp; Grid cookbook, recipes, and conventions</td></tr>
    <tr><td><a href="docs/specs/api.md">API</a></td><td>Core headers, <code>Style</code>, <code>Context</code>, <code>laquec.h</code>, and <code>embed.h</code></td></tr>
    <tr><td><a href="docs/specs/widgets.md">Widgets</a></td><td>Optional controls, <code>Object</code> gizmos, <code>DockSpace</code>, inspector, and <code>TextEditor</code></td></tr>
    <tr><td><a href="docs/specs/architecture.md">Architecture</a></td><td>Frame loop, layout solvers, GPU streams, platforms, and backends</td></tr>
    <tr><td><a href="docs/specs/ai.md">AI &amp; Automation</a></td><td>Canonical API surface, JSON accessibility dump, action injection, and shared-library usage</td></tr>
    <tr><td><a href="docs/version/v0.7.md">Changelog</a></td><td>Release highlights, changes, and fixes for <code>v0.7</code></td></tr>
  </tbody>
</table>

## License

Distributed under the [MIT License](LICENSE). See [Contributing](.github/CONTRIBUTING.md) and [Security](.github/SECURITY.md) for guidelines.

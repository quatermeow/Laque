<div align="center">

<img src="docs/other/laque.png" width="100%" alt="Laque" />

<p>
  A simple-to-use, zero-dependency C++20 graphics engine for GPU-rendered UIs.
</p>

<p>
  <img src="https://img.shields.io/badge/C%2B%2B20-4A4D55?style=for-the-badge&logo=cplusplus&logoColor=white" alt="C++20" />
  <img src="https://img.shields.io/badge/D3D11_%7C_D3D12_%7C_D3D9_%7C_GL_%7C_VK-4A4D55?style=for-the-badge&logo=data%3Aimage%2Fsvg%2Bxml%3Bbase64%2CPHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHZpZXdCb3g9IjAgMCAyNCAyNCIgZmlsbD0ibm9uZSIgc3Ryb2tlPSJ3aGl0ZSIgc3Ryb2tlLXdpZHRoPSIyLjIiIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIgc3Ryb2tlLWxpbmVqb2luPSJyb3VuZCI%2BPHJlY3QgeD0iMiIgeT0iMyIgd2lkdGg9IjIwIiBoZWlnaHQ9IjE0IiByeD0iMiIvPjxwYXRoIGQ9Ik04IDIxaDhNMTIgMTd2NCIvPjwvc3ZnPg%3D%3D" alt="Graphics backends" />
  <img src="https://img.shields.io/badge/Zero_Dependencies-4A4D55?style=for-the-badge&logo=lightning&logoColor=white" alt="Zero Dependencies" />
  <a href="LICENSE"><img src="https://img.shields.io/badge/MIT-4A4D55?style=for-the-badge&logo=spdx&logoColor=white" alt="MIT License" /></a>
</p>

<p>
  <a href="#about-laque">About</a> &nbsp;·&nbsp;
  <a href="#quick-start">Quick Start</a> &nbsp;·&nbsp;
  <a href="#features">Features</a> &nbsp;·&nbsp;
  <a href="#integration">Integration</a> &nbsp;·&nbsp;
  <a href="#documentation">Docs</a>
</p>

</div>

---

## About Laque

Laque is a graphical UI engine written in pure C++20 with no external libraries. It renders interfaces straight on the GPU using analytical SDF surfaces, Dual-Kawase blur, Bezier paths, and custom shaders across five graphics backends.

CSS Flexbox and Grid layout solvers handle sizing and alignment with zero per-frame heap allocations. You can assemble everything from layout and drawing primitives, or pull in the optional widgets, docking, charts, and text editor in `src/presets/`. It covers desktop apps, game editors, launchers, and transparent overlays from the same core.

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

- **Layout:** full CSS Flexbox, native CSS Grid (`fr`, `span`, `auto-fit`, `minmax`), `Position::Sticky`, absolute `inset`/pin anchors, dual-axis interactive scrollbars, and `virtualList` over 100k+ rows.
- **Rendering:** exact `sRGB` analytical SDF quads, squircle corners, gradients, outer/inset shadows, Dual-Kawase blur, MRT HDR bloom, layer blend modes (`Normal`, `Additive`, `Screen`, `Multiply`, `Overlay`), and custom HLSL/GLSL shaders.
- **Text & vectors:** DirectWrite text with italic/underline/strikethrough, in-memory `.ttf`/`.otf` loading, Bezier `Path` fills/strokes, immediate primitives, vector icons, and OKLab/spring animations.
- **Platforms & backends:** Windows (Win32, DirectComposition, IME, dialogs, MSAA `IAccessible`), Linux (zero-SDK X11 with clipboard, `poll()` idle sleep, and dynamic GLX OpenGL 3.3 Core renderer), true multi-window hosting, and headless `Null`, across `D3D11`, `D3D12`, `D3D9`, `OpenGL`, `Vulkan`, and `Null`.
- **Optional presets (`src/presets/`):** themes, controls, floating windows, composable `Object` gizmos, `DockSpace` with cross-window detach, advanced `table`, `treeView`, `tabBar`, `logView`, `inputEx`/`inputMultiline`, `TextFilter`, `commandPalette`, `nodeGraph`, zoomable plots/heatmaps/histograms, 3D `transformGizmo3D`/`viewCube`, `calendar`/`datePicker`/`colorPalette`/`treeSelect`, `colorPicker`, `ShaderPack`, DevTools (`liveInspector`, `metricsWindow`, `styleEditor`, `eventLogWindow`), and UTF-8 `TextEditor`.
- **Ecosystem & tools:** unified scoped hotkey/shortcut system (`shortcuts.h`) with text-input conflict suppression, opt-in accessibility tree (`a11y.h`), persistent `StateStore` (`state.h`), variable-height `virtualListVar`, CSS `outline`/`textShadow`/`displayNone`/`hidden`/`noPointer`, embed mode (`embed.h`), and thin C ABI (`laquec.h`).

## Integration

No CMake or package manager required. Add `include/` and `src/` to your include paths and compile the `.cpp` files directly with C++20:

- **Core:** `src/core/`, `src/layout/`, `src/ui/`, `src/text/`, `src/platform/`, `src/render/`, `src/capi/`.
- **Optional:** add `src/presets/` for ready-made controls, docking, charts, and `TextEditor`.
- **Windows (MSVC):** `/std:c++20 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN`, link `d3d11 d3d12 d3d9 opengl32 dxgi d3dcompiler dcomp dwrite dwmapi windowscodecs user32 gdi32 ole32 oleaut32 oleacc imm32 comdlg32 shell32` (`.lib`).
- **Linux:** compile `src/platform/linux/x11.cpp`, `src/render/gl/linux.cpp`, and `src/platform/null/` with `-std=c++20 -Iinclude -Isrc -ldl`.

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
    <tr><td><a href="docs/version/v0.4.md">Changelog</a></td><td>Release highlights, changes, and fixes for <code>v0.4</code></td></tr>
  </tbody>
</table>

## License

Distributed under the [MIT License](LICENSE).

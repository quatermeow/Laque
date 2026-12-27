<div align="center">

<img src="docs/other/laque.png" width="100%" alt="Laque — Forget heavy, complicated UI engines and discover Laque." />

<p>
  A zero-dependency <strong>C++20</strong> UI constructor for desktop tools, editors, launchers, and overlays — native <strong>Flexbox</strong> layout, analytical GPU surfaces, Bezier vector paths, and zero legacy.
</p>

<p>
  <img src="https://img.shields.io/badge/C%2B%2B20-4A4D55?style=for-the-badge&logo=cplusplus&logoColor=white" alt="C++20" />
  <img src="https://img.shields.io/badge/D3D11_%7C_D3D12_%7C_D3D9_%7C_GL_%7C_VK-4A4D55?style=for-the-badge&logo=data%3Aimage%2Fsvg%2Bxml%3Bbase64%2CPHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHZpZXdCb3g9IjAgMCAyNCAyNCIgZmlsbD0ibm9uZSIgc3Ryb2tlPSJ3aGl0ZSIgc3Ryb2tlLXdpZHRoPSIyLjIiIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIgc3Ryb2tlLWxpbmVqb2luPSJyb3VuZCI%2BPHJlY3QgeD0iMiIgeT0iMyIgd2lkdGg9IjIwIiBoZWlnaHQ9IjE0IiByeD0iMiIvPjxwYXRoIGQ9Ik04IDIxaDhNMTIgMTd2NCIvPjwvc3ZnPg%3D%3D" alt="D3D11, D3D12, D3D9, OpenGL, and Vulkan backends" />
  <img src="https://img.shields.io/badge/Zero_Dependencies-4A4D55?style=for-the-badge&logo=lightning&logoColor=white" alt="Zero Dependencies" />
  <a href="LICENSE"><img src="https://img.shields.io/badge/MIT-4A4D55?style=for-the-badge&logo=spdx&logoColor=white" alt="MIT License" /></a>
</p>

<p>
  <a href="#about-laque">About</a> &nbsp;·&nbsp;
  <a href="#build-anything">Quick Look</a> &nbsp;·&nbsp;
  <a href="#building-blocks">Building Blocks</a> &nbsp;·&nbsp;
  <a href="#integration">Integration</a> &nbsp;·&nbsp;
  <a href="#documentation">Docs</a>
</p>

</div>

## About Laque

Forget heavy, complicated UI engines and discover Laque.

Laque is a fast, modern C++20 UI engine built for developers who want complete freedom over how their interfaces look and feel. It runs straight on the GPU with zero external dependencies, real Flexbox layout, crisp SDF rendering, smooth animations, and vector paths. Whether you are building a desktop app, a game engine editor, a launcher, or a transparent overlay, you can design everything from scratch out of clean primitives or grab optional ready-made controls from `src/presets/` and keep moving.

## Build Anything

```cpp
#include <laque.h>

int main() {
    laque::AppConfig cfg{};
    cfg.title = "Laque";
    cfg.width = 960;
    cfg.height = 600;

    laque::App app;
    if (!app.init(cfg)) return 1;

    bool enabled = true;
    int clicks = 0;

    app.run([&](laque::Context& ui) {
        const auto& t = ui.theme();
        ui.col(laque::Style{}.grow().center().fill(t.bg), [&] {
            ui.col(laque::Style{}.width(360).padAll(24).spaced(14).round(14)
                .fill(t.surface).bdr(1, t.border)
                .shd(laque::Shadow::soft(20, 0.45f)).rim(t.rim), [&] {
                ui.text("Welcome to Laque", laque::TextStyle{}.sz(20).wt(laque::Weight::SemiBold).col(t.text));
                ui.text("Zero-dependency Flexbox UI in pure C++20.", laque::TextStyle{}.sz(13).col(t.muted));
                laque::toggle(ui, "Live effects", enabled);
                if (laque::button(ui, "Click me", laque::ButtonStyle{ .variant = laque::BtnVariant::Primary }).clicked) {
                    clicks++;
                }
            });
        });
    });
    return 0;
}
```

## Building Blocks

- **Flexbox & virtual scrolling:** `row`, `col`, `wrap`, `scroll`, `virtualList` (`O(visible)` over 100,000+ rows), `canvas`, `overlay`, `anchor` — resolved in two passes with zero cursor math and zero `Begin`/`End` mismatches.
- **Fluent surfaces:** per-corner radii, per-side borders, linear/radial gradients (`fillV`/`fillH`), analytical outer/inset shadows, rim highlights, rounded shader clipping, per-quad 2D transforms (`scaled`, `rotate`), and a five-level half-float Dual-Kawase backdrop blur with vibrancy and dithering.
- **Shaders, bloom & textures:** custom HLSL (`D3D11`/`D3D12`/`D3D9`) and GLSL 330 (`OpenGL`) `shaderSurface` passes with `gScene`/`gBlur`/`gImage` slots, built-in `ShaderPack` (`Aurora`, `Hologram`, `DotGrid`, `CyberGrid`, `Plasma`, `Spinner`, `LensGlass`) across **all five** backends, selective MRT HDR bloom (`BloomConfig`, `glow`), WIC/RGBA `TextureId` images (`image` with `Fill`/`Cover`/`Contain`), and runtime `.ttf`/`.otf` font loading (`loadFont`).
- **Multi-backend rendering:** switch between `D3D11` (flagship), `D3D12`, `D3D9`, `OpenGL` (3.3 Core), `Vulkan` (zero-SDK `vulkan-1.dll`), and headless `Null` with `AppConfig::backend` and automatic fallback.
- **Bezier `Path` engine:** `moveTo`, `lineTo`, `quadTo`, `cubicTo`, ear-clipping concave fills, linear/radial vertex gradients, anti-aliased strokes, rounded `TriVert` clipping, and emissive bloom output.
- **Color & motion:** linear `sRGB` blending, OKLab color interpolation, HSV helpers, timed easing, and spring animation tracks keyed by ID.
- **Interaction & portals:** reverse z-layer hit-testing, automatic portal reparenting for floating overlays/popups, focus, drag state, and adaptive event-driven idle sleep.
- **Optional presets (`src/presets/`):** `DockSpace` (drag-and-drop tab docking, live splitters, `saveLayout`/`loadLayout`), ready-made themes, controls, `modal`, `drawer`, `keybind`, `ToastManager`, sortable virtualized `table`, fuzzy `commandPalette`, Bezier `nodeGraph`, `curveEditor`, `plotLines`, `barChart`, `gauge`, `donutChart`, `rangeSlider`, `knob`, `alert`, `breadcrumbs`, `stepper`, `chip`, `card`/`panel`/`grid` layout helpers, `colorPicker`, and the UTF-8 `TextEditor` — completely decoupled from the core engine.

## Integration

No build-system lock-in — no CMake required. Add `include/` and `src/` to your include paths and compile the `.cpp` files directly with any **C++20** compiler:

- **Core engine:** `src/core/`, `src/layout/`, `src/ui/`, `src/text/`, `src/platform/`, `src/render/` (`d3d11/`, `d3d12/`, `d3d9/`, `gl/`, `vulkan/`, or `null/` for headless builds — zero external SDKs).
- **Optional presets:** add `src/presets/` if you want the built-in themes, controls, menus, plots, and `TextEditor` — omit it for a bare UI constructor.

On Windows (MSVC), link against:

```text
d3d11.lib d3d12.lib d3d9.lib opengl32.lib dxgi.lib d3dcompiler.lib dcomp.lib
dwrite.lib dwmapi.lib windowscodecs.lib user32.lib gdi32.lib ole32.lib imm32.lib
```

Compile with `/std:c++20 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /Iinclude /Isrc`. Public headers under `include/` never expose OS or GPU headers.

## Documentation

<table>
  <thead>
    <tr>
      <th align="left" width="164">Document</th>
      <th align="left" width="750">Description</th>
    </tr>
  </thead>
  <tbody>
    <tr><td><a href="docs/specs/guide.md">Guide</a></td><td>Setup, Flexbox cookbook, custom controls, <code>Path</code> recipes, and conventions for AI agents</td></tr>
    <tr><td><a href="docs/specs/api.md">API</a></td><td>Compact reference for headers, fluent styles, <code>Path</code>, widgets, and <code>Context</code></td></tr>
    <tr><td><a href="docs/specs/architecture.md">Architecture</a></td><td>Frame loop, GPU draw streams, backdrop blur, and backend porting contract</td></tr>
    <tr><td><a href="docs/version/v0.2.md">Changelog</a></td><td>Release notes for Laque <code>v0.2</code></td></tr>
  </tbody>
</table>

## License

Distributed under the [MIT License](LICENSE).

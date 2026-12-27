<div align="center">

<h1>Laque</h1>

<p>
  A zero-dependency <strong>C++20</strong> UI constructor for desktop tools, editors, launchers, and overlays — native <strong>Flexbox</strong> layout, analytical GPU surfaces, Bezier vector paths, and zero legacy.
</p>

<p>
  <img src="https://img.shields.io/badge/C%2B%2B20-4A4D55?style=for-the-badge&logo=cplusplus&logoColor=white" alt="C++20" />
  <img src="https://img.shields.io/badge/Win32_%2F_D3D11-4A4D55?style=for-the-badge&logo=windows&logoColor=white" alt="Win32 and Direct3D 11" />
  <img src="https://img.shields.io/badge/Zero_Dependencies-4A4D55?style=for-the-badge" alt="Zero Dependencies" />
  <a href="LICENSE"><img src="https://img.shields.io/badge/MIT-4A4D55?style=for-the-badge" alt="MIT License" /></a>
</p>

<p>
  <a href="#about-laque">About</a> &nbsp;·&nbsp;
  <a href="#build-anything">Quick Look</a> &nbsp;·&nbsp;
  <a href="#building-blocks">Building Blocks</a> &nbsp;·&nbsp;
  <a href="#integration">Integration</a> &nbsp;·&nbsp;
  <a href="#documentation">Docs</a>
</p>

</div>

---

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

- **Flexbox containers:** `row`, `col`, `wrap`, `scroll`, `overlay`, `anchor` — resolved in two passes with zero cursor math and zero `Begin`/`End` mismatches.
- **Fluent surfaces:** per-corner radii, per-side borders, linear/radial gradients, analytical outer/inset shadows, rim highlights, rounded shader clipping, and on-demand Dual-Kawase backdrop blur.
- **Bezier `Path` engine:** `moveTo`, `lineTo`, `quadTo`, `cubicTo`, ear-clipping concave fills, linear/radial vertex gradients, and anti-aliased strokes.
- **Color & motion:** linear `sRGB` blending, OKLab color interpolation, HSV helpers, timed easing, and spring animation tracks keyed by ID.
- **Interaction & portals:** reverse z-layer hit-testing, automatic portal reparenting for floating overlays/popups, focus, drag state, and adaptive event-driven idle sleep.
- **Optional presets (`src/presets/`):** ready-made themes (`obsidianDark`, `midnightIndigo`, `paperLight`, `slateGray`), controls (`button`, `toggle`, `checkbox`, `slider`, `dragFloat`, `dragVec3`, `combo`, `multiCombo`, `colorPicker`, `colorEdit`, `section`, `bannerSection`, `menuBar`, `contextMenu`, `sparkline`), and the UTF-8 `TextEditor` — completely decoupled from the core engine.

## Integration

No build-system lock-in — no CMake required. Add `include/` and `src/` to your include paths and compile the `.cpp` files directly with any **C++20** compiler:

- **Core engine:** `src/core/`, `src/layout/`, `src/ui/`, `src/text/`, `src/platform/`, `src/render/` (pick `win32/` + `d3d11/` + `dwrite/`, or `null/` for headless builds).
- **Optional presets:** add `src/presets/` if you want the built-in themes, controls, menus, plots, and `TextEditor` — omit it for a bare UI constructor.

On Windows (MSVC), link against:

```text
d3d11.lib dxgi.lib d3dcompiler.lib dcomp.lib dwrite.lib dwmapi.lib
windowscodecs.lib user32.lib gdi32.lib ole32.lib imm32.lib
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
    <tr><td><a href="docs/version/v0.1.md">Changelog</a></td><td>Release notes for Laque <code>v0.1</code></td></tr>
  </tbody>
</table>

## License

Distributed under the [MIT License](LICENSE).

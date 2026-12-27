<div align="center">

<img src="docs/other/laque.png" width="100%" alt="Laque — Forget heavy, complicated UI engines and discover Laque." />

<p>
  A simple-to-use, zero-dependency C++20 graphics engine for GPU-rendered UIs.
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

Laque is a graphical UI engine written in pure C++20 with no external libraries. It renders interfaces straight on the GPU using analytical SDF surfaces, Dual-Kawase blur, Bezier paths, and custom shaders across five graphics backends.

A CSS Flexbox layout solver handles sizing and alignment with zero per-frame heap allocations. You can assemble everything from layout and drawing primitives, or pull in the optional widgets, docking, charts, and text editor in `src/presets/`. It covers desktop apps, game editors, launchers, and transparent overlays from the same core.

## Build Anything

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
            .fill(t.surface).bdr(1, t.border)
            .shd(Shadow::soft(20, 0.45f)).rim(t.rim);

        ui.col(Style{}.grow().center().fill(t.bg), [&] {
            ui.col(card, [&] {
                ui.text("Welcome to Laque",
                    TextStyle{}.sz(20).wt(Weight::SemiBold).col(t.text));
                ui.text("GPU-rendered Flexbox UI in pure C++20.",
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

## Building Blocks

- **Full CSS Flexbox & absolute positioning:** `row`, `col`, `rowReverse`, `colReverse`, `wrapItems`, `wrapReverse`, `justifyContent`, `alignItems` (including `Baseline`), `alignSelf`, `alignContent`, iterative freeze `flexGrow`/`flexShrink` (with scaled shrink and fractional grow), `flexBasis`, `order`, separate `rowGap`/`colGap`, `Margin` with `auto` edges, bidirectional `aspectRatio`, and `Position::Absolute` anchors (`insetAll`, `insetTRBL`, `pinTop`, `pinRight`, `pinBottom`, `pinLeft`) — all solved with zero heap allocations per frame.
- **Scrolling & virtualization:** `scroll`, `scrollX`, `scrollXY` with dual-axis scrollbars and inertia, `virtualList` (`O(visible)` over 100,000+ rows), `canvas`, `overlay`, and portal layers.
- **Fluent surfaces, blur & glow:** per-corner radii, per-side borders, linear/radial gradients (`fillV`/`fillH`/`emitGradientRect`), analytical outer/inset shadows, rim highlights, rounded shader clipping, per-quad 2D transforms (`scaled`, `rotate`), full-control `BlurStyle` Dual-Kawase backdrop blur (`radius`, `saturation`, `brightness`, `contrast`, `vibrancy`, `grain`, `tintMix`, `live()`), and universal `GlowStyle` (`Style::glow`, `neonGlow`, `emitGlow`, `emitGlowCircle`).
- **Composable objects, motion & drag-and-drop:** `include/object.h` (`object`, `transformGizmo`, `objectBoard` with live move/resize/rotate and snap grid), `Motion` + `IconAnim` (`Spin`, `Pulse`, `Bounce`, `Shake`, `Tilt`, `Pop`, `FlipX`, `FlipY`, `Breathe`), transformable `IconPen`, typed drag-and-drop payloads (`beginDragSource`/`acceptDragTarget`) with floating previews, and `embed.h` bring-your-own-device integration.
- **Shaders, bloom & textures:** custom HLSL (`D3D11`/`D3D12`/`D3D9`) and GLSL 330 (`OpenGL`) `shaderSurface` passes with `gScene`/`gBlur`/`gImage` slots, built-in `ShaderPack` (`Aurora`, `Hologram`, `DotGrid`, `CyberGrid`, `Plasma`, `Spinner`, `LensGlass`) across **all five** backends, selective MRT HDR bloom (`BloomConfig`, `glow`), WIC/RGBA `TextureId` images (`image` with `Fill`/`Cover`/`Contain`), and runtime `.ttf`/`.otf` font loading (`loadFont`, `loadFontFromMemory`).
- **Multi-backend & cross-platform:** switch between `D3D11` (flagship), `D3D12`, `D3D9`, `OpenGL` (3.3 Core), `Vulkan` (zero-SDK `vulkan-1.dll`), and headless `Null` with `AppConfig::backend` and automatic fallback. Platform layer covers native **Windows** (Win32, DirectWrite, DirectComposition, IME, file/folder dialogs, URL/reveal), zero-SDK **Linux** (dynamic `libX11.so.6` with `poll()` idle sleep), and **Headless** (`Null`) with runtime capability queries (`currentPlatform()`, `platformName()`, `isBackendSupported()`).
- **Zero-alloc primitives & unified stacks:** `pushClip`/`popClip`/`withClip`, `pushOpacity`/`withOpacity`, `pushTransform`/`withTransform`, `pushDisabled`/`withDisabled`, `emitLine`, `emitLineDashed`, `emitPolyline`, `emitBezier`, `emitQuadBezier`, `emitTriangle`, `emitCircle`, `emitRing`, `emitArc`, `emitTextCentered`, `emitTextInRect`, `TextMetrics::capHeight`, and exact piecewise `IEC 61966-2-1` `sRGB` color fidelity across every backend.
- **Bezier `Path` engine:** `moveTo`, `lineTo`, `quadTo`, `cubicTo`, ear-clipping concave fills, linear/radial vertex gradients, anti-aliased strokes, rounded `TriVert` clipping, and emissive bloom output.
- **Color, motion & window control:** linear `sRGB` blending, OKLab color interpolation, HSV helpers, timed easing, spring animation tracks keyed by ID, OS window controls (`setAlwaysOnTop`, `setClickThrough`, `setWindowOpacity`, `screenSize`, `workArea`, `pickFolderDialog`, `openUrl`, `revealPath`), and adaptive event-driven idle sleep.
- **Optional presets (`src/presets/`):** `DockSpace` (drag-and-drop tab docking, live splitters, `saveLayout`/`loadLayout`), ready-made themes, controls, `modal`, `drawer`, `floatingWindow`, `keybind`, `ToastManager`, sortable virtualized `table`, fuzzy `commandPalette`, Bezier `nodeGraph`, `curveEditor`, `plotLines`, `barChart`, `gauge`, `donutChart`, `rangeSlider`, `knob`, `alert`, `breadcrumbs`, `stepper`, `chip`, `card`/`panel`/`grid` layout helpers, `colorPicker`, and the UTF-8 `TextEditor` — completely decoupled from the core engine.

## Integration

No build-system lock-in — no CMake required. Add `include/` and `src/` to your include paths and compile the `.cpp` files directly with any **C++20** compiler:

- **Core engine:** `src/core/`, `src/layout/`, `src/ui/`, `src/text/`, `src/platform/` (`win32/`, `linux/`, or `null/`), and `src/render/` (`d3d11/`, `d3d12/`, `d3d9/`, `gl/`, `vulkan/`, or `null/` for headless builds — zero external SDKs).
- **Optional presets:** add `src/presets/` if you want the built-in themes, controls, menus, plots, and `TextEditor` — omit it for a bare UI constructor.

On Windows (MSVC), link against:

```text
d3d11.lib d3d12.lib d3d9.lib opengl32.lib dxgi.lib d3dcompiler.lib dcomp.lib
dwrite.lib dwmapi.lib windowscodecs.lib user32.lib gdi32.lib ole32.lib imm32.lib
comdlg32.lib shell32.lib
```

Compile with `/std:c++20 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /Iinclude /Isrc`. On Linux, compile `src/platform/linux/x11.cpp` and `src/platform/null/` with `-std=c++20 -Iinclude -Isrc -ldl`. Public headers under `include/` never expose OS or GPU headers.

## Documentation

<table>
  <thead>
    <tr>
      <th align="left" width="164">Document</th>
      <th align="left" width="750">Description</th>
    </tr>
  </thead>
  <tbody>
    <tr><td><a href="docs/specs/guide.md">Guide</a></td><td>Setup, full CSS Flexbox cookbook, custom controls, <code>Path</code> recipes, and conventions for AI agents</td></tr>
    <tr><td><a href="docs/specs/api.md">API</a></td><td>Core headers, <code>Style</code>/<code>effects.h</code>, stacks, emitters, window/OS helpers, <code>Path</code>, and <code>embed.h</code></td></tr>
    <tr><td><a href="docs/specs/widgets.md">Widgets</a></td><td>Controls, custom <code>ColorPickerStyle</code>, <code>Object</code> &amp; gizmos, floating windows, <code>DockSpace</code>, <code>ShaderPack</code>, and <code>TextEditor</code></td></tr>
    <tr><td><a href="docs/specs/architecture.md">Architecture</a></td><td>4-pass Flexbox layout, GPU draw streams, backdrop blur, platform layer, and backend porting contract</td></tr>
    <tr><td><a href="docs/version/v0.3.md">Changelog</a></td><td>Release notes for Laque <code>v0.3</code></td></tr>
  </tbody>
</table>

## License

Distributed under the [MIT License](LICENSE).

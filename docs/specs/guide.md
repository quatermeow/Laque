<div align="center">

<h1>Guide</h1>

<p>Setup, layout cookbook, and practical examples for <strong>Laque v0.6</strong>.</p>

<p>
  <a href="../../README.md">← README</a> &nbsp;·&nbsp;
  <strong>Guide</strong> &nbsp;·&nbsp;
  <a href="api.md">API</a> &nbsp;·&nbsp;
  <a href="widgets.md">Widgets</a> &nbsp;·&nbsp;
  <a href="architecture.md">Architecture</a> &nbsp;·&nbsp;
  <a href="ai.md">AI</a>
</p>

</div>

---

## Integration

Add `include/` and `src/` to your compiler include paths and compile the `.cpp` files directly with C++20. No CMake or external package manager is required.

- **Core:** `src/core/`, `src/layout/`, `src/ui/`, `src/text/`, `src/platform/`, `src/render/`, `src/capi/`.
- **Optional presets:** add `src/presets/` for ready-made controls, docking, charts, tools, 3D gizmos, and `TextEditor`. Omit it for a bare layout and drawing core.
- **Header:** include `<laque.h>` for the full public API, or include individual flat headers from `include/`.

Platform build flags:

- **Windows (MSVC):** `/std:c++20 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN`, link `d3d11`, `d3d12`, `d3d9`, `opengl32`, `dxgi`, `d3dcompiler`, `dcomp`, `dwrite`, `dwmapi`, `windowscodecs`, `user32`, `gdi32`, `ole32`, `oleaut32`, `oleacc`, `imm32`, `comdlg32`, `shell32`. Add `/DLAQUE_BUILD_DLL /LD` for `laque.dll`.
- **Linux (GCC/Clang):** `-std=c++20 -Iinclude -Isrc -ldl` with `src/platform/linux/x11.cpp`, `src/text/ttf/`, `src/render/gl/linux.cpp`, `src/render/vulkan/`, and `src/platform/null/`.
- **Android (NDK):** `-std=c++20 -fPIC -DLAQUE_BUILD_SHARED -Iinclude -Isrc` with `src/platform/android/`, `src/text/ttf/`, `src/render/gles/`, `src/render/vulkan/`, and `src/platform/null/`, linking `-landroid -lEGL -lGLESv3 -llog -ldl`.
- **Headless:** compile `src/platform/null/` and `src/render/null/` with no system libraries.

## Minimal App

```cpp
#include <laque.h>

using namespace laque;

int main() {
    App app;
    if (!app.init({ .title = "Laque", .width = 960, .height = 600 }))
        return 1;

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
                    TextStyle{}.sz(13).col(t.muted).wrapped());
                ButtonStyle btn{
                    .variant = BtnVariant::Primary,
                    .w = Size::grow(),
                };
                if (button(ui, "Click me", btn).clicked) clicks++;
            });
        });
    });
    return 0;
}
```

## Layout Cookbook

`Style` uses order-independent fluent setters modeled directly after CSS Flexbox and Grid.

| CSS Property | Laque Equivalent |
|---|---|
| `display: flex; flex-direction: row` | `ui.row(style, fn)` or `Style{}.row()` |
| `display: flex; flex-direction: column` | `ui.col(style, fn)` or `Style{}.col()` |
| `flex-direction: row-reverse` / `column-reverse` | `.rowReverse()` / `.colReverse()` |
| `flex-wrap: wrap` / `wrap-reverse` | `.wrapItems()` / `.wrapReverse()` |
| `flex-grow` / `flex-shrink` / `flex-basis` | `.flexGrow(g)` / `.flexShrink(s)` / `.basisPx(v)` |
| `flex: 1 0 200px` | `.flex(1.0f, 0.0f, Size::px(200))` |
| `flex: auto` / `none` / `initial` | `.flexAuto()` / `.flexNone()` / `.flexInitial()` |
| `order: 2` | `.order(2)` |
| `width: 240px; height: 100%` | `Style{}.width(240).growH()` |
| `aspect-ratio: 16 / 9` | `.aspectRatio(16.0f / 9.0f)` |
| `padding: 12px 16px` | `.padXY(16, 12)` / `.padTRBL(t, r, b, l)` |
| `margin: auto` / `margin-left: auto` | `.mAuto()` / `.mAutoX()` / `.mAutoY()` / `.mAutoLeft()` |
| `gap: 8px` / `row-gap` / `column-gap` | `.spaced(8)` / `.gaps(rowG, colG)` |
| `justify-content` | `.justifyStart()` / `.justifyCenter()` / `.between()` / `.around()` / `.evenly()` |
| `align-items` | `.alignStart()` / `.alignMid()` / `.alignEnd()` / `.stretch()` / `.baseline()` |
| `align-self` | `.selfAuto()` / `.selfStart()` / `.selfCenter()` / `.selfEnd()` / `.selfStretch()` |
| `align-content` | `.alignContent(AlignContent::Between)` |
| `overflow-y` / `overflow-x` / both | `ui.scroll(...)` / `ui.scrollX(...)` / `ui.scrollXY(...)` |
| `position: absolute; inset` | `.insetAll(v, z)` / `.insetTRBL(t, r, b, l, z)` / `.pinTop()` / `.pinRight()` |
| `position: sticky; top: 0` | `.stickyTopPx(0)` (also `Bottom`, `Left`, `Right`) |
| `display: grid; grid-template-columns: repeat(3, 1fr)` | `Style{}.grid(3)` |
| `grid-template-columns: repeat(auto-fit, minmax(160px, 1fr))` | `Style{}.gridAutoFit(160)` |
| `grid-template-columns: 200px 1fr 2fr` | `ui.gridBox(style, colsSpan, rowsSpan, fn)` |
| `grid-column: span 2; grid-row: span 2` | `.span(2, 2)` / `.gridArea(col, row, cSpan, rSpan)` |
| `outline: 2px solid color; outline-offset: 3px` | `.outline(2, color, 3)` / `.focusRing(color)` |
| `text-shadow: 0 2px #000` | `TextStyle{}.shadow(0, 2, Color::black(0.6f))` |
| `display: none` | `.displayNone()` |
| `visibility: hidden` | `.hidden()` |
| `pointer-events: none` | `.noPointer()` |
| Squircle corners | `.round(14).squircle(0.6f)` |
| Layer blend mode | `.blendMode(BlendMode::Additive \| Screen \| Multiply \| Overlay)` |

Key solver behavior:

- **Iterative freeze:** when a flex item hits `minSize` or `maxSize`, remaining space or deficit redistributes across unfrozen siblings. Fractional `grow` sums under `1.0` claim only that fraction of free space.
- **`margin: auto`:** absorbs free space before `justifyContent` on the main axis and overrides `alignItems` on the cross axis.
- **Zero default minimum:** flex items shrink cleanly without `min-width: auto` surprises unless you set `minSize(...)`.
- **`AlignContent` default:** defaults to `Start` for predictable desktop wrapping; pass `AlignContent::Stretch` or `Between` when you want multi-line expansion.
- **Display vs. visibility:** `Display::None` skips both layout and drawing; `Visibility::Hidden` keeps the box in layout while skipping drawing and hit-testing; `PointerEvents::None` keeps visuals while passing input through.

## Common Patterns

### Application Shell

```cpp
ui.col(Style{}.grow().fill(t.bg), [&] {
    ui.row(Style{}.growW().height(40).padXY(14, 0).alignMid().spaced(10)
        .fill(t.surface).bdr(Border::bottom(1, t.border)), [&] {
        ui.text("My App", TextStyle{}.sz(13).wt(Weight::SemiBold).col(t.text));
        button(ui, "Run", ButtonStyle{ .variant = BtnVariant::Primary });
        ui.box(Style{}.size(1, 1).mAutoLeft());
        ui.text("v0.4", TextStyle{}.sz(11).col(t.muted));
    });

    ui.row(Style{}.grow(), [&] {
        ui.col(Style{}.width(240).growH().padAll(10).spaced(4)
            .fill(t.surfaceAlt).bdr(Border::right(1, t.border)), [&] {
            section(ui, "General", openGeneral, [&] {
                toggle(ui, "Auto sync", autoSync);
            });
        });
        ui.col(Style{}.grow().padAll(20), [&] {
            // workspace content
        });
    });
});
```

### Vector Art & Custom Canvas

`ui.canvas(...)` executes during `endFrame()`, after layout resolves. Capture local values by value (`[accent]`), never by stack reference.

```cpp
ui.canvas("badge", Style{}.size(64, 64).fixed(),
    [accent](Context& dui, Rect r, Rect clip, Vec4 cr, u8 ly) {
        Path shape;
        shape.roundedRect(r, 12.0f, 6);
        shape.fillGrad(dui, { r.cx(), r.y }, { r.cx(), r.bottom() },
            accent.lighten(0.18f), accent.darken(0.12f), clip, ly, cr);
        dui.emitBezier({ r.x + 8, r.bottom() - 10 }, { r.cx() - 8, r.y + 12 },
            { r.cx() + 8, r.bottom() - 12 }, { r.right() - 8, r.y + 10 },
            2.0f, Color::white(0.75f), 20, ly);
    });
```

### Shortcuts, Accessibility, State & Multi-Window

```cpp
// Scoped shortcuts (bare keys are suppressed while text input is focused)
auto palKey = Shortcut::fromString("Ctrl+Shift+P");
if (ui.shortcut(hashId("cmdPalette"), palKey, ShortcutScope::Window))
    paletteOpen = true;

// Opt-in accessibility tree (auto-enabled on Windows when WM_GETOBJECT fires)
ui.setA11yEnabled(true);

// INI state persistence
ui.stateStore().setInt("sidebar.width", 260);
ui.stateStore().saveToFile("layout.ini");

// Secondary OS window hosted by the same App
WindowDesc wd{ .title = "Inspector", .width = 420, .height = 560 };
WindowId sec = app.createWindow(wd, [](Context& wui) {
    wui.col(Style{}.grow().padAll(16), [&] {
        wui.text("Detached tool window");
    });
});
```

### Glass Modal Overlay

```cpp
if (paletteOpen) {
    auto glass = BlurStyle::darkGlass(20).live();
    ui.overlay(3, Color::rgba(0, 0, 0, 120), [&] {
        ui.col(Style{}.width(560).padAll(12).spaced(8).round(14)
            .fill(t.glass).glass(glass).bdr(1, t.borderStrong)
            .shd(Shadow::drop(0, 24, 48, 0, Color::rgba(0, 0, 0, 165)))
            .rim(t.rim).clipped(), [&] {
            inputEx(ui, "cmd-search", query,
                InputExtStyle{ .placeholder = "Type a command..." });
        });
    }, &paletteOpen);
}
```

### Embedding Inside an Existing Engine Loop

```cpp
Context ui(platform, renderer, textEngine);
ui.beginFrame(width, height, dpiScale, dt);
buildMyUi(ui);
ui.endFrame();
renderer.render(ui.drawList());
```

### Working Notes

- All eight GPU backends apply the exact piecewise `IEC 61966-2-1` `sRGB` curve, so `Color::hex(0x181725)` renders as `#181725` with no manual gamma compensation.
- For recessed dark-mode tracks, prefer dark translucent fills (`Color::rgba(0, 0, 0, 72..96)`).
- Pass stable string or hashed IDs to stateful controls and repeated rows.
- `Span<T>` stores `.ptr` and `.count`. `Color::fromHsv(hDeg, s, v, a)` takes `hDeg` in `0..360` and `s, v, a` in `0..1`.

---

<p align="center"><a href="../../README.md">← README</a> &nbsp;·&nbsp; Next: <a href="api.md">API Reference →</a></p>

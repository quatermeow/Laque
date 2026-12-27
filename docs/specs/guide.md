<div align="center">

<h1>Working with Laque</h1>

<p>Practical handbook, full CSS Flexbox cookbook, cross-platform setup, and AI-agent rules for <strong>Laque v0.3</strong>.</p>

<p>
  <a href="../../README.md">← README</a>
  &nbsp;&nbsp;|&nbsp;&nbsp;
  <strong>Guide</strong> &nbsp;·&nbsp;
  <a href="api.md">API</a> &nbsp;·&nbsp;
  <a href="widgets.md">Widgets</a> &nbsp;·&nbsp;
  <a href="architecture.md">Architecture</a>
</p>

</div>

---

## 1. Setup & Integration

Add `include/` and `src/` to your compiler include paths and compile the `.cpp` files directly into your target — no CMake or package manager required:

- **Core:** `src/core/`, `src/layout/`, `src/ui/`, `src/text/`, `src/platform/` (`win32/`, `linux/`, or `null/`), and `src/render/` (`d3d11/`, `d3d12/`, `d3d9/`, `gl/`, `vulkan/`, or `null/` for headless builds).
- **Optional presets:** `src/presets/`. Omit `src/presets/` if you build everything from raw `Context` primitives.

Include the single umbrella header:

```cpp
#include <laque.h>
```

- **Windows (MSVC):** compile with `/std:c++20 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN` and link against `d3d11`, `d3d12`, `d3d9`, `opengl32`, `dxgi`, `d3dcompiler`, `dcomp`, `dwrite`, `dwmapi`, `windowscodecs`, `user32`, `gdi32`, `ole32`, `imm32`, `comdlg32`, and `shell32`.
- **Linux (GCC/Clang):** compile with `-std=c++20 -Iinclude -Isrc -ldl` using `src/platform/linux/x11.cpp` (dynamic zero-SDK `libX11.so.6` loader) and `src/platform/null/` for headless text/renderer fallbacks.
- **Headless:** compile `src/platform/null/` and `src/render/null/` on any platform with zero system libraries.

## 2. Minimal Application

```cpp
#include <laque.h>

int main() {
    laque::AppConfig cfg{};
    cfg.title = "Hello Laque";
    cfg.width = 960;
    cfg.height = 600;

    laque::App app;
    if (!app.init(cfg)) return 1;

    int clicks = 0;
    app.run([&](laque::Context& ui) {
        const auto& t = ui.theme();
        ui.col(laque::Style{}.grow().center().fill(t.bg), [&] {
            ui.col(laque::Style{}.width(340.0f).padAll(24.0f).spaced(12.0f)
                .round(12.0f).fill(t.surface).bdr(1.0f, t.border)
                .shd(laque::Shadow::soft(20.0f, 0.45f)).rim(t.rim), [&] {
                ui.text("Laque Ready", laque::TextStyle{}.sz(18.0f).wt(laque::Weight::SemiBold).col(t.text));
                ui.text("Build layouts like CSS Flexbox at native GPU speed.",
                    laque::TextStyle{}.sz(13.0f).col(t.muted).wrapped());
                if (laque::button(ui, "Increment", laque::ButtonStyle{
                    .variant = laque::BtnVariant::Primary,
                    .w = laque::Size::grow(),
                }).clicked) {
                    clicks++;
                }
            });
        });
    });
    return 0;
}
```

## 3. CSS Flexbox Cookbook

Think directly in **CSS Flexbox** with **order-independent fluent setters**:

| CSS Concept | Laque Equivalent |
|---|---|
| `display: flex; flex-direction: row` | `ui.row(style, [&] { ... })` or `Style{}.row()` |
| `display: flex; flex-direction: column` | `ui.col(style, [&] { ... })` or `Style{}.col()` |
| `flex-direction: row-reverse` | `Style{}.rowReverse()` |
| `flex-direction: column-reverse` | `Style{}.colReverse()` |
| `flex-wrap: wrap` | `.wrapItems()` (works on both `Row` and `Col`) |
| `flex-wrap: wrap-reverse` | `.wrapReverse()` |
| `flex-grow: 1` / `flex-shrink: 0` | `.flexGrow(1)` / `.flexShrink(0)` (or `.fixed()`) |
| `flex-basis: 120px / 50% / auto` | `.basisPx(120)` / `.basisPct(0.5f)` / `.basisAuto()` |
| `flex: 1 0 200px` | `.flex(1.0f, 0.0f, Size::px(200))` |
| `flex: auto` / `none` / `initial` | `.flexAuto()` / `.flexNone()` / `.flexInitial()` |
| `order: 2` | `.order(2)` |
| `width: 240px; height: 100%` | `Style{}.width(240).growH()` |
| `width: fit-content` | default (`Size::fit()`) |
| `aspect-ratio: 16 / 9` | `.aspectRatio(16.0f / 9.0f)` (resolves `w -> h` and `h -> w`) |
| `padding: 12px 16px` | `.padXY(16, 12)` |
| `margin: 8px 12px` | `.mXY(12, 8)` / `.mTRBL(t, r, b, l)` / `.mTop(v)` |
| `margin-left: auto` / `margin: auto` | `.mAutoLeft()` / `.mAutoX()` / `.mAutoY()` / `.mAuto()` |
| `gap: 8px` | `.spaced(8)` |
| `row-gap: 12px; column-gap: 8px` | `.gaps(12, 8)` or `.rowGap(12).colGap(8)` |
| `justify-content: flex-start / center / flex-end` | `.justifyStart()` / `.justifyCenter()` / `.justifyEnd()` |
| `justify-content: space-between / around / evenly` | `.between()` / `.around()` / `.evenly()` |
| `align-items: start / center / end / stretch / baseline` | `.alignStart()` / `.alignMid()` / `.alignEnd()` / `.stretch()` / `.baseline()` |
| `align-self: auto / start / center / end / stretch / baseline` | `.selfAuto()` / `.selfStart()` / `.selfCenter()` / `.selfEnd()` / `.selfStretch()` / `.selfBaseline()` |
| `align-content: space-between` | `.alignContent(AlignContent::Between)` |
| `overflow-y: auto` / `overflow-x: auto` / `both` | `ui.scroll(...)` / `ui.scrollX(...)` / `ui.scrollXY(...)` |
| `position: absolute; top: 8px; right: 12px` | `.pinTop(8).pinRight(12)` |
| `position: absolute; inset: 16px` | `.insetAll(16, z)` or `.insetTRBL(t, r, b, l, z)` |
| `position: absolute; inset: 0; margin: auto` | `.insetAll(0).size(240, 140).mAuto()` |
| `position: absolute; left: x; top: y; z-index: 4` | `.absolute(x, y, 4)` (layers `>= 2` reparent to root portal) |

Key CSS Flexbox details:
- **`grow` / `shrink` iterative freeze:** when a child hits `minSize` or `maxSize`, remaining space or deficit is redistributed accurately among unfrozen siblings. Fractional `grow` sums `< 1.0` reserve only that fraction of free space.
- **`margin: auto`:** absorbs free space before `justifyContent` on the main axis and overrides `alignItems`/`alignSelf` on the cross axis.
- **No `min-width: auto` surprises:** default minimum size is `0`, so flex children shrink cleanly unless you specify `minSize(...)`.
- **`AlignContent` default:** defaults to `Start` for predictable desktop wrapping; pass `.alignContent(AlignContent::Stretch)` or `Between` when you want multi-line spacing.

## 4. Recipes

### Application Shell (Header + Sidebar + Workspace + Status Bar)

```cpp
using namespace laque;

ui.col(Style{}.grow().fill(t.bg), [&] {
    ui.row(Style{}.growW().height(40).padXY(14, 0).alignMid().spaced(10)
        .fill(t.surface).bdr(Border::bottom(1, t.border)), [&] {
        ui.text("My App", TextStyle{}.sz(13).wt(Weight::SemiBold).col(t.text));
        button(ui, "Run", ButtonStyle{ .variant = BtnVariant::Primary, .icon = Icon::Play });
        ui.box(Style{}.size(1, 1).mAutoLeft());
        ui.text("v0.3", TextStyle{}.sz(11).col(t.muted));
    });

    ui.row(Style{}.grow(), [&] {
        ui.col(Style{}.width(240).growH().padAll(10).spaced(4)
            .fill(t.surfaceAlt).bdr(Border::right(1, t.border)), [&] {
            section(ui, "General", openGeneral, [&] {
                toggle(ui, "Auto sync", autoSync);
            });
        });
        ui.col(Style{}.grow().padAll(20), [&] {
            // main view
        });
    });

    ui.row(Style{}.growW().height(24).padXY(12, 0).alignMid()
        .fill(t.surface).bdr(Border::top(1, t.border)), [&] {
        ui.text("Ready", TextStyle{}.sz(11).col(t.muted));
    });
});
```

### Multi-line Tags, Reversed Bars & Baseline Headers

```cpp
ui.row(Style{}.growW().wrapItems().gaps(6, 8).alignContent(AlignContent::Start), [&] {
    for (Str tag : tags) {
        ui.box(Style{}.padXY(10, 4).pill().fill(t.surface).bdr(1, t.border).flexGrow(0), [&] {
            ui.text(tag, TextStyle{}.sz(11.5f).col(t.text));
        });
    }
});

ui.row(Style{}.growW().baseline().spaced(8), [&] {
    ui.text("42.8", TextStyle{}.sz(28).wt(Weight::Bold).col(t.text));
    ui.text("FPS", TextStyle{}.sz(12).col(t.muted));
    ui.box(Style{}.size(6, 6).pill().fill(t.accent).selfCenter().mAutoLeft());
});
```

### Vector Art via `ui.canvas`, `Path` & `emitBezier`

```cpp
ui.canvas("badge-art", Style{}.size(64, 64).fixed(),
    [accent](Context& dui, Rect ar, Rect cl, Vec4 cr, u8 ly) {
        Path shape;
        shape.moveTo(ar.cx(), ar.y + 8)
            .cubicTo({ ar.right() - 6, ar.y + 20 }, { ar.right() - 10, ar.bottom() - 12 }, { ar.cx(), ar.bottom() - 6 })
            .cubicTo({ ar.x + 10, ar.bottom() - 12 }, { ar.x + 6, ar.y + 20 }, { ar.cx(), ar.y + 8 })
            .close();
        shape.fillGrad(dui, { ar.cx(), ar.y }, { ar.cx(), ar.bottom() },
            accent.lighten(0.18f), accent.darken(0.12f), cl, ly, cr);
        dui.emitBezier({ ar.x + 8, ar.bottom() - 10 }, { ar.cx() - 8, ar.y + 12 },
            { ar.cx() + 8, ar.bottom() - 12 }, { ar.right() - 8, ar.y + 10 },
            2.0f, Color::white(0.75f), 20, ly);
    });
```

### Built-in Shaders, Tables, Command Palettes & OS Helpers

```cpp
ShaderPack fx;
fx.init(ui);
fx.draw(ui, "hero", FxKind::Aurora, Style{}.grow().round(14),
    fx::makeTintParams(t.accent, Color::hex(0x8B7CF6), 1.0f, 1.0f));

if (button(ui, "Open Docs").clicked) ui.openUrl("https://github.com/quatermeow/Laque");
if (button(ui, "Choose Folder").clicked) {
    Str folder = ui.pickFolderDialog("Select Project Root");
    if (!folder.empty()) ui.revealPath(folder);
}
```

### Glass Modal Overlay with Backdrop Blur

```cpp
if (paletteOpen) {
    ui.overlay(3, Color::rgba(0, 0, 0, 120), [&] {
        ui.col(Style{}.width(560).padAll(12).spaced(8).round(14)
            .fill(t.glass).glass(BlurStyle::darkGlass(20).live()).bdr(1, t.borderStrong)
            .shd(Shadow::drop(0, 24, 48, 0, Color::rgba(0, 0, 0, 165)))
            .rim(t.rim).clipped(), [&] {
            input(ui, "cmd-search", query, InputStyle{ .placeholder = "Type a command..." });
        });
    }, &paletteOpen);
}
```

### Embedding Inside an Existing Game or Engine Loop

```cpp
laque::Context ui(platform, renderer, textEngine);
ui.beginFrame(width, height, dpiScale, dt);
buildMyUi(ui);
ui.endFrame();
// Submit ui.drawList() to renderer.render(ui.drawList())
```

## 5. AI-Agent Design Rules

1. **Follow a 4px spacing scale** (`4`, `6`, `8`, `10`, `12`, `16`, `20`, `24`).
2. **Use native CSS Flexbox fluent setters:** `.rowReverse()`, `.colReverse()`, `.wrapItems()`, `.wrapReverse()`, `.flexGrow()`, `.flexShrink()`, `.flexBasis()`, `.order()`, `.gaps(rowG, colG)`, `.alignSelf()`, `.alignContent()`, `.baseline()`, `.mAutoLeft()`, `.insetTRBL()`, `.pinRight()`.
3. **Build hierarchy through surface steps** (`t.bg` → `t.surfaceAlt` → `t.surface` → `t.elevated`) and subtle `1px` hairlines instead of heavy outlines around every panel.
4. **Add top rim highlights on floating glass panels:** pair `.shd(Shadow::drop(...))` with `.rim(t.rim)` and `.glass(BlurStyle::darkGlass(...))`.
5. **Match nested radii:** outer shell `12px` → inner well `10px` → cards `8px` → controls `5–6px`.
6. **Maintain typography restraint:** titles `18–20px SemiBold`, labels `12.5–13px Regular/Medium`, metadata `11–11.5px`.
7. **Keep footers/tabs outside `ui.scroll(...)`** so scrolled content never paints over persistent navigation controls.
8. **Pass stable string or hashed IDs** for stateful controls and repeated rows.
9. **Use `.clipped()` on rounded containers** with inner lists or custom artwork.
10. **Capture by value inside `ui.canvas(...)`:** callbacks execute during `endFrame()` after layout finishes, so never capture local stack variables by reference.
11. **Exact `sRGB` colors:** all five GPU backends use the exact piecewise `IEC 61966-2-1` curve, so `Color::hex(0x181725)` renders as `#181725` with zero manual gamma compensation. For recessed tracks in dark mode, prefer dark translucent fills (`Color::rgba(0, 0, 0, 72..96)`).
12. **Never call widgets as methods on `Context` or invent ImGui calls:** use free functions in `laque::` with Flexbox containers (`ui.row`, `ui.col`, `ui.scroll`, `ui.scrollX`, `ui.scrollXY`, `ui.overlay`).

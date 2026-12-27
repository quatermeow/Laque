<div align="center">

<h1>Working with Laque</h1>

<p>Practical handbook, Flexbox cookbook, and AI-agent rules for building crisp interfaces with <strong>Laque v0.1</strong>.</p>

<p>
  <a href="../../README.md">← README</a>
  &nbsp;&nbsp;|&nbsp;&nbsp;
  <strong>Guide</strong> &nbsp;·&nbsp;
  <a href="api.md">API</a> &nbsp;·&nbsp;
  <a href="architecture.md">Architecture</a>
</p>

</div>

---

## 1. Setup & Integration

Add `include/` and `src/` to your compiler include paths and compile the `.cpp` files directly into your target — no CMake or package manager required:

- **Core:** `src/core/`, `src/layout/`, `src/ui/`, `src/text/`, `src/platform/`, `src/render/` (`win32/` + `d3d11/` + `dwrite/` on Windows, or `null/` for headless builds).
- **Optional presets:** `src/presets/` (`themes.cpp`, `widgets.cpp`, `controls.cpp`, `inspector.cpp`, `popups.cpp`, `plots.cpp`, `editops.cpp`, `editdraw.cpp`, `textedit.cpp`). Omit `src/presets/` if you build everything from raw primitives.

Include the single umbrella header:

```cpp
#include <laque.h>
```

On Windows (MSVC), compile with `/std:c++20 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN` and link against `d3d11`, `dxgi`, `d3dcompiler`, `dcomp`, `dwrite`, `dwmapi`, `windowscodecs`, `user32`, `gdi32`, `ole32`, and `imm32`.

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
                ui.text("Build layouts like HTML Flexbox at native GPU speed.",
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

## 3. Core Mental Model

Think in **CSS Flexbox** with **order-independent fluent setters**:

| CSS Concept | Laque Equivalent |
|---|---|
| `display: flex; flex-direction: row` | `ui.row(style, [&] { ... })` |
| `display: flex; flex-direction: column` | `ui.col(style, [&] { ... })` |
| `width: 240px; height: 100%` | `Style{}.width(240).growH()` |
| `width: fit-content` | default (`Size::fit()`) |
| `padding: 12px 16px` | `.padXY(16, 12)` |
| `gap: 8px` | `.spaced(8)` |
| `justify-content: space-between` | `.between()` |
| `align-items: center` | `.alignMid()` |
| `border-radius: 10px` | `.round(10)` |
| `border-right: 1px solid` | `.bdr(Border::right(1, t.border))` |
| `box-shadow: 0 12px 32px` | `.shd(Shadow::soft(32, 0.45f))` |
| `backdrop-filter: blur(18px)` | `.glassBlur(18)` |
| `overflow: auto` | `ui.scroll(id, style, [&] { ... })` |
| `position: absolute; z-index: 4` | `.absolute(x, y, 4)` |

Prefer fluent chains on `Style`, `TextStyle`, `ComboStyle`, and `DragStyle` — they never trigger field-order warnings and read cleanly left-to-right.

## 4. Recipes

### Application Shell (Header + Sidebar + Workspace + Status Bar)

```cpp
using namespace laque;

ui.col(Style{}.grow().fill(t.bg), [&] {
    ui.row(Style{}.growW().height(40).padXY(14, 0).between().alignMid()
        .fill(t.surface).bdr(Border::bottom(1, t.border)), [&] {
        ui.text("My App", TextStyle{}.sz(13).wt(Weight::SemiBold).col(t.text));
        button(ui, "Run", ButtonStyle{ .variant = BtnVariant::Primary, .icon = Icon::Play });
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

### Customizing Controls Without Forking

```cpp
ComboStyle cs = ComboStyle{}.height(26).round(5)
    .fill(Color::rgba(255, 255, 255, 11))
    .bdr(Color::rgba(255, 255, 255, 22))
    .caret(t.muted, Icon::CaretLeft, Icon::CaretDown, 13.0f);

combo(ui, ui.makeId("prio"), priorityIdx, { prioItems, 3 }, cs);
multiCombo(ui, ui.makeId("filter"), filterFlags, { filterItems, 5 }, cs);

dragFloat(ui, ui.makeId("smooth"), smoothVal, 0.05f, 0.0f, 20.0f, "%.2f",
    DragStyle{}.height(24).center(true).round(5));
```

### Vector Art via `Path`

```cpp
ui.addCustomNode(ui.makeId("badge-art"), Style{}.size(64, 64).fixed(),
    [accent](Context& dui, Rect ar, Rect cl, Vec4, u8 ly) {
        Path shape;
        shape.moveTo(ar.cx(), ar.y + 8)
            .cubicTo({ ar.right() - 6, ar.y + 20 }, { ar.right() - 10, ar.bottom() - 12 }, { ar.cx(), ar.bottom() - 6 })
            .cubicTo({ ar.x + 10, ar.bottom() - 12 }, { ar.x + 6, ar.y + 20 }, { ar.cx(), ar.y + 8 })
            .close();
        shape.fillGrad(dui, { ar.cx(), ar.y }, { ar.cx(), ar.bottom() }, accent.lighten(0.18f), accent.darken(0.12f), cl, ly);
    });
ui.endNode();
```

### Glass Modal Overlay with Backdrop Blur

```cpp
if (paletteOpen) {
    ui.overlay(3, Color::rgba(0, 0, 0, 120), [&] {
        ui.col(Style{}.width(560).padAll(12).spaced(8).round(14)
            .fill(t.glass).glassBlur(20).bdr(1, t.borderStrong)
            .shd(Shadow::drop(0, 24, 48, 0, Color::rgba(0, 0, 0, 165)))
            .rim(t.rim).clipped(), [&] {
            input(ui, "cmd-search", query, InputStyle{ .placeholder = "Type a command..." });
        });
    });
}
```

### Embedding Inside an Existing Game or Engine Loop

```cpp
laque::Context ui(platform, renderer, textEngine);
ui.beginFrame(width, height, dpiScale, dt);
buildMyUi(ui);
ui.endFrame();
// Submit ui.drawList() to renderer.render(ui.drawList(), ...)
```

## 5. AI-Agent Design Rules

1. **Follow a 4px spacing scale** (`4`, `6`, `8`, `10`, `12`, `16`, `20`, `24`).
2. **Build hierarchy through surface steps** (`t.bg` → `t.surfaceAlt` → `t.surface` → `t.elevated`) and subtle `1px` hairlines instead of heavy outlines around every panel.
3. **Add top rim highlights on floating glass panels:** pair `.shd(Shadow::drop(...))` with `.rim(t.rim)` and `.glassBlur(...)`.
4. **Match nested radii:** outer shell `12px` → inner well `10px` → cards `8px` → controls `5–6px`.
5. **Maintain typography restraint:** titles `18–20px SemiBold`, labels `12.5–13px Regular/Medium`, metadata `11–11.5px`.
6. **Keep footers/tabs outside `ui.scroll(...)`** so scrolled content never paints over persistent navigation controls.
7. **Pass stable string or hashed IDs** for stateful controls and repeated rows.
8. **Use `.clipped()` on rounded containers** with inner lists or custom artwork.
9. **Never call widgets as methods on `Context`:** use free functions `laque::button(ui, ...)`, `laque::toggle(ui, ...)`, `laque::combo(ui, ...)`, `laque::slider(ui, ...)`.
10. **Never invent ImGui calls:** express rows with `ui.row`, columns with `ui.col`, overlays with `ui.overlay`, and styles with fluent `Style{}`.

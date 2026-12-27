<div align="center">

<h1>API Reference</h1>

<p>Public headers, fluent styles, <code>Path</code>, shaders, bloom, textures, containers, widgets, animations, and editing interfaces for <strong>Laque v0.2</strong>.</p>

<p>
  <a href="../../README.md">← README</a>
  &nbsp;&nbsp;|&nbsp;&nbsp;
  <a href="guide.md">Guide</a> &nbsp;·&nbsp;
  <strong>API</strong> &nbsp;·&nbsp;
  <a href="architecture.md">Architecture</a>
</p>

</div>

---

## Headers

Include `<laque.h>` for the full public API, or include focused headers individually:

| Header | Contents |
|---|---|
| `types.h` | Scalar aliases (`u8`–`u64`, `i32`, `f32`), `Id`, `Str`, `Span<T>`, `hashId` |
| `geom.h` | `Vec2`, `Vec3`, `Vec4`, `Rect`, `Color`, OKLab lerp, `fromHsv`/`toHsv`, `Ease`, `AnimSpec` |
| `style.h` | `Size`, `Pad`, `Radius`, `Border`, `Shadow`, `Gradient`, fluent `Style`, `TextStyle`, `TextSpan` |
| `theme.h` | `Theme` token struct and `obsidianDark()`, `midnightIndigo()`, `paperLight()`, `slateGray()` |
| `input.h` | `Key`, `Mod`, `MouseBtn`, `Event`, `HitZone` |
| `draw.h` | `TextureId`, `ShaderId`, `ImageFit`, `BloomConfig`, `ShaderParams`, `ShaderCall`, `QuadInst`, `GlyphInst`, `TriVert`, `DrawCmd`, `DrawList` |
| `path.h` | `Path` vector builder with Bezier curves, ear-clipping fills, gradients, and AA strokes |
| `icons.h` | `enum class Icon` vector glyph catalog (including `Settings`, `CaretDown`, `CaretLeft`, `CaretRight`) |
| `context.h` | `Context`, `Response`, `ScrollState`, ID scoping, animations, custom draw nodes |
| `widgets.h` | Controls, control style structs, menus, popups, overlays, inspectors, and `sparkline` |
| `fx.h` | `FxKind`, `ShaderPack`, built-in shaders (`aurora`, `hologram`, `dotGrid`, `cyberGrid`, `plasma`, `spinner`, `lensGlass`) across all backends |
| `dock.h` | `DockSpace`, `DockNode`, `DockTab`, `DockSide` — binary split tree, drag-and-drop tab docking, drop-zone previews, and `saveLayout`/`loadLayout` |
| `kit.h` | High-level kit: `card`, `panel`, `grid`, `formRow`, typography helpers, `table`, `commandPalette`, `nodeGraph`, `curveEditor`, `plotLines`, `barChart`, `gauge`, `donutChart`, `rangeSlider`, `knob`, `alert`, `breadcrumbs`, `stepper`, `chip`, `spinner`, `ToastManager`, `fuzzyScore` |
| `textedit.h` | `TextBuffer`, `TextEditorState`, `SyntaxSpan`, `SyntaxFn`, `EditorStyle`, `editor` |
| `backend.h` | `Backend`, `backendName`, `Platform`, `Renderer`, `TextEngine`, `WindowDesc`, `TextMetrics`, `GlyphInfo` |
| `app.h` | `AppConfig` (`backend`), `App` window host (`activeBackend`), adaptive event loop, and `captureFrame` |

## `Color` & Animation

- `Color::hex(0xRRGGBB, alpha = 1.0f)` / `Color::rgba(r, g, b, a)` / `Color::white(a)` / `Color::black(a)`.
- `withAlpha(a)`, `mulAlpha(f)`, `lighten(amount)`, `darken(amount)`, `toHsv(h, s, v)`, `Color::fromHsv(h, s, v, a)`.
- `Color::lerp(a, b, t)` — straight blend; `Color::lerpOklab(a, b, t)` — perceptually uniform OKLab blend.
- `AnimSpec::timed(durationSec, Ease::OutCubic)`, `AnimSpec::snappy()`, `AnimSpec::spring(stiffness, damping)`.

## Fluent `Style` & `TextStyle`

Both `Style` and `TextStyle` are C++20 aggregates supporting both exact-order designated initializers and order-independent fluent chaining:

```cpp
Style{}.row().growW().height(36.0f).padXY(12.0f, 0.0f).spaced(8.0f).between().alignMid()
    .fill(t.surface).round(8.0f).bdr(1.0f, t.border).rim(t.rim).glassBlur(14.0f).clickable();

TextStyle{}.mono().sz(12.0f).wt(Weight::SemiBold).col(t.text).trim();
```

Common `Style` methods: `row()`, `col()`, `wrapItems()`, `width(v)`, `height(v)`, `size(w, h)`, `minSize(w, h)`, `grow()`, `growW()`, `growH()`, `fixed()`, `padAll(v)`, `padXY(x, y)`, `padTRBL(t, r, b, l)`, `spaced(g)`, `center()`, `between()`, `alignMid()`, `absolute(x, y, layer)`, `fill(c)`, `fillV(top, bottom)`, `fillH(left, right)`, `round(r)`, `pill()`, `bdr(w, c)` / `bdr(Border)`, `shd(Shadow)`, `rim(c)`, `glassBlur(r, sat, grain)`, `glow(intensity)`, `scaled(s)` / `scaled(sx, sy)`, `rotate(deg)`, `image(tex, fit, tint)`, `clipped()`, `alpha(a)`, `clickable(cursor)`, `dragCaption()`.

Common `TextStyle` methods: `mono()`, `sz(v)`, `wt(Weight)`, `col(Color)`, `mid()`, `right()`, `track(px)`, `glow(emissive)`, `wrapped()`, `trim()`.

## `Path` Vector API

`laque::Path` builds reusable 2D contours and emits anti-aliased `TriVert` geometry:

```cpp
laque::Path flame;
flame.moveTo(x0, y0)
    .cubicTo(c1, c2, mid, 14)
    .cubicTo(c3, c4, end, 12)
    .close();
flame.fillGrad(ui, p0, p1, topColor, bottomColor, clip, layer);
flame.stroke(ui, 0.7f, rimColor, clip, layer, 0.65f);
```

Methods: `clear()`, `moveTo(...)`, `lineTo(...)`, `quadTo(c, p, steps)`, `cubicTo(c1, c2, p, steps)`, `circle(center, radius, segs)`, `ellipse(center, rx, ry, segs)`, `roundedRect(rect, radius, cornerSegs)`, `close()`, `fill(ui, color, clip, layer, clipRad, emissive)`, `fillGrad(ui, p0, p1, c0, c1, clip, layer, clipRad, emissive)`, `fillRadial(ui, center, radius, inner, outer, clip, layer, clipRad, emissive)`, `stroke(ui, width, color, clip, layer, aa, clipRad, emissive)`.

## Control Style Structs

- **`ToggleStyle`**: `w`, `h`, `knobPad`, `activeBg`, `trackBg`, `activeKnob`, `idleKnob`, `border`, `showBorder`.
- **`SliderStyle`**: `w`, `trackH`, `knobSize`, `fill`, `track`, `knob`, `knobBorder`.
- **`ComboStyle`** (for `combo` and `multiCombo`): `.height()`, `.round()`, `.fill()`, `.hover()`, `.bdr()`, `.fg()`, `.caret(color, closedIcon, openIcon, size)`, `.popupBg()`, `.wt()`, `.sz()`.
- **`DragStyle`** (for `dragFloat`): `.height()`, `.round()`, `.fill()`, `.bdr()`, `.fg()`, `.center(bool)`, `.wt()`, `.sz()`, `.useMono(bool)`.
- **`BannerStyle`** (for `bannerSection`): `h`, `radius`, `padX`, `gap`, `fontSize`, `activeBg`, `idleBg`, `activeFg`, `idleFg`, `openIcon`, `closedIcon`, `iconSize`.

## Built-in Widgets

All widgets are free functions in namespace `laque` taking `Context& ui` as their first parameter:

- **Layout:** `box`, `row`, `col`, `scroll`, `virtualList`, `canvas`, `overlay`, `anchor`, `spacer`, `divider`, `splitPane`, `section`, `bannerSection`, `prop`, `separatorText`.
- **Display:** `text`, `richText`, `icon`, `badge`, `kbd`, `progressBar`, `sparkline`, `toast`, `toastStack`, `tooltip`.
- **Interactive:** `button`, `iconButton`, `toggle`, `checkbox`, `slider`, `dragFloat`, `dragInt`, `dragVec3`, `keybind`, `segmented`, `combo`, `multiCombo`, `colorPicker`, `colorEdit`, `modal`, `drawer`, `tab`, `treeRow`, `input`, `editor`.
- **Menus:** `menuBar`, `menuTrigger`, `menuItem`, `menuSeparator`, `contextMenu`.

Common controls (`toggle`, `slider`, `combo`, `multiCombo`, `bannerSection`, `dragFloat`, `keybind`, `image`, `shaderSurface`, `canvas`, `virtualList`) accept `Str` keys directly as an alternative to explicit `Id` values.

> **Canvas captures:** `ui.canvas(key, style, drawFn)` runs `drawFn` during `endFrame()` after layout finishes. Capture local colors and values by value (`[color]`), never by reference to stack locals declared inside a frame builder function.

- **High-level kit (`kit.h`):** `card`, `panel`, `hstack`, `vstack`, `centerBox`, `grid`, `scopeId`, `formRow`, `h1`, `h2`, `label`, `muted`, `mono`, `themeAccent`, `fuzzyScore`, `alert`, `breadcrumbs`, `stepper`, `chip`, `spinner`, `ToastManager`, `table` (100k+ virtualized sortable table), `commandPalette` (fuzzy `Ctrl+K` overlay), `nodeGraph` (pannable Bezier node editor), `curveEditor` (interactive cubic Bezier curve), `plotLines`, `barChart`, `gauge`, `donutChart`, `rangeSlider`, `knob`.
- **Built-in shader pack (`fx.h`):** `ShaderPack` (`init`, `shutdown`, `draw`) providing `Aurora`, `Hologram`, `DotGrid`, `CyberGrid`, `Plasma`, `Spinner`, and `LensGlass`. Custom HLSL pixel shaders receive `gScene` (`t0`), `gBlur` (`t1`), `gImage` (`t2`), `gLinear` (`s0`), and prelude helpers (`lqHash21`, `lqNoise`, `lqFbm`, `lqPalette`, `lqSdRoundBox`, `lqSdCircle`, `lqSdSegment`, `lqSmin`, `lqSrgbToLin`, `lqLinToSrgb`, `lqDither`, `lqSampleScene`, `lqSampleBlur`, `lqSampleImage`).

Interactive primitives return a `Response` containing `id`, `rect`, `hovered`, `pressed`, `clicked`, `doubleClicked`, `rightClicked`, `focused`, `changed`, and `dragged`.

## Key `Context` Methods

- `theme()` / `setTheme(const Theme&)` / `bloom()` / `setBloom(const BloomConfig&)`
- `loadTexture(Str)` / `createTextureRgba(w, h, rgba)` / `textureSize(TextureId)` / `destroyTexture(TextureId)` / `image(...)`
- `createShader(Str hlslPixelSrc, Str entry)` / `createShaderGlsl(Str glslFragSrc)` / `createShaderBuiltin(u32)` / `destroyShader(ShaderId)` / `lastShaderError()` / `shaderSurface(...)`
- `loadFont(Str path, TextFamily slot)`
- `pushId(Id)` / `popId()` / `makeId(Str)`
- `anim(Id, f32 target, AnimSpec)` / `animColor(Id, Color target, AnimSpec)`
- `hoverAnim(Id)` / `activeAnim(Id)` / `focusAnim(Id)`
- `hovered(Id)` / `pressed(Id)` / `clicked(Id)` / `focused(Id)` / `setFocus(Id)`
- `canvas(Id | Str, Style, CanvasFn)` / `virtualList(Id | Str, i32 count, f32 itemH, Style, rowFn)`
- `addCustomNode(Id, Style, CustomDrawFn)` / `endNode()` / `emitQuad` / `emitTri` / `emitText`
- `keyPressed(Key, Mod = ModNone)` / `mousePos()` / `mouseDown(MouseBtn)` / `wheelDelta()` / `deltaTime()`
- `viewport()` / `prevRect(Id)` / `frameStats()` / `requestRedraw()` / `setClipboard(Str)` / `clipboard()`

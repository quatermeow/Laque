<div align="center">

<h1>Widgets, Objects &amp; Presets</h1>

<p>Optional ready-made controls, customizable <code>Object</code> &amp; gizmo engine, floating windows, <code>ColorPickerStyle</code>, <code>DockSpace</code>, <code>ShaderPack</code>, studio kit, and <code>TextEditor</code> for <strong>Laque v0.3</strong>.</p>

<p>
  <a href="../../README.md">← README</a>
  &nbsp;&nbsp;|&nbsp;&nbsp;
  <a href="guide.md">Guide</a> &nbsp;·&nbsp;
  <a href="api.md">API</a> &nbsp;·&nbsp;
  <strong>Widgets</strong> &nbsp;·&nbsp;
  <a href="architecture.md">Architecture</a>
</p>

</div>

---

All modules on this page live under `src/presets/` and are completely optional — omit `src/presets/` if you want a bare engine built strictly on `Context` primitives.

## Controls (`widgets.h`)

Most controls accept either explicit `Id` or `Str` keys directly and return `bool changed` or `Response`.

- **Buttons & display:** `button`, `iconButton`, `animatedIcon`, `animatedIconButton`, `badge`, `kbd`, `progressBar`, `sparkline`, `toast`, `toastStack`, `tooltip`, `bulletText`, `textLink`, `helpMarker`.
- **Boolean & selection:** `toggle`, `checkbox`, `selectable`, `radioButton`, `radioGroup`, `listBox`, `segmented`, `combo`, `multiCombo`.
- **Numeric & input:** `slider`, `sliderInt`, `sliderAngle`, `sliderVec2`, `dragFloat`, `dragInt`, `dragVec3`, `input`, `inputInt`, `inputFloat`, `keybind`.
- **Containers & layout:** `section`, `collapsingHeader`, `bannerSection`, `prop`, `separatorText`, `flowGrid`, `splitPane`, `tab`, `treeRow`.
- **Overlays & menus:** `popup`, `modal`, `drawer`, `menuBar`, `menuTrigger`, `menuItem`, `menuSeparator`, `contextMenu`.
- **Color pickers:** `colorPicker`, `colorEdit` (both accept `const ColorPickerStyle&`).

### Control Style Structs

- **`ButtonStyle`:** `variant` (`Ghost`/`Secondary`/`Primary`/`Danger`/`Outline`), `icon`, `trailingIcon`, `h`, `fontSize`, `iconSize`, `padX`, `gap`, `radius`, `w`, `align`, `justify`, `weight`, `active`, `disabled`, `customBg`, `customFg`.
- **`ToggleStyle`:** `w`, `h`, `knobPad`, `radius` (set e.g. `4.0f` for rectangular toggles), `knobRadius`, `knobRingWidth`, `knobRingColor`, `activeBg`, `trackBg`, `activeKnob`, `idleKnob`, `border`, `showBorder`.
- **`SliderStyle`:** `w`, `trackH`, `knobSize`, `radius`, `steps`, `dotMode`, `dotSize`, `showFill`, `fill`, `track`, `knob`, `activeDotColor`, `idleDotColor`, `knobBorder`.
- **`ComboStyle`:** `.height()`, `.round()`, `.fill()`, `.hover()`, `.bdr()`, `.fg()`, `.caret(color, closedIcon, openIcon, size)`, `.popupBg()`, `.wt()`, `.sz()`.
- **`DragStyle`:** `.height()`, `.round()`, `.fill()`, `.bdr()`, `.fg()`, `.center(bool)`, `.wt()`, `.sz()`, `.useMono(bool)`.
- **`BannerStyle`:** `h`, `radius`, `padX`, `gap`, `fontSize`, `activeBg`, `idleBg`, `activeFg`, `idleFg`, `openIcon`, `closedIcon`, `iconSize`.
- **`PopupOpts`:** `width`, `estHeight`, `gap`, `layer`, `flipUp`, `closeOnOutside`, `closeOnEsc`, `bg`, `border`, `radius`, `pad`.
- **`ColorPickerStyle`:** `width`, `svHeight`, `barThickness`, `gap`, `radius` (rounded SV/Hue/Alpha bars), `cursorRadius`, `cursorThickness`, `showAlpha`, `showHue`, `showModes`, `showInputs`, `showCompare`, `showSwatches`, `swatches` (`Span<const Color>`), `compact`, `verticalHue` (`false` = horizontal bottom Hue bar), `border`, `cursorOuter`, `cursorInner`, `bg`.

---

## Floating Windows (`widgets.h`)

Movable, resizable, collapsible floating panels inside your UI with optional `BlurStyle` and `GlowStyle`:

- **`WindowState`:** `Rect rect`, `bool open`, `bool collapsed`, `u8 layer`.
- **`WindowOpts`:** `title`, `icon`, `movable`, `resizable`, `collapsible`, `closable`, `showTitlebar`, `useGlass`, `glass` (`BlurStyle`), `useGlow`, `glow` (`GlowStyle`), `minSize`, `maxSize`, `radius`, `bg`, `border`.
- `bool floatingWindow(Context& ui, Id | Str, WindowState&, const WindowOpts&, const Context::Fn& body);`

---

## Composable Objects & Gizmos (`object.h`)

Create, style, blur, glow, shade, rotate, scale, animate, drag, resize, and snap **any** object directly inside a menu or interactive board:

- **`ObjKind`:** `Rect`, `Circle`, `Pill`, `Icon`, `Text`, `Image`, `Shader`, `Gradient`.
- **`ObjectState`:** `pos`, `size`, `rotDeg`, `scale`, `layer`, `selected`, `locked`, `visible`.
- **`ObjectStyle`:**
  - Surface: `fill`, `grad`, `radius`, `border`, `shadow`, `insetShadow`, `blur` (`BlurStyle`), `useBlur`, `glow` (`GlowStyle`), `useGlow`, `opacity`.
  - Content: `icon`, `iconColor`, `text`, `textStyle`, `texture`, `imageFit`, `imageTint`, `shader`, `shaderParams`, `shaderTex`.
  - Interaction: `draggable`, `resizable`, `rotatable`, `showGizmo`, `selectable`, `snapGrid`, `bounds`, `minSize`, `maxSize`.
  - Animation: `hover` (`Motion`), `active` (`Motion`), `idle` (`Motion`).
- **`ObjectResult`:** `resp`, `moved`, `resized`, `rotated`, `selectedChanged`.
- Functions:
  - `object(ui, id | key, state, style)`
  - `transformGizmo(ui, id, state, bounds, snapGrid, minSize, maxSize)`
  - `objectBoard(ui, id | key, style, showGrid, gridStep, children)`

When `useBlur` is enabled on an `Object`, opaque `fill` is skipped automatically and `rotRad`/`scale` stay synchronized across backdrop blur, glow halo, and border.

---

## Docking (`dock.h`)

`DockSpace` provides a binary split tree with live splitters, closable tabs, drag-and-drop tab docking (`Left`, `Right`, `Top`, `Bottom`, `Center` drop-zone previews), and serialization via `saveLayout()` / `loadLayout()`.

---

## Built-in Shader Pack (`fx.h`)

`ShaderPack` (`init`, `shutdown`, `draw`) runs identically across all five GPU backends (`D3D11`, `D3D12`, `D3D9`, `OpenGL`, `Vulkan`):

- `FxKind::Aurora`, `Hologram`, `DotGrid`, `CyberGrid`, `Plasma`, `Spinner`, `LensGlass`.
- Custom HLSL pixel shaders receive `gScene` (`t0`), `gBlur` (`t1`), `gImage` (`t2`), `gLinear` (`s0`), and prelude helpers (`lqHash21`, `lqNoise`, `lqFbm`, `lqPalette`, `lqSdRoundBox`, `lqSdCircle`, `lqSdSegment`, `lqSmin`, `lqSrgbToLin`, `lqLinToSrgb`, `lqDither`, `lqSampleScene`, `lqSampleBlur`, `lqSampleImage`).

---

## High-Level Kit (`kit.h`) & Text Editor (`textedit.h`)

- **Layout & display:** `card`, `panel`, `hstack`, `vstack`, `centerBox`, `grid`, `scopeId`, `formRow`, `h1`, `h2`, `label`, `muted`, `mono`, `themeAccent`, `alert`, `breadcrumbs`, `stepper`, `chip`, `spinner`, `ToastManager`, `fuzzyScore`.
- **Data & editors:** `table` (100k+ virtualized sortable table), `commandPalette` (fuzzy `Ctrl+K` overlay), `nodeGraph` (pannable Bezier node editor), `curveEditor` (interactive cubic Bezier curve), `plotLines`, `barChart`, `gauge`, `donutChart`, `rangeSlider`, `knob`.
- **Text editor (`textedit.h`):** `TextBuffer`, `TextEditorState`, `SyntaxSpan`, `SyntaxFn`, `EditorStyle`, `editor` (UTF-8 editing, selection, coalesced undo/redo, minimap, syntax spans, and native IME preedit with caret-anchored candidate window).

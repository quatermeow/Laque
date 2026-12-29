<div align="center">

<h1>Widgets &amp; Tools</h1>

<p>Optional controls, <code>Object</code> gizmos, docking, plots, 3D helpers, developer tools, and <code>TextEditor</code> for <strong>Laque v0.6</strong>.</p>

<p>
  <a href="../../README.md">← README</a> &nbsp;·&nbsp;
  <a href="guide.md">Guide</a> &nbsp;·&nbsp;
  <a href="api.md">API</a> &nbsp;·&nbsp;
  <strong>Widgets</strong> &nbsp;·&nbsp;
  <a href="architecture.md">Architecture</a> &nbsp;·&nbsp;
  <a href="ai.md">AI</a>
</p>

</div>

---

Everything on this page lives under `src/presets/` and is optional. Omit `src/presets/` to build strictly on core `Context` primitives.

## Controls (`widgets.h`)

Most controls accept either `Id` or `Str` keys and return `bool changed` or `Response`.

- **Buttons & display:** `button`, `iconButton`, `animatedIcon`, `animatedIconButton`, `badge`, `kbd`, `progressBar`, `sparkline`, `toast`, `toastStack`, `tooltip`, `bulletText`, `textLink`, `helpMarker`.
- **Selection:** `toggle`, `checkbox`, `selectable`, `radioButton`, `radioGroup`, `listBox`, `segmented`, `combo`, `multiCombo`.
- **Numeric & input:** `slider`, `sliderInt`, `sliderAngle`, `sliderVec2`, `dragFloat`, `dragInt`, `dragVec3`, `input`, `inputInt`, `inputFloat`, `keybind`.
- **Layout:** `section`, `collapsingHeader`, `bannerSection`, `prop`, `separatorText`, `flowGrid`, `splitPane`, `tab`, `treeRow`.
- **Overlays & menus:** `popup`, `modal`, `drawer`, `menuBar`, `menuTrigger`, `menuItem`, `menuSeparator`, `contextMenu`.
- **Color pickers:** `colorPicker`, `colorEdit` (accept `const ColorPickerStyle&`).

### Style Structs

- **`ButtonStyle`:** `variant` (`Ghost`, `Secondary`, `Primary`, `Danger`, `Outline`), `icon`, `trailingIcon`, `h`, `fontSize`, `iconSize`, `padX`, `gap`, `radius`, `w`, `align`, `justify`, `weight`, `active`, `disabled`, `customBg`, `customFg`.
- **`ToggleStyle`:** `w`, `h`, `knobPad`, `radius`, `knobRadius`, `knobRingWidth`, `knobRingColor`, `activeBg`, `trackBg`, `activeKnob`, `idleKnob`, `border`, `showBorder`.
- **`SliderStyle`:** `w`, `trackH`, `knobSize`, `radius`, `steps`, `dotMode`, `dotSize`, `showFill`, `fill`, `track`, `knob`, `activeDotColor`, `idleDotColor`, `knobBorder`.
- **`ComboStyle`:** `.height()`, `.round()`, `.fill()`, `.hover()`, `.bdr()`, `.fg()`, `.caret(...)`, `.popupBg()`, `.wt()`, `.sz()`.
- **`DragStyle`:** `.height()`, `.round()`, `.fill()`, `.bdr()`, `.fg()`, `.center(bool)`, `.wt()`, `.sz()`, `.useMono(bool)`.
- **`PopupOpts`:** `width`, `estHeight`, `gap`, `layer`, `flipUp`, `closeOnOutside`, `closeOnEsc`, `bg`, `border`, `radius`, `pad`.
- **`ColorPickerStyle`:** `width`, `svHeight`, `barThickness`, `gap`, `radius`, `cursorRadius`, `cursorThickness`, `showAlpha`, `showHue`, `showModes`, `showInputs`, `showCompare`, `showSwatches`, `swatches`, `compact`, `verticalHue`, `border`, `cursorOuter`, `cursorInner`, `bg`.

## Floating Windows (`widgets.h`)

Movable, resizable, collapsible floating panels with optional blur and glow:

- **`WindowState`:** `rect`, `open`, `collapsed`, `layer`.
- **`WindowOpts`:** `title`, `icon`, `movable`, `resizable`, `collapsible`, `closable`, `showTitlebar`, `useGlass`, `glass`, `useGlow`, `glow`, `minSize`, `maxSize`, `radius`, `bg`, `border`.
- **`floatingWindow(ui, id | key, state, opts, body)`**

## Objects & Gizmos (`object.h`, `gizmo.h`)

### 2D Composable Objects (`object.h`)
- **`ObjKind`:** `Rect`, `Circle`, `Pill`, `Icon`, `Text`, `Image`, `Shader`, `Gradient`.
- **`ObjectState`:** `pos`, `size`, `rotDeg`, `scale`, `layer`, `selected`, `locked`, `visible`.
- **`ObjectStyle`:** surface (`fill`, `grad`, `radius`, `border`, `shadow`, `insetShadow`, `blur`, `glow`, `opacity`), content (`icon`, `text`, `texture`, `shader`), interaction (`draggable`, `resizable`, `rotatable`, `showGizmo`, `selectable`, `snapGrid`, `bounds`), and motion (`hover`, `active`, `idle`).
- Functions: `object(...)`, `transformGizmo(...)`, `objectBoard(...)`.

### 3D Helpers (`gizmo.h`)
- **`Mat4`:** `identity()`, `mul(a, b)`, `perspective(fovRad, aspect, zNear, zFar)`, `lookAt(eye, target, up)`, `mulVec4(v)`.
- **`transformGizmo3D`:** projects X/Y/Z axes for `GizmoMode::Translate`, `Rotate`, and `Scale` with interactive axis dragging.
- **`viewCube`:** depth-sorted clickable orientation cube returning the selected axis direction vector.

## Docking (`dock.h`)

`DockSpace` provides a binary split tree with live splitters, closable tabs, drag-and-drop docking (`Left`, `Right`, `Top`, `Bottom`, `Center`), layout serialization (`saveLayout` / `loadLayout`), and cross-window tab detaching (`detachTab`, `redockWindow`, `renderWithWindows`).

## High-Level Kit (`kit.h`)

- **Layout & display:** `card`, `panel`, `hstack`, `vstack`, `centerBox`, `grid`, `scopeId`, `formRow`, `h1`, `h2`, `label`, `muted`, `mono`, `themeAccent`, `alert`, `breadcrumbs`, `stepper`, `chip`, `spinner`, `ToastManager`, `fuzzyScore`.
- **Data & charts:** `table` (virtualized sortable table with column resize, drag reorder, `frozenCols`, and right-click visibility menu), `commandPalette`, `nodeGraph`, `curveEditor`, `plotLines`, `barChart`, `gauge`, `donutChart`, `rangeSlider`, `knob`.

## Productivity Tools (`tools.h`)

- **`TextFilter`:** comma-separated includes and `-exclude` tokens (case-insensitive) with `set`, `clear`, `build`, `pass`, and `draw`.
- **`inputEx` / `inputMultiline`:** click/drag/double-click word selection, `Left`/`Right`/`Home`/`End` (`Shift`/`Ctrl`), `Ctrl+A/C/X/V`, `Backspace`/`Delete`, `password`, `readOnly`, `clearable`, and multiline editing.
- **`LogBuffer` / `logView`:** bounded ring buffer (`info`, `warn`, `error`, `clear`) with level toggles, `TextFilter`, auto-scroll tail detachment, `Copy`, and `Clear`.
- **`TreeItem` / `TreeState` / `treeView`:** `Shift`/`Ctrl` multi-select, drag-reorder (`dropZone`: `-1`, `0`, `1`), and `Up`/`Down`/`Left`/`Right` navigation.
- **`TabBarItem` / `tabBar`:** closable tabs with mouse drag-reorder, horizontal scroll, and overflow menu.
- **`plotLinesEx` / `histogram` / `heatmap`:** `PlotViewState` adds wheel zoom, middle-drag pan, double-click reset, and crosshair readout tooltips.
- **`richTooltip` / `splitPaneReset` / `dragSelect`:** delayed viewport-clamped custom tooltip, double-click splitter reset, and rubber-band rectangle selection.
- **`calendar` / `datePicker` / `colorPalette` / `treeSelect`:** compact date picker, swatch grid, and hierarchical dropdown.
- **Developer overlays:** `liveInspector` (`F12` box-model inspector), `metricsWindow` (frame-time sparkline, atlas and shortcut counts), `styleEditor` (live theme tweaking with C++ export), `eventLogWindow` (recent input/UI event ring).

## Shader Pack (`fx.h`) & Text Editor (`textedit.h`)

- **`ShaderPack` (`fx.h`):** runs across `D3D11`, `D3D12`, `D3D9`, `OpenGL` (Windows/Linux), and `Vulkan` with `Aurora`, `Hologram`, `DotGrid`, `CyberGrid`, `Plasma`, `Spinner`, and `LensGlass`. Custom HLSL pixel shaders receive `gScene`, `gBlur`, `gImage`, and `gLinear`. (`OpenGLES` and macOS `OpenGL` currently expose the core SDF quad, glyph, and triangle pipelines.)
- **`TextEditor` (`textedit.h`):** `TextBuffer`, `EditorState`, `SyntaxSpan`, `SyntaxFn`, `EditorStyle`, `editor` with UTF-8 editing, selection, coalesced undo/redo, minimap, syntax spans, and native IME preedit.

---

<p align="center"><a href="api.md">← API Reference</a> &nbsp;·&nbsp; <a href="architecture.md">Architecture →</a></p>

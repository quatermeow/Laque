<div align="center">

<h1>API Reference</h1>

<p>Public headers, <code>Style</code>, <code>Context</code>, shortcuts, accessibility, persistence, C ABI, and embedding for <strong>Laque v0.6</strong>.</p>

<p>
  <a href="../../README.md">← README</a> &nbsp;·&nbsp;
  <a href="guide.md">Guide</a> &nbsp;·&nbsp;
  <strong>API</strong> &nbsp;·&nbsp;
  <a href="widgets.md">Widgets</a> &nbsp;·&nbsp;
  <a href="architecture.md">Architecture</a> &nbsp;·&nbsp;
  <a href="ai.md">AI</a>
</p>

</div>

---

## Headers

Include `<laque.h>` for the complete public API, or include individual headers from `include/`.

| Header | Contents |
|---|---|
| `types.h` | Scalar aliases (`u8`–`u64`, `i32`, `f32`), `Id`, `Str`, `Span<T>` (constructible from arrays, `std::array`, `std::vector`, `initializer_list`), `hashId`, `hashInt`, `hashCombine` |
| `geom.h` | `Vec2`, `Vec3`, `Vec4`, `Rect`, `Color`, OKLab lerp, `fromHsv`/`toHsv`, `Ease`, `AnimSpec` |
| `effects.h` | `IconAnim`, `Motion`, `MotionState`, `BlurStyle`, `GlowStyle` |
| `grid.h` | `LayoutMode`, `GridAutoFlow`, `TrackKind`, `GridTrack` |
| `text.h` | `TextFamily`, `Weight`, `TextAlign`, `VAlign`, `TextStyle`, `TextSpan` |
| `style.h` | Layout enums, `Display`, `Visibility`, `PointerEvents`, `Size`, `Pad`, `Margin`, `Radius`, `Border`, `Shadow`, `Gradient`, `Style` |
| `theme.h` | `Theme` tokens and `obsidianDark()`, `midnightIndigo()`, `paperLight()`, `slateGray()` |
| `input.h` | `Key`, `Mod`, `MouseBtn`, `EventKind`, `Event`, `HitZone` |
| `shortcuts.h` | `Shortcut`, `ShortcutScope`, `ShortcutEntry`, `ShortcutConflict`, `ShortcutMap`, key formatting and parsing |
| `a11y.h` | `A11yRole`, `A11yNode`, `a11yRoleName` |
| `state.h` | `StateEntry`, `StateStore` (INI persistence) |
| `draw.h` | `TextureId`, `ShaderId`, `ImageFit`, `BlendMode`, `BloomConfig`, `ShaderParams`, `ShaderCall`, `QuadInst`, `GlyphInst`, `TriVert`, `DrawCmd`, `DrawList` |
| `path.h` | `Path` vector builder with Bezier curves, ear-clipping fills, gradients, and AA strokes |
| `icons.h` | `enum class Icon` built-in vector glyph catalog |
| `context.h` | `Context`, `Response`, `ScrollState`, `DragPayload`, `DebugNodeInfo`, ID/clip/opacity/disabled/transform stacks, direct emitters, OS helpers |
| `widgets.h` | Controls, `PopupOpts`, `ColorPickerStyle`, `WindowState`, `WindowOpts`, animated icons |
| `object.h` | Composable `ObjectState`, `ObjectStyle`, `ObjKind`, `transformGizmo`, `objectBoard` |
| `fx.h` | `FxKind`, `ShaderPack` |
| `dock.h` | `DockSpace`, `DockNode`, `DockTab`, `DockSide`, cross-window detaching, layout serialization |
| `kit.h` | `card`, `panel`, `table`, `commandPalette`, `nodeGraph`, `curveEditor`, charts, `ToastManager`, `liveInspector` |
| `tools.h` | `TextFilter`, `dragSelect`, `LogBuffer`, `treeView`, `tabBar`, `inputEx`, `inputMultiline`, `richTooltip`, `splitPaneReset`, `plotLinesEx`, `histogram`, `heatmap`, `calendar`, `datePicker`, `colorPalette`, `treeSelect`, DevTools panels |
| `gizmo.h` | `Mat4`, `GizmoMode`, `GizmoResult`, `transformGizmo3D`, `viewCube` |
| `textedit.h` | `TextBuffer`, `EditorState`, `SyntaxSpan`, `SyntaxFn`, `EditorStyle`, `editor` |
| `backend.h` | `Backend`, `PlatformKind`, `Platform`, `Renderer`, `TextEngine`, `WindowDesc`, `TextMetrics`, `GlyphInfo` |
| `embed.h` | `createExternalPlatform`, `feedExternalMessage`, `createD3D11ExternalRenderer`, `createGLExternalRenderer`, `createSystemTextEngine` |
| `laquec.h` | Versioned `extern "C"` ABI v2 (`LAQUE_API`, `laque.dll` / `liblaque.so`) for foreign-language bindings |
| `app.h` | `AppConfig`, `WindowId`, `kMainWindow`, `kNoWindow`, `App` multi-window host |

## Style & Box Model (`style.h`, `text.h`)

### Enums
- `Dir`: `Col`, `Row`, `ColReverse`, `RowReverse`
- `WrapMode`: `NoWrap`, `Wrap`, `WrapReverse`
- `Justify`: `Start`, `Center`, `End`, `Between`, `Around`, `Evenly`
- `Align`: `Start`, `Center`, `End`, `Stretch`, `Baseline`
- `AlignSelf`: `Auto`, `Start`, `Center`, `End`, `Stretch`, `Baseline`
- `AlignContent`: `Start`, `Center`, `End`, `Between`, `Around`, `Evenly`, `Stretch` (default `Start`)
- `Position`: `Flow`, `Absolute`, `Sticky`
- `Display`: `Auto`, `None`
- `Visibility`: `Visible`, `Hidden`
- `PointerEvents`: `Auto`, `None`
- `SizeKind`: `Fit`, `Px`, `Pct`, `Grow`

### Value Types
- `Margin`: `all(v)`, `xy(x, y)`, `trbl(t, r, b, l)`, `autoAll()`, `autoX()`, `autoY()`, `autoLeft()`, `autoRight()`, `autoTop()`, `autoBottom()`.
- `Pad`: `all(v)`, `xy(x, y)`, `trbl(t, r, b, l)`.
- `Radius`: `all(r)`, `top(r)`, `bottom(r)`, `left(r)`, `right(r)`, `trbl(tl, tr, br, bl)`, `pill()`.
- `Border`: `all(w, c)`, `top`/`right`/`bottom`/`left(w, c)`, `xy(x, y, c)`, `trbl(t, r, b, l, c)`.
- `Shadow`: `drop(x, y, blur, spread, color)`, `soft(blur, alpha)`, `glow(blur, color)`, `inset(x, y, blur, spread, color)`.
- `Gradient`: `linear(angleDeg, from, to)`, `radial(inner, outer)`.

### Fluent Setters on `Style`
- **Direction & wrap:** `row()`, `col()`, `rowReverse()`, `colReverse()`, `flexDir(Dir)`, `wrapItems(bool)`, `wrapReverse(bool)`, `flexWrap(WrapMode)`.
- **Grid:** `grid(cols, rows = 0)`, `gridAutoFit(minColW)`, `gridAutoFlow(GridAutoFlow)`, `span(c, r = 1)`, `gridArea(cStart, rStart, cSpan = 1, rSpan = 1)`.
- **Sizing:** `size(w, h)`, `width(v)`, `height(v)`, `wPct(f)`, `hPct(f)`, `grow(wt = 1)`, `growW(wt = 1)`, `growH(wt = 1)`, `minSize(w, h)`, `maxSize(w, h)`, `aspectRatio(r)`.
- **Flex item:** `flex(grow, shrink = 1, basis = 0px)`, `flexGrow(g)`, `flexShrink(s)`, `flexBasis(Size)`, `basisPx(v)`, `basisPct(f)`, `basisAuto()`, `flexAuto()`, `flexNone()`, `flexInitial()`, `fixed()`, `order(i32)`.
- **Alignment:** `center()`, `justifyContent(Justify)`, `justifyStart()`, `justifyCenter()`, `justifyEnd()`, `between()`, `around()`, `evenly()`, `alignItems(Align)`, `alignStart()`, `alignMid()`, `alignEnd()`, `stretch()`, `baseline()`, `alignSelf(AlignSelf)`, `selfAuto()`, `selfStart()`, `selfCenter()`, `selfEnd()`, `selfStretch()`, `selfBaseline()`, `alignContent(AlignContent)`.
- **Spacing:** `padAll(v)`, `padXY(x, y)`, `padTRBL(t, r, b, l)`, `spaced(g)`, `gaps(rowG, colG)`, `rowGap(g)`, `colGap(g)`, `m(v | Margin)`, `mXY(x, y)`, `mTRBL(t, r, b, l)`, `mTop(v)`, `mRight(v)`, `mBottom(v)`, `mLeft(v)`, `mAuto()`, `mAutoX()`, `mAutoY()`, `mAutoLeft()`, `mAutoRight()`, `mAutoTop()`, `mAutoBottom()`.
- **Positioning:** `absolute(x, y, z = 0)`, `absoluteZ(z = 0)`, `insetAll(v, z = 0)`, `insetTRBL(t, r, b, l, z = 0)`, `pinTop(v)`, `pinRight(v)`, `pinBottom(v)`, `pinLeft(v)`, `stickyTopPx(v)`, `stickyBottomPx(v)`, `stickyLeftPx(v)`, `stickyRightPx(v)`, `z(layer)`.
- **Visual & input:** `fill(c)`, `fillV(top, bottom)`, `fillH(left, right)`, `gradient(g)`, `round(r | Radius)`, `pill()`, `squircle(s = 0.6f)`, `smoothCorners(s)`, `blendMode(BlendMode)`, `bdr(w, c | Border)`, `outline(w, c, offset = 0)`, `focusRing(c, w = 2, offset = 2)`, `displayNone(bool)`, `hidden(bool)`, `setVisibility(Visibility)`, `pointerEvents(PointerEvents)`, `noPointer()`, `shd(Shadow)`, `rim(c)`, `glassBlur(r, sat, grain)`, `glass(BlurStyle)`, `glow(emissive | GlowStyle)`, `neonGlow(c, r, i, e)`, `scaled(s | sx, sy)`, `rotate(deg)`, `image(tex, fit, tint)`, `clipped()`, `scrollBoth()`, `alpha(a)`, `layered(bool)`, `clickable(cursor)`, `canFocus(bool)`, `dragCaption()`.

### `TextStyle` (`text.h`)
`mono()`, `sz(v)`, `wt(Weight)`, `col(Color)`, `mid()`, `right()`, `track(px)`, `glow(e)`, `neonGlow(c, e)`, `shadow(ox, oy, c)`, `textShadow(ox, oy, c)`, `wrapped()`, `trim()`, `ital()`, `ul()`, `strike()`.

## Effects (`effects.h`)

- **`BlurStyle`:** `frosted(r)`, `darkGlass(r, tintAlpha)`, `clearGlass(r)`; fluent `.rad()`, `.sat()`, `.bright()`, `.cont()`, `.vib()`, `.noise()`, `.tintColor(c, mix)`, `.alpha()`, `.live(bool)`.
- **`GlowStyle`:** `soft(c, r, a)`, `neon(c, r, a)`, `accent(c)`.
- **`IconAnim`:** `None`, `Spin`, `Pulse`, `Bounce`, `Shake`, `Tilt`, `Pop`, `FlipX`, `FlipY`, `Breathe`.
- **`Motion`:** `pop(s)`, `lift(dy, s)`, `spin(spd)`, `pulse(spd)`, `tilt(deg)`, `bounce(spd)`, `shake(spd)`, `breathe(spd)`.

## Context (`context.h`)

### Frame, Theme, Assets & Shaders
- `theme()` / `setTheme(const Theme&)` / `bloom()` / `setBloom(const BloomConfig&)`
- `viewport()` / `dpiScale()` / `deltaTime()` / `time()` / `stats()` / `needsRedraw()` / `requestRedraw()` / `requestRedrawAfter(f32)` / `nextWakeMs(u32)`
- `loadTexture(Str)` / `loadTextureFromMemory(Span<const u8>)` / `createTextureRgba(w, h, rgba)` / `updateTextureRgba(tex, w, h, rgba)` / `createTextureFloat(w, h, rgba)` / `updateTextureFloat(tex, w, h, rgba)` / `textureSize(TextureId)` / `destroyTexture(TextureId)`
- `createShader(Str hlslPixelSrc, Str entry = "psMain")` / `createShaderGlsl(Str glslFragSrc)` / `createShaderBuiltin(u32)` / `destroyShader(ShaderId)` / `lastShaderError()`
- `loadFont(Str path, TextFamily)` / `loadFontFromMemory(Span<const u8>, TextFamily)`

### Layout & Containers
- `box`, `row`, `col`, `gridBox` (accept `Id`, `Str`, or omitted ID)
- `scroll` / `scrollX` / `scrollXY` / `scrollIntoView(id, padding)`
- `virtualList(id | key, count, itemH, style, rowFn)` / `virtualListVar(id | key, count, estH, style, heightFn, rowFn)`
- `canvas(id | key, style, drawFn)` / `overlay(layer, backdrop, children, bool* dismiss)`
- `spacer(weight)` / `divider(vertical, thickness, color)`
- `text` / `textf(style, fmt, ...)` / `textf(fmt, ...)` / `richText` / `icon` / `image` / `shaderSurface`

### Stacks
- **ID:** `pushId(Id | Str | i32)` / `popId()` / `makeId(Str)` / `autoId()`
- **Clip:** `pushClip(Rect, Radius)` / `popClip()` / `withClip(Rect, Radius, fn)` / `currentClip()` / `currentClipRad()`
- **Opacity:** `pushOpacity(f32)` / `popOpacity()` / `withOpacity(f32, fn)` / `currentOpacity()`
- **Blend:** `withBlendMode(BlendMode, fn)` (`Normal`, `Additive`, `Screen`, `Multiply`, `Overlay`)
- **Disabled:** `pushDisabled(bool)` / `popDisabled()` / `withDisabled(bool, fn)` / `isDisabled()`
- **Transform:** `pushTransform(translate, rotDeg, scale)` / `popTransform()` / `withTransform(...)` / `transformPoint(Vec2)`

### Direct Emitters
All emitters honor `currentClip()`, `currentClipRad()`, `currentOpacity()`, and the active `transformStack`:

- `emitQuad` / `emitRect` / `emitGradientRect` / `emitBorderRect` / `emitShadow`
- `emitBlur` / `emitGlow` / `emitGlowCircle` / `emitImage` / `emitShader`
- `emitText` / `emitTextCentered` / `emitTextInRect` / `emitTextSpans` / `measureText`
- `emitIcon` / `emitIconTransformed`
- `emitLine` / `emitLineDashed` / `emitPolyline` / `emitBezier` / `emitQuadBezier` / `emitTriangle` / `emitCircle` / `emitRing` / `emitArc` / `emitTri`

### Input, Focus, Drag-and-Drop & Inspector
- `hit` / `queryResponse` / `hovered` / `pressed` / `clicked` / `focused` / `prevRect`
- `focusedId` / `hoveredId` / `activeId` / `setFocus` / `clearFocus` / `focusNext` / `focusPrev`
- `isItemHovered` / `isItemClicked` / `isItemActive` / `isItemFocused` / `lastResponse`
- `wantCaptureMouse` / `wantCaptureKeyboard`
- `mousePos` / `mouseDelta` / `wheelDelta` / `mouseDown` / `mouseClicked` / `mouseDoubleClicked`
- `keyPressed(Key, Mod)` / `keyPressedAny(Key)` / `keyDown(Key)` / `modifiers` / `textInputs`
- `beginDragSource` / `beginDragValueSource` / `acceptDragTarget` / `isDraggingPayload` / `activePayload` / `cancelDragPayload`
- `setInspectorEnabled(bool)` / `inspectorEnabled()` / `inspectPoint(Vec2, DebugNodeInfo&)`
- `anim` / `animColor` / `hoverAnim` / `activeAnim` / `focusAnim` / `evalMotion`

### Shortcuts, Accessibility, State & OS Helpers
- **Shortcuts:** `setShortcutScope` / `shortcutScope` / `setTextInputFocused` / `isTextInputFocused` / `consumeKey` / `isKeyConsumed` / `shortcut(...)` / `registerShortcut(...)` / `shortcutTriggered(id)` / `shortcuts()`
- **Accessibility & AI:** `setA11yEnabled(bool)` / `a11yEnabled()` / `setA11y(...)` / `a11yNodes()` / `findA11yNode(id, out)` / `findA11yByName(name, out, role)` / `a11yFocusedNode(out)` / `dumpA11yJson(std::string&)` / `auditUiJson(std::string&)` / `injectClick(Id)` / `injectClickByName(name, role)` / `injectHover(Id)` / `injectMove(x, y)` / `injectScroll(x, y, dy, dx)` / `injectDrag(x0, y0, x1, y1, steps)` / `injectKey(Key, u8)` / `injectText(Str)` / `setStrictIds(bool)` / `strictIds()`
- **Touch & mobile:** `isTouchActive()` / `pinchDelta()` / `safeAreaInsets()`
- **State & event ring:** `stateStore()` / `setEventLogEnabled(bool)` / `eventLogEnabled()` / `logEvent(Str)` / `eventLogCount()` / `eventLogItem(u32)` / `clearEventLog()`
- **OS & window:** `hasClipboardText` / `clipboard` / `setClipboard` / `droppedFiles` / `clearDroppedFiles` / `imeText` / `imeCursor` / `setImeRect` / `openFileDialog` / `saveFileDialog` / `pickFolderDialog` / `openUrl` / `revealPath` / `setWindowTitle` / `setAlwaysOnTop` / `setClickThrough` / `setWindowOpacity` / `setWindowPos` / `windowPos` / `screenSize` / `workArea` / `minimizeWindow` / `toggleMaximizeWindow` / `isWindowMaximized` / `isWindowMinimized` / `isWindowFocused` / `focusWindow` / `setMinWindowSize` / `requestClose` / `hitTestWindow`

## Shortcuts, A11y, State & C ABI

- **`shortcuts.h`:** `Shortcut{ key, mods }`, `ShortcutScope` (`Global`, `Window`, `Panel`, `Focused`), `ShortcutMap` (`registerBinding`, `removeBinding`, `find`, `match`, `findConflicts`), `keyName(Key)`, `formatShortcut(Key, u8)`, `parseShortcut(Str)`, `shortcutAllowedDuringText(Key, u8)`. Bare keys are suppressed while text input is focused unless `allowInText` is set or the chord uses `Ctrl`/`Alt`/`Super`/`Escape`/`Enter`/`F1..F12`.
- **`a11y.h`:** `A11yRole` (`Window`, `Group`, `Button`, `CheckBox`, `Toggle`, `Slider`, `Text`, `TextInput`, `List`, `ListItem`, `Tab`, `Menu`, `MenuItem`, `ComboBox`, `ScrollArea`, `ProgressBar`, `Dialog`), `A11yNode`, `a11yRoleName(A11yRole)`. Opt-in via `setA11yEnabled(true)`, and activated automatically on Windows on `WM_GETOBJECT`.
- **`state.h`:** `StateStore` supports `setStr`/`getStr`, `setInt`/`getInt`, `setFloat`/`getFloat`, `setBool`/`getBool`, `setRect`/`getRect`, `saveToString`, `loadFromString`, `saveToFile`, `loadFromFile`.
- **`laquec.h`:** versioned C ABI v2 (`LAQUE_C_ABI_VERSION`, `LAQUE_API`) with `structSize` descriptors, opaque `LqApp`/`LqContext`/`LqHeadless` handles, `LqStr`, `LqEvent`, `LqFrameStats`, headless frame execution, full `LqStyle`, ID scopes, controls (`input`, `combo`, `segmented`, `rangeSlider`, `badge`, `spinner`, `alert`, `chip`), assets, immediate emitters, `lqDumpA11yJson`, `lqAuditUiJson`, `lqFindA11yIdByName`, and click/hover/move/scroll/drag/key/text injection.

## Platform, Multi-Window & Embed

- **Capabilities (`backend.h`):** `PlatformKind` (`Windows`, `Linux`, `MacOS`, `Android`, `Web`, `Headless`), `Backend` (`Auto`, `D3D11`, `D3D12`, `D3D9`, `OpenGL`, `Vulkan`, `Null`, `OpenGLES`, `Metal`, `WebGL2`), `currentPlatform()`, `platformName(PlatformKind)`, `isBackendSupported(Backend)`, `backendName(Backend)`.
- **SVG (`svg.h`):** `parseSvg`, `loadSvgFile`, `rasterizeSvg`, `SvgDoc`, `SvgClipPath`, `Context::emitSvg`, `Context::createSvgTexture`, `Context::loadSvgTexture` supporting `<path>` (`M/L/H/V/C/S/Q/T/A/Z`), `<rect>`, `<circle>`, `<ellipse>`, `<line>`, `<polyline>`, `<polygon>`, `<g>`, `<defs>`, `<style>`, `<use>`, `<clipPath>`, `<linearGradient>`, `<radialGradient>`, `stroke-dasharray`/`stroke-dashoffset`, `transform`, `viewBox`/`preserveAspectRatio`, `nonzero`/`evenodd` fill rules, stroke caps, and CSS color formats.
- **`AppConfig` (`app.h`):** `title`, `width`, `height`, `minWidth`, `minHeight`, `resizeBorder`, `frameless`, `vsync`, `darkTitlebar`, `resizable`, `overlay`, `alwaysOnTop`, `clickThrough`, `startMaximized`, `backend`.
- **Multi-window (`app.h`):** `WindowId`, `kMainWindow`, `kNoWindow`, `createWindow(WindowDesc, buildFn)`, `destroyWindow(id)`, `hasWindow(id)`, `windowCount()`, `focusedWindow()`, `windowContext(id)`, `windowPlatform(id)`, `windowRenderer(id)`, `setWindowBuild(id, buildFn)`, `renderWindow(id, [buildFn])`.
- **Embed (`embed.h`):** `createExternalPlatform`, `feedExternalMessage`, `createD3D11ExternalRenderer`, `createGLExternalRenderer`, `createSystemTextEngine`. Non-Windows targets provide safe null fallbacks.

---

<p align="center"><a href="guide.md">← Guide</a> &nbsp;·&nbsp; <a href="widgets.md">Widgets →</a></p>

<div align="center">

<h1>Core API Reference</h1>

<p>Public headers, full CSS Flexbox <code>Style</code>, <code>effects.h</code>, stacks, direct emitters, window/OS helpers, <code>Path</code>, and <code>embed.h</code> for <strong>Laque v0.3</strong>.</p>

<p>
  <a href="../../README.md">← README</a>
  &nbsp;&nbsp;|&nbsp;&nbsp;
  <a href="guide.md">Guide</a> &nbsp;·&nbsp;
  <strong>API</strong> &nbsp;·&nbsp;
  <a href="widgets.md">Widgets</a> &nbsp;·&nbsp;
  <a href="architecture.md">Architecture</a>
</p>

</div>

---

## Headers

Include `<laque.h>` for the full public API, or include only what you need:

| Header | Contents |
|---|---|
| `types.h` | Scalar aliases (`u8`–`u64`, `i32`, `f32`), `Id`, `Str`, `Span<T>` (`.ptr`, `.count`), `hashId`, `hashInt`, `hashCombine` |
| `geom.h` | `Vec2`, `Vec3`, `Vec4`, `Rect`, `Color`, OKLab lerp, `fromHsv(hDeg, s, v, a)` / `toHsv`, `Ease`, `AnimSpec` |
| `effects.h` | `IconAnim`, `Motion`, `MotionState`, `BlurStyle`, `GlowStyle` |
| `style.h` | `Dir`, `WrapMode`, `Justify`, `Align`, `AlignSelf`, `AlignContent`, `Position`, `Size`, `Pad`, `Margin`, `Radius`, `Border`, `Shadow`, `Gradient`, `VAlign`, `Style`, `TextStyle`, `TextSpan` |
| `theme.h` | `Theme` token struct and `obsidianDark()`, `midnightIndigo()`, `paperLight()`, `slateGray()` |
| `input.h` | `Key` (including `Shift`, `Alt`, `Super`), `Mod`, `MouseBtn`, `EventKind` (including `ImeComposition`, `FileDrop`), `Event`, `HitZone` |
| `draw.h` | `TextureId`, `ShaderId`, `ImageFit`, `BloomConfig`, `ShaderParams`, `ShaderCall`, `QuadInst`, `GlyphInst`, `TriVert`, `CmdKind`, `DrawCmd`, `DrawList` |
| `path.h` | `Path` vector builder with Bezier curves, ear-clipping fills, gradients, and AA strokes |
| `icons.h` | `enum class Icon` vector glyph catalog (including `ChevronUp`, `Sparkle`, `Palette`, `Layers`, `Sliders`, `Cube`) |
| `context.h` | `Context`, `Response`, `ScrollState`, `DragPayload`, ID scoping, stacks, direct emitters, input, dialogs, window/OS helpers |
| `widgets.h` | Optional controls, `PopupOpts`, `ColorPickerStyle`, `WindowState`/`WindowOpts`, animated icons, extra widgets (see [widgets.md](widgets.md)) |
| `object.h` | Composable transformable `ObjectState`, `ObjectStyle`, `ObjKind`, `transformGizmo`, `objectBoard` |
| `fx.h` | `FxKind`, `ShaderPack` (`Aurora`, `Hologram`, `DotGrid`, `CyberGrid`, `Plasma`, `Spinner`, `LensGlass`) |
| `dock.h` | `DockSpace`, `DockNode`, `DockTab`, `DockSide`, `saveLayout`/`loadLayout` |
| `kit.h` | High-level layout helpers, `table`, `commandPalette`, `nodeGraph`, `curveEditor`, charts, `ToastManager` |
| `textedit.h` | `TextBuffer`, `TextEditorState`, `SyntaxSpan`, `SyntaxFn`, `EditorStyle`, `editor` |
| `backend.h` | `Backend`, `PlatformKind`, `backendName`, `platformName`, `currentPlatform`, `isBackendSupported`, `Platform`, `Renderer`, `TextEngine`, `WindowDesc`, `TextMetrics`, `GlyphInfo` |
| `embed.h` | BYO-device integration: `createExternalPlatform`, `feedExternalMessage`, `createD3D11ExternalRenderer`, `createGLExternalRenderer`, `createSystemTextEngine` |
| `app.h` | `AppConfig`, `App` window host (`activeBackend`, `renderFrame`, `captureFrame`, `run`) |

> **Note:** `Span<T>` stores `.ptr` and `.count` (not `.data`). `Color::fromHsv(hDeg, s, v, a)` expects `hDeg` in `0..360` degrees and `s, v, a` in `0..1`. `ui.canvas(...)` executes during `endFrame()`, so capture local values by value (`[color]`).

---

## `Style` & CSS Flexbox (`style.h`)

### Layout Enums
- `Dir`: `Col`, `Row`, `ColReverse`, `RowReverse`
- `WrapMode`: `NoWrap`, `Wrap`, `WrapReverse`
- `Justify`: `Start`, `Center`, `End`, `Between`, `Around`, `Evenly`
- `Align`: `Start`, `Center`, `End`, `Stretch`, `Baseline`
- `AlignSelf`: `Auto`, `Start`, `Center`, `End`, `Stretch`, `Baseline`
- `AlignContent`: `Start`, `Center`, `End`, `Between`, `Around`, `Evenly`, `Stretch` (default `Start`)
- `Position`: `Flow`, `Absolute`
- `SizeKind`: `Fit`, `Px`, `Pct`, `Grow`

### `Margin`, `Pad`, `Radius`, `Border`, `Shadow`, `Gradient`
- `Margin`: `all(v)`, `xy(x, y)`, `trbl(t, r, b, l)`, `autoAll()`, `autoX()`, `autoY()`, `autoLeft()`, `autoRight()`, `autoTop()`, `autoBottom()`.
- `Pad`: `all(v)`, `xy(x, y)`, `trbl(t, r, b, l)`.
- `Radius`: `all(r)`, `top(r)`, `bottom(r)`, `left(r)`, `right(r)`, `trbl(tl, tr, br, bl)`, `pill()`.
- `Border`: `all(w, c)`, `top`/`right`/`bottom`/`left(w, c)`, `xy(x, y, c)`, `trbl(t, r, b, l, c)`.
- `Shadow`: `drop(x, y, blur, spread, color)`, `soft(blur, alpha)`, `glow(blur, color)`, `inset(x, y, blur, spread, color)`.
- `Gradient`: `linear(angleDeg, from, to)`, `radial(inner, outer)`.

### Fluent Setters on `Style`
- **Direction & wrap:** `row()`, `col()`, `rowReverse()`, `colReverse()`, `flexDir(Dir)`, `wrapItems(bool = true)`, `wrapReverse(bool = true)`, `flexWrap(WrapMode)`.
- **Sizing:** `size(w, h)`, `width(v)`, `height(v)`, `wPct(f)`, `hPct(f)`, `grow(wt = 1)`, `growW(wt = 1)`, `growH(wt = 1)`, `minSize(w, h)`, `maxSize(w, h)`, `aspectRatio(r)`.
- **Flex item:** `flex(grow, shrink = 1, basis = 0px)`, `flexGrow(g)`, `flexShrink(s)`, `flexBasis(Size)`, `basisPx(v)`, `basisPct(f)`, `basisAuto()`, `flexAuto()`, `flexNone()`, `flexInitial()`, `fixed()`, `order(i32)`.
- **Alignment:** `center()`, `justifyContent(Justify)`, `justifyStart()`, `justifyCenter()`, `justifyEnd()`, `between()`, `around()`, `evenly()`, `alignItems(Align)`, `alignStart()`, `alignMid()`, `alignEnd()`, `stretch()`, `baseline()`, `alignSelf(AlignSelf)`, `selfAuto()`, `selfStart()`, `selfCenter()`, `selfEnd()`, `selfStretch()`, `selfBaseline()`, `alignContent(AlignContent)`.
- **Spacing:** `padAll(v)`, `padXY(x, y)`, `padTRBL(t, r, b, l)`, `spaced(g)`, `gaps(rowG, colG)`, `rowGap(g)`, `colGap(g)`, `m(v | Margin)`, `mXY(x, y)`, `mTRBL(t, r, b, l)`, `mTop(v)`, `mRight(v)`, `mBottom(v)`, `mLeft(v)`, `mAuto()`, `mAutoX()`, `mAutoY()`, `mAutoLeft()`, `mAutoRight()`, `mAutoTop()`, `mAutoBottom()`.
- **Absolute / inset:** `absolute(x, y, z = 0)`, `absoluteZ(z = 0)`, `insetAll(v, z = 0)`, `insetTRBL(t, r, b, l, z = 0)`, `pinTop(v)`, `pinRight(v)`, `pinBottom(v)`, `pinLeft(v)`, `z(layer)`.
- **Visual & input:** `fill(c)`, `fillV(top, bottom)`, `fillH(left, right)`, `gradient(g)`, `round(r | Radius)`, `pill()`, `bdr(w, c | Border)`, `shd(Shadow)`, `rim(c)`, `glassBlur(r, sat, grain)`, `glass(BlurStyle)`, `glow(emissive | GlowStyle)`, `neonGlow(c, r, i, e)`, `scaled(s | sx, sy)`, `rotate(deg)`, `image(tex, fit, tint)`, `clipped()`, `scrollBoth()`, `alpha(a)`, `layered(bool)`, `clickable(cursor)`, `canFocus(bool)`, `dragCaption()`.

---

## `effects.h`: `BlurStyle`, `GlowStyle` & `Motion`

- **`BlurStyle`:** `radius`, `saturation`, `brightness`, `contrast`, `vibrancy`, `grain`, `tint`, `tintMix`, `opacity`, `perElement`. Presets: `frosted(r)`, `darkGlass(r, tintAlpha)`, `clearGlass(r)`. Fluent: `.rad()`, `.sat()`, `.bright()`, `.cont()`, `.vib()`, `.noise()`, `.tintColor(c, mix)`, `.alpha()`, `.live(bool)`.
- **`GlowStyle`:** `color`, `radius`, `intensity`, `spread`, `emissive`, `offset`. Presets: `soft(c, r, a)`, `neon(c, r, a)`, `accent(c)`.
- **`IconAnim`:** `None`, `Spin`, `Pulse`, `Bounce`, `Shake`, `Tilt`, `Pop`, `FlipX`, `FlipY`, `Breathe`.
- **`Motion`:** `pop(s)`, `lift(dy, s)`, `spin(spd)`, `pulse(spd)`, `tilt(deg)`, `bounce(spd)`, `shake(spd)`, `breathe(spd)`.
- **`Context::evalMotion(id, hover, active = {}, idle = {})`** returns `MotionState`.

---

## `TextStyle` (`style.h`)

`mono()`, `sz(v)`, `wt(Weight)`, `col(Color)`, `mid()`, `right()`, `track(px)`, `glow(e)`, `neonGlow(c, e)`, `wrapped()`, `trim()`, `ital()`, `ul()`, `strike()`.

---

## `Context` Reference (`context.h`)

### Frame, Theme, Assets & Shaders
- `theme()` / `setTheme(const Theme&)` / `bloom()` / `setBloom(const BloomConfig&)`
- `viewport()` / `dpiScale()` / `deltaTime()` / `time()` / `stats()` / `needsRedraw()` / `requestRedraw()`
- `loadTexture(Str)` / `loadTextureFromMemory(Span<const u8>)` / `createTextureRgba(w, h, rgba)` / `textureSize(TextureId)` / `destroyTexture(TextureId)`
- `createShader(Str hlslPixelSrc, Str entry = "psMain")` / `createShaderGlsl(Str glslFragSrc)` / `createShaderBuiltin(u32)` / `destroyShader(ShaderId)` / `lastShaderError()`
- `loadFont(Str path, TextFamily)` / `loadFontFromMemory(Span<const u8>, TextFamily)`

### Layout & Containers
- `box`, `row`, `col` (accept `Id`, `Str`, or omitted ID)
- `scroll(id | key, style, children)` / `scrollX(id | key, style, children)` / `scrollXY(id | key, style, children)`
- `virtualList(id | key, count, itemH, style, rowFn)` (honors `rowGap`)
- `canvas(id | key, style, drawFn)` (pushes rounded bounds onto the clip stack)
- `overlay(layer, backdrop, children, bool* dismiss)` (uses `insetAll(0, layer)`)
- `spacer(weight)` / `divider(vertical, thickness, color)`
- `text(Str, TextStyle)` / `richText(Span<const TextSpan>, TextStyle)` / `icon(Icon, size, color)` / `image(...)` / `shaderSurface(...)`

### Stacks (Scope Helpers)
- **ID:** `pushId(Id | Str | i32)` / `popId()` / `makeId(Str)` / `autoId()`
- **Clip:** `pushClip(Rect, Radius)` / `popClip()` / `withClip(Rect, Radius, fn)` / `currentClip()` / `currentClipRad()`
- **Opacity:** `pushOpacity(f32)` / `popOpacity()` / `withOpacity(f32, fn)` / `currentOpacity()`
- **Disabled:** `pushDisabled(bool)` / `popDisabled()` / `withDisabled(bool, fn)` / `isDisabled()`
- **Transform:** `pushTransform(translate, rotDeg, scale)` / `popTransform()` / `withTransform(...)` / `transformPoint(Vec2)`

### Direct Emitters & Zero-Alloc Primitives
All direct emitters consistently honor `currentClip()`, `currentClipRad()`, `currentOpacity()`, and the active `transformStack` (including drag-and-drop previews):

- `emitQuad(const QuadInst&, layer = 0)`
- `emitRect(r, bg, rad, bdr, layer)` / `emitGradientRect(r, grad, rad, bdr, layer)` / `emitBorderRect(r, bdr, rad, layer)`
- `emitShadow(r, shd, rad, inset, layer)` / `emitBlur(r, radius | BlurStyle, ...)` / `emitGlow(r, glow, rad, layer)` / `emitGlowCircle(center, radius, glow, layer)`
- `emitImage(tex, r, rad, tint, fit, layer)` or full explicit-clip overload
- `emitShader(shader, r, clip, clipRad, rad, params, opacity, emissive, layer, tex)`
- `emitText(...)` / `emitTextCentered(...)` / `emitTextInRect(text, box, style, VAlign, layer)` / `emitTextSpans(...)`
- `emitIcon(...)` / `emitIconTransformed(icon, r, color, rotDeg, scale, strokeMul, emissive, layer)`
- `emitLine` / `emitLineDashed` / `emitPolyline` / `emitBezier` / `emitQuadBezier` / `emitTriangle` / `emitCircle` / `emitRing` / `emitArc` / `emitTri`
- `measureText(Str, TextStyle, maxWidth = 0.0f)` (returns `TextMetrics` including `capHeight`, `ascent`, `descent`, `lineH`)

### Input, Focus, Drag-and-Drop, IME, Dialogs & Window Control
- `hit(Id, Rect, Cursor, focusable, layer)` / `queryResponse(Id)`
- `hovered(Id)` / `pressed(Id)` / `clicked(Id)` / `focused(Id)` / `prevRect(Id)`
- `focusedId()` / `hoveredId()` / `activeId()` / `setFocus(Id)` / `clearFocus()` / `focusNext()` / `focusPrev()`
- `isItemHovered()` / `isItemClicked()` / `isItemActive()` / `isItemFocused()` / `lastResponse()`
- `wantCaptureMouse()` / `wantCaptureKeyboard()`
- `mousePos()` / `mouseDelta()` / `wheelDelta()` / `mouseDown(MouseBtn)` / `mouseClicked(MouseBtn)` / `mouseDoubleClicked()`
- `keyPressed(Key, Mod = ModNone)` / `keyPressedAny(Key)` / `keyDown(Key)` / `modifiers()` / `textInputs()`
- `beginDragSource(...)` / `beginDragValueSource(...)` / `acceptDragTarget(...)` / `isDraggingPayload(tag)` / `activePayload()` / `cancelDragPayload()`
- `hasClipboardText()` / `clipboard()` / `setClipboard(Str)` / `droppedFiles()` / `clearDroppedFiles()`
- `imeText()` / `imeCursor()` / `setImeRect(Rect)`
- `openFileDialog(title, filter)` / `saveFileDialog(title, defaultName, filter)` / `pickFolderDialog(title)` / `openUrl(url)` / `revealPath(path)`
- `setWindowTitle(title)` / `setAlwaysOnTop(bool)` / `setClickThrough(bool)` / `setWindowOpacity(f32)` / `setWindowPos(x, y)` / `windowPos()` / `screenSize()` / `workArea()` / `minimizeWindow()` / `toggleMaximizeWindow()` / `isWindowMaximized()` / `isWindowMinimized()` / `isWindowFocused()` / `focusWindow()` / `setMinWindowSize(w, h)` / `requestClose()` / `hitTestWindow(x, y, border)`
- `anim(id, target, AnimSpec)` / `animColor(id, target, AnimSpec)` / `hoverAnim(id)` / `activeAnim(id)` / `focusAnim(id)` / `evalMotion(id, hover, active, idle)`

---

## `Platform`, `AppConfig` & `embed.h`

- **Capability helpers (`backend.h`):** `PlatformKind` (`Windows`, `Linux`, `MacOS`, `Headless`), `currentPlatform()`, `platformName(PlatformKind)`, `isBackendSupported(Backend)`, `backendName(Backend)`.
- **`AppConfig` (`app.h`):** `title`, `width`, `height`, `minWidth`, `minHeight`, `resizeBorder`, `frameless`, `vsync`, `darkTitlebar`, `resizable`, `overlay`, `alwaysOnTop`, `clickThrough`, `startMaximized`, `backend`.
- **`embed.h`:** `createExternalPlatform(void* nativeWindow)`, `feedExternalMessage(Platform&, msg, wParam, lParam)`, `createD3D11ExternalRenderer(void* device, void* deviceContext)`, `createGLExternalRenderer(void* nativeWindow)`, `createSystemTextEngine()`. On non-Windows targets, safe null fallbacks link cleanly with zero platform-specific code.

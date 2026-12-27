<div align="center">

<h1>Architecture &amp; Backends</h1>

<p>How frames run, how pixels are drawn, and how to plug in a new OS or GPU backend in <strong>Laque v0.1</strong>.</p>

<p>
  <a href="../../README.md">← README</a>
  &nbsp;&nbsp;|&nbsp;&nbsp;
  <a href="guide.md">Guide</a> &nbsp;·&nbsp;
  <a href="api.md">API</a> &nbsp;·&nbsp;
  <strong>Architecture</strong>
</p>

</div>

---

## Frame Loop

Every frame runs over a paged linear arena that resets in `O(1)` after submission:

1. **Build:** lexical lambda scopes populate a flat `u32`-indexed node tree. Nodes with `Position::Absolute` and `layer > parent.layer` automatically reparent to the root portal so popovers and menus escape clipping.
2. **Measure (bottom-up):** resolves `fit` sizes, `min`/`max` clamps, padding, gaps, borders, wrapping, and text metrics via `TextEngine`.
3. **Arrange (top-down):** distributes `grow`/`shrink`/`pct` space, computes `Justify`/`Align`, scroll bounds, and final screen rects.
4. **Hit-test & state:** walks z-layers top-down against scissor and rounded-rect clips; updates hover, press, focus, drag origin, wheel inertia, caret blink, and easing/spring tracks.
5. **Emit:** records compact draw streams per layer.
6. **Submit:** uploads dynamic buffers, runs optional blur, renders into a linear `sRGB` target, and presents. When nothing is animating or blinking, the host sleeps on OS events.

## GPU Streams

- **`QuadInst` (SDF shader):** rounded rects with 4 independent radii, per-side borders, linear/radial gradients, Gaussian outer/inset shadows, rim highlights, rounded clipping, textured/backdrop sampling, and subtle dithering.
- **`GlyphInst`:** lightweight per-glyph quad referencing the shelf-packed atlas with theme-aware gamma tuning.
- **`TriVert`:** anti-aliased triangles for built-in vector icons, `sparkline`, and `laque::Path` (ear-clipping concave triangulation + vertex gradients + AA strokes).

When a visible node sets `blur > 0`, the renderer copies the scene to a half-res texture and executes Dual-Kawase downsample/upsample passes inside that node's rounded SDF mask. Frames without blurred nodes pay zero blur cost.

## Text & Animation

- `TextBuffer` / `TextEditor` handle UTF-8 editing, word navigation, mouse drag/double/triple selection, coalesced undo/redo, clipboard, line numbers, minimap, and pluggable `SyntaxFn` spans.
- State and animations are keyed by 64-bit FNV-1a IDs scoped to parent containers. Colors interpolate in **OKLab** so fades stay vibrant; stale tracks evict automatically.

## Backends (`include/backend.h`)

Public headers never include `<windows.h>` or `<d3d11.h>`. Ships with **Win32 + Direct3D 11 + DirectWrite** and a headless **Null** backend. To port Laque to another platform or graphics API, implement three small interfaces:

- **`Platform`:** window lifecycle, DPI scale, normalized `Event` polling/waiting (`waitEvents` for idle sleep), cursor, clipboard, frameless drag/resize hit-testing.
- **`Renderer`:** glyph atlas upload, dynamic buffers for `QuadInst` / `GlyphInst` / `TriVert`, premultiplied linear `sRGB` pipelines, optional Dual-Kawase blur pass, ascending layer execution, and optional PNG snapshot capture.
- **`TextEngine`:** single-line and wrapped measurement, caret lookup, glyph rasterization into the shared atlas, and font fallback.

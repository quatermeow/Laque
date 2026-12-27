<div align="center">

<h1>Architecture &amp; Backends</h1>

<p>How frames run, how the 4-pass CSS Flexbox solver works, how pixels are drawn, and how platforms and GPU backends plug into <strong>Laque v0.3</strong>.</p>

<p>
  <a href="../../README.md">← README</a>
  &nbsp;&nbsp;|&nbsp;&nbsp;
  <a href="guide.md">Guide</a> &nbsp;·&nbsp;
  <a href="api.md">API</a> &nbsp;·&nbsp;
  <a href="widgets.md">Widgets</a> &nbsp;·&nbsp;
  <strong>Architecture</strong>
</p>

</div>

---

## Frame Loop

Every frame runs over a paged linear arena that resets in `O(1)` after submission:

1. **Build:** lexical lambda scopes populate a flat `u32`-indexed node tree. Nodes with `Position::Absolute` and `layer > parent.layer` automatically reparent to the root portal so popovers and menus escape clipping.
2. **Measure widths (bottom-up):** resolves `fit` widths, `margin`, `min`/`max` clamps, `flexBasis`, `aspectRatio` (`h -> w`), padding, gaps, borders, and text widths via `TextEngine`.
3. **Arrange widths (top-down):** resolves `order` sorting, `Row`/`RowReverse` line breaking (tagging each node with `wrapLine`), iterative freeze `grow`/`shrink` per line, `margin: auto`, `justifyContent`, `Col` cross-axis alignment (`alignItems` + `alignSelf`), and `Position::Absolute` horizontal anchors (`left`/`right`).
4. **Measure heights (bottom-up):** measures wrapped text against resolved `rectW`, records `TextMetrics::ascent` as `baseline`, computes line heights for `wrapLine`-grouped `Row` containers (including `Align::Baseline` ascent + descent envelopes), and resolves `aspectRatio` (`w -> h`).
5. **Arrange heights (top-down):** resolves `Col`/`ColReverse` iterative freeze `grow`/`shrink`, `Col` multi-column wrapping (`alignContent`, `crossGap`, `wrapReverse`), `Row` multi-line `alignContent`/`wrapReverse`/`Baseline`, `margin: auto`, and `Position::Absolute` vertical anchors (`top`/`bottom`).
6. **Hit-test & state:** walks z-layers top-down against scissor and rounded-rect clips; updates hover, press, focus, drag origin, wheel inertia, caret blink, and easing/spring tracks.
7. **Emit:** records compact draw streams per layer, honoring active clip, opacity, and 2D transform stacks uniformly across all emitters.
8. **Submit:** uploads dynamic buffers, runs optional blur/bloom passes, converts `sRGB` colors with the exact piecewise `IEC 61966-2-1` curve into a linear `sRGB` target so hex values match output 1:1, and presents. When nothing is animating or blinking, the host sleeps on OS events.

All temporary layout arrays (`flow`, `sizes`, `frozen`, `lines`, span join buffers) use small fixed stack buffers with fallback to the per-frame `Arena` — zero heap allocations during frame layout.

## GPU Streams

- **`QuadInst` (SDF shader):** rounded rects with 4 independent radii, per-side borders, linear/radial gradients, Gaussian outer/inset shadows, rim highlights, rounded clipping, 2D affine transforms (`rotRad`, `scaleX`, `scaleY`), textured/backdrop sampling, emissive bloom output, and subtle dithering.
- **`GlyphInst`:** lightweight per-glyph quad referencing the shelf-packed atlas with theme-aware gamma tuning and optional emissive bloom output.
- **`TriVert`:** anti-aliased triangles with per-corner rounded SDF clipping (`clipRad`) and emissive bloom output for built-in vector icons, immediate primitives, `sparkline`, and `laque::Path`.
- **`ShaderCall`:** custom compiled HLSL or GLSL 330 pixel shader surfaces masked inside rounded SDF bounds with `time`, `resolution`, `dpi`, `mouse`, and four `float4` parameter vectors.

When a visible node sets `blur > 0`, the renderer copies the scene into an `sRGB`-sampled texture and builds a five-level half-float Dual-Kawase pyramid with Karis-weighted downsampling and tent upsampling. Each blurred node blends adjacent mip levels for its continuous radius, applying optional Rec.709 vibrancy and luminance-scaled IGN dithering. When `BloomConfig::enabled` is set, emissive geometry writes into a second half-float render target for soft-knee thresholding, progressive multi-level upsampling, and additive composition. Frames without blur or bloom pay zero post-process cost.

## Shared Render Core (`src/render/core/`)

Common rendering math lives once under `src/render/core/` and is shared across all five backends:

- **`plan.{h,cpp}`:** `computeBlurPlan(radius)`, `resolveLayerOpacities(list, out)` (`CmdKind::PushLayer`/`PopLayer` alpha table), `srgbToLin`/`linToSrgb`, `unpackRgba`, `scalePackedAlpha`, `quadBoundsPad`, and `gradeGlassCpu`.
- **`dialect.{h,cpp}`:** `ShaderDialect` adapters (`Hlsl5`, `Hlsl3`, `Glsl330`) emitting unified `sRGB`, `ignNoise`, and `gradeGlass` shader helpers.

## Platform Layer (`src/platform/`)

Public headers never include OS or GPU headers. `PlatformKind` (`Windows`, `Linux`, `MacOS`, `Headless`), `currentPlatform()`, `platformName()`, and `isBackendSupported(Backend)` expose runtime capabilities:

- **Windows (`src/platform/win32/`):** native Win32 windowing with per-monitor DPI v2, frameless DWM snap/resize/dark titlebar, DirectComposition overlay toggle, always-on-top, click-through, window opacity, monitor work-area queries, clipboard, `WM_DROPFILES`, native IME composition and candidate positioning, `IFileOpenDialog` folder picker, file open/save dialogs, URL launch, file-manager reveal, full global key polling, and external-host `embed.h` integration.
- **Linux (`src/platform/linux/`):** zero-SDK dynamic X11 backend loaded from `libX11.so.6` via `dlopen` with `poll()` idle sleep, monotonic `clock_gettime`, resize/focus/keyboard/mouse/wheel events, DPI detection, cursors, minimize/maximize, and title/position control.
- **Headless (`src/platform/null/`):** steady-clock null platform and link-safe `embed.h` fallbacks for non-Windows targets and automated headless runs.

## GPU Backends (`include/backend.h`, `include/embed.h`)

Select a backend at startup via `AppConfig::backend` (`Backend::Auto`, `D3D11`, `D3D12`, `D3D9`, `OpenGL`, `Vulkan`, `Null`) and query the resolved backend with `App::activeBackend()` / `backendName(Backend)`. In `Auto` mode on Windows, Laque probes `D3D11 -> OpenGL -> D3D12 -> D3D9 -> Vulkan -> Null`.

- **`src/render/d3d11/` (flagship):** DirectComposition transparency, offscreen HDR `R16G16B16A16_FLOAT` `PushLayer`/`PopLayer` group opacity compositing, external embed mode (`createD3D11ExternalRenderer`), five-level half-float Dual-Kawase backdrop blur, selective MRT HDR bloom, WIC/RGBA & in-memory textures, custom HLSL `ps_5_0` pixel shaders with `gScene`/`gBlur`/`gImage` slots, and WIC PNG capture.
- **`src/render/d3d12/`:** flip-discard swapchain, root signature, PSO, SRV heap, dynamic upload buffers, fence synchronization, custom HLSL `ps_5_0` shaders, backdrop blur, WIC/RGBA textures, linear `sRGB` SDF quads, glyph atlas, rounded-clip triangles, shadows, and PNG capture.
- **`src/render/d3d9/`:** Shader Model 3.0 HLSL (`ps_3_0`) compiled dynamically, custom and built-in FX shaders, backdrop blur via `StretchRect`, WIC/RGBA textures, `D3DRS_SRGBWRITEENABLE` linear blending, SDF quads, glyph atlas, rounded-clip triangles, shadows, and PNG capture.
- **`src/render/gl/`:** OpenGL 3.3 Core via dynamic WGL loading (`GL_FRAMEBUFFER_SRGB`), native GLSL 330 FX shaders (`createShaderGlsl` + `createShaderBuiltin`), FBO backdrop blur, SDF quads with 2D affine transforms, glyph atlas, rounded-clip triangles, shadows, textures, and `glReadPixels` PNG capture.
- **`src/render/vulkan/`:** zero-SDK Vulkan 1.x loaded dynamically from `vulkan-1.dll` with a real `VkInstance` / `VkWin32SurfaceKHR` / `VkDevice` / `VkSwapchainKHR` / command buffer / fence pipeline and linear-`sRGB` staging rasterizer supporting SDF quads, gradients, shadows, blur, textures, glyphs, triangles, and all built-in `ShaderPack` effects without `shaderc`/`glslang`.
- **`src/render/null/`:** headless no-op renderer for automated layout and state testing.

## Porting Contract

To port Laque to another platform or graphics API, implement three small interfaces in `include/backend.h`:

- **`Platform`:** window lifecycle, DPI scale, normalized `Event` polling/waiting (`waitEvents` for idle sleep), cursor, clipboard, screen/work-area metrics, window flags, optional file/folder dialogs, URL/reveal helpers, and frameless hit-testing.
- **`Renderer`:** glyph atlas upload, optional textures and custom pixel shaders, dynamic buffers for `QuadInst` / `GlyphInst` / `TriVert`, premultiplied linear `sRGB` blending, ascending layer execution, and optional PNG snapshot capture.
- **`TextEngine`:** single-line and wrapped measurement (including `capHeight` and `ascent`), glyph rasterization into the shared atlas, runtime font loading, and font fallback.

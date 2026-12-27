<div align="center">

<h1>Architecture &amp; Backends</h1>

<p>How frames run, how pixels are drawn, and how to plug in a new OS or GPU backend in <strong>Laque v0.2</strong>.</p>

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

- **`QuadInst` (SDF shader):** rounded rects with 4 independent radii, per-side borders, linear/radial gradients, Gaussian outer/inset shadows, rim highlights, rounded clipping, 2D affine transforms (`rotRad`, `scaleX`, `scaleY`), textured/backdrop sampling, emissive bloom output, and subtle dithering.
- **`GlyphInst`:** lightweight per-glyph quad referencing the shelf-packed atlas with theme-aware gamma tuning and optional emissive bloom output.
- **`TriVert`:** anti-aliased triangles with per-corner rounded SDF clipping (`clipRad`) and emissive bloom output for built-in vector icons, `sparkline`, and `laque::Path`.
- **`ShaderCall`:** custom compiled HLSL pixel shader surfaces masked inside rounded SDF bounds with `time`, `resolution`, `dpi`, `mouse`, and four `float4` parameter vectors.

When a visible node sets `blur > 0`, the renderer copies the scene into a `B8G8R8A8_TYPELESS` texture sampled as `sRGB` and builds a five-level `R16G16B16A16_FLOAT` Dual-Kawase pyramid with Karis-weighted downsampling and tent upsampling. Each blurred node blends adjacent mip levels for its own continuous radius, applying optional Rec.709 vibrancy and luminance-scaled IGN dithering. When `BloomConfig::enabled` is set, emissive geometry writes into a second `R16G16B16A16_FLOAT` render target (`SV_Target1`), which passes through soft-knee thresholding, progressive multi-level upsampling, and additive composition. Frames without blur or bloom pay zero post-process cost.

## Text & Animation

- `TextBuffer` / `TextEditor` handle UTF-8 editing, word navigation, mouse drag/double/triple selection, coalesced undo/redo, clipboard, line numbers, minimap, and pluggable `SyntaxFn` spans.
- State and animations are keyed by 64-bit FNV-1a IDs scoped to parent containers. Colors interpolate in **OKLab** so fades stay vibrant; stale tracks evict automatically.

## Backends (`include/backend.h`)

Public headers never include `<windows.h>`, `<d3d11.h>`, `<d3d12.h>`, `<d3d9.h>`, or `<GL/gl.h>`. Select a backend at startup via `AppConfig::backend` (`Backend::Auto`, `D3D11`, `D3D12`, `D3D9`, `OpenGL`, `Vulkan`, `Null`) and query the resolved backend with `App::activeBackend()` / `backendName(Backend)`. In `Auto` mode, Laque probes `D3D11 -> OpenGL -> D3D12 -> D3D9 -> Vulkan -> Null`.

- **`src/render/d3d11/` (flagship):** DirectComposition transparency, five-level half-float Dual-Kawase backdrop blur, selective MRT HDR bloom, WIC/RGBA textures, custom HLSL `ps_5_0` pixel shaders with `gScene` (`t0`), `gBlur` (`t1`), `gImage` (`t2`), and procedural noise/SDF/palette prelude helpers, per-quad 2D affine transforms, SDF quads, glyph atlas, rounded-clip triangles, and WIC PNG capture.
- **`src/render/d3d12/`:** flip-discard swapchain, root signature, PSO, SRV heap, dynamic upload vertex/atlas buffers, fence synchronization, custom HLSL `ps_5_0` shader PSOs (`createShader`), multi-pass backdrop blur render target, WIC/RGBA textures, linear `sRGB` SDF quads with independent gradient and border colors, inset rim highlights, glyph atlas, rounded-clip triangles, analytical shadows, and readback PNG capture.
- **`src/render/d3d9/`:** legacy Direct3D 9 Shader Model 3.0 HLSL (`ps_3_0`) compiled dynamically via `d3dcompiler.lib`, custom and built-in FX shaders, backdrop blur render target via `StretchRect`, WIC/RGBA textures, `D3DRS_SRGBWRITEENABLE` linear blending, SDF quads with independent gradient and border colors, inset rim highlights, glyph atlas, rounded-clip triangles, shadows, and `GetRenderTargetData` PNG capture.
- **`src/render/gl/`:** OpenGL 3.3 Core via WGL dynamic loading (`GL_FRAMEBUFFER_SRGB`), native GLSL 330 FX shaders (`createShaderGlsl` + `createShaderBuiltin`), FBO backdrop blur via `glCopyTexSubImage2D`, SDF quads with 2D affine transforms (`rotRad`, `scaleX`, `scaleY`), inset rim highlights, directional linear/radial gradients with independent border color, glyph atlas, rounded-clip triangles, shadows, per-run bound WIC/RGBA textures, and `glReadPixels` PNG capture.
- **`src/render/vulkan/`:** zero-SDK Vulkan 1.x loaded dynamically from `vulkan-1.dll` with a real `VkInstance` / `VkWin32SurfaceKHR` / `VkDevice` / `VkSwapchainKHR` / command buffer / fence pipeline and a linear-`sRGB` staging-buffer rasterizer (`vkCmdCopyBufferToImage` → `vkQueuePresentKHR`) supporting SDF quads, gradients, shadows, inset rim highlights, backdrop blur, WIC/RGBA textures, glyphs, triangles, and all built-in `ShaderPack` effects without external `shaderc`/`glslang` dependencies.
- **`src/render/null/`:** headless no-op renderer for automated layout and state testing.

To port Laque to another platform or graphics API, implement three small interfaces:

- **`Platform`:** window lifecycle, DPI scale, normalized `Event` polling/waiting (`waitEvents` for idle sleep), cursor, clipboard, frameless drag/resize hit-testing.
- **`Renderer`:** glyph atlas upload, optional textures and custom pixel shaders, dynamic buffers for `QuadInst` / `GlyphInst` / `TriVert`, premultiplied linear `sRGB` blending, ascending layer execution, and optional PNG snapshot capture.
- **`TextEngine`:** single-line and wrapped measurement, caret lookup, glyph rasterization into the shared atlas, runtime `.ttf`/`.otf` font loading (`loadFont`), and font fallback.

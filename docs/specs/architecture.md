<div align="center">

<h1>Architecture</h1>

<p>Frame loop, layout solvers, GPU streams, platform abstraction, and backend contracts for <strong>Laque v0.7</strong>.</p>

<p>
  <a href="../../README.md">← README</a> &nbsp;·&nbsp;
  <a href="guide.md">Guide</a> &nbsp;·&nbsp;
  <a href="api.md">API</a> &nbsp;·&nbsp;
  <a href="widgets.md">Widgets</a> &nbsp;·&nbsp;
  <strong>Architecture</strong> &nbsp;·&nbsp;
  <a href="ai.md">AI</a>
</p>

</div>

---

## Frame Loop

Every frame runs over a paged linear arena that resets in `O(1)` after submission:

1. **Build:** lexical lambda scopes populate a flat `u32`-indexed node tree. `Position::Absolute` nodes with `layer > parent.layer` reparent to the root portal to escape clipping.
2. **Measure widths (bottom-up):** resolves `fit` widths, `margin`, `min`/`max` clamps, `flexBasis`, `aspectRatio`, padding, gaps, borders, and text widths via `TextEngine`.
3. **Arrange widths (top-down):** resolves `order` sorting, flex line breaking, iterative freeze `grow`/`shrink`, `margin: auto`, `justifyContent`, cross-axis alignment, CSS Grid column tracks, and `Position::Absolute` horizontal anchors.
4. **Measure heights (bottom-up):** measures wrapped text against resolved `rectW`, records `ascent` as `baseline`, computes line heights and Grid row sizes, and resolves `aspectRatio`.
5. **Arrange heights (top-down):** resolves vertical `grow`/`shrink`, multi-column wrapping, `alignContent`, `wrapReverse`, `margin: auto`, Grid row placement, and vertical anchors.
6. **Hit-test & state:** walks z-layers top-down against scissor and rounded-rect clips; skips `Display::None`, `Visibility::Hidden`, and `PointerEvents::None`; updates hover, press, focus, drag origin, scrollbar drags, wheel inertia, caret blink, and spring tracks.
7. **Emit:** records draw streams per layer, clamping `Position::Sticky` nodes in a second pass above scrolled siblings, honoring clip, opacity, blend mode, and 2D transform stacks uniformly.
8. **Submit:** uploads dynamic buffers, runs optional blur/bloom passes, converts `sRGB` colors with the exact piecewise `IEC 61966-2-1` curve, and presents. When idle, the host sleeps on OS events.

Temporary layout arrays use small fixed stack buffers with fallback to the per-frame `Arena`, keeping layout free of hot-frame heap allocations.

## GPU Streams

- **`QuadInst`:** analytical SDF rounded rects with per-corner radii, squircle superellipse curvature (`cornerSmooth`), per-side borders, linear/radial gradients, Gaussian outer/inset shadows, rim highlights, rounded clipping, 2D affine transforms, textures, backdrop blur sampling, emissive bloom, and dithering.
- **`GlyphInst`:** per-glyph quads referencing the shelf-packed atlas with theme-aware gamma tuning and optional emissive bloom output.
- **`TriVert`:** anti-aliased triangles with per-corner rounded SDF clipping and emissive bloom output for vector icons, immediate primitives, `sparkline`, and `Path`.
- **`ShaderCall`:** custom HLSL or GLSL 330 pixel shaders masked inside rounded SDF bounds with `time`, `resolution`, `dpi`, `mouse`, and four `float4` parameter vectors.

When a visible node enables `blur > 0`, the renderer builds a five-level half-float Dual-Kawase pyramid with Karis-weighted downsampling and tent upsampling. When `BloomConfig::enabled` is set, emissive geometry writes to a second half-float render target for soft-knee thresholding, upsampling, and additive composition. Frames without blur or bloom pay zero post-process cost.

## Shared Render Core

Common rendering math lives once under `src/render/core/`:

- **`plan.{h,cpp}`:** `computeBlurPlan`, `resolveLayerOpacities`, `srgbToLin`/`linToSrgb`, `unpackRgba`, `scalePackedAlpha`, `quadBoundsPad`, and `gradeGlassCpu`.
- **`dialect.{h,cpp}`:** `ShaderDialect` adapters (`Hlsl5`, `Hlsl3`, `Glsl330`) emitting unified `sRGB`, `ignNoise`, and `gradeGlass` helpers.

## Subsystems

- **Shortcuts & event ring (`src/ui/shortcuts.cpp`, `src/ui/state.cpp`):** `ShortcutMap` evaluates active scopes (`Focused` > `Panel` > `Window` > `Global`), consumes matched keys once per frame, suppresses bare chords during text input, and records input actions in a bounded 128-entry ring buffer.
- **Accessibility & AI (`src/ui/a11y.cpp`, `src/ui/aiaudit.cpp`, `src/platform/win32/a11y.cpp`):** opt-in `A11yNode` trees backed by stable `std::deque<std::string>` storage synchronized to Win32 MSAA `IAccessible` on `WM_GETOBJECT`, plus `dumpA11yJson()`, `auditUiJson()`, `findA11yByName()`, semantic action injection (`injectClick`, `injectClickByName`, `injectHover`, `injectMove`, `injectScroll`, `injectDrag`, `injectKey`, `injectText`), and `setStrictIds()`.
- **Multi-window hosting (`src/ui/app.cpp`):** each secondary window owns an isolated `Platform`, `Renderer`, `TextEngine`, and `Context`, inherits the primary window theme, and guards `PostQuitMessage(0)` behind `WindowDesc::primary` so closing child windows never terminates the app.

## Platforms (`src/platform/`)

Public headers never include OS or GPU headers.

- **Windows (`src/platform/win32/`):** Win32 windowing with per-monitor DPI v2, frameless DWM snap/resize/dark titlebar, DirectComposition overlay toggle, multi-window lifecycle, on-demand MSAA `IAccessible` provider, always-on-top, click-through, opacity, work-area metrics, clipboard, `WM_DROPFILES`, IME composition, `IFileOpenDialog` folder picker, file dialogs, URL launch, reveal-in-folder, global key polling, and `embed.h`.
- **Linux (`src/platform/linux/`, `src/render/gl/{linux,wayland}.cpp`, `src/render/vulkan/`):** zero-SDK dynamic Wayland (`libwayland-client.so.0` + `xdg-shell` + `wl_seat` + `wl_data_device_manager` system clipboard + `libwayland-cursor.so.0` cursors) and X11 (`libX11.so.6`) backends selected via `LAQUE_PLATFORM` or `WAYLAND_DISPLAY` with `poll()` idle sleep, monotonic `clock_gettime`, resize/focus/input events, minimize/maximize, and title control, paired with Wayland EGL OpenGL 3.3 Core (`libwayland-egl.so.1` + `libEGL.so.1`), GLX OpenGL 3.3 Core (X11), and `VK_KHR_wayland_surface` / `VK_KHR_xlib_surface` GPU Vulkan support, backed by `TtfTextEngine` (`src/text/ttf/` with `.ttc` collections, `COLR`/`CPAL` color emoji, bold/italic slots, lazy Unicode fallback chain, and basic RTL/bidi ordering).
- **macOS (`src/platform/macos/`, `src/render/metal/`, `src/render/gl/macos.cpp`, `src/render/vulkan/`):** pure C++20 Cocoa platform over the Objective-C runtime (`libobjc.A.dylib`) with `NSApplication`, `NSWindow` (dark Aqua, frameless/overlay options, DPI `backingScaleFactor`), `NSEvent` translation, `NSPasteboard` clipboard, `NSCursor`, and `NSWorkspace`, paired with native `Metal` (MSL shaders on `CAMetalLayer`), `NSOpenGLContext` OpenGL 3.2/3.3 Core, and `VK_EXT_metal_surface` (MoltenVK) Vulkan support, backed by `TtfTextEngine`.
- **Web (`src/platform/web/`, `src/render/webgl/`):** Emscripten WebAssembly platform with HTML5 mouse, wheel, keyboard, resize, DPR, and `requestAnimationFrame` main-loop integration paired with an instanced `#version 300 es` `WebGL2` renderer and `TtfTextEngine`.
- **Android (`src/platform/android/`, `src/render/gles/`, `src/render/vulkan/`):** native NDK `ANativeActivity` platform with `AInputQueue` multi-touch (`TouchDown`/`Move`/`Up`/`Cancel`, `pointerId`, `pressure`), two-finger pinch delta, drag-to-scroll momentum, content-rect `safeAreaInsets()`, density DPI scaling, pause/resume and surface lifecycle recovery (`SurfaceLost`/`SurfaceCreated`), JNI soft-keyboard toggling, OpenGL ES 3.0 + EGL and `VK_KHR_android_surface` GPU Vulkan renderers, and `TtfTextEngine` system font discovery.
- **Headless (`src/platform/null/`):** steady-clock null platform and link-safe `embed.h` fallbacks.

## GPU Backends

Select a backend via `AppConfig::backend` (`Auto`, `D3D11`, `D3D12`, `D3D9`, `OpenGL`, `Vulkan`, `Null`, `OpenGLES`, `Metal`, `WebGL2`). On Windows, `Auto` probes `D3D11 -> OpenGL -> D3D12 -> D3D9 -> Vulkan -> Null`. On macOS, `Auto` probes `Metal -> OpenGL -> Vulkan -> Null`. On Linux, `Auto` probes `OpenGL (Wayland EGL / X11 GLX) -> Vulkan -> Null`. On Android, `Auto` probes `OpenGLES -> Vulkan -> Null`. On Web, `Auto` probes `WebGL2 -> Null`.

- **`D3D11` (flagship):** precompiled shader bytecode headers, DirectComposition transparency, offscreen HDR `R16G16B16A16_FLOAT` `PushLayer`/`PopLayer` compositing with hardware blend modes (`Additive`, `Screen`, `Multiply`) and `Overlay` shader pass, Dual-Kawase blur, MRT HDR bloom, squircle SDF, dirty-rect atlas uploads, RGBA/float textures, custom HLSL `ps_5_0` shaders, external embed mode, and PNG capture.
- **`D3D12`:** flip-discard swapchain, root signature, PSO, SRV heap, dynamic upload buffers, fence sync, custom HLSL `ps_5_0` shaders, dirty-rect atlas uploads, blur, RGBA/float textures, and PNG capture.
- **`D3D9`:** Shader Model 3.0 HLSL (`ps_3_0`), custom/built-in FX shaders, `StretchRect` blur, `D3DRS_SRGBWRITEENABLE` linear blending, textures, and PNG capture.
- **`Metal`:** native macOS renderer (`src/render/metal/`) over Objective-C runtime and `CAMetalLayer` with MSL shaders for analytical SDF quads, squircles, gradients, shadows, textures (including color emoji), gamma-tuned glyphs, clipped triangles, vsync display sync, and texture readback PNG snapshots.
- **`WebGL2`:** instanced `#version 300 es` WebGL2 renderer (`src/render/webgl/`) for Emscripten WebAssembly with analytical SDF quads, squircles, textures (including color emoji), glyph atlas, and clipped triangles.
- **`OpenGL`:** OpenGL 3.3 Core via dynamic WGL (Windows), GLX (Linux X11), EGL (Linux Wayland), or `NSOpenGLContext` (macOS) with `GL_FRAMEBUFFER_SRGB`, squircle SDF, native GLSL 330 FX shaders (Windows/Linux), FBO blur, 2D affine SDF quads, RGBA/float textures, and `glReadPixels` PNG capture.
- **`OpenGLES`:** OpenGL ES 3.0 + EGL (`src/render/gles/`) with `#version 300 es` analytical SDF quads, squircles, glyph atlas, rounded-clip triangles, `suspendSurface`/`recreateSurface` lifecycle support, textures, and `glReadPixels` PNG capture.
- **`Vulkan`:** real GPU Vulkan 1.0 renderer loaded dynamically (`vulkan-1.dll` / `libvulkan.so.1` / `libvulkan.so` / `libvulkan.1.dylib` / `libMoltenVK.dylib`) with `VkRenderPass`, `VkFramebuffer`, `VkDescriptorSet`, `VkGraphicsPipeline`, and embedded pre-validated SPIR-V shaders for quads, squircles, glyphs, rounded-clip triangles, and all seven built-in FX shaders, plus Win32/Xlib/Wayland/Android/Metal surface creation, `recreateSurface`/`suspendSurface`, GPU textures, and readback PNG capture.
- **`Null`:** headless no-op renderer for automated testing.

## Porting Contract

To port Laque to another platform or graphics API, implement three interfaces in `include/backend.h`:

- **`Platform`:** window lifecycle, DPI scale, `Event` polling and `waitEvents` idle sleep, cursor, clipboard, screen/work-area metrics, optional dialogs, accessibility bridge, URL/reveal helpers, and frameless hit-testing.
- **`Renderer`:** glyph atlas upload, optional textures and custom pixel shaders, dynamic `QuadInst`/`GlyphInst`/`TriVert` buffers, premultiplied linear `sRGB` blending, ascending layer execution, and optional PNG snapshot capture.
- **`TextEngine`:** single-line and wrapped measurement (including `capHeight` and `ascent`), atlas rasterization, runtime font loading, and font fallback.

---

<p align="center"><a href="widgets.md">← Widgets &amp; Tools</a> &nbsp;·&nbsp; <a href="ai.md">AI &amp; Automation →</a></p>

<div align="center">

<h1>Contributing</h1>

<p>
  Engineering standards, build instructions, and pull request workflow for <strong>Laque</strong>.
</p>

<p>
  <a href="https://github.com/quatermeow/Laque/blob/main/README.md">← README</a> &nbsp;·&nbsp;
  <strong>Contributing</strong> &nbsp;·&nbsp;
  <a href="https://github.com/quatermeow/Laque/blob/main/.github/SECURITY.md">Security</a>
</p>

</div>

---

Thank you for helping push Laque forward. The codebase is intentionally small, strict, and self-contained so it stays fast to read, fast to compile, and trivial to embed.

## Core Principles

- **Zero external dependencies:** only standard C++20 and native OS/GPU APIs loaded directly or dynamically. Do not add third-party libraries, package managers, or vendored single-header deps.
- **Flexible builds:** primary builds run directly through `build/build.bat` and `build/build.sh`, with an optional `build/CMakeLists.txt` for CMake-based projects.
- **Clean core boundaries:** `include/`, `src/core/`, `src/layout/`, and `src/ui/` never include platform or graphics API headers (`<windows.h>`, `<d3d11.h>`, `<GL/gl.h>`, Objective-C headers, etc.). All OS, text, and GPU integration flows through `include/backend.h`.
- **No hot-frame allocations:** layout and frame emission run over the paged linear `Arena`. Avoid `new`, `malloc`, or growing heap containers inside per-frame hot paths.
- **Optional presets stay optional:** ready-made controls, docking, charts, and `TextEditor` belong in `src/presets/`. Do not couple core layout or rendering back to preset code.

## Repository Layout

| Directory | Purpose |
| :--- | :--- |
| `include/` | Flat public C++20 headers and the versioned C ABI (`laquec.h`). |
| `src/core/` | Paged arena, flat map, color/math utilities, and UTF-8 string helpers. |
| `src/layout/` | CSS Flexbox and Grid measurement and arrangement solvers. |
| `src/ui/` | Frame loop, builder scopes, input, animations, painting, paths, icons, shortcuts, accessibility, and AI audit tools. |
| `src/text/` | Shelf-packed monochrome and RGBA color emoji atlases, DirectWrite (Windows), and zero-dependency TrueType engine with `COLR`/`CPAL`, `.ttc`, fallback, and basic RTL/bidi (Linux, macOS, Android, Web). |
| `src/platform/` | Platform implementations: `win32/`, `linux/` (X11 + Wayland), `macos/` (Cocoa), `android/`, `web/` (Emscripten), and headless `null/`. |
| `src/render/` | Shared render core, PNG codec, and backends: `d3d11/`, `d3d12/`, `d3d9/`, `gl/` (WGL/GLX/EGL/NSOpenGL), `gles/`, `vulkan/`, `metal/`, `webgl/`, and `null/`. |
| `src/presets/` | Optional controls, docking, tables, trees, plots, node graph, color picker, dev tools, and `TextEditor`. |
| `src/capi/` | Shared-library C ABI v2 implementation (`laque.dll`, `liblaque.so`, `liblaque.dylib`). |
| `build/` | Build scripts (`build.bat`, `build.sh`) and optional `CMakeLists.txt` (outputs go to `out/`). |
| `docs/` | Public specs (`docs/specs/`) and release notes (`docs/version/`). |

## Building

Outputs are written to `out/` at the repository root. Compile each `src/` subdirectory into its own object folder so identically named files (such as `ui/input.cpp` and `platform/win32/input.cpp`) never collide.

**Windows (MSVC):**

```bat
build\build.bat all
build\build.bat lib
build\build.bat static
build\build.bat dll
build\build.bat all --no-presets
build\build.bat clean
```

**Linux & macOS:**

```sh
./build/build.sh all
./build/build.sh static
./build/build.sh shared
./build/build.sh --wasm
./build/build.sh all --no-presets
./build/build.sh --out /path/to/out
./build/build.sh clean
```

On Linux, toggle display backend at runtime with `LAQUE_PLATFORM=wayland` or `LAQUE_PLATFORM=x11`.

## Code Style

- **Standard & warnings:** code must compile cleanly with zero warnings under:
  - MSVC: `/std:c++20 /W4 /WX /permissive- /utf-8`
  - GCC / Clang: `-std=c++20 -Wall -Wextra -Werror`
- **File naming:** lowercase English names only inside `include/` and `src/` — no underscores and no redundant folder prefixes.
- **Focused modules:** keep source and header files compact and single-purpose. Split growing modules into a sibling file rather than turning one file into a monolith.
- **Self-documenting code:** write clear identifiers, explicit types, and short functions instead of comments, `#if 0` blocks, or stubbed placeholders in `include/` and `src/`.
- **No dead code:** remove unused helpers, stale variables, and incomplete stubs before opening a PR.
- **Formatting:** UTF-8, LF line endings, 4-space indentation, no trailing whitespace.

## Rendering & Layout Notes

- Render targets blend in linear space using the exact piecewise `IEC 61966-2-1` `sRGB` curve. Account for linear blending when tuning low-alpha overlays or dark recessed tracks.
- Triangle batches (`TriVert`) clip against rectangular/rounded bounds differently from analytical SDF quads — draw frames and strokes on top of triangle fills when rounding matters.
- Text vertical centering uses `capHeight` snapped to the physical pixel grid (`dpi`). Keep `DWriteTextEngine` and `TtfTextEngine` metrics aligned when changing text layout.
- If a feature only applies to a subset of backends or platforms, document it clearly in `docs/specs/architecture.md` or `docs/specs/widgets.md` instead of silently no-oping.

## Documentation & Versioning

- Releases use strict `vX.Y` versioning (for example `v0.5`, `v0.6`) with no patch number.
- Commit messages follow the pattern `vX.Y: short english description` or a concise imperative summary for non-release PRs.
- Keep all six navigation links synchronized in `docs/specs/*.md` (`README · Guide · API · Widgets · Architecture · AI`).
- Public docs describe product capabilities, APIs, and architecture only.

## Pull Requests

1. **Keep it focused:** one logical fix or feature per PR. Large refactors should be discussed in an issue first.
2. **Respect backend isolation:** when changing `include/backend.h` or `include/laquec.h`, update every affected implementation and bump ABI compatibility carefully.
3. **Verify locally:** build both with presets and with `--no-presets` on your platform, and confirm zero compiler warnings.
4. **Describe what changed:** include your OS, compiler, active backend(s), what you tested, and screenshots for any visual or layout change.
5. **Security reports:** do not open public issues for vulnerabilities — see [`SECURITY.md`](https://github.com/quatermeow/Laque/blob/main/.github/SECURITY.md).

## License

By contributing to Laque, you agree that your contributions will be licensed under the [MIT License](https://github.com/quatermeow/Laque/blob/main/LICENSE).

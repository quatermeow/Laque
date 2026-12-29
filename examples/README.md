# Examples & Native Tests

Build Laque first via [`build/build.bat`](../build/build.bat) (Windows), [`build/build.sh`](../build/build.sh) (Linux / macOS), or [`build/CMakeLists.txt`](../build/CMakeLists.txt) so outputs exist in `out/`.

## `hello.cpp`

Minimal desktop window using Flexbox, squircle cards, shadows, rim highlights, `toggle`, and `button`.

**Windows (MSVC):**

```bat
cl /std:c++20 /O2 /MD /EHsc /Iinclude /Fe:out\hello.exe examples\hello.cpp out\laque.lib ^
  d3d11.lib d3d12.lib d3d9.lib opengl32.lib dxgi.lib d3dcompiler.lib dcomp.lib ^
  dwrite.lib dwmapi.lib windowscodecs.lib user32.lib gdi32.lib ole32.lib oleaut32.lib ^
  oleacc.lib imm32.lib comdlg32.lib shell32.lib
out\hello.exe
```

**Linux:**

```sh
c++ -std=c++20 -O2 -Iinclude examples/hello.cpp out/liblaque.a -ldl -lpthread -o out/hello
./out/hello
```

**macOS:**

```sh
c++ -std=c++20 -O2 -Iinclude examples/hello.cpp out/liblaque.a -framework Cocoa -framework Metal -framework OpenGL -framework QuartzCore -ldl -o out/hello
./out/hello
```

## `selftest.cpp`

Native C++20 headless verification covering CSS Flexbox/Grid sizing, AI semantic inspection (`dumpA11yJson`, `auditUiJson`, `injectHover`, `injectClickByName`), `TtfTextEngine` bold/italic/bidi helpers, and SVG (`clipPath`, `stroke-dasharray`, `evenodd`, gradient rasterization + microsecond timing).

```bat
cl /std:c++20 /O2 /MD /EHsc /Iinclude /Isrc /Fe:out\selftest.exe examples\selftest.cpp out\laque.lib ^
  d3d11.lib d3d12.lib d3d9.lib opengl32.lib dxgi.lib d3dcompiler.lib dcomp.lib ^
  dwrite.lib dwmapi.lib windowscodecs.lib user32.lib gdi32.lib ole32.lib oleaut32.lib ^
  oleacc.lib imm32.lib comdlg32.lib shell32.lib
out\selftest.exe
```

## `cabitest.cpp`

Native C++ dynamic-loading test for the versioned C ABI v2 (`out/laque.dll`, `out/liblaque.so`, or `out/liblaque.dylib`). Exercises `lqAbiVersion`, headless framing, `lqDumpA11yJson`, `lqAuditUiJson`, `lqFindA11yIdByName`, `lqInjectHover`, `lqInjectClickByName`, `lqInjectScroll`, and `lqInjectDrag`.

```bat
cl /std:c++20 /O2 /MD /EHsc /Iinclude /Fe:out\cabitest.exe examples\cabitest.cpp
out\cabitest.exe out\laque.dll
```

```sh
c++ -std=c++20 -O2 -Iinclude examples/cabitest.cpp -ldl -o out/cabitest
./out/cabitest out/liblaque.so
```

## CMake

```sh
cmake -S build -B out/cmake -DLAQUE_BUILD_EXAMPLES=ON
cmake --build out/cmake --config Release
```

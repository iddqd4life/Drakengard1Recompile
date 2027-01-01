# Standalone native HUD pip GPU probe

This directory is an isolated Windows/WGL CMake target. It accepts synthetic
indexed4 texture bytes and semantic pip rectangles, uploads the asset as an
OpenGL 4.3 shader-storage buffer, and uses a vertex shader to create each quad.
The fragment shader unpacks the 4-bit index, reads RGBA8 palette entries, and
the native OpenGL blend unit composites draws in submission order.
The caller supplies a current context, bound target framebuffer, and viewport;
each draw sets this component's program/VAO/SSBO and blend state and does not
restore the prior GL state.

There are no game, runner, guest-memory, packet-builder, or PS2 renderer
includes or link dependencies. The only required graphics backend is a current
OpenGL 4.3 core context. Missing context/functions/shaders are errors; this
component does not fall back to CPU rendering.

## Build and run (Windows)

From PowerShell with the same local llvm-mingw/Ninja kit used by
`native/field_gradient_gpu`:

```powershell
$kit = "$env:LOCALAPPDATA\Temp\opencode\dod1-canary-kit\toolchain"
$env:PATH = "$kit\llvm-mingw\bin;$kit\ninja;$kit\cmake\bin;$env:PATH"
cmake -S native/hud_pips_gpu -B build/hud-pips-gpu -G Ninja `
  -DCMAKE_CXX_COMPILER="$kit\llvm-mingw\bin\clang++.exe" -DCMAKE_BUILD_TYPE=Release
cmake --build build/hud-pips-gpu
ctest --test-dir build/hud-pips-gpu --output-on-failure
```

The test creates a hidden WGL window and a 3×1 RGBA8 framebuffer. It checks
different indexed4 palette entries, transparent source alpha, overlapping draw
order, final blend values, and rejection of an invalid semantic rectangle.
The same test also rejects a synthetic byte-size value above `UINT32_MAX`
without constructing a large backing allocation and injects a partial
buffer/VAO allocation failure to verify rollback. The framebuffer is read back
only by the test to verify GPU output.

The executable statically links the MSVC C/C++ runtime (`/MT` or `/MTd`) when
built with MSVC, so it does not require the separate VC redistributable. It
still requires Windows system DLLs (`opengl32.dll`, `user32.dll`, `gdi32.dll`)
and an installed OpenGL ICD/driver capable of OpenGL 4.3. The system DLL
dispatches to the active driver; this source does not bundle or select a
vendor driver. With MinGW/llvm-mingw, `-static` is used to avoid importing
toolchain runtime DLLs; the tested executable still imports Windows API-set
CRT DLL names supplied by Windows, but no `libc++`, `libunwind`, or MinGW
runtime DLL. No DLL is copied or published with this target. CTest skips (77)
on detected software OpenGL renderers.
A successful framebuffer test proves the OpenGL pipeline
produced the tested pixels, but by itself does not prove that the selected ICD
executes on physical GPU hardware rather than a software implementation.

## Fidelity boundary / hypotheses

This is an API and GPU-path proof using a synthetic format. It is not a
validated implementation of the game's HUD asset format or a visual match.
The following are explicit project hypotheses, not confirmed game facts:

- The test uses row-major linear indexed4 texels, low nibble first, and a
  16-entry RGBA8 palette. Actual game texture tiling, palette layout, channel
  interpretation, and alpha encoding have not been proven by this probe.
- Destination/source are top-left integer rectangles. The test uses 1×1
  sprites; actual pip dimensions, coordinate conversion, scaling, and
  half-texel/edge conventions need a frame comparison.
- Blend state is straight source-alpha RGB (`SRC_ALPHA`,
  `ONE_MINUS_SRC_ALPHA`) with accumulated output alpha (`ONE`,
  `ONE_MINUS_SRC_ALPHA`). The real HUD pip's original blend/test/depth state
  and exact byte rounding are not established by this synthetic test.
- Sequential OpenGL draw submission is the ordering model. The real producer's
  complete 40-pip ordering and its relation to the gradient require runtime
  evidence.

The earlier source review found candidate values in `native_sprite_direct.h`
and `native_hud_player_health.h`; those code comments and checks are not a
substitute for a captured reference frame. This standalone target deliberately
does not import or depend on those runtime files. No real-game match is claimed.

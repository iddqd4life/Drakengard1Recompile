# Standalone field-gradient GPU probe

This directory contains a reusable static GPU component and a synthetic
OpenGL test executable. Neither includes nor links `ps2_runtime`, PS2Recomp,
VU, VIF, GIF, GS, or any project renderer. The test host creates a hidden WGL
context and test framebuffer; the component owns only its GL program and VAO.

## What is source-derived, and what is not

The existing overlay patch observes a candidate call at `0x269608` with return
address `0x19FFE4`, object address `0x486910`, enabled argument `1`, and GP
`0x572C70`. The existing capture helper reads four signed words at object
offsets `0x10..0x1C`, four at `0x30..0x3C`, plus words at `0x54` and `0x64`.
These are facts about the current project code and its guards, not independent
proof that the original game always uses this contract.

This probe makes **no claim of matching the game**. Its 10 columns, four
vertical bands, 64-unit column width, 320×240 coordinate mapping, integer
quarter-step row colors, clamping, interpolation, and fragment truncation are
synthetic assumptions copied as a testable hypothesis from the existing CPU
builder/renderer. No original-game framebuffer, trace, or output is used.
The test input is fixed locally in `main.cpp`; there is no guest memory, game
save, disc, or packet input.
The GPU consumer currently accepts each color component in `[-4096, 4096]`,
`yBegin`/`yEnd` in `[-1024, 1024]`, `yEnd > yBegin`, and a nonzero integer
quarter-step. These are implementation safety bounds for the synthetic model,
not part of `GradientCommand`'s semantic contract.

## Public component and GPU boundary

Use `field_gradient_gpu.h` and link the `field_gradient_gpu` CMake target.
The single semantic type is `render_commands::GradientCommand` from
`native/render_commands/gradient_command.h`: `upperColor[4]`, `lowerColor[4]`,
signed `yBegin`, and signed `yEnd`. The GPU API accepts that type directly;
there is no second GPU-side input struct, PS2 binding, frame identifier, or
field conversion/copy contract. `Renderer::draw` submits it to a caller-owned
framebuffer. The vertex shader calculates vertex IDs, all 40 quads (240
triangle vertices), positions, and five row colors. The fragment shader
interpolates/truncates and writes the synthetic color. CPU code validates
synthetic bounds and submits the command's fields as uniforms; it does not
build quads, per-row color arrays, or rasterize.

`Renderer::draw` defaults to `CompositeMode::Replace`, preserving the
standalone probe's direct-write behavior. Its optional
`CompositeMode::GsAlpha128SeparateAlpha` selects RGB
`Cs * (As / 128) + Cd * (1 - As / 128)` using the secondary fragment output's
alpha as the source blend factor. The alpha lane is separately replaced with
the primary source alpha (`ONE`, `ZERO`). This mode accepts endpoint alpha in
`[0,128]`; if `GL_MAX_DUAL_SOURCE_DRAW_BUFFERS` is below one, the call fails
before drawing and has no fallback. This is the formula implemented in the
existing runner renderer, not evidence that the game output matches.

The caller must provide a current OpenGL 4.3 core context and a framebuffer
whose `COLOR_ATTACHMENT0` is the intended draw target. The renderer does not
create or destroy the context, framebuffer, or attachments. It saves/restores
draw framebuffer binding, viewport, current program, VAO, depth/color write
masks, and blend/depth/cull/scissor/dither/framebuffer-sRGB/color-logic/
rasterizer-discard enable state, plus separate RGB/alpha blend factors and
equations for indexed draw buffer 0 only. Buffer 1's distinct blend state is
not touched. Replace mode disables indexed blending for buffer 0; GS alpha/128
mode enables it with the selected dual-source factors. Both disable
depth/cull/scissor/dither/framebuffer-sRGB/color-logic/rasterizer-discard,
enable all color channels, and disable depth writes during the draw. Texture
bindings, framebuffer attachments, and draw-buffer selection are not changed.
No CPU fallback exists.

Before submitting, the renderer checks that the caller FBO is complete. It
checks GL errors after the state-restoring scope and reports failure instead of
returning `submitted=true` if a GL command or state restore generated an error.
At draw entry it also checks pending GL error flags. OpenGL has no way to put
consumed error flags back, so if any pre-existing errors are found the call
aborts, consumes them, and includes their hexadecimal codes in `DrawResult`;
they are never cleared silently. A command error can happen after the driver
has partially executed work, so failure does not promise framebuffer rollback.

Create and destroy `Renderer` while its GL context is current. Explicitly call
`shutdown()` before releasing that context, or ensure the destructor runs
before context teardown. The object is tied to the context used at creation
and cannot be migrated between contexts.

## Build and test

From the repository root on Windows with CMake, Ninja, and a C++20 compiler
already available on `PATH`:

```powershell
cmake -S native/field_gradient_gpu -B build/field-gradient-gpu -G Ninja
cmake --build build/field-gradient-gpu
ctest --test-dir build/field-gradient-gpu --output-on-failure
```

The GPU CMake project also adds the independent `render_commands` contract
project, so its CTest run includes both the contract test and the GPU
framebuffer test. The contract project can still be configured and tested on
its own as documented in its README. For MinGW, both executables link their
C++/unwind runtimes statically; no private toolchain paths or toolchain DLLs
are baked into the project. Build tools must be available on `PATH` to
configure/build. Afterward, CTest and the probe executable need only system
Windows/OpenGL DLLs, not the compiler/toolchain path.

CTest returns skipped (77) if a hardware OpenGL 4.3 core WGL context is
unavailable or the reported renderer is a known software implementation. The
test draws only through the public `Renderer` API and checks invalid-input
rejection, caller-state restoration including distinct indexed blend state
0/1, incomplete-FBO rejection, pre-existing and injected GL error reporting,
dual-source-unavailable rejection, and synthetic framebuffer pixels.

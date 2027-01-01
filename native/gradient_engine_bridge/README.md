# Native gradient engine-state extraction probe

This directory contains a CPU-only extraction seam for the source-visible
entry state of `fn_00269608`. The redundant `EngineGradientFields` /
`gradient_engine_bridge` adapter experiment has been removed. It duplicated
`GradientCommand` and only forwarded values to the renderer; the useful GPU
probe remains in `native/field_gradient_gpu`.

## Source-visible extraction contract

The generated call path at `0x19FFDC` calls `0x269608`; its delay slot supplies
object address `0x486910`, `$a1 = 1`, and the return address is `0x19FFE4`.
Before the call, the caller tests bit 2 of the word at `$gp - 0x2720`; the
observed `$gp` is `0x572C70`, so the live flag is at `0x570550`. The callee
loads signed words from object offsets `0x10,0x14,0x18,0x1C`, `0x30,0x34,0x38,
0x3C`, `0x54`, and `0x64`. `gradient_engine_state::extractGradient` checks those call identity
values and the live gate, bounds-checks the model-RAM span, then reads those
words unchanged into the existing `GradientCommand`.

This is CPU-side model-state extraction only: it does not read packet state,
allocate packets, calculate graphics, or write RAM. Rejection leaves the
output unchanged. The synthetic test exercises extraction from bytes laid out
as the source-visible object and rejects wrong call identity, truncated RAM,
and a cleared producer flag. Bounds tests separately exercise the end of the
live-gate word and the `object + 0x68` end bound, checking that the output
remains unchanged on either rejection.

The success case differentially compares the result with
`drakengard::captureNativeFieldGradient` from `native/runner/native_field_gradient.h`
using the same synthetic byte array. That helper is read-only for this call;
the test invokes only capture and does not call `buildNativeFieldGradient`.
The helper header has no PS2 runtime dependency, so this check runs without
calling a recompiled function or binding PS2 runtime.

`CallView::ram` is not a synchronized snapshot. The caller must invoke
extraction while object and gate bytes are stable and mutually coherent, e.g.
on the owning EE execution thread at function entry before guest execution
continues. Do not pass concurrently-mutated RAM or retain the span for deferred
work. If extraction is moved to another thread, the caller must first provide
an immutable snapshot or hold the project's appropriate synchronization across
the extraction; this API implements no lock, seqlock, or retry protocol.

`engine_extract_gpu_framebuffer` is the synthetic end-to-end check:
synthetic engine RAM → `extractGradient` → the real
`field_gradient_gpu::Renderer::draw` → WGL framebuffer readback. It also checks
that a rejected call leaves the output sentinel intact and the cleared
framebuffer unchanged, without calling `draw` on that failure path. The test
does not call a guest draw/PS2 function or calculate geometry on the CPU; it
skips if hardware OpenGL 4.3 is unavailable.

## Side-effect boundary and current status

This API must only observe the entry state and then allow the original guest
function to continue. The function itself adjusts/saves its stack and register
state, performs float/integer operations, and calls other guest functions
including `0x269E78`, `0x26A2B8`, `0x269D9C`, and `0x269898` in its loops.
Replacing it with extraction or returning early would skip unverified effects;
this code does not do that.

The current runner overlay already has an observational collector path using
`captureNativeFieldGradient`; this extractor is not wired into that path and
does not prove a live runtime capture. Source inspection confirms the
generated call/loads, but gameplay values, timing, and state remain unverified.

## Existing direct branch is separate and unverified

`native/runner/cmake/native_model.cmake:517` has an existing
`nativeGradientDirectEnabled()` branch. When its environment, frame, return
address, object, enabled argument, and GP guards match, it prepares a retirement
plan, captures the legacy fields through the existing collector, appends a
native OT gradient event, commits scratch/allocator state, writes return
register/FPU/LO/HI values, sets the return PC, and returns early. It does **not**
continue through the original `0x269608` body. If that path is enabled but
preflight fails, it throws rather than falling through.

The new extractor is not connected to that direct branch or to the existing
collector. This directory does not establish that retirement reproduces all
guest side effects; the safety of that early-return path is unproven. The
original function saves/restores state and invokes `0x269E78`, `0x26A2B8`,
`0x269D9C`, and `0x269898` in its loops. Extraction must remain observational:
the next integration step outside this directory is to call it beside the
existing entry observer, compare results with the collector, and let the
original body run unconditionally. No native GPU replacement is claimed.

Build/test on Windows with CMake, Ninja, and a C++20 compiler:

```powershell
cmake -S native/gradient_engine_bridge -B build/gradient-engine-bridge -G Ninja
cmake --build build/gradient-engine-bridge
ctest --test-dir build/gradient-engine-bridge --output-on-failure
```

The CTest suite has three extractor cases, the end-to-end extractor/GPU test,
a WGL sentinel unit test, and two existing tests from
`native/field_gradient_gpu` (seven tests on Windows). The sentinel test runs
without creating a WGL context and rejects null, 1, 2, 3, and -1 while
accepting an ordinary function pointer. On non-Windows, CMake builds the CPU
extractor cases only; WGL targets are omitted rather than replaced by a
software renderer.

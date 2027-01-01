# Native frame resource lifetime model

This directory is a standalone, backend-neutral **CPU administrative model**
plus an isolated OpenGL integration test. Neither is integrated into
`native/runner` or the game. The model itself has no OpenGL dependency and
performs no graphics calculations, GPU work, readback, waits, or polling.
The Registry's public methods are thread-safe and serialize access internally;
callers must still keep the Registry object alive while operations are active.
The OpenGL test uses a hidden WGL 4.3 context and real compute dispatches/fences;
it has no CPU renderer or fallback and includes no PS2Recomp, VU, VIF, GIF, or
GS code. It demonstrates real OpenGL API fence behavior, not that the driver
uses physical GPU hardware.

The caller explicitly reports `Signaled`, `Unknown`, or `Failed` completion.
Only `Signaled` advances readiness or permits reuse. Unknown and failed
completion quarantine the resource permanently in this model; provision a
different resource identity rather than guessing that the old one is safe.
Generation values must increase for each resource identity, including after
cancellation. This prevents stale completions from releasing a newer lease.

Normal flow:

1. `acquireProducer(id, generation)`
2. `producerSubmitted(...)`
3. `producerCompleted(..., Signaled)`
4. `acquireConsumer(...)`
5. `consumerSubmitted(...)`
6. `consumerCompleted(..., Signaled)`
7. Acquire a strictly newer generation for reuse.

Cancellation is allowed only before the corresponding submission: producer
cancellation returns to `Free`, while consumer cancellation returns to `Ready`.
Out-of-order calls and stale generations fail without changing state.

## Test

With CMake, Ninja, and a C++20 compiler on `PATH`:

```powershell
cmake -S native/frame_resource_lifetime -B build/frame-resource-lifetime -G Ninja
cmake --build build/frame-resource-lifetime
ctest --test-dir build/frame-resource-lifetime --output-on-failure
```

The host-only state-machine test is synthetic. The separate real OpenGL fence
test reports completion only after `glClientWaitSync(sync, 0, 0)` returns
`GL_ALREADY_SIGNALED` or `GL_CONDITION_SATISFIED`; a timeout leaves the model
pending and is polled only by the bounded test harness. An invalid null sync
must produce `GL_WAIT_FAILED`/`GL_INVALID_VALUE` and quarantine its resource.
CTest skips this GPU test (77) if a WGL 4.3 context cannot be created or the
renderer matches a short software-renderer denylist. That denylist is only a
best-effort skip: `GL_RENDERER` cannot reliably establish whether execution is
on physical GPU hardware, so a passing test makes no hardware claim.

The test verifies model ownership/generation transitions against statuses from
real fences. It does **not** attempt to reallocate or reuse the actual SSBO
before the consumer fence completes; premature physical buffer reuse is not
tested. It also does not establish integration with the native renderer or
game.

`frame_resource_lifetime_hud_ssbo_vertical` is a separate caller-side vertical
test. It compiles the actual `native/hud_pips_gpu/hud_pips_gpu.cpp` into this
test executable and calls the real `HudPipsGpu::upload()` and `draw()` methods.
Its local adapter exclusively owns one `HudPipsGpu` instance, maps one Registry
resource ID/generation to that instance's private SSBO, and gates every upload
and draw made by this harness. It inserts a real producer fence after upload
and a real consumer fence after draw; both are polled with timeout zero. The
harness tries a newer upload while producer-pending, ready, and
consumer-pending, verifies each is rejected before reaching `HudPipsGpu`, and
only sees the resource become free after consumer-fence completion. It also
checks stale-generation polls and quarantines on a real `GL_WAIT_FAILED` API
result. Framebuffer readback is used only by this test to validate the GPU pip.

This proves the test adapter can guard this one private SSBO because it owns
the only renderer instance and routes all test calls. The component's public
API itself is unchanged and does not expose a resource identity or enforce
Registry ownership for other callers. This is **not production safety or game
integration**. A production integration would need to make the actual owner of
`HudPipsGpu` route every upload/draw through the adapter (or add an explicit
resource-lifetime contract to the component API), while preserving its current
context-thread and shutdown rules.

# Native field replay (diagnostic)

Re-render one immutable native field snapshot without booting the guest runtime or executing VU, GIF, or GS raster packets. Uses the identical native terrain, actor and HUD compositor as the integrated snapshot path. The current renderer is diagnostic; missing passes and approximations are reported, not silently replaced by legacy pixels.

Build separately with the project's Windows LLVM/MinGW toolchain:

```
cmake -S native/tools/native_field_replay -B build/native-field-replay -G Ninja
cmake --build build/native-field-replay
```

```
native_field_replay <snapshot> <private-kvm-bundle> <original-iso> <output.ppm> [nearest|fog-nearest|fog-linear|dual|geometry]
```

The default is the dual-material shaded diagnostic mode. The comparison modes intentionally preserve older diagnostic behavior. Existing output paths are refused. The local KVM bundle and HUD original ISO must match the validated PAL RU revision. The frame codec checks immutable content hashes, counts, bounds, ordinals and matching frame IDs; unknown or corrupted snapshots fail. The snapshot contains private original actor resources and captured semantic render data, not game saves. Keep snapshots, bundles, original ISO and rendered game images local/private; never add them to tracked assets or distribute them.

The first real field snapshot (frame4556) was re-rendered with byte-identical PPM output to the integrated run in its matching renderer version. Later shader modes can be compared on that same frame without repeating menu navigation.

## Static-frame rendering benchmark

Set `DRAKENGARD_NATIVE_FIELD_BENCH_FRAMES` to an integer 1..120 before the usual replay command. Two untimed warmup draws are followed by that many timed redraws of the **same immutable snapshot** with the same resident resource caches; each draw is synchronized using `glFinish` on the owning GPU context. Reports median, nearest-rank p95 and maximum milliseconds; captures one PPM after timing, not one per iteration. Repeated diagnostic lines are buffered, while changed lines and failures remain visible. Invalid values stop the replay.

The measurement includes CPU draw submission and GPU completion at the native 640x480 field target. It excludes game simulation, fresh snapshot capture, pose/material changes, frame presentation, disk import and screenshot readback. It is not gameplay FPS. Use the same snapshot, sky + glyph sidecars and original water bundle for comparisons; `dual` and `clip` select the respective terrain modes, and `DRAKENGARD_NATIVE_REPLAY_ACTOR_PASS_PLAN=1` selects the optional actor strip-operation plan.

Set `DRAKENGARD_NATIVE_TERRAIN_SCOPED=1` to opt into ordered terrain state scopes and contiguous RGB-only dual-batch merging (default off; also supported by live preview). Replay accepts the alias `DRAKENGARD_NATIVE_REPLAY_TERRAIN_SCOPED_BATCHES=1`. No primary FB_ONLY alpha/depth partition is reordered. On captured frame4501, 30 synchronized timed repetitions showed 527 to 445 GL submissions and 527 to 23 state scopes per frame, with byte-identical color and depth readback. Equivalence and timings refer to that specific static diagnostic snapshot, not unrestricted gameplay correctness or FPS.

Optional actual same-frame blur semantic sidecar: set DRAKENGARD_NATIVE_REPLAY_BLUR_SNAPSHOT to the D1BLUR01 file captured via DRAKENGARD_NATIVE_FIELD_BLUR_SNAPSHOT. Active blur requires matching enemy-bar/glyph and gradient sidecars; set DRAKENGARD_NATIVE_FIELD_ENEMY_BAR_SNAPSHOT and DRAKENGARD_NATIVE_FIELD_GRADIENT_SNAPSHOT. The renderer explicitly marks original source-edge active clamping and Q4 sampling as diagnostic; no previous/legacy pixels are imported.

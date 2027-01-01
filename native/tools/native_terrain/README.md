# Native terrain packed KVM GPU probe

This is not a game renderer or a scene-equivalence demo. It consumes validated type 0x400 KVM strips from `native/runner/native_terrain_mesh.h` and uses only the native OpenGL context and GLSL draw calls. No PS2 VIF/VU/GIF/GS commands are replayed. CPU supplies strip ranges and byte offsets; vertex fetching, signed unpacking, interpolation, transform and clipping are GPU work. Packed data is uploaded once per explicit resource replacement.

Use the synthetic test to check RGB, signed vector/UV visualization, camera translation, clipping, resource ownership, upload count and validation. The renderer accepts an explicit 4x4 column-major matrix; it does not guess the real map camera, scale, depth, normals or material linkage. It intentionally disables culling and blending for attribute diagnostics; the state and tag flags are not interpreted. The actual KVM camera, culling, lighting, texture/material and depth semantics are still pending.

Commands (with project's existing LLVM-MinGW and CMake/Ninja on PATH):
```
cmake -S native/tools/native_terrain -B build/native-terrain -G Ninja -DCMAKE_CXX_COMPILER=clang++
cmake --build build/native-terrain --parallel 2
ctest --test-dir build/native-terrain -V
```

A private local KVM asset can be examined with `native_terrain --mesh <local-kvm> <clip-matrix.txt> <output.ppm>` or streamed via `--stdin <clip-matrix.txt> <output.ppm>`. Matrix file contains exactly 16 explicit finite floats. RGB diagnostic only; unsupported descriptors are rejected rather than silently omitted. Do not publish original assets or captures.


Use `--validate-stdin` to validate and upload a streamed local asset without drawing or assuming a transform. It reports counts and rejects unsupported descriptors.

World-mode probe: `--world-stdin <clip-matrix.txt> <output.ppm>` uses verified descriptor-to-cluster mapping and signed packed cluster origins. GPU decodes each coordinate as (raw signed 16-bit value + signed cluster origin) / 16; the supplied matrix operates in decoded world units. The diagnostic remains RGB-only with no material or game camera claims.

Only the explicitly named `--world-visual-only-stdin` diagnostic permits rendering verified type 0x400 strips while skipping unsupported descriptor types. It reports both counts and intentionally produces a partial geometry-only visualization, never a full scene.

Renderer integration contract: `drawDescriptors(framebuffer, width, height, clipMatrix, descriptorIds, preview)` submits only those verified descriptor IDs in caller order, without reuploading the packed resource. Empty means no draw; unknown/unsupported IDs fail. The adapter can issue distinct pass/LOD/material batches once verified. Raw state words are never guessed as material IDs; subset preparation is command submission, not CPU geometry/culling math. Fully-native GPU-driven visibility/indirect submission remains future work.

### Imported alternate visual descriptors

`native/runner/native_terrain_variants.h` adds a strict static parser of KVM types 0x2, 0x100 and 0x20000. It maps all their packed attribute source offsets, strip boundaries, exact vertex and triangle totals, material ordinals and raw state records without executing the original graphics pipeline. Type 0x2 and 0x100 batch arrays contain one tag per strip plus a terminating zero-count tag. Type 0x20000 uses one final tag per strip. The real Chapter 1 Verse 2 `map_a1` resource validated 233 type2, 17 type100, and 17 type20000 descriptors. Test the importer separately with `test_native_terrain_variants.exe`, or pipe local original KVM bytes into it with `--stdin`.

`ordinaryStrips(mesh, variants)` merges the verified type 0x400 and type 0x2 packed position/normal/UV/RGB geometries in descriptor order. Submit only the exact desired descriptor selection; these types may be LOD alternatives. Types 0x100 and 0x20000 contain two packed vec2 fields and extra RGBA, and are deliberately excluded from this ordinary RGB diagnostic until their dual-material semantics are confirmed. Their metadata remains available to a future adapter.

`drawDescriptorsProjected(..., Perspective, descriptorIds, preview)` accepts explicitly supplied camera matrix, map scale, viewport origin and size, plus Q4 cluster origins at resource upload. It uses the statically verified type-0x400 projection formula, including local-scale/origin separation. The synthetic GPU test verifies the transform and its immutable resource behavior. This is not a live game camera capture and no real viewport/depth parity is claimed. Callers must select only verified type-0x400 descriptors when using this particular projection path.

### Explicit indexed material sampling

`setResource(bytes, strips, origins, bindings, materialIds)` accepts optional `MaterialBinding` entries containing verified texture/palette `TextureResource` ranges and explicit sampler settings (`linearFilter`, `clampU`, `clampV`). Per-strip material IDs reference these entries; UINT32_MAX means unavailable. Texture and palette chunks remain immutable offsets in the original uploaded source bytes. Fragment GLSL performs 4-bit packed nibble selection, 8-bit CSM1 CLUT remapping, RGBA fetch and nearest/bilinear filtering; interpolated UVs are signed packed values divided by 4096 and scaled by source texture dimensions. No CPU texel expansion occurs. `Preview::Texture` outputs unlit palette RGBA; `Preview::PlainModulate` additionally applies the statically verified plain variant RGB modulation formula (not the alternate lighting variants). RGB interpolation is affine; UV interpolation is perspective-correct. The caller must provide actual per-draw sampler/material state; no default state is asserted for real assets. Missing or invalid selected material bindings are rejected, not silently rendered untextured. Alpha testing, blending, fog, dual layer shading and real scene parity remain pending.

Synthetic GPU tests verify discontiguous byte chunks, low/high nibble addressing, Index8 palette swap, alpha 128, negative wrapping, clamp, bilinear filtering, constant-color modulation, no resource reupload during draw, and preservation of resident resource after malformed input.

### Observed local camera cohort

The private `--observed-type400-stdin <selection.txt> <output.ppm>` and `--observed-ordinary-stdin <selection.txt> <output.ppm>` modes validate original trace-selected descriptor triples and cluster origins against local asset metadata, then draw only the supported selected ordinary strips on the GPU with an explicitly provided observed camera. Type2 projection is statically verified (all three ordinary programs; same unit scale and matrix). The text file uses decimal fields: width height; 16 column-major projection floats; 3 scale components; 2 viewport origin components; 2 viewport size components; count; then every record as descriptor, cluster, pass, lod, listA offset, listB offset, signed packed origin x/y/z. The texture-only approximate mode `--observed-ordinary-texture-approx-stdin` resolves the same observed lists per strip, refuses invalid ordinals, skips entire descriptors with reserved textures, and explicitly uses nearest-repeat addressing (filter unverified in the observed capture). It applies no fog, alpha test, blending or lighting. Missing dual material descriptors are counted, not guessed. Every output is a diagnostic partial cohort, not a frame-equivalence claim or finished scene.

### Ordered one-shot capture

A private capture-log consumer validates the one-shot primary begin/end markers, exact trace sequence and draw indices, camera attribution, no rejected/overflow/foreign draws, and the final hook count. Old global-deduplicated traces are rejected as not frame-coherent. It prepares a private `NATIVE_TERRAIN_CAPTURE_V1` metadata fixture and a bounded stdin bundle containing the original immutable KVM resources in memory. The original assets are never saved/exported by the consumer. The new `--capture-validate-stdin <fixture> <unused-output>` mode validates every logged selected cluster/pass/LOD/list/type/count/origin against independently imported KVM asset bytes, with no GPU initialization. `--capture-ordinary-stdin` and `--capture-ordinary-texture-approx-stdin` submit observed records in order, preserving every captured camera change and asset/instance transition. They retain one renderer/resource per actual map, alias only strip metadata for distinct material list pairs, and batch consecutive records with identical asset and camera without reordering. The captured instance camera already includes its world transform: do not apply the instance placement again.

This validates coherent **selected descriptor submission metadata**, not visual game equivalence. Dual-layer descriptors are imported and checked but skipped in ordinary shading, reserved textures are skipped in explicit approximate texture mode, and actual fog, alpha/depth, lighting and sampler state remain unresolved. The private legacy-derived synthetic fixture exercises both real map resource imports and several camera records; it is not itself a coherent frame.

# Gradient command semantic contract

This directory defines an independent, minimal C++ value type for passing
gradient inputs. It is not integrated into the game and does not intercept,
decode, or invoke any legacy path.

`GradientCommand` carries four signed 32-bit upper color components, four
signed 32-bit lower color components, and two signed 32-bit vertical values.
The component and vertical values are preserved as supplied; the interface
does not calculate colors or geometry and does not impose a validity range.
The GPU gradient component accepts this exact type directly; it does not
declare a duplicate semantic-input structure or convert/copy it to another
public contract.

The semantic conventions are not established by this contract: component
ordering, color encoding/range, alpha meaning, coordinate origin/direction,
whether vertical bounds are inclusive, and behavior when `yBegin` exceeds
`yEnd` all remain unspecified. Consumers must not infer these conventions
from the type alone.

There is no queue or frame identity/order field. A caller that needs ordering
must establish it outside this value contract; no ordering semantics are
asserted here. This type is not integrated into the game or any PS2-facing
path.

Build and run the synthetic ABI/value-preservation test with:

```sh
cmake -S native/render_commands -B build/render-commands
cmake --build build/render-commands
ctest --test-dir build/render-commands --output-on-failure
```

The standalone GPU project adds this contract project as a subdirectory and
runs the same contract test alongside its synthetic framebuffer test:

```powershell
cmake -S native/field_gradient_gpu -B build/field-gradient-gpu -G Ninja
cmake --build build/field-gradient-gpu
ctest --test-dir build/field-gradient-gpu --output-on-failure
```

For MinGW, the contract-test executable statically links the toolchain C++
runtime; CTest does not require the toolchain DLL directory on `PATH`.

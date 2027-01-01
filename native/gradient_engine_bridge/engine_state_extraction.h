#pragma once

#include <cstdint>
#include <span>

#include "render_commands/gradient_command.h"

namespace gradient_engine_state {

// Snapshot of the native recompiler state at source-visible function entry.
// The RAM span is guest model memory, not packet/GS memory. The caller must
// keep every byte read by extractGradient stable and coherent for the complete
// call. A span provides neither locking nor snapshot/sequence consistency.
struct CallView {
    std::span<const std::uint8_t> ram;
    std::uint32_t pc;
    std::uint32_t returnAddress;
    std::uint32_t object;
    std::uint32_t enabledArgument;
    std::uint32_t gp;
};

enum class ExtractionError {
    none,
    wrongEntry,
    wrongCaller,
    wrongObject,
    disabledArgument,
    wrongGlobalPointer,
    truncatedObjectState,
    truncatedGateState,
    liveProducerDisabled,
};

// Reads only the source object words loaded by fn_00269608 at 0x269650,
// 0x269664-0x26969c, 0x2696a8, and 0x2696b0. It neither mutates RAM nor
// executes/replaces any original instruction or side effect.
ExtractionError extractGradient(
    const CallView& call,
    render_commands::GradientCommand& output) noexcept;

} // namespace gradient_engine_state

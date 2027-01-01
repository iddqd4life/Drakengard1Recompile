#include "engine_state_extraction.h"

#include <bit>
#include <cstddef>
#include <cstdint>

namespace gradient_engine_state {
namespace {
constexpr std::uint32_t EntryPc = 0x269608u;
constexpr std::uint32_t CallerPc = 0x19ffe4u;
constexpr std::uint32_t ObjectAddress = 0x486910u;
constexpr std::uint32_t EnabledArgument = 1u;
constexpr std::uint32_t GlobalPointer = 0x572c70u;
constexpr std::uint32_t ProducerFlagOffset = 0x2720u;
constexpr std::uint32_t ProducerFlagMask = 4u;
constexpr std::uint32_t ObjectExtent = 0x68u;

std::uint32_t loadU32(std::span<const std::uint8_t> ram, std::uint32_t address) noexcept {
    const auto i = static_cast<std::size_t>(address);
    return std::uint32_t(ram[i]) |
           (std::uint32_t(ram[i + 1]) << 8) |
           (std::uint32_t(ram[i + 2]) << 16) |
           (std::uint32_t(ram[i + 3]) << 24);
}

std::int32_t loadS32(std::span<const std::uint8_t> ram, std::uint32_t address) noexcept {
    return std::bit_cast<std::int32_t>(loadU32(ram, address));
}
} // namespace

ExtractionError extractGradient(
    const CallView& call,
    render_commands::GradientCommand& output) noexcept {
    if (call.pc != EntryPc) return ExtractionError::wrongEntry;
    if (call.returnAddress != CallerPc) return ExtractionError::wrongCaller;
    if (call.object != ObjectAddress) return ExtractionError::wrongObject;
    if (call.enabledArgument != EnabledArgument) return ExtractionError::disabledArgument;
    if (call.gp != GlobalPointer) return ExtractionError::wrongGlobalPointer;

    const std::uint64_t objectEnd = std::uint64_t(call.object) + ObjectExtent;
    const std::uint64_t flagAddress = std::uint64_t(call.gp) - ProducerFlagOffset;
    const std::uint64_t flagEnd = flagAddress + sizeof(std::uint32_t);
    if (objectEnd > call.ram.size()) return ExtractionError::truncatedObjectState;
    if (flagEnd > call.ram.size()) return ExtractionError::truncatedGateState;
    if ((loadU32(call.ram, static_cast<std::uint32_t>(flagAddress)) &
         ProducerFlagMask) == 0)
        return ExtractionError::liveProducerDisabled;

    // These are the exact signed words consumed by the original guest body.
    // Preserve them as semantic inputs; do no interpolation or geometry work.
    render_commands::GradientCommand extracted{
        .upperColor = {
            loadS32(call.ram, call.object + 0x10u),
            loadS32(call.ram, call.object + 0x14u),
            loadS32(call.ram, call.object + 0x18u),
            loadS32(call.ram, call.object + 0x1cu),
        },
        .lowerColor = {
            loadS32(call.ram, call.object + 0x30u),
            loadS32(call.ram, call.object + 0x34u),
            loadS32(call.ram, call.object + 0x38u),
            loadS32(call.ram, call.object + 0x3cu),
        },
        .yBegin = loadS32(call.ram, call.object + 0x54u),
        .yEnd = loadS32(call.ram, call.object + 0x64u),
    };
    output = extracted;
    return ExtractionError::none;
}

} // namespace gradient_engine_state

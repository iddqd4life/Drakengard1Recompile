#include "engine_state_extraction.h"
#include "runner/native_field_gradient.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <string_view>
#include <vector>

namespace {
constexpr std::uint32_t Object = 0x486910u;
constexpr std::uint32_t Gp = 0x572c70u;
constexpr std::uint32_t FlagAddress = Gp - 0x2720u;
constexpr std::size_t RamSize = 0x570554u;

void storeU32(std::vector<std::uint8_t>& ram, std::uint32_t address,
              std::uint32_t value) {
    for (unsigned i = 0; i != 4; ++i)
        ram[address + i] = std::uint8_t(value >> (i * 8));
}

void storeS32(std::vector<std::uint8_t>& ram, std::uint32_t address,
              std::int32_t value) {
    storeU32(ram, address, std::bit_cast<std::uint32_t>(value));
}

gradient_engine_state::CallView callView(
    std::span<const std::uint8_t> ram) {
    return {ram, 0x269608u, 0x19ffe4u, Object, 1u, Gp};
}

bool rejectedWithoutWrite(const gradient_engine_state::CallView& call,
                          gradient_engine_state::ExtractionError expected) {
    render_commands::GradientCommand output{
        .upperColor = {91, 92, 93, 94},
        .lowerColor = {81, 82, 83, 84},
        .yBegin = -71,
        .yEnd = 73,
    };
    const auto before = output;
    return gradient_engine_state::extractGradient(call, output) == expected &&
           output.upperColor == before.upperColor &&
           output.lowerColor == before.lowerColor &&
           output.yBegin == before.yBegin &&
           output.yEnd == before.yEnd;
}
} // namespace

int successCase() {
    std::vector<std::uint8_t> modelRam(RamSize);
    storeU32(modelRam, FlagAddress, 4u);
    constexpr std::array<std::int32_t, 4> upper{-1, 0x12345678, -300, 2048};
    constexpr std::array<std::int32_t, 4> lower{255, -2, 0x10203040, -4096};
    for (unsigned i = 0; i != 4; ++i) {
        storeS32(modelRam, Object + 0x10u + i * 4u, upper[i]);
        storeS32(modelRam, Object + 0x30u + i * 4u, lower[i]);
    }
    storeS32(modelRam, Object + 0x54u, -37);
    storeS32(modelRam, Object + 0x64u, 219);

    render_commands::GradientCommand output{};
    if (gradient_engine_state::extractGradient(callView(modelRam), output) !=
            gradient_engine_state::ExtractionError::none ||
        output.upperColor != upper || output.lowerColor != lower ||
        output.yBegin != -37 || output.yEnd != 219)
        return EXIT_FAILURE;

    // Differential oracle: this existing helper only reads and publishes the
    // ten signed words here. Do not call buildNativeFieldGradient (CPU geometry).
    drakengard::NativeFieldGradientInput reference{};
    const auto call = callView(modelRam);
    if (!drakengard::captureNativeFieldGradient(
            call.ram, call.pc, call.object, call.enabledArgument, reference) ||
        output.upperColor != reference.upper || output.lowerColor != reference.lower ||
        output.yBegin != reference.yBegin || output.yEnd != reference.yEnd)
        return EXIT_FAILURE;
    return EXIT_SUCCESS;
}

int identityAndGateCase() {
    std::vector<std::uint8_t> modelRam(RamSize);
    storeU32(modelRam, FlagAddress, 4u);
    auto bad = callView(modelRam);
    bad.pc++;
    if (!rejectedWithoutWrite(bad, gradient_engine_state::ExtractionError::wrongEntry))
        return EXIT_FAILURE;
    bad = callView(modelRam);
    bad.returnAddress++;
    if (!rejectedWithoutWrite(bad, gradient_engine_state::ExtractionError::wrongCaller))
        return EXIT_FAILURE;
    bad = callView(modelRam);
    bad.object++;
    if (!rejectedWithoutWrite(bad, gradient_engine_state::ExtractionError::wrongObject))
        return EXIT_FAILURE;
    bad = callView(modelRam);
    bad.enabledArgument = 0;
    if (!rejectedWithoutWrite(bad, gradient_engine_state::ExtractionError::disabledArgument))
        return EXIT_FAILURE;
    bad = callView(modelRam);
    bad.gp++;
    if (!rejectedWithoutWrite(bad, gradient_engine_state::ExtractionError::wrongGlobalPointer))
        return EXIT_FAILURE;
    storeU32(modelRam, FlagAddress, 0u);
    if (!rejectedWithoutWrite(callView(modelRam),
                              gradient_engine_state::ExtractionError::liveProducerDisabled))
        return EXIT_FAILURE;
    return EXIT_SUCCESS;
}

int boundsCase() {
    std::vector<std::uint8_t> modelRam(RamSize);
    storeU32(modelRam, FlagAddress, 4u);
    auto call = callView(modelRam);
    call.ram = std::span<const std::uint8_t>(modelRam.data(), FlagAddress + 3u);
    if (!rejectedWithoutWrite(call, gradient_engine_state::ExtractionError::truncatedGateState))
        return EXIT_FAILURE;
    // This span ends one byte before object+0x68. Gate state is also outside
    // this short span, but the object-range check must reject it distinctly.
    call.ram = std::span<const std::uint8_t>(modelRam.data(), Object + 0x68u - 1u);
    if (!rejectedWithoutWrite(call,
                              gradient_engine_state::ExtractionError::truncatedObjectState))
        return EXIT_FAILURE;
    return EXIT_SUCCESS;
}

int main(int argc, char** argv) {
    if (argc != 2) return EXIT_FAILURE;
    if (std::string_view(argv[1]) == "success") return successCase();
    if (std::string_view(argv[1]) == "identity-gate") return identityAndGateCase();
    if (std::string_view(argv[1]) == "bounds") return boundsCase();
    return EXIT_FAILURE;
}

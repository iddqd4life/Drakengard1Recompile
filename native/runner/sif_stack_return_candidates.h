#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace drakengard {
struct EeCodeRange {
    uint32_t begin{}, end{};
};

struct EeStackReturnCandidate {
    uint32_t stackOffset{}, returnPc{};
};

// Read-only PT_LOAD/PF_X range from the local boot ELF; do not ship the ELF.
inline constexpr EeCodeRange DrakengardBootExecutableRange{0x00120000u, 0x00345a18u};

struct EeCdvdStopFields {
    bool callerField38Valid{}, callerStateValid{}, streamStateValid{};
    uint32_t callerField38{}, callerState{}, streamState{};
};

inline EeCdvdStopFields readEeCdvdStopFields(const uint8_t* eeRam, size_t eeRamSize) {
    EeCdvdStopFields fields{};
    if (!eeRam) return fields;
    const auto readWord = [eeRam, eeRamSize](uint32_t address, uint32_t& value) {
        if ((address & 3u) || address > eeRamSize || 4 > eeRamSize - address) return false;
        value = uint32_t(eeRam[address]) | uint32_t(eeRam[address + 1]) << 8 |
                uint32_t(eeRam[address + 2]) << 16 | uint32_t(eeRam[address + 3]) << 24;
        return true;
    };
    fields.callerField38Valid = readWord(0x00345c48u, fields.callerField38);
    fields.callerStateValid = readWord(0x003465b4u, fields.callerState);
    fields.streamStateValid = readWord(0x0048ff00u, fields.streamState);
    return fields;
}

inline bool isEeCdvdStreamStatRequest(uint32_t sid, uint32_t function,
                                      std::span<const uint8_t> arguments) {
    return sid == 0x80000595u && function == 9 && arguments.size() == 20 &&
           arguments[12] == 6 && arguments[13] == 0 &&
           arguments[14] == 0 && arguments[15] == 0;
}

inline size_t findEeStackReturnCandidates(
    std::span<const uint8_t> eeRam, uint32_t stackPointer,
    std::span<const EeCodeRange> executableRanges,
    std::span<EeStackReturnCandidate> output) {
    if (output.empty() || (stackPointer & 3u)) return 0;

    uint32_t stackPhysical{};
    if (stackPointer < eeRam.size()) {
        stackPhysical = stackPointer;
    } else if ((stackPointer >= 0x20000000u && stackPointer < 0x40000000u) ||
               (stackPointer >= 0x80000000u && stackPointer < 0xc0000000u)) {
        stackPhysical = stackPointer & 0x1fffffffu;
    } else {
        return 0;
    }
    if (stackPhysical > eeRam.size() || 4 > eeRam.size() - stackPhysical) return 0;

    const size_t scanBytes = std::min<size_t>(512, eeRam.size() - stackPhysical);
    const size_t alignedBytes = scanBytes & ~size_t{3};
    size_t found{};
    for (size_t offset = 0; offset < alignedBytes && found < output.size(); offset += 4) {
        const uint32_t returnPc =
            uint32_t(eeRam[stackPhysical + offset]) |
            uint32_t(eeRam[stackPhysical + offset + 1]) << 8 |
            uint32_t(eeRam[stackPhysical + offset + 2]) << 16 |
            uint32_t(eeRam[stackPhysical + offset + 3]) << 24;
        if ((returnPc & 3u) || returnPc < 8) continue;

        const uint32_t callPc = returnPc - 8;
        const bool executable = std::any_of(executableRanges.begin(), executableRanges.end(),
            [callPc, returnPc](const EeCodeRange& range) {
                return callPc >= range.begin && returnPc < range.end &&
                       uint64_t(callPc) + 4 <= range.end;
            });
        if (!executable || callPc > eeRam.size() || 4 > eeRam.size() - callPc) continue;

        const uint32_t instruction =
            uint32_t(eeRam[callPc]) | uint32_t(eeRam[callPc + 1]) << 8 |
            uint32_t(eeRam[callPc + 2]) << 16 | uint32_t(eeRam[callPc + 3]) << 24;
        const uint32_t opcode = instruction >> 26;
        const bool jalr = opcode == 0 && (instruction & 0x3fu) == 9 &&
                          ((instruction >> 11) & 0x1fu) == 31;
        if (opcode != 3 && !jalr) continue;
        output[found++] = {static_cast<uint32_t>(offset), returnPc};
    }
    return found;
}
}

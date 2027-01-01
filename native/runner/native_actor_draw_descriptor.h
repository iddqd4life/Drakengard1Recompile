#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace drakengard {
// Diagnostic boundary at fn_29DC28's call to fn_2983E8, PAL RU 1.01.
// Guest addresses are temporary observations, not persistent resource IDs.
struct NativeActorDrawHook {
    uint32_t pc{}, stack{}, resource{}, bankField{}, selectorOffset{}, ordinal{};
};
struct NativeActorDrawDescriptor {
    uint32_t caller{}, resource{}, bankOffset{}, bank{}, selectedIndex{}, groupIndex{}, groupCount{};
    uint32_t mesh{}, meshFlags{}, group{}, pose{}, textureArchive{};
    uint32_t lightMatrix{}, colorMatrix{};
    std::array<uint32_t, 4> groupStreams{}; // descriptor offsets +8,+4,+0xc,+0x10
};

// Verifies original table resolution and stack descriptor aliases. Does not
// interpret mesh flags, material topology, or infer the number of actor parts.
inline bool decodeNativeActorDraw(std::span<const uint8_t> ram,
                                  const NativeActorDrawHook& state,
                                  NativeActorDrawDescriptor& result) noexcept {
    const auto range = [&](uint64_t at, size_t count) {
        return at <= ram.size() && count <= ram.size() - size_t(at);
    };
    const auto word = [&](uint64_t at, uint32_t& v) {
        if (!range(at, 4)) return false;
        v = uint32_t(ram[size_t(at)]) | (uint32_t(ram[size_t(at)+1]) << 8) |
            (uint32_t(ram[size_t(at)+2]) << 16) | (uint32_t(ram[size_t(at)+3]) << 24);
        return true;
    };
    const auto checkedWord = [&](uint64_t at, uint32_t& v) {
        return word(at, v) && v >= 0x10000u && range(v, 4);
    };
    if (state.pc != 0x29e214 || !state.ordinal || state.selectorOffset % 16 ||
        !range(state.stack, 0x200) || state.resource < 0x10000u || !range(state.resource, 0x194) ||
        state.bankField < state.resource ||
        state.bankField - state.resource != 0x88u &&
        state.bankField - state.resource != 0x90u &&
        state.bankField - state.resource != 0x98u) return false;
    NativeActorDrawDescriptor d{};
    d.resource = state.resource;
    d.bankOffset = state.bankField - state.resource;
    d.selectedIndex = state.selectorOffset / 16;
    d.groupIndex = state.ordinal - 1;
    // The first two selector banks represent exactly 0x80 possible values.
    if (d.bankOffset != 0x98u && d.selectedIndex >= 0x80u) return false;
    uint32_t relative{}, meshMagic{}, stackMesh{}, alias{}, groupHeader{};
    if (!word(uint64_t(state.stack) + 0x1f8, d.caller) ||
        !checkedWord(state.bankField, d.bank) ||
        !word(uint64_t(d.bank) + 0x14, relative) ||
        !checkedWord(uint64_t(d.bank) + relative + state.selectorOffset, d.mesh) ||
        !word(d.mesh, meshMagic) || meshMagic != 0x67465343u ||
        !word(uint64_t(d.mesh) + 4, groupHeader) ||
        !word(uint64_t(d.mesh) + 8, d.meshFlags)) return false;
    d.groupCount = groupHeader & 0xffffu;
    if (d.groupIndex >= d.groupCount ||
        !word(uint64_t(d.mesh) + 0x30 + uint64_t(d.groupIndex)*4u, relative)) return false;
    const uint64_t group = uint64_t(d.mesh) + relative;
    if (group > UINT32_MAX || !range(group, 0x14)) return false;
    d.group = uint32_t(group);
    if (!word(uint64_t(state.stack) + 0x14, stackMesh) || stackMesh != d.mesh ||
        !word(uint64_t(state.stack) + 0x18, alias) || alias != d.mesh ||
        !word(uint64_t(state.stack) + 0x1c, alias) || alias != d.group ||
        !word(uint64_t(state.stack) + 0x20, alias) || alias != d.group) return false;
    constexpr std::array<uint32_t, 4> descriptorOffsets{8,4,0xc,0x10};
    for (size_t i = 0; i < descriptorOffsets.size(); ++i) {
        if (!word(uint64_t(d.group) + descriptorOffsets[i], relative)) return false;
        const uint64_t stream = uint64_t(d.mesh) + relative;
        const uint64_t stackSlot = uint64_t(state.stack) + 0x24 + i*8;
        if (stream > UINT32_MAX || !range(stream, 1) ||
            !word(stackSlot, alias) || alias != stream ||
            !word(stackSlot + 4, alias) || alias != stream) return false;
        d.groupStreams[i] = uint32_t(stream);
    }
    if (!word(uint64_t(state.stack) + 0x190, d.pose) ||
        (d.pose && !range(d.pose, 64)) ||
        !word(uint64_t(state.resource) + 0xa8, d.textureArchive) ||
        (d.textureArchive && !range(d.textureArchive, 4)) ||
        !word(uint64_t(state.stack) + 0x198, d.lightMatrix) ||
        d.lightMatrix != uint64_t(state.resource) + 0x100 ||
        !word(uint64_t(state.stack) + 0x19c, d.colorMatrix) ||
        d.colorMatrix != uint64_t(state.resource) + 0x140) return false;
    result = d;
    return true;
}
} // namespace drakengard


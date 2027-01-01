#include "../runner/native_sprite_direct.h"

#include <cassert>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

namespace {
using namespace drakengard;

void checkPackedAxisAdmissionMatchesLegacyInterval() {
    for (int32_t origin = -3000; origin <= 3000; ++origin) {
        for (int64_t edge : {int64_t(1), int64_t(16), int64_t(32), int64_t(4096)}) {
            const int64_t legacy = int64_t(origin) + edge;
            const bool oldAccepts = legacy >= -1728 && legacy <= 2367;
            assert(nativeSpritePackedAxisAdmitted(origin, edge, -1728, 2367) == oldAccepts);
        }
    }
    assert(nativeSpritePackedAxisAdmitted(-1729, 1, -1728, 2367));
    assert(!nativeSpritePackedAxisAdmitted(-1730, 1, -1728, 2367));
    assert(nativeSpritePackedAxisAdmitted(2366, 1, -1728, 2367));
    assert(!nativeSpritePackedAxisAdmitted(2367, 1, -1728, 2367));
    assert(nativeSpritePackedAxisAdmitted(-1728, 0, -1728, 2367));
    assert(!nativeSpritePackedAxisAdmitted(-1729, 0, -1728, 2367));
    assert(nativeSpritePackedAxisAdmitted(2367, 0, -1728, 2367));
    assert(!nativeSpritePackedAxisAdmitted(2368, 0, -1728, 2367));
    assert(nativeSpritePackedAxisAdmitted(-5824, 4096, -1728, 2367));
    assert(!nativeSpritePackedAxisAdmitted(-5825, 4096, -1728, 2367));
    assert(nativeSpritePackedAxisAdmitted(-1729, 4096, -1728, 2367));
    assert(!nativeSpritePackedAxisAdmitted(-1728, 4096, -1728, 2367));
    assert(!nativeSpritePackedAxisAdmitted(0, INT64_MIN, -1728, 2367));
    assert(!nativeSpritePackedAxisAdmitted(INT32_MIN, INT64_MAX, -1728, 2367));
    assert(!nativeSpritePackedAxisAdmitted(INT32_MAX, INT64_MAX, -1728, 2367));
}

void checkPlanMarksOnlyDeadReturnRegisters() {
    const NativeSpriteDirectPlan retired{0x212c5cu, 0x212eacu, 0x2a9d90u, 0, 0, true};
    const NativeSpriteDirectPlan ordinary{0x2b60bcu, 0x2b6b84u, 0x2a974cu, 1, 2, false};
    assert(retired.returnRegistersUnused);
    assert(!ordinary.returnRegistersUnused);
    assert(retired.v0 == 0 && retired.v1 == 0);
    assert(ordinary.v0 == 1 && ordinary.v1 == 2);
}

void write32(std::vector<uint8_t>& ram, uint32_t address, uint32_t value) {
    for (unsigned i = 0; i != 4; ++i) ram[address + i] = uint8_t(value >> (i * 8));
}

void write16(std::vector<uint8_t>& ram, uint32_t address, uint16_t value) {
    ram[address] = uint8_t(value);
    ram[address + 1] = uint8_t(value >> 8);
}

void checkExactCallerPlanPreservesSemanticAdmission() {
    constexpr uint32_t builder = 0x4f94f0u;
    constexpr uint32_t texture = 0x60000u;
    constexpr uint32_t start = 0x70000u;
    constexpr uint32_t sp = 0x80000u;
    std::vector<uint8_t> ram(0x2000000u);
    write32(ram, 0x4f9254u, start);
    write32(ram, builder, start);
    write32(ram, builder + 4, start + 16);
    write32(ram, builder + 8, start);
    write32(ram, builder + 12, 1);
    write32(ram, texture, 0x4d495a77u);
    write16(ram, texture + 0x2c, 16);
    write16(ram, texture + 0x2e, 16);
    write32(ram, texture + 0x34, 128);
    write32(ram, texture + 0x48, 0x1e0);
    write32(ram, texture + 0x4c, 64);
    const uint64_t tex0 = uint64_t(20) << 20;
    for (unsigned i = 0; i != 8; ++i) ram[texture + 0x38 + i] = uint8_t(tex0 >> (i * 8));
    write32(ram, sp, 128); // blue
    write32(ram, sp + 8, 0xffffffffu); // width: native texture width
    write32(ram, sp + 16, 0xffffffffu); // height: native texture height
    write32(ram, sp + 24, 0);
    write32(ram, sp + 32, 0);
    write32(ram, sp + 40, 0xffffffffu); // source width
    write32(ram, sp + 48, 0xffffffffu); // source height
    write32(ram, sp + 56, 0xffffffffu);
    write32(ram, sp + 64, 1);
    write32(ram, sp + 0xa0, 0x212eacu);

    std::array<uint32_t, 32> regs{};
    regs[4] = 0x50000u;
    regs[5] = builder;
    regs[6] = 0;
    regs[7] = 0;
    regs[8] = 0xffffu;
    regs[9] = 128;
    regs[10] = regs[11] = 128;
    regs[29] = sp;
    regs[31] = 0x2a9f6cu;
    write32(ram, regs[4], texture);

    auto word = [&](uint32_t address, uint32_t& value) {
        if (!nativeHudRange(address, 4, ram.size())) return false;
        value = nativeHudU32(ram, address);
        return true;
    };
    NativeHudRectArgs args{};
    NativeHudTexture parsed{};
    assert(nativeHudOuterCaller(regs, word) == 0x212eacu);
    assert(captureNativeHudRectArgs(regs, word, args));
    assert(readNativeHudGuestTexture(ram, args.zimAddress, parsed));

    auto plan = prepareNativeSpriteDirect(ram, 0x2a9754u, regs, 0.f, 1.f);
    assert(plan && plan->owner == 0x212c5cu && plan->caller == 0x212eacu);
    assert(plan->returnPc == 0x2a9d90u && plan->returnRegistersUnused);

    // Same exact caller must still fail closed on invalid source semantics
    // and on either original packed-coordinate boundary.
    regs[8] = 0;
    assert(!prepareNativeSpriteDirect(ram, 0x2a9754u, regs, 0.f, 1.f));
    regs[8] = 0xffffu;
    regs[6] = 2367;
    assert(!prepareNativeSpriteDirect(ram, 0x2a9754u, regs, 0.f, 1.f));
    regs[6] = 0;
    regs[7] = -1817;
    assert(!prepareNativeSpriteDirect(ram, 0x2a9754u, regs, 0.f, 1.f));
}
} // namespace

int main() {
    checkPackedAxisAdmissionMatchesLegacyInterval();
    checkPlanMarksOnlyDeadReturnRegisters();
    checkExactCallerPlanPreservesSemanticAdmission();
}

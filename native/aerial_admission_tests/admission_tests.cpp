#include "../runner/native_aerial_effect_full_source.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <vector>

namespace {
using namespace drakengard;

constexpr uint32_t guestAddress = 0x30000;
constexpr uint32_t stackAddress = 0x20000;
constexpr uint32_t objectAddress = 0x18000;
constexpr uint32_t descriptorAddress = objectAddress + 0x10;

struct SyntheticAerialMemory {
    std::vector<uint8_t> bytes = std::vector<uint8_t>(0x510000);

    void u16(uint32_t address, uint16_t value) {
        bytes.at(address) = uint8_t(value);
        bytes.at(address + 1) = uint8_t(value >> 8);
    }

    void u32(uint32_t address, uint32_t value) {
        for (unsigned i = 0; i < 4; ++i) bytes.at(address + i) = uint8_t(value >> (8 * i));
    }

    void initialize(int32_t dx, int32_t dy) {
        u32(stackAddress + 0x158, 0x2115ec);
        u32(stackAddress + 0x140, descriptorAddress);
        u32(stackAddress + 0x128, objectAddress);
        u32(descriptorAddress, guestAddress);
        u32(stackAddress + 0x50, uint32_t((0x800 - dx) * 16));
        u32(stackAddress + 0x54, uint32_t((0x800 - dy) * 16));

        u32(guestAddress, 0x4d495a77); // synthetic wZIM magic
        u32(guestAddress + 0x10, 0x20);
        u16(guestAddress + 0x24, 1);
        u16(guestAddress + 0x2c, 128);
        u16(guestAddress + 0x2e, 56);
        u32(guestAddress + 0x34, 7168);
        u64(guestAddress + 0x38, uint64_t(19) << 20); // indexed 8-bit PSM
        u32(guestAddress + 0x48, 0x1d60);
        u32(guestAddress + 0x4c, 1024);

        u32(0x4f9250, 0x4c0000);
        u32(0x4f9254, 0x4e2000);
        u32(0x4f9494, 0x4c0000);
    }

    void u64(uint32_t address, uint64_t value) {
        u32(address, uint32_t(value));
        u32(address + 4, uint32_t(value >> 32));
    }
};

int32_t aerialSpriteY(int32_t top, int32_t bottom) {
    return (top + bottom) / 32 - 0x710;
}

void checkAdmittedBounds() {
    // bbox admission bounds each endpoint to [32, 65503]. The actual bbox is
    // ordered and has bounded extent, but relaxing those relations only widens
    // the possible center: (32+32)/32-0x710 == -1806 and
    // (65503+65503)/32-0x710 == 2285.
    constexpr std::array<int32_t, 4> coords{32, 65503, 32, 65503};
    constexpr float maxAngle = std::bit_cast<float>(0x43490f80u);
    constexpr std::array<float, 13> angles{
        0.f, -0.f, 0.1f, -0.1f, 0.7853982f, -0.7853982f,
        1.5707964f, -1.5707964f, 3.1415927f, -3.1415927f,
        100.f, -100.f, maxAngle
    };

    int32_t minY = std::numeric_limits<int32_t>::max();
    int32_t maxY = std::numeric_limits<int32_t>::min();
    for (const int32_t top : coords) {
        for (const int32_t bottom : coords) {
            const int32_t y = aerialSpriteY(top, bottom);
            minY = std::min(minY, y);
            maxY = std::max(maxY, y);
            for (const float angle : angles) {
                const bool admitted = nativeSpriteExactCornersAdmitted(
                    0, y, 64, 128, -32, -64, 1.f, 1.f, angle, true);
                assert(admitted);
                const auto corners = nativeSpriteExactCorners(
                    0, y, 64, 128, -32, -64, 1.f, 1.f, angle, true);
                assert(corners);
                assert(corners->y[3] >= -32768.f && corners->y[3] <= 32767.f);
                // For corner 3, x/y offsets and unit scale make dx=32, dy=64.
                // On admitted angles the reduced-angle kernels have
                // |sin|,|cos|<2, so |rotated dy| <= 2*(32+64)=192.
                // Thus the full scalar bound is 2285+192=2477, well inside
                // int16; it is independent of angle sign and endpoint choice.
                assert(std::abs(int64_t(y)) + 192 <= 32767);
            }
        }
    }

    assert(minY == -1806);
    assert(maxY == 2285);
}

void checkRejectsInvalidScalarsAndAngles() {
    constexpr float maxAngle = std::bit_cast<float>(0x43490f80u);
    assert(nativeSpriteExactCornersAdmitted(0, 0, 64, 128, -32, -64, 1.f, 1.f, maxAngle, true));
    assert(nativeSpriteExactCornersAdmitted(0, 0, 64, 128, -32, -64, 1.f, 1.f, -maxAngle, true));
    assert(!nativeSpriteExactCornersAdmitted(0, 0, 64, 128, -32, -64, 1.f, 1.f,
                                              std::nextafter(maxAngle, INFINITY), true));
    assert(!nativeSpriteExactCornersAdmitted(0, 0, 64, 128, -32, -64, 1.f, 1.f,
                                              std::numeric_limits<float>::infinity(), true));
    assert(!nativeSpriteExactCornersAdmitted(0, 0, 64, 128, -32, -64, 1.f, 1.f,
                                              std::numeric_limits<float>::quiet_NaN(), true));
    assert(!nativeSpriteExactCornersAdmitted(0, 0, 0, 128, -32, -64, 1.f, 1.f, 0.f, true));
    assert(!nativeSpriteExactCornersAdmitted(0, 0, 64, 128, -65536, -64, 1.f, 1.f, 0.f, true));
    assert(!nativeSpriteExactCornersAdmitted(0, 0, 64, 128, -32, -64, 65.f, 1.f, 0.f, true));
}

void checkActualPrepareWithSyntheticSource() {
    constexpr float maxAngle = std::bit_cast<float>(0x43490f80u);
    struct Case {
        AerialQ4 bbox;
        int32_t halfW;
        int32_t halfH;
    };
    // Both boxes touch the crop's inclusive lower/upper edges. The large case
    // exercises the largest half extents that still fit NativeAerialSourceCapture.
    constexpr std::array<Case, 3> cases{{
        {{0x6c00, 0x7100, 0x6c60, 0x7160}, 48, 48},
        {{0x6c10, 0x89f0, 0x93f0, 0x8ef0}, 0x13f0, 0x280},
        {{0x6c00, 0x7100, 0x6c60, 0x7600}, 48, 0x280},
    }};
    struct DistanceCase {
        int32_t dx, dy;
        float returnF0;
        uint32_t alpha;
        bool condition;
    };
    constexpr std::array<DistanceCase, 3> distances{{
        {0, 0, 1.f, 128, false},
        {115, 0, 0.75f, 96, false},
        {32767, 0, 0.f, 0, true},
    }};
    constexpr std::array<float, 5> angles{
        0.f, maxAngle, -maxAngle, 1.5707964f, -1.5707964f
    };

    for (const auto& test : cases) {
        for (const float angle : angles) {
            for (const auto& distance : distances) {
                SyntheticAerialMemory memory;
                memory.initialize(distance.dx, distance.dy);
                for (unsigned i = 0; i < 4; ++i) {
                    memory.u32(stackAddress + 0xd0 + i * 4,
                               uint32_t(test.bbox[i]));
                }
                memory.u32(stackAddress + 0xc4, 128);
                memory.u32(stackAddress + 0xc8, 96);
                memory.u32(stackAddress + 0xcc, 64);
                memory.u32(stackAddress + 0xc0, 255);

                const auto source = prepareNativeAerialFullSource(
                    memory.bytes, 1, 0x1cbe40, stackAddress, descriptorAddress,
                    test.halfW, test.halfH, angle);
                if (!source) {
                    std::fprintf(stderr, "synthetic prepare rejected bbox=%d,%d,%d,%d half=%d,%d angle=%g dx=%d dy=%d\n",
                                 test.bbox[0], test.bbox[1], test.bbox[2], test.bbox[3],
                                 test.halfW, test.halfH, angle, distance.dx, distance.dy);
                }
                assert(source);
                assert(source->plan);
                assert(source->returnF0 == distance.returnF0);
                assert(source->alpha == distance.alpha);
                assert(source->condition == distance.condition);
            }
        }
    }

    SyntheticAerialMemory memory;
    memory.initialize(0, 0);
    const auto& bbox = cases[0].bbox;
    for (unsigned i = 0; i < 4; ++i) {
        memory.u32(stackAddress + 0xd0 + i * 4, uint32_t(bbox[i]));
    }
    memory.u32(stackAddress + 0xc4, 128);
    memory.u32(stackAddress + 0xc8, 96);
    memory.u32(stackAddress + 0xcc, 64);
    memory.u32(stackAddress + 0xc0, 255);
    assert(!prepareNativeAerialFullSource(
        memory.bytes, 1, 0x1cbe40, stackAddress, descriptorAddress,
        cases[0].halfW, cases[0].halfH, std::nextafter(maxAngle, INFINITY)));
}
} // namespace

int main() {
    checkAdmittedBounds();
    checkRejectsInvalidScalarsAndAngles();
    checkActualPrepareWithSyntheticSource();
}

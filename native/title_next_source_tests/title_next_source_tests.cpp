#include "../runner/native_logo_direct.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {
using namespace drakengard;

constexpr uint32_t object = 0x504b40u;
constexpr uint32_t memorySize = 0x2000000u;

void require(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::abort();
    }
}

void write32(std::vector<uint8_t>& ram, uint32_t address, uint32_t value) {
    for (unsigned i = 0; i != 4; ++i)
        ram[address + i] = uint8_t(value >> (i * 8));
}

void checkPhase0LogoSourceAdmissionIsNarrowAndFailClosed() {
    std::vector<uint8_t> ram(memorySize);
    ram[object + 0x10] = 0;
    ram[object + 0x12] = 1; // signed positive phase-0 counter
    write32(ram, object + 0x194, 0x60000u); // initialized title-pack resource

    require(nativeLogoSourceActive(ram, 0x2e1604u, 0x2e4f24u, object),
            "exact phase-0 dispatcher call should be admitted");

    require(!nativeLogoSourceActive(ram, 0x2e190cu, 0x2e4f2cu, object),
            "phase-1 producer must not alias the phase-0 logo source");
    require(!nativeLogoSourceActive(ram, 0x2e1604u, 0x2e4f2cu, object),
            "wrong dispatcher return address must reject");
    require(!nativeLogoSourceActive(ram, 0x2e1604u, 0x2e4f24u, object + 4),
            "wrong object identity must reject");

    ram[object + 0x10] = 1;
    require(!nativeLogoSourceActive(ram, 0x2e1604u, 0x2e4f24u, object),
            "nonzero phase must reject");
    ram[object + 0x10] = 0;

    ram[object + 0x12] = 0;
    require(!nativeLogoSourceActive(ram, 0x2e1604u, 0x2e4f24u, object),
            "zero phase-0 counter must reject");
    ram[object + 0x12] = 0xff; // signed -1, not positive
    require(!nativeLogoSourceActive(ram, 0x2e1604u, 0x2e4f24u, object),
            "negative signed phase-0 counter must reject");
    ram[object + 0x12] = 1;

    write32(ram, object + 0x194, 0);
    require(!nativeLogoSourceActive(ram, 0x2e1604u, 0x2e4f24u, object),
            "uninitialized resource pointer must reject");

    require(!nativeLogoSourceActive(ram, 0x2e1604u, 0x2e4f24u,
                                    memorySize - 0x80u),
            "out-of-range object tail must reject before reads");
}
} // namespace

int main() {
    checkPhase0LogoSourceAdmissionIsNarrowAndFailClosed();
}

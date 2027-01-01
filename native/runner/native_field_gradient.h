#pragma once
#include <array>
#include <bit>
#include <cstdint>
#include <span>

namespace drakengard {
// Semantic screen-space gradient from fn269608 (PAL, Chapter 1). The
// producer is called late from fn19fe90 after 141424, conditional on GP
// -0x2720 bit4. The overlay has no texture/depth write; source alpha /128.
struct NativeFieldGradientInput {
    std::array<int32_t,4> upper{}, lower{};
    int32_t yBegin{}, yEnd{};
};

// Read the actual CPU effect parameters, not GS command memory. The object
// is mutable and ELF defaults are not render values; never infer its values
// from an earlier frame. A different/disabled call is deliberately rejected.
inline bool captureNativeFieldGradient(std::span<const uint8_t> ram,uint32_t pc,
                                        uint32_t object,uint32_t enabled,
                                        NativeFieldGradientInput& output) noexcept {
    if(pc!=0x269608u || object!=0x486910u || !enabled ||
       object>ram.size() || 0x68u>ram.size()-object)return false;
    const auto signedWord=[&](size_t rel) {
        const auto i=size_t(object)+rel;
        return std::bit_cast<int32_t>(uint32_t(ram[i])|uint32_t(ram[i+1])<<8|
                                     uint32_t(ram[i+2])<<16|uint32_t(ram[i+3])<<24);
    };
    NativeFieldGradientInput result;
    for(size_t i=0;i<4;++i) {
        result.upper[i]=signedWord(0x10+i*4);
        result.lower[i]=signedWord(0x30+i*4);
    }
    result.yBegin=signedWord(0x54);result.yEnd=signedWord(0x64);
    output=result;return true;
}
} // namespace drakengard

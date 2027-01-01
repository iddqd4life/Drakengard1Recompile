#pragma once
#include <algorithm>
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
struct NativeFieldGradientVertex {
    int32_t x{},y{};
    std::array<uint8_t,4> rgba{};
};
using NativeFieldGradientQuad=std::array<NativeFieldGradientVertex,4>;
using NativeFieldGradientQuads=std::array<NativeFieldGradientQuad,40>;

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

// Original producer uses CVT.W.S on 0.25*(end-start), EE truncation toward
// zero, then integer row*step + start; color clamp in fn26a2b8. Bounds here
// deliberately limit this implementation to normal screen-space gradients,
// where quarter-step float and signed integer division agree exactly.
inline bool buildNativeFieldGradient(const NativeFieldGradientInput& input,
                                     NativeFieldGradientQuads& output) noexcept {
    if(input.yBegin < -1024 || input.yBegin > 1024 || input.yEnd < -1024 || input.yEnd > 1024 ||
       input.yEnd<=input.yBegin)return false;
    for(size_t i=0;i<4;++i) if(input.upper[i]<-4096 || input.upper[i]>4096 ||
                               input.lower[i]<-4096 || input.lower[i]>4096)return false;
    const int32_t step=(input.yEnd-input.yBegin)/4;
    if(!step)return false;
    std::array<std::array<uint8_t,4>,5> levels{};
    for(int32_t row=0;row<5;++row) for(size_t c=0;c<4;++c)
        levels[row][c]=uint8_t(std::clamp(input.upper[c]+row*((input.lower[c]-input.upper[c])/4),0,255));
    NativeFieldGradientQuads quads{};
    size_t index=0;
    for(int32_t column=0;column<10;++column)for(int32_t row=0;row<4;++row) {
        const int32_t x=column*64,y=input.yBegin+row*step;
        quads[index++]={NativeFieldGradientVertex{x,y,levels[row]},
                        NativeFieldGradientVertex{x+64,y,levels[row]},
                        NativeFieldGradientVertex{x,y+step,levels[row+1]},
                        NativeFieldGradientVertex{x+64,y+step,levels[row+1]}};
    }
    output=quads;return true;
}
} // namespace drakengard

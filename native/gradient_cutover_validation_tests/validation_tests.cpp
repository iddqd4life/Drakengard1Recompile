#include "native_gradient_cutover.h"

#include <array>
#include <cstdint>
#include <iostream>
#include <vector>

namespace {
using namespace drakengard;

void put32(std::vector<uint8_t>& ram,uint32_t address,uint32_t value) {
    for(unsigned i=0;i<4;++i)ram[address+i]=uint8_t(value>>(i*8));
}

void putSigned(std::vector<uint8_t>& ram,uint32_t address,int32_t value) {
    put32(ram,address,uint32_t(value));
}

void setInput(std::vector<uint8_t>& ram,const NativeFieldGradientInput& input) {
    for(size_t i=0;i<4;++i) {
        putSigned(ram,0x486910u+0x10u+uint32_t(i*4),input.upper[i]);
        putSigned(ram,0x486910u+0x30u+uint32_t(i*4),input.lower[i]);
    }
    putSigned(ram,0x486910u+0x54u,input.yBegin);
    putSigned(ram,0x486910u+0x64u,input.yEnd);
}

std::vector<uint8_t> makeRam(const NativeFieldGradientInput& input) {
    std::vector<uint8_t> ram(0x2000000);
    ram[0x570550]=4;
    put32(ram,0x4f9250,0x1000);
    put32(ram,0x4f9254,0x2040);
    put32(ram,0x4f94b8,0x1000+152*16);
    setInput(ram,input);
    return ram;
}

bool oldBuilderAcceptance(const NativeFieldGradientInput& input) {
    if(input.yBegin < -1024 || input.yBegin > 1024 ||
       input.yEnd < -1024 || input.yEnd > 1024 || input.yEnd<=input.yBegin)return false;
    for(size_t i=0;i<4;++i)
        if(input.upper[i]<-4096 || input.upper[i]>4096 ||
           input.lower[i]<-4096 || input.lower[i]>4096)return false;
    return (input.yEnd-input.yBegin)/4!=0;
}

bool require(bool condition,const char* message) {
    if(condition)return true;
    std::cerr<<message<<'\n';
    return false;
}

bool scalarAcceptanceMatchesOldBuilder() {
    constexpr std::array<int32_t,9> ys{-1025,-1024,-1000,-1,0,1,1024,1025,2048};
    constexpr std::array<int32_t,8> colors{-4097,-4096,-1,0,255,256,4096,4097};
    for(int32_t begin:ys)for(int32_t end:ys) {
        NativeFieldGradientInput input{};
        input.yBegin=begin;input.yEnd=end;
        if(validNativeFieldGradientInput(input)!=oldBuilderAcceptance(input))return false;
    }
    for(int32_t upper:colors)for(int32_t lower:colors) {
        NativeFieldGradientInput input{};
        input.upper.fill(upper);input.lower.fill(lower);
        input.yBegin=-3;input.yEnd=1;
        if(validNativeFieldGradientInput(input)!=oldBuilderAcceptance(input))return false;
    }
    return true;
}

bool preflightBoundaries() {
    NativeFieldGradientInput input{};
    input.yBegin=-1024;input.yEnd=-1020;
    input.upper.fill(-4096);input.lower.fill(4096);
    auto ram=makeRam(input);
    if(!require(bool(prepareNativeGradientRetirement(ram,1,0x269608,0x19ffe4,
                     0x486910,1,0x572c70)),"valid scalar boundary rejected"))return false;

    input.yBegin=0;input.yEnd=3;
    ram=makeRam(input);
    if(!require(!prepareNativeGradientRetirement(ram,1,0x269608,0x19ffe4,
                     0x486910,1,0x572c70),"sub-quarter vertical span accepted"))return false;

    input.yBegin=-1024;input.yEnd=-1020;input.upper[2]=4097;
    ram=makeRam(input);
    return require(!prepareNativeGradientRetirement(ram,1,0x269608,0x19ffe4,
                   0x486910,1,0x572c70),"out-of-range color accepted");
}
}

int main() {
    if(!require(scalarAcceptanceMatchesOldBuilder(),
                "scalar validator changed buildNativeFieldGradient acceptance")||
       !preflightBoundaries())return 1;
    return 0;
}

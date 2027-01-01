#include "native_field_gradient_scene.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

namespace {
using namespace drakengard;

void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

void write32(std::vector<uint8_t>& ram,size_t address,uint32_t value) {
    for(size_t i=0;i<4;++i)ram[address+i]=uint8_t(value>>(i*8));
}

std::vector<uint8_t> makeRam(const NativeFieldGradientInput& input) {
    std::vector<uint8_t> ram(0x570554u);
    write32(ram,0x570550u,4u);
    constexpr size_t object=0x486910u;
    for(size_t i=0;i<4;++i) {
        write32(ram,object+0x10+i*4,std::bit_cast<uint32_t>(input.upper[i]));
        write32(ram,object+0x30+i*4,std::bit_cast<uint32_t>(input.lower[i]));
    }
    write32(ram,object+0x54,std::bit_cast<uint32_t>(input.yBegin));
    write32(ram,object+0x64,std::bit_cast<uint32_t>(input.yEnd));
    return ram;
}

bool captureEnabled(NativeFieldGradientSceneCollector& collector,uint64_t frame,
                    const NativeFieldGradientInput& input) {
    auto ram=makeRam(input);
    return collector.gate(frame,0x19ffd0u,4u)&&
           collector.capture(frame,ram,0x269608u,0x486910u,1u,0x572c70u,0x19ffe4u);
}

void testScalarDomainAndAlphaBoundaries() {
    NativeFieldGradientInput input{};
    input.yBegin=-1024;input.yEnd=-1020;
    input.upper={-4096,4096,0,-4096};
    input.lower={4096,-4096,0,4096};
    require(validNativeFieldGradientInput(input),"inclusive color and alpha bounds rejected");
    require(validNativeFieldGradientSceneFrame({7,true,input}),"valid enabled frame rejected");

    input.yBegin=-1024;input.yEnd=1024;
    require(validNativeFieldGradientInput(input),"inclusive Y bounds rejected");
    input.yBegin=10;input.yEnd=13;
    require(!validNativeFieldGradientInput(input),"sub-four Y interval accepted");
    input.yEnd=14;
    require(validNativeFieldGradientInput(input),"minimum nonzero quarter-step rejected");
    input.upper[3]=-4097;
    require(!validNativeFieldGradientInput(input),"alpha below accepted bound");
    input.upper[3]=-4096;
    input.lower[3]=4097;
    require(!validNativeFieldGradientInput(input),"alpha above accepted bound");
    input.lower[3]=4096;
    input.upper[0]=std::numeric_limits<int32_t>::min();
    require(!validNativeFieldGradientInput(input),"INT32_MIN color accepted");
    input.upper[0]=0;
    input.yBegin=std::numeric_limits<int32_t>::min();
    input.yEnd=std::numeric_limits<int32_t>::max();
    require(!validNativeFieldGradientInput(input),"extreme Y values accepted");
    require(!validNativeFieldGradientSceneFrame({0,true,{}}),"zero frame ID accepted");
    require(validNativeFieldGradientSceneFrame({8,false,{}}),"zeroed disabled frame rejected");
}

void testExactFrameIdsAndImmutablePublication() {
    NativeFieldGradientSceneCollector collector;
    require(collector.begin(40),"first frame did not begin");
    require(collector.gate(40,0x19ffd0u,0),"disabled gate rejected");
    require(collector.end(40,true),"disabled frame did not publish");
    auto disabled=collector.latest();
    require(disabled&&disabled->frameId==40&&!disabled->enabled,"disabled publication frame mismatch");

    NativeFieldGradientInput accepted{};
    accepted.upper={1,2,3,-4096};accepted.lower={4,5,6,4096};
    accepted.yBegin=-100;accepted.yEnd=100;
    require(collector.begin(41),"second frame did not begin");
    require(captureEnabled(collector,41,accepted),"valid semantic capture rejected");
    require(collector.end(41,true),"valid frame did not publish");
    const auto previous=collector.latest();
    require(previous&&previous->frameId==41&&previous->enabled,"enabled publication frame mismatch");
    require(previous->input.upper==accepted.upper&&previous->input.lower==accepted.lower&&
            previous->input.yBegin==accepted.yBegin&&previous->input.yEnd==accepted.yEnd,
            "published semantic input changed");
    require(disabled->frameId==40&&!disabled->enabled,"older immutable publication changed");

    auto invalid=accepted;
    invalid.upper[3]=4097;
    require(collector.begin(42),"rejection frame did not begin");
    require(!captureEnabled(collector,42,invalid),"out-of-domain alpha capture accepted");
    require(!collector.end(42,true),"rejected frame published");
    const auto afterReject=collector.latest();
    require(afterReject==previous,"rejected frame replaced previous immutable snapshot");
    require(afterReject->frameId==41,"rejection changed the published frame ID");
}

void testSignedExtremeCaptureRejectedWithoutReplacingSnapshot() {
    NativeFieldGradientSceneCollector collector;
    NativeFieldGradientInput accepted{};
    accepted.upper[3]=128;accepted.lower[3]=128;accepted.yBegin=0;accepted.yEnd=4;
    require(collector.begin(100)&&captureEnabled(collector,100,accepted)&&collector.end(100,true),
            "baseline frame failed");
    const auto baseline=collector.latest();

    auto overflowRisk=accepted;
    overflowRisk.yBegin=std::numeric_limits<int32_t>::min();
    overflowRisk.yEnd=std::numeric_limits<int32_t>::max();
    require(collector.begin(101),"overflow test frame did not begin");
    require(!captureEnabled(collector,101,overflowRisk),"signed extreme Y capture accepted");
    require(!collector.end(101,true),"signed extreme Y frame published");
    require(collector.latest()==baseline&&collector.latest()->frameId==100,
            "signed extreme rejection replaced the prior frame");
}
} // namespace

int main() {
    try {
        testScalarDomainAndAlphaBoundaries();
        testExactFrameIdsAndImmutablePublication();
        testSignedExtremeCaptureRejectedWithoutReplacingSnapshot();
        std::cout<<"native gradient collector tests passed\n";
        return EXIT_SUCCESS;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return EXIT_FAILURE;
    }
}

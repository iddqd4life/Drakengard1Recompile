#include "../native/runner/native_packed_vertex_tag.h"
#include <cassert>
#include <array>
#include <random>
#include <limits>
#include <cstdint>

int main() {
    using namespace drakengard;
    constexpr int needed[]{1,2,2,3,3,3,2};
    constexpr unsigned allowed[]{1,2,3,4,5,0xa,0xc,0xd,0xf};
    std::mt19937 rnd(0x44e2);
    // Compare the exact queue/index state to individual legacy vertexKick
    // transitions for every primitive, pending count and multi-tag chain.
    // Includes XYZ3/ADC (same count transition) and replicated attribute writes.
    for(unsigned prim=0;prim<7;++prim) for(int initial=0;initial<needed[prim];++initial) {
        int pending=initial,index=18;
        for(int iter=0;iter<10000;++iter) {
            uint32_t nreg=1+rnd()%16,loops=2+rnd()%100;
            uint64_t desc=0;
            for(unsigned r=0;r<nreg;++r) desc|=uint64_t(allowed[rnd()%9])<<(4*r);
            auto plan=planNativePackedVertexTag(true,false,loops,nreg,desc,16*nreg*loops,prim,pending,index);
            assert(plan && plan.bytes==16*nreg*loops);
            int oldPending=pending,oldIndex=index;
            std::array<uint32_t,16> expected{},fast{};
            expected.fill(0xdead); fast=expected;
            unsigned vertices=0;
            for(unsigned l=0;l<loops;++l) for(unsigned r=0;r<nreg;++r) {
                unsigned d=(desc>>(4*r))&15;
                if(d==4||d==5||d==0xc||d==0xd) {
                    ++vertices; ++oldIndex;
                    if(++oldPending>=needed[prim]) oldPending=(prim==2||prim==4||prim==5)?needed[prim]-1:0;
                } else if(d!=0xf) expected[d]=l*16+r;
            }
            for(unsigned r=0;r<nreg;++r) if(plan.finalAttributes&(1u<<r)) fast[(desc>>(4*r))&15]=(loops-1)*16+r;
            assert(plan.pending==oldPending && plan.index==oldIndex && plan.vertices==vertices);
            assert(expected==fast);
            pending=plan.pending;index=plan.index;
            // PRIM/PRE is processed outside the bulk path and resets both.
            if(iter%11==0) pending=index=0;
        }
    }
    assert(!planNativePackedVertexTag(false,false,2,3,0x512,96,3,0,0));
    assert(!planNativePackedVertexTag(true,true,2,3,0x512,96,3,0,0));
    assert(!planNativePackedVertexTag(true,false,2,3,0x512,95,3,0,0));
    for(unsigned d:{0u,6u,7u,8u,9u,11u,14u}) assert(!planNativePackedVertexTag(true,false,2,2,0x10|d,64,3,0,0));
    assert(!planNativePackedVertexTag(true,false,1,1,4,16,3,0,0));
    assert(!planNativePackedVertexTag(true,false,0,1,4,0,3,0,0));
    assert(!planNativePackedVertexTag(true,false,0x8000,1,4,UINT32_MAX,3,0,0));
    assert(!planNativePackedVertexTag(true,false,3,17,4,UINT32_MAX,3,0,0));
    assert(!planNativePackedVertexTag(true,false,3,1,4,48,7,0,0));
    assert(!planNativePackedVertexTag(true,false,3,1,4,48,3,3,0));
    assert(!planNativePackedVertexTag(true,false,3,1,4,48,3,0,std::numeric_limits<int>::max()-2));
    auto max=planNativePackedVertexTag(true,false,0x7fff,16,0x4444444444444444ull,0x7fff*16*16,4,2,0);
    assert(max && max.vertices==0x7fff*16 && max.pending==2);
}

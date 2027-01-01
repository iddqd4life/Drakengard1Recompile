#include "../native/runner/native_terrain_dual_renderer.h"
#include <cassert>
#include <iostream>
#include <iterator>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
using namespace drakengard;
using namespace ::native_terrain;
static void put(std::vector<uint8_t>& b,size_t o,uint32_t v) {
    for(int i=0;i<4;i++)b[o+i]=uint8_t(v>>(8*i));
}
static std::vector<uint8_t> synthetic(bool withTextures=false) {
    std::vector<uint8_t> b(0x200,0);
    put(b,0,1);put(b,4,1);put(b,8,1);put(b,12,2);put(b,16,2);
    const std::array<uint32_t,8> sections={0x50,0x54,0x60,0x150,0x170,0x178,0x1b8,0x1c0};
    for(size_t i=0;i<8;i++)put(b,0x24+i*4,sections[i]);
    put(b,0x50,0x54);put(b,0x54,1);
    put(b,0x90,0x150);put(b,0x94,0x170);put(b,0x98,0x1b8);
    b[0x170]=2;b[0x174]=1;b[0x1b8]=2;b[0x1bc]=1;
    put(b,0x150,0x20000);put(b,0x154,2);put(b,0x158,6);put(b,0x164,0x200);
    auto w=[&](uint32_t value){size_t n=b.size();b.resize(n+4);put(b,n,value);};
    w(0x6c014398);w(0);w(1);w(0);w(0);
    auto batch=[&] {
        w(0x6c01c000);w(0x8003);w(0x303e4000);w(0x412);w(0);
        auto attr=[&](uint32_t code,size_t stride) {w(code);b.resize(b.size()+((3*stride+3)&~size_t(3)),0);};
        attr(0x69038002,6);attr(0x6503800b,4);attr(0x65038014,4);
        attr(0x6a03c01d,3);attr(0x6e03c026,4);
    };
    batch();w(0x14000200);batch();w(0x14000200);w(0x1400000a);w(0x1400000a);
    b.resize((b.size()+15)&~size_t(15),0);
    put(b,0x160,0x30000000u|uint32_t((b.size()-0x200)/16));
    if(withTextures) {
        auto put64=[&](size_t o,uint64_t value){put(b,o,uint32_t(value));put(b,o+4,uint32_t(value>>32));};
        auto texture=[&](size_t record,bool palette,uint8_t fill) {
            size_t p=b.size(),data=palette?64:32,bytes=112+data;
            b.resize(p+bytes,0); // fixed original import layout, synthetic colors only
            if(!palette)put64(record,(uint64_t(0x14)<<20)|(uint64_t(3)<<26)|(uint64_t(3)<<30));
            put(b,record+16,0x30000000u|uint32_t(bytes/16));put(b,record+20,uint32_t(p));
            put64(p+8,0x5000000400000000ull);put64(p+16,0x1000000000000003ull);put64(p+24,0xe);
            put64(p+40,0x51);put64(p+48,uint64_t(palette?2:8)<<32|8);put64(p+56,0x52);put64(p+72,0x53);
            put64(p+88,uint64_t(0x50000000u+(bytes/16-6))<<32);put64(p+96,0x1800000000008000ull|data/16);
            for(size_t i=0;i<data;++i)b[p+112+i]=fill;
        };
        texture(0x178,false,0);texture(0x198,false,0);
        texture(0x1c0,true,128);texture(0x1e0,true,64);
    }
    return b;
}
int main(int argc,char**) {
    if(argc>1) {
#ifdef _WIN32
        _setmode(_fileno(stdin),_O_BINARY);
#endif
        std::vector<uint8_t> b{std::istreambuf_iterator<char>(std::cin),{}};
        NativeTerrainSceneBridge bridge;
        if(!bridge.registerResource(1,std::move(b)))return 1;
        auto r=bridge.resource(1);NativeTerrainDualAliasPlan plan;
        if(!buildNativeTerrainDualAliasPlan(*r,plan)) {
            for(uint32_t di=0;di<r->mesh.descriptors.size();++di) {
                auto type=r->mesh.descriptors[di].type;
                if(type!=0x100 && type!=0x20000)continue;
                std::vector<NativeTerrainDualIssue> order;
                if(!nativeTerrainDualIssueOrder(*r,di,order))std::cerr<<"order rejected "<<di<<'\n';
            }
            return 2;
        }
        size_t secondary=0;
        for(auto stride:plan.colorStrides)if(stride==4)++secondary;
        std::cout<<"dual aliases="<<plan.sequences.size()<<" steps="<<plan.nextAliasId
                 <<" strips="<<plan.strips.size()<<" secondary="<<secondary
                 <<" materials="<<plan.materialBindings.size()<<'\n';
        if(plan.strips.size()!=2*secondary || plan.strips.size()!=plan.materialIds.size())return 3;
        return 0;
    }
    NativeTerrainSceneBridge bridge;auto b=synthetic();
    assert(bridge.registerResource(1,b));auto r=bridge.resource(1);
    std::vector<NativeTerrainDualIssue> order;
    assert(nativeTerrainDualIssueOrder(*r,0,order));
    assert(order.size()==4 && order[0].batchIndex==0 && !order[0].secondary &&
           order[1].batchIndex==1 && !order[1].secondary &&
           order[2].batchIndex==0 && order[2].secondary &&
           order[3].batchIndex==1 && order[3].secondary);
    NativeTerrainDualAliasPlan plan;
    assert(!buildNativeTerrainDualAliasPlan(*r,plan)); // synthetic palette records intentionally empty
    assert(bridge.registerResource(2,synthetic(true)));
    assert(buildNativeTerrainDualAliasPlan(*bridge.resource(2),plan));
    assert(plan.sequences.size()==1 && plan.nextAliasId==4 && plan.strips.size()==4);
    assert(plan.colorStrides==std::vector<uint8_t>({3,3,4,4}));
    assert(plan.materialBindings.size()==2 && plan.materialIds==std::vector<uint32_t>({0,0,1,1}));
    const auto& seq=plan.sequences.begin()->second;
    assert(!seq[0].secondary && !seq[1].secondary && seq[2].secondary && seq[3].secondary);
    assert(plan.strips[0].positionOffset==plan.strips[2].positionOffset &&
           plan.strips[0].uvOffset!=plan.strips[2].uvOffset && plan.strips[0].rgbOffset!=plan.strips[2].rgbOffset);
}



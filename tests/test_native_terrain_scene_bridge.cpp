#include "../native/runner/native_terrain_scene_bridge.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <iterator>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
using namespace drakengard;
using namespace native_terrain;
static void put(std::vector<uint8_t>& b,size_t o,uint32_t v) {
    for(int i=0;i<4;i++)b[o+i]=uint8_t(v>>(8*i));
}
static std::vector<uint8_t> synthetic() {
    std::vector<uint8_t> b(0x250);
    put(b,0,1);put(b,4,1);put(b,8,1);
    const std::array<uint32_t,8> sections={0x50,0x54,0x60,0x150,0x170,0x174,0x174,0x178};
    for(size_t i=0;i<8;i++)put(b,0x24+i*4,sections[i]);
    put(b,0x50,0x54);put(b,0x54,1);
    put(b,0x60,uint32_t(-32));put(b,0x64,16);put(b,0x68,48);
    put(b,0x90,0x150);put(b,0x94,0x170);put(b,0x98,0x174);
    put(b,0x150,0x400);put(b,0x154,1);put(b,0x158,3);put(b,0x160,0x30000007);put(b,0x164,0x178);
    size_t p=0x178;
    put(b,p,0x6c01c000);put(b,p+4,0x8003);put(b,p+8,0x303e4000);put(b,p+12,0x412);
    put(b,p+20,0x69038002);put(b,p+44,0x6903800b);put(b,p+68,0x65038014);put(b,p+84,0x6a03c01d);
    return b;
}
static constexpr uint32_t base=0x1000000,owner=0x200;
static std::vector<uint8_t> relocatedFixture(const std::vector<uint8_t>& b,const Mesh& m) {
    // Test only: construct a synthetic address-space image by relocating the
    // observed metadata, not invoking any legacy rendering.
    std::vector<uint8_t> ram(0x2000000);
    assert(b.size()<=ram.size()-base);
    std::memcpy(ram.data()+base,b.data(),b.size());put(ram,owner,base);
    for(size_t i=0;i<8;++i)put(ram,base+0x24+i*4,base+m.sections[i]);
    for(size_t i=0;i<m.groups.size();++i) {
        size_t o=size_t(m.sections[0])+i*4;put(ram,base+o,base+read32(b,o));
    }
    for(const auto& c:m.clusters)
        for(size_t i=0;i<c.referenceWords.size();++i) {
            uint32_t rel=c.referenceWords[i];
            put(ram,base+c.recordOffset+0x30+i*4,rel?base+rel:0);
        }
    for(size_t i=0;i<m.descriptors.size();++i) {
        size_t o=m.sections[3]+i*32+20;
        uint32_t original=read32(b,o);
        put(ram,base+o,(original&0x80000000u)|(base+(original&0x7fffffffu)));
    }
    put(ram,0x484dc0,std::bit_cast<uint32_t>(1.0f));
    put(ram,0x484dc0+15*4,std::bit_cast<uint32_t>(1.0f));
    put(ram,0x484cc0+0x29c,std::bit_cast<uint32_t>(530.0f));
    put(ram,0x484cc0+0x2a0,std::bit_cast<uint32_t>(1500.0f));
    put(ram,0x484cc0+0x2b0,126);put(ram,0x484cc0+0x2b4,120);put(ram,0x484cc0+0x2b8,106);
    put(ram,0x484b74,122);
    return ram;
}

static std::vector<uint8_t> waterFixture() {
    auto plain=synthetic();
    std::vector<uint8_t> b(0x248);
    std::copy(plain.begin(),plain.begin()+0x170,b.begin());
    put(b,12,1);put(b,16,1);
    put(b,0x24+5*4,0x174);put(b,0x24+6*4,0x194);put(b,0x24+7*4,0x198);
    put(b,0x98,0x194);
    put(b,0xc0,0x150);put(b,0xc4,0x170);put(b,0xc8,0x194);
    // Singleton original reserved pair, no image/palette asset payload.
    b[0x170]=b[0x194]=1;
    put(b,0x174,0x20010000);put(b,0x178,6);put(b,0x17c,0x40000);
    put(b,0x180,16);put(b,0x184,0x30000000);put(b,0x188,0x248);
    put(b,0x198+16,0x30000000);put(b,0x198+20,0x248);
    put(b,0x160,0x30000009);put(b,0x164,0x1b8);
    put(b,0x1b8,0x6c014398); // material ordinal0 and remaining zeros
    std::copy(plain.begin()+0x178,plain.begin()+0x178+112,b.begin()+0x1b8+20);
    return b;
}
static void waterCaptureTest() {
    auto bytes=waterFixture();Mesh m;assert(parse(bytes,m));auto ram=relocatedFixture(bytes,m);
    NativeTerrainSceneBridge bridge;assert(bridge.registerResource(1,bytes));
    const auto setTime=[&](float t){put(ram,0x466cbc,std::bit_cast<uint32_t>(t));};
    assert(bridge.begin(1,{1728,1808,640,480}));
    assert(bridge.capture(ram,owner,base+0x60,0,0)); // ordinary still publishes
    assert(bridge.capture(ram,owner,base+0x60,1,0)); // absent dynamic object
    assert(bridge.end(1,2));
    auto f=bridge.latest();assert(f->draws.size()==2 && f->waterDraws==1 && !f->waterAnimation);
    assert(bridge.stats().waterCaptureFailures==1);
    put(ram,0x466cb8,0x549f80);put(ram,0x549f8c,0x22b5a4);setTime(9.7f);
    assert(bridge.begin(2,{1728,1808,640,480}));
    assert(bridge.capture(ram,owner,base+0x60,1,0));
    assert(bridge.capture(ram,owner,base+0x60,1,0));
    assert(bridge.end(2,2));
    auto good=bridge.latest();assert(good->waterDraws==2 && good->waterAnimation && good->waterAnimation->uv[2][1]==31);
    assert(bridge.stats().waterCaptureFailures==0);
    assert(bridge.begin(3,{1728,1808,640,480}));
    assert(bridge.capture(ram,owner,base+0x60,1,0));setTime(9.8f);
    assert(bridge.capture(ram,owner,base+0x60,1,0));
    assert(bridge.capture(ram,owner,base+0x60,1,0));
    assert(bridge.end(3,3));
    f=bridge.latest();assert(f->waterDraws==3 && !f->waterAnimation && f->draws.size()==3);
    assert(good->waterAnimation && good->waterAnimation->uv[2][1]==31);
    assert(bridge.begin(4,{1728,1808,640,480}));
    assert(bridge.capture(ram,owner,base+0x60,0,0));
    assert(bridge.end(4,1));assert(bridge.latest()->waterDraws==0 && !bridge.latest()->waterAnimation);
}

int main(int argc,char**) {
    if(argc>1) {
#ifdef _WIN32
        _setmode(_fileno(stdin),_O_BINARY);
#endif
        std::vector<uint8_t> b{std::istreambuf_iterator<char>(std::cin),{}};
        Mesh mesh;
        if(!parse(b,mesh))return 1;
        auto ram=relocatedFixture(b,mesh);
        put(ram,0x466cb8,0x549f80);put(ram,0x549f8c,0x22b5a4);put(ram,0x466cbc,std::bit_cast<uint32_t>(9.7f));
        NativeTerrainSceneBridge bridge;
        if(!bridge.registerResource(1,std::move(b)) || !bridge.begin(1,{1728,1808,640,480}))return 2;
        size_t draws=0;
        for(const auto& c:mesh.clusters)
            for(size_t slot=0;slot<12;++slot)if(c.referenceWords[slot*3]) {
                if(!bridge.capture(ram,owner,base+c.recordOffset,uint32_t(slot/4),uint32_t(slot%4))) {
                    std::cerr<<"rejected "<<draws<<'\n';return 3;
                }
                ++draws;
            }
        if(!bridge.end(1,draws))return 4;
        auto f=bridge.latest();std::cout<<"structural fixture draws="<<f->draws.size()<<" dual="<<bridge.stats().dualVariant<<" water="<<f->waterDraws<<" waterValid="<<bool(f->waterAnimation)<<'\n';
        return 0;
    }
    waterCaptureTest();
    auto b=synthetic();Mesh mesh;assert(parse(b,mesh));
    auto ram=relocatedFixture(b,mesh);
    NativeTerrainSceneBridge bridge;
    assert(bridge.registerResource(0x1234,b));assert(!bridge.registerResource(0x1234,b));
    auto imported=bridge.resource(0x1234);assert(imported && !bridge.resource(3));
    assert(bridge.begin(1,{1728,1808,640,480}));
    assert(bridge.capture(ram,owner,base+0x60,0,0));
    put(ram,0x484dc0,std::bit_cast<uint32_t>(2.0f));
    assert(bridge.capture(ram,owner,base+0x60,0,0));
    assert(bridge.end(1,2));
    auto old=bridge.latest();assert(old && old->draws.size()==2);
    assert(old->draws[0].resource->id==0x1234 && old->draws[0].resource==old->draws[1].resource);
    assert(old->draws[0].projection[0]==std::bit_cast<uint32_t>(1.0f));
    assert(old->draws[1].projection[0]==std::bit_cast<uint32_t>(2.0f));
    assert(old->draws[0].packedOrigin[0]==-32 && old->draws[0].materialListOffset==0x170);
    assert(old->draws[0].resource==imported && old->draws[0].fog.nearDistance==530 && old->draws[0].fog.farDistance==1500);
    assert(old->draws[0].fog.color[0]==126 && old->draws[0].fog.color[2]==106 && old->draws[0].alphaReference==122);
    assert(fogFactor(old->draws[0].fog,530)==255 && fogFactor(old->draws[0].fog,1500)==0);
    assert(fogFactor(old->draws[0].fog,1015)==127 && fogFactor(Fog{1,1,{}},0)==255);
    assert(fogColorChannel(128,126,255)==127 && fogColorChannel(128,126,0)==125);
    assert(bridge.begin(2,{1728,1808,640,480}));
    assert(bridge.capture(ram,owner,base+0x60,0,0));
    assert(!bridge.end(2,2));assert(bridge.latest()==old);
    assert(bridge.begin(3,{1728,1808,640,480}));
    put(ram,base+0x154,7);
    assert(!bridge.capture(ram,owner,base+0x60,0,0));assert(!bridge.end(3,1));
    assert(bridge.latest()==old);
    put(ram,base+0x154,1);
    assert(bridge.registerResource(0x2345,b)); // Same layout but ambiguous binding.
    assert(bridge.begin(4,{1728,1808,640,480}));
    assert(!bridge.capture(ram,owner,base+0x60,0,0));assert(!bridge.end(4,1));
    assert(bridge.stats().rejected[static_cast<size_t>(NativeTerrainSceneReject::AmbiguousResource)]==1);
    assert(bridge.clearResources());assert(!bridge.resource(0x1234) && old->draws[0].resource->bytes==b);
}





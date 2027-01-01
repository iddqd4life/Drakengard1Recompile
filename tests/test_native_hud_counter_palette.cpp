#include "native_hud_private_import.h"
#include <cassert>
#include <cstdio>
using namespace drakengard;
static void put32(std::vector<uint8_t>& b,size_t p,uint32_t v){for(int i=0;i<4;i++)b.at(p+i)=uint8_t(v>>(i*8));}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    NativeHudSceneBridge bridge;std::string error;auto imported=preloadNativeHudFieldFromIso(bridge,argv[1],&error);assert(imported&&nativeHudKnownCounterTexture(imported.d2d));
    const auto& original=imported.d2d;const auto& t=original->textures[44];
    constexpr uint32_t base=0x20000,descriptor=0x12000,stack=0x15000;
    std::vector<uint8_t> ram(0x100000);std::copy(original->bytes.begin(),original->bytes.end(),ram.begin()+base);
    const auto row=base+nativeHudU32(original->bytes,0x10)+44*16;
    put32(ram,row,base+t.entryOffset);put32(ram,descriptor,base+t.entryOffset);put32(ram,stack+0xa8,0x2be370);
    std::array<uint32_t,32> gpr{};gpr[4]=descriptor;gpr[6]=550;gpr[7]=460;gpr[8]=0xffff;gpr[9]=7;gpr[11]=64;gpr[29]=stack;gpr[31]=0x2c1218;
    for(size_t p:{0,8,16})put32(ram,stack+p,128);put32(ram,stack+24,14);put32(ram,stack+32,UINT32_MAX);put32(ram,stack+56,14);put32(ram,stack+64,UINT32_MAX);put32(ram,stack+72,12288);
    assert(bridge.begin(1)&&bridge.capture(ram,0x2c04c8,gpr)&&bridge.end(1,1));assert(bridge.latest()->draws[0].archive==original);
    // Change two palette bytes only; version is immutable, original unaffected.
    ram[base+t.paletteOffset+4]^=1;ram[base+t.paletteOffset+5]^=2;
    assert(bridge.begin(2)&&bridge.capture(ram,0x2c04c8,gpr)&&bridge.capture(ram,0x2c04c8,gpr)&&bridge.end(2,2));
    auto frame=bridge.latest();const auto& draw=frame->draws[0];auto version=draw.archive;assert(version!=original&&draw.entryIndex==44&&draw.contentId!=original->identities[44]&&version==frame->draws[1].archive);
    for(size_t i=0;i<original->bytes.size();++i)if(i<t.paletteOffset||i>=t.paletteOffset+64)assert(version->bytes[i]==original->bytes[i]);
    auto palette=std::span<const uint8_t>(ram).subspan(base+t.paletteOffset,64);auto replay=nativeHudCounterPaletteVariant(original,palette);assert(replay&&replay->bytes==version->bytes&&replay->identities==version->identities);
    // Non-counter caller rejects this live variant, including same-address cached path.
    assert(bridge.begin(3)&&bridge.capture(ram,0x2c04c8,gpr));put32(ram,stack+0xa8,0x1234);assert(!bridge.capture(ram,0x2c04c8,gpr)&&!bridge.end(3,2));assert(bridge.latest()==frame);put32(ram,stack+0xa8,0x2be370);
    // Exact same original slot/caller/layout permits a bounded texel variant; never another caller.
    ram[base+t.texelOffset]^=1;assert(bridge.begin(4)&&bridge.capture(ram,0x2c04c8,gpr)&&bridge.end(4,1));auto changedFrame=bridge.latest();
    const auto changed=changedFrame->draws[0].archive;assert(changed!=version&&changed->identities[44]!=version->identities[44]);
    auto texels=std::span<const uint8_t>(ram).subspan(base+t.texelOffset,t.texelBytes);auto replayChanged=nativeHudCounterTextureVariant(original,texels,palette);
    assert(replayChanged&&replayChanged->bytes==changed->bytes&&replayChanged->identities==changed->identities);
    assert(!nativeHudCounterTextureVariant(original,texels.first(16),palette));
    put32(ram,stack+0xa8,0x1234);assert(bridge.begin(5)&&!bridge.capture(ram,0x2c04c8,gpr)&&!bridge.end(5,1));put32(ram,stack+0xa8,0x2be370);
    put32(ram,row+8,1);assert(bridge.begin(6)&&!bridge.capture(ram,0x2c04c8,gpr)&&!bridge.end(6,1));assert(bridge.latest()==changedFrame);
    put32(ram,row+8,t.entrySize);
    // Same live source repeated across distinct frames is the same immutable object.
    const auto before=bridge.materialCacheStats();assert(bridge.begin(7)&&bridge.capture(ram,0x2c04c8,gpr)&&bridge.end(7,1));
    assert(bridge.latest()->draws[0].archive==changed&&bridge.materialCacheStats().created==before.created);
    uint64_t id=8;NativeHudArchiveRef oldest,newest;uint64_t unique=0;
    for(unsigned i=0;i<70;++i){
        ram[base+t.paletteOffset+8]=uint8_t(i);ram[base+t.paletteOffset+9]=0xa5;
        assert(bridge.begin(id)&&bridge.capture(ram,0x2c04c8,gpr)&&bridge.end(id,1));++id;
        auto fresh=bridge.latest()->draws[0].archive;if(!oldest)oldest=fresh;newest=fresh;
        assert(bridge.begin(id)&&bridge.capture(ram,0x2c04c8,gpr)&&bridge.end(id,1));++id;
        assert(bridge.latest()->draws[0].archive==fresh&&bridge.materialCacheStats().resident<=32);++unique;
    }
    auto stats=bridge.materialCacheStats();assert(stats.created>=before.created+69&&stats.hits>=before.hits+70&&stats.evicted>=38&&stats.resident==32);
    assert(oldest&&newest&&oldest!=newest&&oldest->bytes[t.paletteOffset+8]==0&&newest->bytes[t.paletteOffset+8]==69);
    // Evicted historical frame is still intact; the value may be safely re-interned.
    ram[base+t.paletteOffset+8]=0;assert(bridge.begin(id)&&bridge.capture(ram,0x2c04c8,gpr)&&bridge.end(id,1));
    auto reloaded=bridge.latest()->draws[0].archive;assert(reloaded!=oldest&&reloaded->bytes==oldest->bytes&&reloaded->identities==oldest->identities);
    assert(version->bytes==replay->bytes&&bridge.materialCacheStats().resident==32);
    std::fill(ram.begin(),ram.end(),0);assert(version->bytes==replay->bytes);std::puts("native counter version LRU PASS (70 distinct values, repeated frames, historical immutable references)");
}

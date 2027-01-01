#include "../native/runner/native_actor_impostor_plan.h"
#include <cassert>
using namespace drakengard;

static std::shared_ptr<NativeActorSceneFrame> frame(uint64_t id, bool extra=false, bool wrong=false)
{
    auto f=std::make_shared<NativeActorSceneFrame>(); f->frameId=id;
    for (unsigned slot : {16u,18u}) {
        auto& d=f->draws.emplace_back(); d.bankOffset=0x88; d.sourceCaller=0x28f948;
        d.passInputs.hasSlots=true; d.passInputs.primarySlot=slot; d.passInputs.secondarySlot=slot+1;
    }
    if(extra) { auto d=f->draws[0]; if(wrong){d.passInputs.primarySlot=20;d.passInputs.secondarySlot=21;} f->draws.push_back(d); }
    return f;
}
static void setup(NativeActorImpostorCollector& c,uint64_t id)
{
    c.begin(id);
    for(unsigned slot:{16u,18u}) {
        assert(c.producer(id,slot,128,128));
        assert(c.sourceSetup(id,320,128,128,0,0x47c35000u,slot,0x017e786au));
    }
}
int main()
{
    NativeActorImpostorCollector c;
    setup(c,1);
    for(unsigned slot:{17u,19u}) {c.observeAlpha(1,slot,29);assert(c.clipped(1,slot,29,0,2));}
    auto all=c.end(1,frame(1,true));assert(all&&all->sprites.empty()&&nativeActorImpostorGroupsValid(*all));
    auto bad=*all;bad.groups[1].clippedCalls=0;assert(!nativeActorImpostorGroupsValid(bad));
    bad=*all;bad.groups[0].nonzeroCalls=0;assert(!nativeActorImpostorGroupsValid(bad));
    setup(c,2);c.observeAlpha(2,17,29);assert(!c.clipped(2,17,29,0xffffffffu));assert(!c.end(2,frame(2)));
    setup(c,3);c.observeAlpha(3,17,29);assert(c.clipped(3,17,29,1));assert(!c.end(3,frame(3)));
    setup(c,4);for(unsigned slot:{17u,19u}){c.observeAlpha(4,slot,29);assert(c.clipped(4,slot,29,1));}
    c.observeAlpha(4,21,29);assert(!c.end(4,frame(4)));
    setup(c,5);for(unsigned slot:{17u,19u}){c.observeAlpha(5,slot,29);assert(c.clipped(5,slot,29,1));}
    assert(!c.end(5,frame(5,true,true)));
    setup(c,7);c.observeAlpha(7,17,29);assert(!c.clipped(7,17,29,1,2));assert(!c.end(7,frame(7)));
    setup(c,8);c.observeAlpha(8,17,29);assert(!c.clipped(8,17,29,0,4));assert(!c.end(8,frame(8)));
    setup(c,9);c.observeAlpha(9,17,29);c.texture(9,nativeActorImpostorTexture);assert(!c.clipped(9,17,29,0,2));assert(!c.end(9,frame(9)));
    setup(c,6);c.observeAlpha(6,17,29);assert(!c.clipped(6,17,30,1));assert(!c.end(6,frame(6)));
    setup(c,10);c.texture(10,nativeActorImpostorTexture256);
    c.sprite(10,{100,100,20,20,10,256,2,0,255,1,2,3,128,21});
    assert(c.rejectStats().hasVariantArgs && c.rejectStats().firstVariantArgs.queueSlot==21);
    assert(c.rejectStats().matchedSprites==1 && c.rejectStats().acceptedPairs==0);
    assert(!c.end(10,frame(10,true,true))); // No 256 source authorization.
    c.begin(11);assert(!c.producer256(11,20,256,256,0x19e218));
    c.begin(12);assert(c.producer256(12,20,256,256,0x19e214));
    assert(!c.sourceSetup(12,320,128,128,0,0x47c35000u,20,0x017e786au));
    c.begin(13);assert(c.producer256(13,20,256,256,0x19e214));
    assert(c.sourceSetup(13,320,256,256,0,0x47c35000u,20,0x017e786au));
    c.observeAlpha(13,21,29);assert(c.clipped(13,21,29,0,2));
    assert(!c.end(13,frame(13,true,true))); // No complete 256 consumer proof yet.
    c.begin(14);
    assert(c.producer256(14,16,256,256,0x19e214));
    assert(c.sourceSetup(14,320,256,256,0,0x47c35000u,16,0x017e786au));
    NativeActorImpostorArgs a{32292,31794,134,134,33,256,4,2715,255,128,128,128,127,17};
    std::array<NativeActorImpostorSprite,4> tiles{};
    assert(expandNativeActorImpostorTiles(a,tiles));
    assert(tiles[0].u0==8 && tiles[3].u1==4088 && tiles[3].v1==3968);
    assert(tiles[0].x1==tiles[1].x0 && tiles[2].x1==tiles[3].x0);
    c.texture(14,nativeActorImpostorTexture256);c.sprite(14,a);
    auto actors=frame(14);actors->draws.resize(1);
    auto verified=c.end(14,actors);
    assert(verified&&verified->sourceSize==256&&verified->sprites.size()==4);
    assert(nativeActorImpostorGroupsValid(*verified));
    a.tiles=2;assert(!expandNativeActorImpostorTiles(a,tiles));
}

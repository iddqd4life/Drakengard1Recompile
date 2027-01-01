#include "native_hud_scene.h"
#include <cassert>
#include <vector>
using namespace drakengard;
static void put32(std::vector<uint8_t>& b,size_t p,uint32_t v){for(int i=0;i<4;i++)b.at(p+i)=uint8_t(v>>(i*8));}
static void put64(std::vector<uint8_t>& b,size_t p,uint64_t v){put32(b,p,uint32_t(v));put32(b,p+4,uint32_t(v>>32));}
static std::vector<uint8_t> pack(unsigned variant){
    std::vector<uint8_t> disk(0x400);constexpr uint32_t z=0x100,pal=z+0x170;
    put32(disk,0,0x006b7066);put32(disk,8,1);put32(disk,0xc,16);put32(disk,0x10,0x80);put32(disk,0x28,z);
    put32(disk,0x88,0x300);put32(disk,0x8c,0x007a696d);put32(disk,z,0x4d495a77);put32(disk,z+0x2c,4|(2<<16));
    put32(disk,z+0x34,16);put64(disk,z+0x38,uint64_t(20)<<20);put32(disk,z+0x48,pal-z);put32(disk,z+0x4c,64);
    put64(disk,z+0xe0,uint64_t(20)<<56);put32(disk,z+0x120,4);put32(disk,z+0x124,2);put32(disk,z+0x140,2);put64(disk,z+0x150,0x0800000000008001ull);
    put32(disk,pal+0x60,8);put32(disk,pal+0x64,2);put32(disk,pal+0x80,5);put64(disk,pal+0x90,0x0800000000008004ull);
    disk[z+0x160]=uint8_t(variant);put32(disk,pal+0xa0+4,0x80123456u);return disk;
}
int main(){
    NativeHudSceneBridge bridge;
    auto a=pack(0x21),b=pack(0x22);
    auto ra=bridge.preload(1028,a),rb=bridge.preload(1035,b);assert(ra&&rb&&ra->identities[0]!=rb->identities[0]);
    assert(bridge.preload(1028,a)==ra&&!bridge.preload(1028,b));
    constexpr uint32_t base=0x20000,descriptor=0x12000,stack=0x15000;
    std::vector<uint8_t> ram(0x40000);
    auto install=[&](const std::vector<uint8_t>& disk){std::copy(disk.begin(),disk.end(),ram.begin()+base);put32(ram,base+0x80,base+0x100);put32(ram,base+0x11c,1);};
    install(a);put32(ram,descriptor,base+0x100);put32(ram,stack,128);put32(ram,stack+8,4);put32(ram,stack+16,2);put32(ram,stack+40,4);put32(ram,stack+48,2);put32(ram,stack+0xa0,0x1234abcd);
    std::array<uint32_t,32> gpr{};gpr[4]=descriptor;gpr[6]=10;gpr[7]=30;gpr[8]=42;gpr[9]=128;gpr[10]=128;gpr[11]=128;gpr[29]=stack;gpr[31]=0x2a9e60;
    assert(bridge.begin(1)&&!bridge.begin(2));
    assert(bridge.capture(ram,0x2a931c,gpr));assert(bridge.capture(ram,0x2a931c,gpr)); // exact repeat retained
    gpr[6]=11;gpr[31]=0x2a9f6c;assert(bridge.capture(ram,0x2a9754,gpr,0.5f,2));
    // Same-address archive reload inside a frame: must revalidate payload and select new resource.
    install(b);assert(bridge.capture(ram,0x2a931c,gpr));assert(bridge.end(1,4));
    auto frame=bridge.latest();assert(frame&&frame->draws.size()==4&&frame->frameId==1);
    for(size_t i=0;i<frame->draws.size();++i)assert(frame->draws[i].ordinal==i);
    assert(frame->draws[0].archive==ra&&frame->draws[1].archive==ra&&frame->draws[2].archive==ra&&frame->draws[3].archive==rb);
    assert(frame->draws[0].gameCaller==0x1234abcd&&frame->draws[2].rect.transform[2]==2.0f);
    // Corrupt guest table; frame rejection must not publish a partial overlay.
    assert(bridge.begin(2));put32(ram,base+0x88,0x20);assert(!bridge.capture(ram,0x2a931c,gpr));assert(!bridge.end(2,1));assert(bridge.latest()==frame);
    assert(bridge.begin(3)&&bridge.end(3,0));assert(bridge.latest()->draws.empty()&&frame->draws.size()==4);
    assert(bridge.begin(4));install(a);assert(bridge.capture(ram,0x2a931c,gpr));assert(!bridge.end(4,2));assert(bridge.latest()->frameId==3);
    // Old immutable frame is still usable even after all guest bytes change.
    std::fill(ram.begin(),ram.end(),0);assert(frame->draws[0].archive->bytes==a);
    assert(!bridge.begin(4));assert(bridge.begin(5)&&bridge.abort(5)&&bridge.latest()->frameId==3);
    // Alternate ABIs share same collector and immutable resources.
    install(a);put32(ram,descriptor,base+0x100);put32(ram,stack+0xa8,0x11223344);put32(ram,stack+0x98,0x55667788);
    gpr[31]=0x2c1218;gpr[8]=0xffff;gpr[9]=2;gpr[10]=1;gpr[11]=64;
    for(size_t i=0;i<10;i++)put32(ram,stack+8*i,0);
    put32(ram,stack,128);put32(ram,stack+8,128);put32(ram,stack+16,128);put32(ram,stack+24,4);put32(ram,stack+32,2);put32(ram,stack+56,4);put32(ram,stack+64,2);
    assert(bridge.begin(6));assert(bridge.capture(ram,0x2c04c8,gpr,0.5f,2));
    gpr[31]=0x2c131c;gpr[9]=128;gpr[10]=128;gpr[11]=128;
    put32(ram,stack,128);put32(ram,stack+8,4);put32(ram,stack+16,2);put32(ram,stack+24,0);put32(ram,stack+32,0);put32(ram,stack+40,4);put32(ram,stack+48,2);
    assert(bridge.capture(ram,0x2c0c28,gpr,3,999));assert(bridge.end(6,2));
    auto alternateFrame=bridge.latest();assert(alternateFrame->draws.size()==2);auto& p0=alternateFrame->draws[0];auto& p1=alternateFrame->draws[1];
    assert(p0.alternateQuad&&p0.alternateRotate&&p0.alternateAngle==0.5f&&p0.alternateScaleXY[0]==2&&p0.alternateScaleXY[1]==1&&p0.gameCaller==0x11223344);
    assert(p1.alternateQuad&&!p1.alternateRotate&&p1.alternateScaleXY[0]==3&&p1.alternateScaleXY[1]==3&&p1.gameCaller==0x55667788);

}

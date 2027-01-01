#include "native_hud_trace.h"
#include <cassert>
#include <vector>
using namespace drakengard;
static void put32(std::vector<uint8_t>& b,size_t p,uint32_t v){for(int i=0;i<4;i++)b.at(p+i)=uint8_t(v>>(i*8));}
static void put64(std::vector<uint8_t>& b,size_t p,uint64_t v){put32(b,p,uint32_t(v));put32(b,p+4,uint32_t(v>>32));}
int main(){
    std::vector<uint8_t> disk(0x400);constexpr uint32_t z=0x100,pal=z+0x170;
    put32(disk,0,0x006b7066);put32(disk,8,1);put32(disk,0xc,16);put32(disk,0x10,0x80);put32(disk,0x28,z);
    put32(disk,0x88,0x300);put32(disk,0x8c,0x007a696d);put32(disk,z,0x4d495a77);put32(disk,z+0x2c,4|(2<<16));
    put32(disk,z+0x34,16);put64(disk,z+0x38,uint64_t(20)<<20);put32(disk,z+0x48,pal-z);put32(disk,z+0x4c,64);
    put64(disk,z+0xe0,uint64_t(20)<<56);put32(disk,z+0x120,4);put32(disk,z+0x124,2);put32(disk,z+0x140,2);put64(disk,z+0x150,0x0800000000008001ull);
    put32(disk,pal+0x60,8);put32(disk,pal+0x64,2);put32(disk,pal+0x80,5);put64(disk,pal+0x90,0x0800000000008004ull);
    disk[z+0x160]=0x21;put32(disk,pal+0xa0+4,0x80123456u);
    std::vector<NativeHudTexture> textures;assert(parseNativeHudPack(disk,textures));assert(textures.size()==1);
    uint64_t expected{};assert(nativeHudContentIdentity(disk,textures[0],expected));
    std::vector<uint8_t> ram(0x2000000);constexpr uint32_t base=0x20000,descriptor=0x12000,stack=0x15000;
    std::copy(disk.begin()+z,disk.end(),ram.begin()+base);
    // Relocated upload address changes identity of raw header, not payload.
    put32(ram,base+0x1c,1);put32(ram,base+0x144,base+0x160);
    NativeHudTexture live{};assert(readNativeHudGuestTexture(ram,base,live));uint64_t actual{};
    assert(nativeHudContentIdentity(ram,live,actual));assert(actual==expected);
    assert(!readNativeHudGuestTexture(ram,0x1ffffe0,live));assert(!readNativeHudGuestTexture(ram,0x10,live));
    put32(ram,descriptor,base);put32(ram,stack,128);put32(ram,stack+8,4);put32(ram,stack+16,2);put32(ram,stack+40,4);put32(ram,stack+48,2);
    std::array<uint32_t,32> gpr{};gpr[4]=descriptor;gpr[6]=10;gpr[7]=30;gpr[8]=42;gpr[9]=128;gpr[10]=128;gpr[11]=128;gpr[29]=stack;gpr[31]=0x2abc00;
    for(int i=0;i<8;i++)traceNativeHudDraw(ram.data(),0x2a931c,gpr);
    for(unsigned i=0;i<7;i++){gpr[6]=i;traceNativeHudDraw(ram.data(),0x2a931c,gpr);}
    // Selected frame capture retains repeats in order, independently of regular dedup.
    gpr[31]=0x2a9e60;put32(ram,stack+0xa0,0xdeadbeef);
    for(int i=0;i<3;i++)traceNativeHudCapture(11,0x2a931c,gpr,ram,0,1);
    traceNativeHudCapture(12,0x2a931c,gpr,ram,0,1);
    gpr[4]=0xffffffffu;traceNativeHudCapture(12,0x2a931c,gpr,ram,0,1);
    ram[base+0x160]^=1;assert(readNativeHudGuestTexture(ram,base,live));assert(nativeHudContentIdentity(ram,live,actual));assert(actual!=expected);
    put32(ram,base+0x48,0xffffff00);assert(!readNativeHudGuestTexture(ram,base,live));
}

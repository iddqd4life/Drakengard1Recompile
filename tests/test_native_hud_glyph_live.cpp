#include "native_hud_glyph_live.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <cstdio>
using namespace drakengard;
static void put32(std::vector<uint8_t>& b,size_t p,uint32_t v){for(int i=0;i<4;i++)b.at(p+i)=uint8_t(v>>(i*8));}
int main(int argc,char** argv){
    if(argc!=2)return 2;std::ifstream f(argv[1],std::ios::binary);assert(f);
    std::vector<uint8_t> elf((std::istreambuf_iterator<char>(f)),{});NativeHudBuiltinFont font;assert(importNativeHudBuiltinFont(elf,font));
    std::vector<uint8_t> ram(0x430000);std::copy_n(font.archive->bytes.begin(),NativeHudBuiltinFontExtent,ram.begin()+NativeHudBuiltinFontVa);
    constexpr uint32_t descriptor=0x10000,stack=0x11000,codePtr=0x12000;
    put32(ram,descriptor,NativeHudBuiltinFontVa);put32(ram,stack,128);put32(ram,stack+8,128);put32(ram,stack+16,128);
    std::array<uint32_t,32> gpr{};gpr[4]=descriptor;gpr[6]=0x6c10;gpr[7]=0x7120;gpr[8]=0xffffff;gpr[9]=codePtr;gpr[10]=24;gpr[11]=128;gpr[29]=stack;gpr[31]=0x261090;
    uint8_t letter=0,sentinel=0;bool gotLetter=false,gotSentinel=false;for(unsigned i=0;i<256;++i){if(font.records[i].sentinel()&&!gotSentinel){sentinel=uint8_t(i);gotSentinel=true;}if(!font.records[i].sentinel()&&!gotLetter){letter=uint8_t(i);gotLetter=true;}}assert(gotLetter&&gotSentinel);
    NativeHudGlyphLiveBridge bridge;
    assert(bridge.begin(1)&&!bridge.begin(2));ram[codePtr]=letter;assert(bridge.capture(1,0,ram,gpr));ram[codePtr]=sentinel;assert(bridge.capture(1,0,ram,gpr));ram[codePtr]=letter;assert(bridge.capture(1,0,ram,gpr));assert(bridge.end(1,0,true));
    auto frame=bridge.latest();assert(frame&&frame->glyphs.size()==3&&frame->glyphs[1].blockId==0&&bridge.stats().sentinels==1&&bridge.stats().captured==3);
    std::shared_ptr<const NativeHudSceneFrame> merged;assert(mergeNativeHudGlyphs(NativeHudSceneFrame{1,{}},font,*frame,merged)&&merged->draws.size()==2&&merged->draws[0].ordinal==0&&merged->draws[1].ordinal==1);
    // Ordered insertion positions including repeats; one late lower ordinal poisons frame.
    assert(bridge.begin(2)&&bridge.capture(2,1,ram,gpr)&&!bridge.capture(2,0,ram,gpr)&&!bridge.end(2,1,true)&&bridge.latest()==frame);
    // Invalid guest source rejected; unchanged prior immutable publication.
    assert(bridge.begin(3));put32(ram,descriptor,0);assert(!bridge.capture(3,0,ram,gpr)&&!bridge.end(3,0,true));put32(ram,descriptor,NativeHudBuiltinFontVa);
    assert(bridge.begin(4)&&bridge.capture(4,0,ram,gpr)&&!bridge.end(4,0,false)&&bridge.latest()==frame);
    // Frame marker mismatch and bounds.
    assert(bridge.begin(5)&&!bridge.capture(4,0,ram,gpr)&&!bridge.capture(5,8193,ram,gpr)&&!bridge.end(5,8193,true));
    assert(bridge.begin(6)&&bridge.capture(6,1,ram,gpr)&&!bridge.end(6,0,true));
    assert(bridge.begin(7));for(size_t i=0;i<2048;++i)assert(bridge.capture(7,0,ram,gpr));assert(!bridge.capture(7,0,ram,gpr)&&!bridge.end(7,0,true));
    // Tampered original block may be captured numerically, but exact import merge rejects it.
    const auto& t=font.archive->textures[font.records[letter].packedIndex];ram[NativeHudBuiltinFontVa+t.texelOffset]^=1;
    assert(bridge.begin(8)&&bridge.capture(8,0,ram,gpr)&&bridge.end(8,0,true));assert(!mergeNativeHudGlyphs(NativeHudSceneFrame{8,{}},font,*bridge.latest(),merged));
    // Empty complete frame clears stale state; previous frame remains independent.
    assert(bridge.begin(9)&&bridge.end(9,0,true)&&bridge.latest()->glyphs.empty()&&frame->glyphs.size()==3);
    assert(bridge.begin(10)&&bridge.abort(10)&&bridge.latest()->frameId==9);
    std::puts("native glyph live bridge PASS");
}

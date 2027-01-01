#pragma once
// Diagnostic only. Complete semantic validation of exact level0 GIF span before
// first omitted write. Must call at the actual generic parser tag boundary,
// with state lock held and earlier commands consumed. Never authorizes raster omission.
#include "native_blur_backend_receipt.h"
#include <cstring>
#include <span>
namespace drakengard {
struct BlurPreflightInherited {
 bool prmodecont{}; uint64_t alpha2{},scanmsk{},dthe{},fba2{}; bool pabe{};
};
inline bool blurPreflightInheritedValid(const BlurPreflightInherited& s) noexcept {
 return s.prmodecont && (s.alpha2==0x44||s.alpha2==0x8000000064ull) && !s.scanmsk && !s.dthe && !s.fba2 && !s.pabe;
}
inline bool blurPacketPreflight(std::span<const uint8_t> bytes,const NativeFieldBlurInput& in,const BlurPreflightInherited& s)noexcept {
 if(bytes.size()!=154*16||!validNativeFieldBlurInput(in)||!blurPreflightInheritedValid(s))return false;
 auto word=[&](size_t o){uint64_t w;std::memcpy(&w,bytes.data()+o,8);return w;};
 auto q=[&](size_t o,uint64_t l,uint64_t h){return word(o)==l&&word(o+8)==h;};
 // TEXFLUSH payload word is ignored by GS::writeRegisterUnlocked, only
 // exact register selector is relevant. TEX0 REGLIST's padding is ignored.
 if(!q(0,0x1000000000000007ull,0xe)||word(0x18)!=0x3f||!q(0x20,0x13a000000,0x4f)||!q(0x30,0x30000,0x48)||!q(0x40,0x60,0x15)||!q(0x50,0,0x19)||!q(0x60,0x80,0x3b)||!q(0x70,1,0x46)||
 !q(0x80,0x2400000000000001ull,0x19)||!q(0x90,5,0x80808080)||!q(0xa0,0x118b400000000001ull,0xe)||!q(0xb0,0xff000000ff0000ull,0x41)||
 !q(0xc0,0x1400000000000001ull,7)||word(0xd0)!=0x2a8028a00ull||!q(0xe0,0x1000000000000001ull,0xe)||!q(0xf0,0xff00000000040140ull,0x4d)||!q(0x100,0x4400000000000014ull,0x5353)||
 !q(0x390,0x1000000000000001ull,0xe)||!q(0x3a0,0xff00000000040160ull,0x4d)||!q(0x3b0,0x4400000000000014ull,0x5353)||
 !q(0x640,0x1000000000000001ull,0xe)||!q(0x650,0x44,0x43)||!q(0x660,0x11ab400000000001ull,0xe)||!q(0x670,in.scissorWord,0x41)||!q(0x680,0x1000000000000001ull,0xe)||!q(0x690,in.frameWord,0x4d)||!q(0x6a0,0x2400000000000001ull,0x71)||!q(0x6b0,in.rgbaFirst,0x220112800ull)||!q(0x6c0,0x440000000000000aull,0x5353)||
 !q(0x810,0x2400000000000001ull,0x71)||!q(0x820,in.rgbaSecond,0x220112c00ull)||!q(0x830,0x440000000000000aull,0x5353)||!q(0x980,0x1000000000008001ull,0xe)||word(0x998)!=0x3f)return false;
 for(unsigned n=0;n<60;++n){const auto e=nativeBlurSpriteExpected(in,n);const auto off=nativeBlurSpritePortOffset(n)-24; if(!q(off,e.u0|(uint64_t(e.v0)<<16),e.x0|(uint64_t(e.y0)<<16))||!q(off+16,e.u1|(uint64_t(e.v1)<<16),e.x1|(uint64_t(e.y1)<<16)))return false;}
 return true;
}
}

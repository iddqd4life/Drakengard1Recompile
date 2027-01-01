#pragma once
#include "native_hud_glyph_guest.h"
#include "native_hud_font.h"
#include <optional>
#include <cstdlib>
namespace drakengard {
// Original 2a6708 at 2a6ba8..2a6bc0. 2a6200 plus the rest of the
// non-sentinel glyph body write only current graphics builder/packet.
// Keep owner setup/seal and native source ordering; no synthetic packet.
inline bool nativeGlyphDirectEnabled()noexcept {
 static const bool enabled=[] {const char* v=std::getenv("DRAKENGARD_NATIVE_GLYPH_DIRECT");return v&&v[0]=='1'&&v[1]=='\0';}();
 return enabled;
}
struct NativeGlyphDirectPlan {uint32_t owner{},caller{},result{},quotient{},remainder{};};
inline std::optional<NativeGlyphDirectPlan> prepareNativeGlyphDirect(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr)noexcept {
 constexpr uint32_t builder=0x4f94f0, descriptor=0x4f9218;
 if(gpr[4]!=descriptor||gpr[5]!=builder||!nativeHudRange(builder,0x34,ram.size()))return {};
 uint32_t owner{},caller=gpr[31];
 if(caller==0x166ae0||caller==0x166b24)owner=0x166530;
 else if(caller==0x2a6c7c&&nativeHudRange(gpr[29],0x70,ram.size())){
  caller=nativeHudU32(ram,gpr[29]+0x68);
  if(caller==0x2bfd28||caller==0x2bfd70)owner=0x2bf9c8;
  else if(caller==0x2dcc98||caller==0x2dcd0c)owner=0x2dca38;
 }
 if(!owner)return {};
 // All admitted groups initialize 4f94f0 from 4f9254 and write real
 // setup commands before calling the leaf; retaining those commands
 // makes the original footer valid even when every glyph is native.
 const auto start=nativeHudU32(ram,builder),cursor=nativeHudU32(ram,builder+4),
   packet=nativeHudU32(ram,builder+8),count=nativeHudU32(ram,builder+12),tag=nativeHudU32(ram,builder+32);
 if(start<0x10000||start!=nativeHudU32(ram,0x4f9254)||packet<start||cursor<=packet||tag<packet||tag>=cursor||
    ((start|packet|cursor|tag)&15u)||!nativeHudRange(start,cursor-start,ram.size())||!count||count>0xffff)return {};
 NativeHudGlyphTraceData d{};
 if(!decodeNativeHudGlyphTrace(ram,gpr,d)||d.font!=NativeHudBuiltinFontVa||
    d.headerWord!=0x00010136u||d.fontField4!=224||d.nominal!=24||d.bitmapRel!=0x410||d.stride!=288||
    d.sentinel||!d.blockValid||d.metric<0||d.metric>24||d.packedIndex<0||d.packedIndex>=224||
    d.destinationSize<=0||d.destinationSize>4096||d.r>255||d.g>255||d.b>255||d.alpha>255)return {};
 const uint32_t product=uint32_t(d.metric*d.destinationSize),q=product/24u,r=product%24u;
 return NativeGlyphDirectPlan{owner,caller,gpr[6]+16u*(q+1u),q,r};
}
}

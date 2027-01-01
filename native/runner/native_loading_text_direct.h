#pragma once
#include "native_hud_glyph_live.h"
#include <optional>
#include <cstdlib>
namespace drakengard {
// Source 2a47dc uses 31adf0 first. Its formatted bytes are consumed by
// 2a4a60 (newline/cursor), 2a6bf4 (byte iteration), 2a6708 (font metric).
// No legacy packet allocation, font cache or VRAM state is needed here.
inline bool nativeLoadingTextDirectEnabled() noexcept {static const bool on=[] {const char* v=std::getenv("DRAKENGARD_NATIVE_LOADING_TEXT_DIRECT");return v&&v[0]=='1'&&v[1]=='\0';}();return on;}
struct NativeFormattedTextPlan {
 struct Glyph {NativeHudGlyphTraceData source{};uint64_t blockHash{};};
 uint32_t cursorX{},cursorY{};std::vector<Glyph> glyphs;
};
inline std::optional<NativeFormattedTextPlan> prepareNativeLoadingFormattedText(std::span<const uint8_t> ram,uint32_t descriptor,uint32_t formatted) noexcept {
 try {
  constexpr uint32_t dfont=0x4f9218u;
  if(descriptor!=0x4f90c0u||!nativeHudRange(descriptor,0x158,ram.size())||!nativeHudRange(formatted,512,ram.size())||!nativeHudRange(dfont,4,ram.size()))return {};
  const uint32_t f=nativeHudU32(ram,dfont);if(f!=NativeHudBuiltinFontVa||!nativeHudRange(f,NativeHudBuiltinFontExtent,ram.size())||nativeHudU32(ram,f)!=0x00010136u||nativeHudU16(ram,f+4)!=224||nativeHudU16(ram,f+6)!=24||nativeHudU32(ram,f+8)!=0x410||nativeHudU32(ram,f+12)!=288)return {};
  auto w=[&](uint32_t off){return nativeHudU32(ram,descriptor+off);};
  if(!w(0x14c)||w(0x148)==0||w(0x148)>4096||w(0x12c)!=0xffffu||w(0x138)>255||w(0x13c)>255||w(0x140)>255||w(0x144)>255)return {};
  const auto xs=int32_t(w(0x150)),ys=int32_t(w(0x154)),size=int32_t(w(0x148));
  int64_t x=int32_t(w(0x124)),y=int32_t(w(0x128));
  const auto text=ram.subspan(formatted,512);const auto nul=std::find(text.begin(),text.end(),uint8_t(0));if(nul==text.end())return {};
  NativeFormattedTextPlan out;out.glyphs.reserve(size_t(nul-text.begin()));
  int64_t lineX=x*16+xs;
  for(auto it=text.begin();it!=nul;++it){
   if(*it==10){x=int32_t(w(0x130));y+=size+1;lineX=x*16+xs;continue;}
   if(out.glyphs.size()>=128)return {};
   const int64_t py=y*16+ys;
   if(lineX<INT32_MIN+0x6c00||lineX>INT32_MAX||py<INT32_MIN+0x7100||py>INT32_MAX)return {};
   NativeHudGlyphTraceData d{};d.descriptor=dfont;d.font=f;d.headerWord=0x00010136u;d.fontField4=224;d.nominal=24;d.bitmapRel=0x410;d.stride=288;d.code=*it;d.record=f+16+4*d.code;d.metric=int16_t(nativeHudU16(ram,d.record));d.packedIndex=int16_t(nativeHudU16(ram,d.record+2));d.sentinel=d.packedIndex==-1;
   if(d.metric<0||d.metric>24||d.packedIndex<-1||d.packedIndex>=224)return {};
   d.destinationX16=int32_t(lineX-0x6c00);d.destinationY16=int32_t(py-0x7100);d.destinationSize=size;d.depth=w(0x12c);d.r=w(0x138);d.g=w(0x13c);d.b=w(0x140);d.alpha=w(0x144);
   uint64_t hash=0;if(!d.sentinel){d.bitmapBlock=f+0x410+uint32_t(d.packedIndex/2)*288;d.blockValid=true;if(!nativeHudRange(d.bitmapBlock,288,ram.size()))return {};hash=nativeHudFontHash(ram.subspan(d.bitmapBlock,288));lineX+=16*(d.metric*size/24+1);if(lineX<INT32_MIN||lineX>INT32_MAX)return {};}else lineX=0; // 2a6778 delay slot: v0=0.
   out.glyphs.push_back({d,hash});
  }
  // Final non-newline line sets x from returned absolute X16; a trailing
  // newline retains reset x. Empty input does not modify either cursor.
  if(nul!=text.begin()&&*(nul-1)!=10){const int64_t v=lineX-xs;if(v<INT32_MIN||v>INT32_MAX)return {};x=v>=0?v/16:-((-v+15)/16);}
  if(x<INT32_MIN||x>INT32_MAX||y<INT32_MIN||y>INT32_MAX)return {};
  out.cursorX=uint32_t(x);out.cursorY=uint32_t(y);return out;
 }catch(...){return {};}
}
}

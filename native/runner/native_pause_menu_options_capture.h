#pragma once
#include "native_pause_menu_quad.h"
#include "native_story_menu_live.h"
#include <source_location>
namespace drakengard {
// This child transaction represents all visible draws in fn271718, not the
// surrounding weapon menu. It may be joined only into that native owner's
// current OT generation. Four textured rows then four localized text calls.
struct NativePauseOptionFrame {uint64_t generation{};uint32_t root{},selection{};std::array<uint32_t,4> attempts{};NativeHudSceneFrame content;};
class NativePauseOptionCapture {
 NativePauseOptionFrame f_{};NativeHudBuiltinFont font_{};uint32_t sp_{},sprites_{},text_{},textSp_{};bool active_{},bad_{},sealed_{},inText_{};
 bool reject(std::source_location where=std::source_location::current())noexcept{if(!bad_){static unsigned count{};if(count<24||count%120==0)std::fprintf(stderr,"[native-pause-options-reject] generation=%llu stage=%s line=%u sprites=%u sealed=%u text=%u in_text=%u attempts=%u,%u,%u,%u\n",(unsigned long long)f_.generation,where.function_name(),where.line(),sprites_,unsigned(sealed_),text_,unsigned(inText_),f_.attempts[0],f_.attempts[1],f_.attempts[2],f_.attempts[3]);++count;}bad_=true;return false;}
 static bool owner(std::span<const uint8_t>b){return nativeHudRange(0x3b4c20,0x88,b.size())&&nativeHudU32(b,0x3b4c24)==3&&(nativeHudU32(b,0x3b4c9c)&0x104u)==0x104u&&nativeHudU32(b,0x3b4ca4)==3;}
public:
 void reset()noexcept{f_={};sp_=sprites_=text_=textSp_=0;active_=bad_=sealed_=inText_=false;}
 bool active()const noexcept{return active_&&!bad_;}
 bool begin(std::span<const uint8_t>b,std::span<const uint32_t,32>g,uint64_t generation){
  if(active_||!generation||!owner(b)||g[31]!=0x271288u||!nativeHudRange(g[29],8,b.size())||nativeHudU32(b,g[29])!=0x12b404u||g[28]<0x1b84u||!nativeHudRange(g[28]-0x1b84u,4,b.size())||!nativeHudRange(0x4f9250,4,b.size()))return false;
  const auto detail=nativeHudU32(b,g[28]-0x1b84u);if(!nativeHudRange(detail,0x30,b.size()))return false;const auto sel=nativeHudU32(b,detail+0xc),root=nativeHudU32(b,0x4f9250);if(sel>3||!root)return false;
  if(!font_.archive&&(!nativeHudRange(NativeHudBuiltinFontVa,NativeHudBuiltinFontExtent,b.size())||!parseNativeHudBuiltinFont(b.subspan(NativeHudBuiltinFontVa,NativeHudBuiltinFontExtent),font_)))return false;
  f_={generation,root,sel,{},NativeHudSceneFrame{generation,{}}};sp_=g[29];sprites_=text_=textSp_=0;active_=true;bad_=sealed_=inText_=false;return true;
 }
 bool sprite(std::span<const uint8_t>b,std::span<const uint32_t,32>g){if(!active()||sealed_||sprites_>=4)return reject();auto q=nativePauseMenuOptionSource(b,g,sprites_);if(!q)return reject();q->draw.ordinal=uint32_t(f_.content.draws.size());f_.content.draws.push_back(std::move(q->draw));++sprites_;return true;}
 bool seal(std::span<const uint32_t,32>g,uint32_t pc){if(!active()||sealed_||sprites_!=4||pc!=0x271c00u||g[2]!=0x4f94f0u)return reject();sealed_=true;return true;}
 bool textBegin(std::span<const uint8_t>b,std::span<const uint32_t,32>g){
  if(!nativeHudRange(0x4fa994u,4,b.size()))return reject();const auto kpsPack=nativeHudU32(b,0x4fa994u);if(!nativeHudRange(kpsPack,0x18,b.size())||nativeHudU32(b,kpsPack)!=0x006b7066u||nativeHudU32(b,kpsPack+8)<3)return reject();const auto entry=uint64_t(kpsPack)+nativeHudU32(b,kpsPack+0x14)+0x20u;if(entry>UINT32_MAX||!nativeHudRange(size_t(entry),4,b.size()))return reject();
  if(!active()||!sealed_||inText_||text_>=4||g[31]!=0x271ca4u||g[4]!=nativeHudU32(b,size_t(entry))||g[5]!=50u+text_||int32_t(g[6])>54||g[7]!=22u+32u*text_||g[8]!=18||g[9]!=128||g[10]!=(text_==f_.selection?0u:20u)||g[11]!=g[10]||!nativeHudRange(g[29],28,b.size())||nativeHudU32(b,g[29])!=g[10]||nativeHudU32(b,g[29]+8)||nativeHudU32(b,g[29]+16)||nativeHudU32(b,g[29]+24))return reject();
  textSp_=g[29];inText_=true;return true;
 }
 bool glyph(std::span<const uint8_t>b,std::span<const uint32_t,32>g){
  if(!active()||!inText_||f_.content.draws.size()>1024)return reject();const auto slot=nativeStoryReadMapGlyphSlot(b,g);NativeHudGlyphTraceData d{};if(slot.slot!=154||slot.wrapperCaller!=0x271ca4||uint64_t(g[29])+0x350u!=textSp_||!decodeNativeHudGlyphTrace(b,g,d)||d.depth!=0xffffu||d.font!=NativeHudBuiltinFontVa||!matchNativeHudGlyphSource(font_,b,d.font,d.code))return reject();
  ++f_.attempts[text_];NativeHudSceneSubmission out;const NativeHudGlyphInput in{d.code,g[31],d.destinationX16,d.destinationY16,d.destinationSize,d.depth,d.r,d.g,d.b,d.alpha};const auto result=resolveNativeHudGlyph(font_,in,uint32_t(f_.content.draws.size()),out);if(result==NativeHudGlyphResolve::Skip&&d.sentinel)return true;if(result!=NativeHudGlyphResolve::Draw||!d.blockValid)return reject();f_.content.draws.push_back(std::move(out));return true;
 }
 bool textEnd(std::span<const uint32_t,32>g){if(!active()||!inText_||g[29]!=textSp_||!f_.attempts[text_])return reject();inText_=false;++text_;return true;}
 std::optional<NativePauseOptionFrame> finish(std::span<const uint8_t>b,std::span<const uint32_t,32>g,uint64_t generation){const bool ok=active()&&sealed_&&sprites_==4&&text_==4&&!inText_&&g[31]==0x271288u&&uint64_t(g[29])+0xa0u==sp_&&generation==f_.generation&&owner(b)&&nativeHudU32(b,0x4f9250)==f_.root;active_=false;if(!ok)return {};return std::move(f_);}
};
}

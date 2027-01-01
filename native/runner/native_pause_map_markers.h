#pragma once
#include "native_pause_map_panel.h"
namespace drakengard {
// The original caller computes f13 at 26E4F8/26E51C or 26E868..26E8C8.
// Capture at its real JAL and compare the wrapper leaf bit-for-bit: 2A9EDC
// saves f13 into f21, 2A9F0C restores it before 2A9754. No host rounding guess.
struct NativePauseMarkerArgsReceipt {
 uint32_t caller{},parentSp{},texture{},builder{},x{},y{},depth{},alpha{},red{},green{},angle{},scale{};
 static std::optional<NativePauseMarkerArgsReceipt> capture(uint32_t pc,std::span<const uint32_t,32> g,float angle,float scale)noexcept{
  if((pc!=0x26e554u&&pc!=0x26e950u)||g[29]<0xc0u||g[4]<0x10000u||g[5]!=0x4f94f0u||!std::isfinite(angle)||!std::isfinite(scale)||scale<0.f)return {};
  return NativePauseMarkerArgsReceipt{pc+8,g[29],g[4],g[5],g[6],g[7],g[8],g[9],g[10],g[11],std::bit_cast<uint32_t>(angle),std::bit_cast<uint32_t>(scale)};
 }
 bool matches(uint32_t ra,std::span<const uint32_t,32> g,const NativeHudRectArgs& a,float theta,float factor)const noexcept{
  return ra==caller&&g[31]==0x2a9f6cu&&uint64_t(g[29])+0xc0u==parentSp&&a.zimAddress==texture&&g[5]==builder&&g[6]==x&&g[7]==y&&g[8]==depth&&g[9]==alpha&&g[10]==red&&g[11]==green&&std::bit_cast<uint32_t>(theta)==angle&&std::bit_cast<uint32_t>(factor)==scale;
 }
};
struct NativePauseMapMarker{uint32_t group{},actor{},row{},test{},depth{};NativeHudSceneSubmission draw;};
// 26D120 stable-map markers. Source is the original actor/map table and
// transformed sprite arguments, including original selector and pulse.
// This helper does not enumerate/guess missing actors and never reads GIF.
inline std::optional<NativePauseMapMarker> nativePauseMapMarkerSource(std::span<const uint8_t>b,std::span<const uint32_t,32>g,float angle,float scale,uint32_t* why=nullptr,const NativePauseMarkerArgsReceipt* receipt=nullptr){
 auto fail=[&](uint32_t code)->std::optional<NativePauseMapMarker>{if(why)*why=code;return std::nullopt;};
 using namespace nativeSpriteMath;auto word=[&](uint32_t p,uint32_t& v){if(!nativeHudRange(p,4,b.size()))return false;v=nativeHudU32(b,p);return true;};
 if(g[28]<0x42d8u||!nativeHudRange(g[28]-0x1b88,4,b.size())||!nativeHudRange(g[28]-0x42d8,20,b.size())||!nativeHudRange(g[29],0x13c,b.size())||g[5]!=0x4f94f0u)return fail(1);
 const auto menu=nativeHudU32(b,g[28]-0x1b88);if(!nativeHudRange(menu,0xd4,b.size())||nativeHudU32(b,menu)!=1||nativeHudU32(b,menu+4)<4||nativeHudU32(b,menu+4)>7)return fail(2);
 NativeHudRectArgs a{};if(!captureNativeHudRectArgs(g,word,a)||a.red!=128||a.green!=128||a.blue!=128||a.w!=-1||a.h!=-1||a.sx||a.sy||a.sw!=-1||a.sh!=-1||a.bindingHint!=-1||std::bit_cast<uint32_t>(angle)!=nativeHudU32(b,g[29]+0xa8))return fail(3);
 const uint32_t caller=nativeHudOuterCaller(g,word),parent=g[29]+0xc0,idx=nativeHudU32(b,parent+0x6c),count=nativeHudU32(b,parent+0x70),savedS2=nativeHudU32(b,g[29]+0x70),savedS5=nativeHudU32(b,g[29]+0x88),savedS6=nativeHudU32(b,g[29]+0x90);if(int32_t(nativeHudU32(b,parent+0x64))!=a.x||int32_t(nativeHudU32(b,parent+0x68))!=a.y)return fail(4);
 uint32_t row{},test{},group{},actor{},expectedAlpha{};float expectedScale{};const int pulse=std::max(0,int32_t(nativeHudU32(b,menu+0x14))-10);if(pulse>26)return fail(5);
 const auto pulseAlpha=uint32_t(((26-pulse)*64)/26);
 if(caller==0x26e1d0u||caller==0x26e55cu){
  if((caller==0x26e1d0u&&g[31]!=0x2aa28cu)||(caller==0x26e55cu&&g[31]!=0x2a9f6cu)||count>48||idx>=count||savedS2!=0x572920u+560u*idx||!nativeHudRange(savedS2,0x230,b.size())||nativeHudU32(b,savedS2+0x220)>32||savedS6>=nativeHudU32(b,savedS2+0x220)||!savedS5||a.depth!=53000u+savedS5-1||savedS5>1536)return fail(6);
  const uint32_t entry=savedS2+0x20+savedS6*16;const float x=bits(nativeHudU32(b,entry)),y=bits(nativeHudU32(b,entry+8));const float xmin=bits(nativeHudU32(b,menu+0x20)),xmax=bits(nativeHudU32(b,menu+0x24)),ymin=bits(nativeHudU32(b,menu+0x28)),ymax=bits(nativeHudU32(b,menu+0x2c));if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(xmin)||!std::isfinite(xmax)||!std::isfinite(ymin)||!std::isfinite(ymax)||x<xmin||x>xmax||y<ymin||y>ymax)return fail(7);
  group=caller==0x26e1d0u?0:1;actor=idx*32+savedS6;row=group==0?31:36;test=group==0?0x33001u:0x21001u;expectedAlpha=group==0?64:pulseAlpha;expectedScale=group==0?1.f:scale;const auto markerFlag=nativeHudU32(b,entry+12);if((group==0&&markerFlag==1)||(group==1&&!markerFlag)||a.updateBinding!=(group==0?0u:1u))return fail(8);
 }else if(caller==0x26e958u){
  if(g[31]!=0x2a9f6cu||idx>=4||savedS6!=idx*24||savedS2!=savedS6+0x70||!nativeHudRange(menu+savedS2,16,b.size())||!nativeHudU32(b,menu+savedS2+4)||savedS5!=uint32_t(pulse)||a.updateBinding!=1||a.depth!=54000u+idx)return fail(9);
  const auto entry=menu+savedS2;const int32_t type=int32_t(nativeHudU32(b,entry));const float x=bits(nativeHudU32(b,entry+8)),y=bits(nativeHudU32(b,entry+12)),xmin=bits(nativeHudU32(b,menu+0x20)),xmax=bits(nativeHudU32(b,menu+0x24)),ymin=bits(nativeHudU32(b,menu+0x28)),ymax=bits(nativeHudU32(b,menu+0x2c));if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(xmin)||!std::isfinite(xmax)||!std::isfinite(ymin)||!std::isfinite(ymax)||x<xmin||x>xmax||y<ymin||y>ymax)return fail(10);
  group=2;actor=idx;row=type==2?32:33;test=0x33001u;expectedAlpha=type==2?64:pulseAlpha;expectedScale=type==2?1.f:scale;
 }else return fail(11);
 if((group==0&&receipt)||(group!=0&&(!receipt||!receipt->matches(caller,g,a,angle,scale))))return fail(19);
 if(a.alpha!=expectedAlpha||std::bit_cast<uint32_t>(scale)!=std::bit_cast<uint32_t>(expectedScale)||!std::isfinite(scale)||!std::isfinite(angle)||!nativeHudRange(0x4fa9b4,4,b.size())){static unsigned n{};if(n++<24)std::fprintf(stderr,"[native-pause-marker-pulse-reject] caller=%x gp=%x pulse=%d alpha=%u expected_alpha=%u scale=%08x expected_scale=%08x constants=%08x,%08x,%08x,%08x,%08x\n",caller,g[28],pulse,a.alpha,expectedAlpha,std::bit_cast<uint32_t>(scale),std::bit_cast<uint32_t>(expectedScale),nativeHudU32(b,g[28]-0x42d8),nativeHudU32(b,g[28]-0x42d4),nativeHudU32(b,g[28]-0x42d0),nativeHudU32(b,g[28]-0x42cc),nativeHudU32(b,g[28]-0x42c8));return fail(12);}
 const auto pack=nativeHudU32(b,0x4fa9b4);if(!nativeHudRange(pack,0x18,b.size())||nativeHudU32(b,pack)!=0x006b7066u||nativeHudU32(b,pack+8)<=row)return fail(13);const uint64_t rowAddr=uint64_t(pack)+nativeHudU32(b,pack+0x14)+16u*row;if(rowAddr>UINT32_MAX||!nativeHudRange(size_t(rowAddr),4,b.size())||nativeHudU32(b,size_t(rowAddr))!=a.zimAddress)return fail(14);
  NativeHudTexture src{};uint64_t id{};if(!readNativeHudGuestTexture(b,a.zimAddress,src)||!nativeHudContentIdentity(b,src,id))return fail(15);if(src.width>65535u||src.height>65535u||!nativeSpriteExactCornersAdmitted(a.x,a.y,int32_t(src.width),int32_t(src.height),-int32_t(src.width)/2,-int32_t(src.height)/2,scale,scale,angle,true))return fail(17);auto archive=nativeHudFreezeLiveSource(b,src,NativeHudLiveSourceRoot,id);if(!archive)return fail(16);
  NativePauseMapMarker out{group,actor,row,test,a.depth,{}};auto& d=out.draw;d.sourceFunction=0x2a9754u;d.gameCaller=caller;d.archive=std::move(archive);d.contentId=id;if(!decodeNativeHudTransformedRect(a,d.archive->textures[0],angle,scale,d.rect))return fail(18);return out;
}
}

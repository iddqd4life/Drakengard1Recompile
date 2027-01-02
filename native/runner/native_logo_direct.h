#pragma once
#include "native_menu_scene_proposal.h"
#include "native_scene_mode.h"
#include <array>
#include <optional>
#include <stdlib.h>
#include <cstdio>
namespace drakengard {
// This native producer never emits/links the logo draw or upload DMA tags.
// A mixed old renderer still owns the frame allocator and display chain;
// preserve the initially unoccupied slot and reserve only its next empty
// builder sentinel (as the original fn2e1604 tail initializes), not fake draw
// bytes. Preserve the lazy asset relocation state from 2a78ac/2a7904.
inline bool nativeLogoDirectEnabled() noexcept {
 static const bool requested=[] {const char* v=std::getenv("DRAKENGARD_NATIVE_LOGO_DIRECT");return v&&v[0]=='1'&&v[1]=='\0';}();return requested&&nativeRenderExclusive();
}
struct NativeLogoDirectPlan {uint64_t frame{};uint32_t root{},cursor{},end{},oldTail{},guestTexture{},row{};uint8_t alpha{};bool relocate{};std::array<uint32_t,4> relocs{};};
inline bool nativeLogoSourceActive(std::span<const uint8_t> ram,uint32_t pc,uint32_t caller,uint32_t object) noexcept {
 return pc==0x2e1604u&&caller==0x2e4f24u&&object==0x504b40u&&nativeHudRange(object,0x19cu,ram.size())&&ram[object+0x10]==0&&int8_t(ram[object+0x12])>0&&nativeHudU32(ram,object+0x194)!=0;
}
inline std::optional<NativeLogoDirectPlan> prepareNativeLogoDirectPlan(std::span<const uint8_t> ram,uint64_t frame,uint32_t pc,uint32_t caller,uint32_t object,uint32_t pack,uint32_t row,uint8_t alpha,const NativeMenuUiResource& resource,NativeHudSceneSubmission& draw) noexcept {
 auto fail=[&](const char* reason,uint32_t a=0,uint32_t b=0,uint32_t c=0)->std::optional<NativeLogoDirectPlan>{std::fprintf(stderr,"[native-logo-direct-reject] stage=plan reason=%s frame=%llu pack=%x row=%u alpha=%u a=%x b=%x c=%x\n",reason,(unsigned long long)frame,pack,row,unsigned(alpha),a,b,c);return {};};
 try {
  if(!frame||!nativeLogoSourceActive(ram,pc,caller,object)||!resource.archive||resource.archive->rootIndex!=1075u||nativeHudU32(ram,object+0x198)!=pack||ram[object+0x16]!=row||row>=128||ram[object+0x17]!=alpha||!nativeHudRange(0x4f9250,0x2d4,ram.size())||!nativeHudRange(pack,resource.archive->bytes.size(),ram.size())||row>=resource.originalRows.size())return fail("source");
  const auto root=nativeHudU32(ram,0x4f9250),cursor=nativeHudU32(ram,0x4f9254),oldTail=nativeHudU32(ram,0x4f94c0);
  if(root<0x10000u||(root&15u)||(cursor&15u)||uint64_t(root)+164u*16u>cursor||uint64_t(cursor)+16u>uint64_t(root)+0x23000u||uint64_t(cursor)+16u>ram.size()||oldTail!=uint64_t(root)+154u*16u)return fail("allocator",root,cursor,oldTail);
  auto overlaps=[&](uint32_t a,size_t n){return uint64_t(root)<uint64_t(a)+n&&a<uint64_t(cursor)+16u;};if(overlaps(object,0x19c)||overlaps(pack,resource.archive->bytes.size())||overlaps(0x4f9250,0x2d4))return fail("overlap",root,cursor,oldTail);
  const auto table=nativeHudU32(ram,pack+0x14);const uint64_t rowAddress=uint64_t(pack)+table+16u*row;if(rowAddress>UINT32_MAX||!nativeHudRange(size_t(rowAddress),16,ram.size()))return fail("table",table,uint32_t(rowAddress));
  const uint32_t guest=nativeHudU32(ram,size_t(rowAddress));NativeHudTexture t{};uint64_t id{};if(!readNativeHudGuestTexture(ram,guest,t)||!nativeHudContentIdentity(ram,t,id)||!resolveNativeMenuUiRow(resource,{1075u,pack,row},ram,t,id))return fail("resource",guest,t.width,t.height);
  // 2a78ac sets wZIM initialized=1; 2a7904 adds base to +4 of each 16-byte address record. This exact known layout is four records at +80. Validate both first use and already relocated form against original source, not a guessed pointer. No texture upload data modified.
  const auto disk=std::span<const uint8_t>(resource.archive->bytes);const auto offset=resource.archive->textures[row].entryOffset;const auto expectedSize=resource.originalRows[row].size;
  if(!nativeHudRange(offset,expectedSize,disk.size())||!nativeHudRange(guest,expectedSize,ram.size())||nativeHudU32(ram,guest+0x18)!=0x80u||nativeHudU32(disk,offset+0x18)!=0x80u||uint64_t(nativeHudU32(ram,guest+8))*3+nativeHudU32(ram,guest+12)!=4||uint64_t(nativeHudU32(disk,offset+8))*3+nativeHudU32(disk,offset+12)!=4)return fail("relocation_layout",guest,nativeHudU32(ram,guest+0x18),nativeHudU32(ram,guest+0x1c));
  const uint32_t flag=nativeHudU32(ram,guest+0x1c);if(flag>1||nativeHudU32(disk,offset+0x1c)!=0)return fail("relocation_flag",guest,flag);
  NativeLogoDirectPlan plan{frame,root,cursor,cursor+16u,oldTail,guest,row,alpha,flag==0,{}};
  for(unsigned i=0;i<4;i++){const uint32_t rel=nativeHudU32(disk,offset+0x84u+i*16u);if(rel>=expectedSize||uint64_t(guest)+rel>=ram.size())return fail("relocation_range",guest,rel,i);plan.relocs[i]=guest+rel;if(nativeHudU32(ram,guest+0x84u+i*16u)!=(flag?plan.relocs[i]:rel))return fail("relocation_value",i,nativeHudU32(ram,guest+0x84u+i*16u),flag?plan.relocs[i]:rel);}
   NativeHudSceneSubmission d{};d.ordinal=0;d.sourceFunction=pc;d.gameCaller=caller;d.archive=resource.archive;d.entryIndex=row;d.contentId=id;
   const auto& texture=d.archive->textures[row];
   // Keep only semantic material/identity on the CPU. The existing title GPU
   // pass expands this exact direct-logo source to the authenticated full image.
    // Keep source alpha as an unnormalized byte; normalization is logo-shader only.
    d.rect.rgbaScale={1.f,1.f,1.f,float(alpha&255u)};
   d.rect.texture={texture.texelOffset,texture.paletteOffset,texture.bitsPerTexel,texture.width};
   d.rect.textureHeight=texture.height;d.rect.depth=0xffffu;
   draw=std::move(d);return plan;
 }catch(...){return fail("exception");}
}
template<class Write32,class Write64> inline void commitNativeLogoDirectPlan(const NativeLogoDirectPlan& p,Write32&& w32,Write64&& w64){
 // The old OT slot and old tag stay unchanged. Do not initialize a fake logo command.
 // Exact logical result of the common empty builder tail, only one unused sentinel reserved.
 if(p.relocate){w32(p.guestTexture+0x1c,1u);for(unsigned i=0;i<4;i++)w32(p.guestTexture+0x84u+i*16u,p.relocs[i]);}
 w32(0x4f94f0u,p.cursor);w32(0x4f94f4u,p.end);w32(0x4f94f8u,p.cursor);w32(0x4f94fcu,UINT32_MAX);w32(0x4f9500u,1u);w32(0x4f9510u,0u);w64(0x4f9518u,0u);w32(0x4f9520u,0u);w32(0x4f9254u,p.end);
}
}

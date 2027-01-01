#pragma once
#include "native_aerial_effect_source.h"
#include "native_hud_guest.h"
#include "native_sprite_corners.h"
#include <cstring>
namespace drakengard {
inline bool nativeAerialFullSourceEnabled() noexcept {static const bool flag=[] {const char* q=std::getenv("DRAKENGARD_NATIVE_AERIAL_FULL_SOURCE");return q&&q[0]=='1'&&!q[1];}();return flag;}
inline bool nativeAerialFullReferenceEnabled() noexcept {static const bool flag=[] {const char* q=std::getenv("DRAKENGARD_NATIVE_AERIAL_FULL_REFERENCE");return q&&q[0]=='1'&&!q[1];}();return flag;}
struct NativeAerialFullSource {
 uint64_t frame{};uint32_t group{},cursor{},end{},assetMeta{};uint16_t assetMetaHalf{};uint64_t binding{};
 NativeHudRectArgs sprite{};NativeHudTexture texture{};float angle{},returnF0{},distanceSquared{};uint32_t alpha{},lo{};bool condition{};
 std::shared_ptr<const AerialPlan> plan;
};
// Original 1CD29C..1CD31C, opcode 460C0044 is sqrt.s f1,f12.
// The current pinned lift corrects the raw generated sqrt operand to f12.
// Finite nonnegative squared distance, nonzero 230 divisor, bounded return.
// Keep separate binary32 operations as original, never fuse multiply/subtract.
struct NativeAerialFalloff {float value{};uint32_t alpha{};bool negative{};};
inline NativeAerialFalloff nativeAerialOriginalFalloff(float distanceSquared) noexcept {
 const float radial=std::sqrt(distanceSquared);volatile float ratio=radial/230.f;
 volatile float squared=ratio*ratio;volatile float raw=1.f-squared;
 const bool negative=raw<0.f;const float value=negative?0.f:raw;
 volatile float scaled=value*128.f;return {value,uint32_t(scaled),negative};
}
inline std::optional<NativeAerialFullSource> prepareNativeAerialFullSource(std::span<const uint8_t> b,uint64_t frame,uint32_t pc,uint32_t sp,uint32_t descriptor,int32_t halfW,int32_t halfH,float angle) {
 auto fail=[&](const char* reason)->std::optional<NativeAerialFullSource>{
  if(nativeAerialFullSourceEnabled()||nativeAerialFullReferenceEnabled()){
   auto rd=[&](uint32_t p){return nativeHudRange(p,4,b.size())?nativeHudU32(b,p):0u;};const auto guest=rd(descriptor);
   std::fprintf(stderr,"[native-aerial-full-preflight-reject] frame=%llu reason=%s pc=%x sp=%x descriptor=%x owner=%x return=%x saved_descriptor=%x half=%d,%d angle=%08x bbox=%d,%d,%d,%d rgba=%u,%u,%u,%u projected=%d,%d guest=%x meta=%x meta4=%x root=%x cursor=%x tail=%x\n",(unsigned long long)frame,reason,pc,sp,descriptor,rd(sp+0x128),rd(sp+0x158),rd(sp+0x140),halfW,halfH,std::bit_cast<uint32_t>(angle),int32_t(rd(sp+0xd0)),int32_t(rd(sp+0xd4)),int32_t(rd(sp+0xd8)),int32_t(rd(sp+0xdc)),rd(sp+0xc4),rd(sp+0xc8),rd(sp+0xcc),rd(sp+0xc0),int32_t(rd(sp+0x50)),int32_t(rd(sp+0x54)),guest,rd(guest+0x10),rd(guest+0x24),rd(0x4f9250),rd(0x4f9254),rd(0x4f9494));
  }return {};
 };

 if(!frame||pc!=0x1cbe40u||!nativeHudRange(sp,0x170,b.size()))return fail("frame-stack");
 if(nativeHudU32(b,sp+0x158)!=0x2115ecu||nativeHudU32(b,sp+0x140)!=descriptor||descriptor!=nativeHudU32(b,sp+0x128)+0x10u||!nativeHudRange(descriptor,4,b.size()))return fail("caller-descriptor");
 if(halfW<=0||halfW>0x1400||halfH<=0||halfH>0x500||(halfW&15)||(halfH&15)||!std::isfinite(angle))return fail("extent-angle");
 NativeAerialFullSource s;s.frame=frame;s.group=sp;s.angle=angle;
 auto w=[&](uint32_t off){return int32_t(nativeHudU32(b,sp+off));};
 const AerialQ4 bbox{w(0xd0),w(0xd4),w(0xd8),w(0xdc)},rgba{w(0xc4),w(0xc8),w(0xcc),w(0xc0)};
 if(bbox[2]-int64_t(bbox[0])!=2*halfW||bbox[3]-int64_t(bbox[1])!=2*halfH||std::any_of(rgba.begin(),rgba.end(),[](int32_t q){return q<0||q>255;}))return fail("bbox-color");
 const AerialColor color{uint8_t(rgba[0]),uint8_t(rgba[1]),uint8_t(rgba[2]),uint8_t(rgba[3])};
 NativeAerialSourceCapture capture;if(!capture.begin(frame,sp,0x2115ec,bbox,color))return fail("mask-bbox");
 const uint32_t guest=nativeHudU32(b,descriptor);uint64_t id{};if(!readNativeHudGuestTexture(b,guest,s.texture)||s.texture.width!=128||s.texture.height!=56||s.texture.bitsPerTexel!=8||!nativeHudContentIdentity(b,s.texture,id))return fail("texture-identity");
 if(!nativeHudRange(guest,0x160,b.size())||nativeHudU32(b,guest+0x10)!=0x20u||int16_t(nativeHudU16(b,guest+0x24))<0)return fail("texture-binding");
 // Only semantic mutable TEX0 fields from 2A8348/874C; preceding SH delay slots write packet payload, never source metadata.
 // native texture identity/pixels never read legacy generated tags.
 s.assetMeta=guest+0x20;s.assetMetaHalf=nativeHudU16(b,s.assetMeta+4);const auto tex0=nativeHudU64(b,s.assetMeta+0x18);s.binding=(tex0&~(uint64_t(0x3fff)|uint64_t(0x3fff)<<37))|0x2740u|(uint64_t(0x2720u)<<37);
 s.sprite={guest,(bbox[0]+bbox[2])/32-0x6c0,(bbox[1]+bbox[3])/32-0x710,0,64,128,128,128,halfW/8,halfH/8,0,0,-1,-1,0x2720,1};
 const int64_t y3AbsBound=std::abs(int64_t(s.sprite.y))+2*(32+64);
 if(!nativeSpriteExactCornersAdmitted(s.sprite.x,s.sprite.y,s.sprite.w,s.sprite.h,-s.sprite.w/2,-s.sprite.h/2,1.f,1.f,angle,true)||y3AbsBound>32767)return fail("sprite-corners");
 const int64_t dx=0x800-int64_t(w(0x50)>>4),dy=0x800-int64_t(w(0x54)>>4);if(std::abs(dx)>32767||std::abs(dy)>32767||dx*dx+dy*dy>INT32_MAX)return fail("distance");
 s.distanceSquared=float(dx*dx+dy*dy);s.lo=uint32_t(dy*dy);
 const auto falloff=nativeAerialOriginalFalloff(s.distanceSquared);s.returnF0=falloff.value;s.alpha=falloff.alpha;s.condition=falloff.negative;
 const int32_t top=bbox[3]-0x500>0x8000?0x7100:0x8ef0-halfH*2;
 const AerialQ4 panel{0x6c00,top,0x6c00+halfW*2,top+halfH*2};
 const AerialQ4 clip{std::max(bbox[0],0x6c00),std::max(bbox[1],0x7100),std::min(bbox[2],0x93f0),std::min(bbox[3],0x8ef0)};
 auto floor16=[](int32_t n){return n&~15;};
 const AerialQ4 cropUV{floor16(clip[0])-0x6bf8,floor16(clip[1])-0x70f8,floor16(clip[2])-0x6bf8,floor16(clip[3])-0x70f8};
 if(!capture.sprite(0x2a9754,0x1cc3b4,id))return fail("sprite");if(!capture.panel(panel))return fail("panel");if(!capture.crop(clip,cropUV))return fail("crop");
 const AerialQ4 uv{8,floor16(panel[1])-0x70f8,panel[2]-0x6c08,floor16(panel[3])-0x7108};
 for(int32_t i=0;i<5;++i)if(!capture.stripe(i,0x6bf8+0x200*i-0x20*i*(i-1),0x200-0x40*i,uv))return fail("stripe");
 if(!capture.center(uv))return fail("center");for(int32_t i=0;i<16;++i)if(!capture.feedback(0x408+32*(i%4),0x2e8+32*(i/4),color[3]))return fail("feedback");
 if(!capture.alpha(s.alpha))return fail("alpha");for(int32_t i=0;i<5;++i)if(!capture.final(i,8+0x200*i-0x20*i*(i-1),0x200-0x40*i,0x200-0x40*i-16))return fail("final-stripe");
 s.plan=capture.sealNativeSource(frame,sp,pc);if(!s.plan)return fail("seal");
 // Preserve only the original empty builder sentinel. Do not initialize any
 // synthetic DMA/GIF command bytes or change prior slot143 tail.
 if(!nativeHudRange(0x4f9250,0x2d4,b.size()))return fail("builder-range");const auto root=nativeHudU32(b,0x4f9250),tail=nativeHudU32(b,0x4f9494);s.cursor=nativeHudU32(b,0x4f9254);s.end=s.cursor+16u;
 if(root<0x10000u||(root&15u)||(tail&15u)||(s.cursor&15u)||uint64_t(root)+164u*16u>s.cursor||tail<root||uint64_t(tail)+16u>s.cursor||uint64_t(s.cursor)+16u>uint64_t(root)+0x23000u||!nativeHudRange(s.cursor,16,b.size()))return fail("builder-cursor");
 return s;
}
template<class W32,class W64> inline void commitNativeAerialFullSource(const NativeAerialFullSource& s,W32&& w32,W64&& w64){
 // Source texture metadata compatibility, not packet data or upload.
 w64(s.assetMeta+0x18,s.binding);
 w32(0x4f94f0,s.cursor);w32(0x4f94f4,s.end);w32(0x4f94f8,s.cursor);w32(0x4f94fc,UINT32_MAX);w32(0x4f9500,1);w32(0x4f9510,0);w64(0x4f9518,0);w32(0x4f9520,0);w32(0x4f9254,s.end);
}
inline bool nativeAerialPlansEqual(const AerialPlan& a,const AerialPlan& b){if(a.frame!=b.frame||a.group!=b.group||a.textureId!=b.textureId)return false;for(size_t i=0;i<a.draws.size();++i){const auto& x=a.draws[i];const auto& y=b.draws[i];if(x.pc!=y.pc||x.target!=y.target||x.sample!=y.sample||x.dst!=y.dst||x.uv!=y.uv||x.rgba!=y.rgba||x.additive!=y.additive||x.sharedDepth!=y.sharedDepth||x.nearest!=y.nearest)return false;}return true;}
inline void reportNativeAerialPlanMismatch(const AerialPlan& a,const AerialPlan& b){
 if(a.frame!=b.frame||a.group!=b.group||a.textureId!=b.textureId)std::fprintf(stderr,"[native-aerial-full-plan-difference] frame=%llu source_identity expected=%016llx actual=%016llx group=%x/%x\n",(unsigned long long)b.frame,(unsigned long long)a.textureId,(unsigned long long)b.textureId,a.group,b.group);
 for(size_t i=0;i<a.draws.size();++i){const auto& x=a.draws[i];const auto& y=b.draws[i];if(x.pc==y.pc&&x.target==y.target&&x.sample==y.sample&&x.dst==y.dst&&x.uv==y.uv&&x.rgba==y.rgba&&x.additive==y.additive&&x.sharedDepth==y.sharedDepth&&x.nearest==y.nearest)continue;
 const char* names[]={"pc","target","sample","dst","uv","rgba","blend","depth","nearest"};const bool equal[]={x.pc==y.pc,x.target==y.target,x.sample==y.sample,x.dst==y.dst,x.uv==y.uv,x.rgba==y.rgba,x.additive==y.additive,x.sharedDepth==y.sharedDepth,x.nearest==y.nearest};
 std::fprintf(stderr,"[native-aerial-full-plan-difference] frame=%llu op=%zu pc=%x/%x rgba=%u,%u,%u,%u/%u,%u,%u,%u dst=%d,%d,%d,%d/%d,%d,%d,%d uv=%d,%d,%d,%d/%d,%d,%d,%d fields=",(unsigned long long)b.frame,i,x.pc,y.pc,unsigned(x.rgba[0]),unsigned(x.rgba[1]),unsigned(x.rgba[2]),unsigned(x.rgba[3]),unsigned(y.rgba[0]),unsigned(y.rgba[1]),unsigned(y.rgba[2]),unsigned(y.rgba[3]),x.dst[0],x.dst[1],x.dst[2],x.dst[3],y.dst[0],y.dst[1],y.dst[2],y.dst[3],x.uv[0],x.uv[1],x.uv[2],x.uv[3],y.uv[0],y.uv[1],y.uv[2],y.uv[3]);for(unsigned k=0;k<9;++k)if(!equal[k])std::fprintf(stderr,"%s,",names[k]);std::fputc('\n',stderr);break;}
}
struct NativeAerialFullAudit {std::optional<NativeAerialFullSource> candidate;bool planMatch{},spriteMatch{};};
inline thread_local NativeAerialFullAudit nativeAerialFullAudit;
}

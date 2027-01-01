#pragma once
#include "native_hud_guest.h"
#include "native_sprite_corners.h"
#include "native_hud_alternate.h"
#include <optional>
#include <cstdlib>
#include <bit>
namespace drakengard {
// Original leaf graphics-only work, scoped to proven terminal wrappers.
// Keep original setup/seal and compact original packet cursor; no fake bytes.
inline bool nativeSpriteDirectEnabled()noexcept {
 static const bool enabled=[] {const char* v=std::getenv("DRAKENGARD_NATIVE_SPRITE_DIRECT");return v&&v[0]=='1'&&v[1]=='\0';}();return enabled;
}
inline bool nativeMinimapGroupEnabled()noexcept{static const bool on=[] {const char* q=std::getenv("DRAKENGARD_NATIVE_MINIMAP_GROUP");return q&&q[0]=='1'&&q[1]=='\0';}();return on&&nativeSpriteDirectEnabled()&&nativeSpriteExactCornersEnabled();}
// 2BAB40's 40 HP pips: original 2BB5E0..2BB600 supplies full
// 16x10 d2d row53, x=88+i*10, y=458, original centered scale and tint.
// This validates only the terminal pip draw, not the separate solid/map/flash.
inline bool nativeHealthPipDirectSource(const NativeHudRectArgs& a,const NativeHudTexture& t,uint64_t id)noexcept{
 return id==0x65e67932bffeb812ull&&t.width==16&&t.height==10&&t.bitsPerTexel==4&&a.x>=88&&a.x<=478&&(a.x-88)%10==0&&a.y==458&&a.depth==0xffffu&&a.alpha<=64u&&a.red==128&&a.green==128&&a.blue==128&&a.w==-1&&a.h==-1&&a.sx==0&&a.sy==0&&a.sw==-1&&a.sh==-1&&a.bindingHint==-1&&a.updateBinding==1;
}
// Original 2B12E8→2A9D98 wrapper preserves the parent s1 actor-bar
// record at SP+68 and parent projected vector at (SP+B0)+90. Reconstruct
// only exact authored marker args; original row28 content is local d2d.
inline bool nativeEnemyMarkerDirectSource(std::span<const uint8_t>b,std::span<const uint32_t,32>g,const NativeHudRectArgs&a,const NativeHudTexture&t,uint64_t id)noexcept{
 const uint64_t sp=g[29],parent=sp+0xb0u;if(!nativeHudRange(size_t(sp),0xb0u,b.size())||!nativeHudRange(size_t(parent),0xf0u,b.size())||nativeHudU64(b,size_t(parent)+0xe8u)!=0x2b727cu)return false;
 const auto record=nativeHudU32(b,size_t(sp)+0x68u);if(record<0x10000u||!nativeHudRange(record,0x1c,b.size()))return false;const uint32_t cls=nativeHudU16(b,record+0x16u),alpha=nativeHudU32(b,record+0x18u);if(cls<2||cls>3||alpha>128u)return false;
 const int64_t x=int32_t(nativeHudU32(b,size_t(parent)+0x90u)),y=int32_t(nativeHudU32(b,size_t(parent)+0x94u));const int32_t z=int32_t(nativeHudU32(b,size_t(parent)+0x98u));if(z<0)return false;
 return id==0x84b433acac1ea780ull&&t.width==16&&t.height==16&&t.bitsPerTexel==4&&a.x==((x-0x360)>>4)-0x6c0&&a.y==((y-0xa0)>>4)-0x710&&a.depth==uint32_t(z)/16u&&a.alpha==alpha/2&&a.red==128&&a.green==128&&a.blue==128&&a.w==-1&&a.h==-1&&a.sx==0&&a.sy==0&&a.sw==-1&&a.sh==-1&&a.bindingHint==-1&&a.updateBinding==1;
}
// Two original weapon/status HUD leaves in slot154; no change to manager
// updates, string formatting, animation, other sprites or final source seal.
inline bool nativeWeaponHudDirectEnabled()noexcept{static const bool on=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_WEAPON_HUD_DIRECT");return v&&v[0]=='1'&&!v[1];}();return on&&nativeSpriteDirectEnabled();}
inline bool nativeWeaponHudPackRow(std::span<const uint8_t>b,uint32_t base,uint32_t index,const NativeHudTexture&t,uint32_t expectedCount=0)noexcept{
 if(base<0x10000u||!nativeHudRange(base,0x80u,b.size()))return false;const auto pack=b.subspan(base);const uint32_t count=nativeHudU32(pack,8),table=nativeHudU32(pack,0x14),data=nativeHudU32(pack,0x28),payload=nativeHudU32(pack,0x2c);
 if(nativeHudU32(pack,0)!=0x006b7066u||!count||count>4096u||(expectedCount&&count!=expectedCount)||index>=count||nativeHudU32(pack,0xc)!=16u||table!=nativeHudU32(pack,0x10)||table<0x80u||data<table||uint64_t(count)*16u>data-table||!nativeHudRange(data,payload,pack.size()))return false;
 const size_t row=size_t(table)+index*16u;const uint32_t relative=nativeHudU32(pack,row+4u),size=nativeHudU32(pack,row+8u);
 return nativeHudU32(pack,row)==t.entryOffset&&nativeHudU32(pack,row+12u)==0x007a696du&&uint64_t(base)+data+relative==t.entryOffset&&size>=t.entrySize&&nativeHudRange(relative,size,payload);
}
inline bool nativeWeaponHudParent(std::span<const uint8_t>b,std::span<const uint32_t,32>g,uint32_t wrapperBytes,uint32_t outer)noexcept{
 const uint64_t sp=g[29],parent=sp+wrapperBytes;constexpr uint32_t manager=0x4f9630u;
 if(sp<0x10000u||!nativeHudRange(size_t(sp),wrapperBytes,b.size())||!nativeHudRange(size_t(parent),0xb0u,b.size())||!nativeHudRange(manager,0x1388u,b.size())||g[4]!=sp+0x50u||nativeHudU64(b,size_t(sp)+0x78u)!=manager||nativeHudU64(b,size_t(sp)+(wrapperBytes==0xc0u?0xa8u:0xa0u))!=outer)return false;
 const auto ra=nativeHudU64(b,size_t(parent)+0xa8u);return ra==0x2bddb0u||ra==0x2bde8cu;
}
inline bool nativeWeaponHudPanelSource(std::span<const uint8_t>b,std::span<const uint32_t,32>g,const NativeHudRectArgs&a,const NativeHudTexture&t,uint64_t id)noexcept{
 constexpr uint32_t manager=0x4f9630u;if(!nativeWeaponHudParent(b,g,0xb0u,0x2be92cu)||g[31]!=0x2a9e60u||!nativeHudU32(b,manager+0x1380u)||a.zimAddress!=t.entryOffset||id!=0x6356f9384b6c7b1dull||t.width!=80u||t.height!=64u||t.bitsPerTexel!=4u)return false;
 const auto pack=nativeHudU32(b,manager+0x1368u),row=nativeHudU32(b,manager+0xcbcu);if(!nativeWeaponHudPackRow(b,pack,row,t))return false;
 return a.x==548&&a.y==407&&a.depth==0xffffu&&a.alpha==64u&&a.red==b[manager+0xc36u]&&a.green==b[manager+0xc37u]&&a.blue==b[manager+0xc38u]&&a.w==-1&&a.h==-1&&a.sx==0&&a.sy==0&&a.sw==-1&&a.sh==-1&&a.bindingHint==0x3000&&a.updateBinding==1u;
}
inline bool nativeWeaponHudDigitSource(std::span<const uint8_t>b,std::span<const uint32_t,32>g,const NativeHudAlternateArgs&a,const NativeHudTexture&t)noexcept{
 constexpr uint32_t manager=0x4f9630u;const uint64_t sp=g[29],parent=sp+0xc0u;const auto&r=a.rect;
 if(!nativeWeaponHudParent(b,g,0xc0u,0x2be370u)||g[31]!=0x2c1218u||a.pc!=0x2c04c8u||a.alignment!=7u||a.scaleMode||std::bit_cast<uint32_t>(a.angle)||r.zimAddress!=t.entryOffset||t.width!=184u||t.height!=20u||t.bitsPerTexel!=4u||t.texelBytes!=1840u||t.paletteBytes!=64u)return false;
 // Exact mode4 D2D row44 selected by original ELF table 4FB128.
 if(!nativeHudRange(0x4fb138u,4,b.size())||nativeHudU32(b,manager+0xc14u)!=4u||nativeHudU32(b,0x4fb138u)!=44u)return false;
 const auto pack=nativeHudU32(b,manager+0x1384u);if(uint64_t(pack)+0x10b40u!=t.entryOffset||!nativeWeaponHudPackRow(b,pack,44u,t,80u))return false;
 // The parent formatter has already emitted the actual digit buffer.
 // Source 2BE27C..2BE36C selects its byte, preincrements S2 and S1,
 // decrements S0, then passes x=548+S1_before, sx=(digit-'0')*14.
 const uint64_t initialS2=nativeHudU64(b,size_t(parent)+0x70u),currentS2=g[18];if(initialS2!=parent+0x50u||currentS2<=parent+0x50u||currentS2>parent+0x60u)return false;
 const uint32_t index=uint32_t(currentS2-(parent+0x51u)),last=nativeHudU32(b,manager+0xcc0u);if(last>=16u||index>last)return false;
 const auto digit=b[size_t(currentS2)-1u];if(digit<'0'||digit>'9')return false;
 const int32_t x=550-14*int32_t(last)+15*int32_t(index);const auto savedS1=int32_t(nativeHudU64(b,size_t(parent)+0x68u));if(savedS1!=2-14*int32_t(last)||int32_t(g[17])!=savedS1+15*int32_t(index))return false;
 const uint32_t pulseAddress=manager+0xca0u+(last-index)*4u;const uint64_t savedS0=nativeHudU64(b,size_t(parent)+0x60u);if(savedS0!=manager+0xca0u+uint64_t(last)*4u||g[16]!=pulseAddress)return false;
 const bool pulse=nativeHudU32(b,pulseAddress)!=0;const uint32_t alpha=pulse?nativeHudU32(b,manager+0xcb4u):64u,scale=pulse?nativeHudU32(b,manager+0xcb8u):0x3f800000u;
 return r.x==x&&r.y==460&&r.depth==0xffffu&&r.alpha==alpha&&r.red==128u&&r.green==128u&&r.blue==128u&&r.w==14&&r.h==-1&&r.sx==14*(digit-'0')&&r.sy==0&&r.sw==14&&r.sh==-1&&r.bindingHint==0x3000&&r.updateBinding==1u&&std::bit_cast<uint32_t>(a.scale)==scale;
}
 struct NativeSpriteDirectPlan {uint32_t owner{},caller{},returnPc{};uint64_t v0{},v1{};bool returnRegistersUnused{};};
 // Check the legacy packed-coordinate interval without constructing a
 // destination coordinate. `edge` is the integer BR displacement for the
 // zero-angle/unit-scale path. Actual sprite edges are in [1, 4096]; reject
 // everything else before subtraction so the helper is defined for all int64.
 inline bool nativeSpritePackedAxisAdmitted(int32_t origin,int64_t edge,int32_t minimum,int32_t maximum)noexcept{
  if(edge<0||edge>4096)return false;
  return int64_t(origin)>=int64_t(minimum)-edge&&int64_t(origin)<=int64_t(maximum)-edge;
 }
inline std::optional<NativeSpriteDirectPlan> prepareNativeSpriteDirect(std::span<const uint8_t> ram,uint32_t pc,
 std::span<const uint32_t,32> gpr,float angle=0.f,float scale=1.f,bool minimapGroup=false)noexcept {
 constexpr uint32_t builder=0x4f94f0;
 const bool alt=pc==0x2c04c8||pc==0x2c0c28;
 const uint32_t raOffset=pc==0x2c04c8?0xa8:pc==0x2c0c28?0x98:0xa0;
 if(gpr[5]!=builder||!nativeHudRange(builder,0x34,ram.size())||!nativeHudRange(gpr[29],raOffset+4,ram.size()))return {};
 const uint32_t caller=nativeHudU32(ram,gpr[29]+raOffset);
 uint32_t owner{},ret{};
 if(pc==0x2a931c&&gpr[31]==0x2a9e60){
  ret=0x2a974c;
  switch(caller){
  case 0x2b6b84: owner=0x2b60bc;break;
  case 0x2b7914: owner=0x2b7220;break;
  case 0x2b7598:case 0x2b76bc:case 0x2b77c0:if(!minimapGroup)return {};owner=0x2b7220;break;
  case 0x2bb874: owner=0x2bab40;break;
  case 0x2b12f0: owner=0x2b0ce8;break;
  case 0x2be99c: owner=0x2bdec0;break;
  case 0x2be92c:if(!nativeWeaponHudDirectEnabled())return {};owner=0x2bdec0;break;
  case 0x2e1f34: owner=0x2e190c;break;
  case 0x2e42a8: case 0x2e4560: case 0x2e4870: owner=0x2e40c4;break;
  case 0x2dd3a4: owner=0x2dcea4;break;
  default:return {};
  }
 }else if(pc==0x2a9754&&gpr[31]==0x2a9f6c&&caller==0x212eac&&((angle==0.f&&scale==1.f)||nativeSpriteExactCornersEnabled())){
  // Terminal scaler/rotation source; exact CPU corners opt-in extends previous axis-aligned subset.
  owner=0x212c5c;ret=0x2a9d90;
 }else if(pc==0x2c0c28&&gpr[31]==0x2c131c&&caller==0x2bcc60){
  // MP pips: caller writes every live volatile register before use, next
  // loop iteration reloads the source f12 scale. Owner commits slot154.
  owner=0x2bbb18;ret=0x2c1128;
 }else if(pc==0x2c0c28&&gpr[31]==0x2c131c&&caller==0x2bb604){
  // HP loop increments s7 before JAL; 2BB604..2BB610 overwrite return
  // temporaries, subsequent iteration reloads all source arguments and f12.
  owner=0x2bab40;ret=0x2c1128;
 }else if(minimapGroup&&pc==0x2c04c8&&gpr[31]==0x2c1218&&(caller==0x2b7488||caller==0x2b78bc)){
  owner=0x2b7220;ret=0x2c0c20;
 }else if(pc==0x2c04c8&&gpr[31]==0x2c1218&&caller==0x2be370&&nativeWeaponHudDirectEnabled()&&nativeSpriteExactCornersEnabled()){
  owner=0x2bdec0;ret=0x2c0c20;
 }else if(pc==0x2c04c8&&gpr[31]==0x2c1218&&caller==0x2bd160&&(angle==0.f||nativeSpriteExactCornersEnabled())){
  // Terminal MP glow; source native full corner path required for nonzero angle.
  owner=0x2bbb18;ret=0x2c0c20;
 }else return {};
 if(minimapGroup&&owner!=0x2b7220)return {};
 if(!minimapGroup){const auto start=nativeHudU32(ram,builder),cursor=nativeHudU32(ram,builder+4),
   packet=nativeHudU32(ram,builder+8),count=nativeHudU32(ram,builder+12),tag=nativeHudU32(ram,builder+32);
 if(start<0x10000||start!=nativeHudU32(ram,0x4f9254)||packet<start||cursor<=packet||
   (tag&&(tag<packet||tag>=cursor))||((start|packet|cursor|tag)&15u)||
   !nativeHudRange(start,cursor-start,ram.size())||!count||count>0xffff)return {};}
 NativeHudRectArgs a{};NativeHudTexture t{};
 auto word=[&](uint32_t p,uint32_t& v){if(!nativeHudRange(p,4,ram.size()))return false;v=nativeHudU32(ram,p);return true;};
 NativeHudAlternateArgs aa{};
 if(alt){if(!captureNativeHudAlternateArgs(pc,gpr,word,angle,scale,aa))return {};a=aa.rect;}
 else if(!captureNativeHudRectArgs(gpr,word,a))return {};
 if(!readNativeHudGuestTexture(ram,a.zimAddress,t)||
    a.updateBinding!=1||(caller!=0x2b12f0u&&a.depth!=0xffffu)||a.red>255||a.green>255||a.blue>255||(!minimapGroup?a.alpha>255:(a.alpha>255&&a.alpha<0xffffff80u)))return {};
 if(caller==0x2b12f0u){uint64_t id{};if(!nativeHudContentIdentity(ram,t,id)||!nativeEnemyMarkerDirectSource(ram,gpr,a,t,id))return {};}
 if(caller==0x2be92cu){uint64_t id{};if(!nativeHudContentIdentity(ram,t,id)||!nativeWeaponHudPanelSource(ram,gpr,a,t,id))return {};}
 if(caller==0x2be370u&&!nativeWeaponHudDigitSource(ram,gpr,aa,t))return {};
 if(caller==0x2bb604u){uint64_t id{};if(!nativeHudContentIdentity(ram,t,id)||!nativeHealthPipDirectSource(a,t,id))return {};}
  const int64_t w=a.w<0?t.width:a.w,h=a.h<0?t.height:a.h,sw=a.sw<0?t.width:a.sw,sh=a.sh<0?t.height:a.sh;
  if(w<=0||h<=0||w>4096||h>4096||sw<=0||sh<=0||a.sx<0||a.sy<0||int64_t(a.sx)+sw>t.width||int64_t(a.sy)+sh>t.height)return {};
  // For this exact outer caller, the return registers are dead before use.
  // Keep the original zero-angle/unit-scale admission boundary, but avoid
  // calculating the CPU corner and packed XYZ values entirely.
  if(pc==0x2a9754u&&caller==0x212eacu&&angle==0.f&&scale==1.f){
   if(!nativeSpritePackedAxisAdmitted(a.x,w-w/2,-1728,2367)||
      !nativeSpritePackedAxisAdmitted(a.y,h-h/2,-1808,2287))return {};
   return NativeSpriteDirectPlan{owner,caller,ret,0,0,true};
  }
 int64_t x=a.x,y=a.y;NativeHudAlternateQuad q{};
 if(alt){
  if(!decodeNativeHudAlternateQuad(aa,t,q)||aa.scale<0.f||aa.scale>4.f||aa.alignment>9||aa.scaleMode>2)return {};
  // 2C0F84..2C1018, 2C0984..2C0BA0: independent scaled edges,
  // final bottom-right; use separate float arithmetic and truncation.
  const float dx=q.anchorOffset[0]+float(w),dy=q.anchorOffset[1]+float(h);
  const volatile float px=dx*q.scaleXY[0],py=dy*q.scaleXY[1];
  const float sx=float(a.x)+px,sy=float(a.y)+py;
  if(!std::isfinite(sx)||!std::isfinite(sy)||sx< -4096||sx>4096||sy< -4096||sy>4096)return {};
  x=int32_t(sx);y=int32_t(sy);
 }
 // Plain 2a9724: returned top-left XYZ and depth. Zero-angle unit
 // scale transformed 2a9d54 returns final (BR) XYZ and packed Y.
 if(pc==0x2a9754){x+=w-w/2;y+=h-h/2;}
 if(nativeSpriteExactCornersEnabled()&&(alt||pc==0x2a9754)){
  const int32_t ox=alt?int32_t(q.anchorOffset[0]):-int32_t(w)/2;
  const int32_t oy=alt?int32_t(q.anchorOffset[1]):-int32_t(h)/2;
  const auto corners=nativeSpriteExactCorners(a.x,a.y,int32_t(w),int32_t(h),ox,oy,alt?q.scaleXY[0]:scale,alt?q.scaleXY[1]:scale,alt?aa.angle:angle,pc!=0x2c0c28);
  if(!corners)return {};x=int32_t(corners->x[3]);y=int32_t(corners->y[3]);
 }
 const int64_t xx=x*16+0x6c00,yy=y*16+0x7100;
 if(xx<0||xx>65535||yy<0||yy>65535)return {};
 const uint64_t z=uint64_t(a.depth)<<32,yp=uint64_t(yy)<<16;
 const uint64_t xyz=z|yp|uint64_t(xx);
 // 2C0C28 returns depth in v0 and BR XYZ in v1; 2C04C8 matches
 // 2A9754's final packed XYZ/v1 Y. No caller reads either before write.
  if(pc==0x2c0c28)return NativeSpriteDirectPlan{owner,caller,ret,z,xyz,false};
  return NativeSpriteDirectPlan{owner,caller,ret,xyz,pc==0x2a931c?z:yp,false};
}
}

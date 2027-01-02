#pragma once
#include "native_pause_menu_quad.h"
#include "native_sprite_corners.h"
#include <array>
#include <optional>
namespace drakengard {
struct NativePauseMapPanel {uint32_t caller{},branch{},seal{},slot{},depth{},alphaEquation{},test{};NativeHudSceneSubmission draw;int32_t pivotX{},pivotY{};float angle{},scale{},gpuAngle{};bool gpuAngleSet{};uint32_t cornerSp{},cornerReturn{},cornerStores{},cornerReceipts{};int32_t cornerSourceX{},cornerSourceY{};NativePausePanelEvidence evidence;};
inline std::optional<NativePauseMapPanel> nativePauseMapPanelSource(std::span<const uint8_t>b,std::span<const uint32_t,32>g,float angle,float scale){
 // Source jump table 564150 in PAL original. Only mode1 known map branches.
 // Three actual callsites, the first two use the live map image pointer,
 // the last uses original d2d row34 (compass icon), never a guessed asset.
 if(g[28]<0x1b88||!nativeHudRange(g[28]-0x1b88,4,b.size())||!nativeHudRange(g[29],0x54,b.size())||g[5]!=0x4f94f0u)return {};
 const auto menu=nativeHudU32(b,g[28]-0x1b88);if(!nativeHudRange(menu,0xd4,b.size())||nativeHudU32(b,menu)!=1)return {};const uint32_t branch=nativeHudU32(b,menu+4);uint32_t seal{},test{},depth{};
 switch(g[31]){case 0x26d638u:if(branch!=3&&branch!=8)return {};seal=0x26d748u;test=0x30000u;depth=51000;break;case 0x26dc0cu:if(branch<4||branch>7)return {};seal=0x26ec6cu;test=0x53001u;depth=51000;break;case 0x26eb50u:if(branch<4||branch>7)return {};seal=0x26ec6cu;test=0x33001u;depth=55000;break;default:return {};}
 if(g[8]!=depth||g[11]>128)return {};auto arg=[&](size_t offset){return nativeHudU32(b,g[29]+offset);};
 if(arg(0)!=128||arg(8)!=128||arg(16)!=128||arg(40)||arg(48)||arg(80)!=1)return {};
 if(g[31]==0x26eb50u){if(scale!=1.f||g[11]!=64||arg(24)!=UINT32_MAX||arg(32)!=UINT32_MAX||arg(56)!=UINT32_MAX||arg(64)!=UINT32_MAX||!nativeHudRange(0x4fa9b4,4,b.size()))return {};const auto pack=nativeHudU32(b,0x4fa9b4);if(!nativeHudRange(pack,0x18,b.size())||nativeHudU32(b,pack)!=0x006b7066u||nativeHudU32(b,pack+8)<=34)return {};const uint64_t row=uint64_t(pack)+nativeHudU32(b,pack+0x14)+0x220u;if(row>UINT32_MAX||!nativeHudRange(size_t(row),4,b.size())||nativeHudU32(b,size_t(row))!=g[4])return {};}
 else if(g[4]!=nativeHudU32(b,menu+0xd0)||arg(24)!=512||arg(32)!=512||arg(56)!=UINT32_MAX||arg(64)!=UINT32_MAX)return {};
 NativeHudTexture src{};uint64_t id{};if(!readNativeHudGuestTexture(b,g[4],src)||!nativeHudContentIdentity(b,src,id))return {};auto archive=nativeHudFreezeLiveSource(b,src,NativeHudLiveSourceRoot,id);if(!archive)return {};
 auto dimension=[](uint32_t v,uint32_t fallback){return int32_t(v)<0?int32_t(fallback):int32_t(v);};const int32_t dw=dimension(arg(24),src.width),dh=dimension(arg(32),src.height),sw=dimension(arg(56),src.width),sh=dimension(arg(64),src.height);
 if(!std::isfinite(angle)||std::abs(angle)>65535.f||!std::isfinite(scale)||std::abs(scale)>64.f||dw<=0||dh<=0||dw>4096||dh>4096||sw<=0||sh<=0||uint32_t(sw)>src.width||uint32_t(sh)>src.height||std::abs(int64_t(std::bit_cast<int32_t>(g[6])))>8192||std::abs(int64_t(std::bit_cast<int32_t>(g[7])))>8192||std::abs(int64_t(std::bit_cast<int32_t>(g[9])))>8192||std::abs(int64_t(std::bit_cast<int32_t>(g[10])))>8192)return {};
 NativePauseMapPanel out{g[31],branch,seal,154u,depth,0x48u,test,{}};auto& d=out.draw;d.sourceFunction=0x26f9d8u;d.gameCaller=g[31];d.archive=std::move(archive);d.contentId=id;d.rect.destination={float(int32_t(g[9])),float(int32_t(g[10])),float(dw),float(dh)};d.rect.source={0,0,float(sw),float(sh)};d.rect.rgbaScale={1,1,1,g[11]/128.f};const auto&t=d.archive->textures[0];d.rect.texture={t.texelOffset,t.paletteOffset,t.bitsPerTexel,t.width};d.rect.textureHeight=t.height;d.rect.depth=depth;out.pivotX=int32_t(g[6]);out.pivotY=int32_t(g[7]);out.angle=angle;out.scale=scale;auto& e=out.evidence;e.contentId=id;e.caller=out.caller;e.branch=branch;e.depth=depth;e.test=test;e.originalAngleBits=std::bit_cast<uint32_t>(angle);e.scaleBits=std::bit_cast<uint32_t>(scale);e.sourceWidth=uint32_t(sw);e.sourceHeight=uint32_t(sh);e.textureAddress=g[4];e.panelSp=g[29];e.pivotX=out.pivotX;e.pivotY=out.pivotY;e.left=std::bit_cast<int32_t>(g[9]);e.top=std::bit_cast<int32_t>(g[10]);return out;
}
// fn26F894 receipts retain the original call frame, reduced angle argument,
// output pointers, stores and return locals. They certify source identity and
// ordering only; returned guest coordinates are never used as draw geometry.
inline bool nativePauseMapCornerInput(NativePauseMapPanel& p,std::span<const uint8_t>b,std::span<const uint32_t,32>g,float angle,float liveScale,float liveCx,float liveCy,unsigned corner)noexcept{
 constexpr std::array<uint32_t,4> ret{0x26fe84u,0x26ff14u,0x26ffa0u,0x270010u};const uint32_t sp=g[29];
 if(corner>=4||p.cornerSp||p.cornerReceipts!=((1u<<corner)-1u)||g[31]!=ret[corner]||!nativeHudRange(sp,0x58,b.size())||g[4]!=sp+0x18||g[5]!=sp+0x1c||int32_t(g[8])!=p.pivotX||int32_t(g[9])!=p.pivotY||liveCx!=float(p.pivotX)||liveCy!=float(p.pivotY)||std::bit_cast<uint32_t>(liveScale)!=std::bit_cast<uint32_t>(p.scale))return false;
 if(!std::isfinite(angle)||std::abs(angle)>201.061f||(corner&&(!p.gpuAngleSet||std::bit_cast<uint32_t>(angle)!=std::bit_cast<uint32_t>(p.gpuAngle))))return false;
 const auto& d=p.draw.rect.destination;const int32_t left=int32_t(nativeHudU32(b,sp+0x28)),top=int32_t(nativeHudU32(b,sp+0x2c)),right=int32_t(nativeHudU32(b,sp+0x48)),bottom=int32_t(nativeHudU32(b,sp+0x50));
 // Actual 26FA3C..26FA4C: +20 pivot Y, +24 original t0/depth,
 // +28 original t1/left, +2c original t2/top, +30 t3/alpha.
 // +48/+50 are the authored right/bottom endpoints at 26FC40/48.
 if(left!=int32_t(d[0])||top!=int32_t(d[1])||right!=int32_t(d[0]+d[2])||bottom!=int32_t(d[1]+d[3])||int32_t(nativeHudU32(b,sp+0x20))!=p.pivotY||nativeHudU32(b,sp+0x24)!=p.depth||nativeHudU32(b,sp+0x30)!=uint32_t(p.draw.rect.rgbaScale[3]*128.f)){static unsigned samples{};if(samples++<24)std::fprintf(stderr,"[native-pause-map-local-reject] caller=%x corner=%u local_pivot_y=%d local_depth=%u expected_depth=%u local_alpha=%u expected_alpha=%u local=%d,%d,%d,%d expected=%g,%g,%g,%g\n",p.caller,corner,int32_t(nativeHudU32(b,sp+0x20)),nativeHudU32(b,sp+0x24),p.depth,nativeHudU32(b,sp+0x30),uint32_t(p.draw.rect.rgbaScale[3]*128.f),left,top,right,bottom,d[0],d[1],d[0]+d[2],d[1]+d[3]);return false;}
 auto& e=p.evidence;const auto reducedBits=std::bit_cast<uint32_t>(angle);
 if(!corner){p.gpuAngle=angle;p.gpuAngleSet=true;e.reducedAngleBits=reducedBits;e.right=right;e.bottom=bottom;}
 if(e.left!=left||e.top!=top||e.right!=right||e.bottom!=bottom||e.reducedAngleBits!=reducedBits||e.receiptMask!=p.cornerReceipts)return false;
 e.inputX[corner]=std::bit_cast<int32_t>(g[6]);e.inputY[corner]=std::bit_cast<int32_t>(g[7]);e.returnPc[corner]=g[31];e.parentSp[corner]=sp;
 p.cornerSp=sp;p.cornerReturn=ret[corner];p.cornerStores=0;return true;
}
// The original typed geometry leaf's two actual integer stores are the
// authoritative current source, not a reconstruction from GS packet bytes.
// Bind each exact store to the previously checked parent arguments and to
// the real saved return PC in the leaf's 0x50-byte call frame.
inline bool nativePauseMapCornerStore(NativePauseMapPanel& p,std::span<const uint8_t>b,uint32_t leafSp,uint32_t pc,uint32_t address,uint32_t word,unsigned corner)noexcept{
 if(corner>=4||!p.cornerSp||p.cornerReceipts!=((1u<<corner)-1u)||uint64_t(leafSp)+0x50u!=p.cornerSp||!nativeHudRange(leafSp,0x50,b.size())||nativeHudU32(b,leafSp+0x20)!=p.cornerReturn||nativeHudU32(b,leafSp+0x24)!=0)return false;
 const bool x=pc==0x26f910u,y=pc==0x26f960u;if((!x&&!y)||p.cornerStores!=(x?0u:1u)||address!=p.cornerSp+(x?0x18u:0x1cu)||!nativeHudRange(address,4,b.size()))return false;
 const int32_t value=std::bit_cast<int32_t>(word);
 if(x){p.cornerSourceX=value;p.evidence.storeX[corner]=value;p.evidence.storeAddressX[corner]=address;}else{p.cornerSourceY=value;p.evidence.storeY[corner]=value;p.evidence.storeAddressY[corner]=address;}++p.cornerStores;return true;
}
inline bool nativePauseMapCornerReceipt(NativePauseMapPanel& p,std::span<const uint8_t>b,uint32_t sp,uint32_t returnPc,unsigned corner)noexcept{
 constexpr std::array<uint32_t,4> ret{0x26fe84u,0x26ff14u,0x26ffa0u,0x270010u};
 if(corner>=4||p.cornerReceipts!=((1u<<corner)-1u)||!p.cornerSp||sp!=p.cornerSp||returnPc!=ret[corner]||returnPc!=p.cornerReturn||p.cornerStores!=2||!nativeHudRange(sp,0x58,b.size()))return false;
 const auto& d=p.draw.rect.destination;
 if(int32_t(nativeHudU32(b,sp+0x20))!=p.pivotY||nativeHudU32(b,sp+0x24)!=p.depth||int32_t(nativeHudU32(b,sp+0x28))!=int32_t(d[0])||int32_t(nativeHudU32(b,sp+0x2c))!=int32_t(d[1])||nativeHudU32(b,sp+0x30)!=uint32_t(p.draw.rect.rgbaScale[3]*128.f)||int32_t(nativeHudU32(b,sp+0x48))!=int32_t(d[0]+d[2])||int32_t(nativeHudU32(b,sp+0x50))!=int32_t(d[1]+d[3]))return false;
 const auto rx=std::bit_cast<int32_t>(nativeHudU32(b,sp+0x18)),ry=std::bit_cast<int32_t>(nativeHudU32(b,sp+0x1c));if(rx!=p.cornerSourceX||ry!=p.cornerSourceY)return false;
 p.evidence.returnX[corner]=rx;p.evidence.returnY[corner]=ry;p.evidence.receiptMask|=1u<<corner;
 p.cornerReceipts|=1u<<corner;p.cornerSp=p.cornerReturn=p.cornerStores=0;return true;
}
}

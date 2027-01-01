#pragma once
#include "native_pause_menu_quad.h"
#include "native_sprite_corners.h"
#include <array>
#include <optional>
namespace drakengard {
struct NativePauseMapPanel {uint32_t caller{},branch{},seal{},slot{},depth{},alphaEquation{},test{};NativeSpriteCorners corners;NativeHudSceneSubmission draw;int32_t pivotX{},pivotY{};float angle{},scale{};uint32_t cornerSp{},cornerReturn{},cornerStores{},cornerReceipts{};int32_t cornerInputX{},cornerInputY{},cornerSourceX{},cornerSourceY{};};
// Original fn283E98 angular reduction. 2F7448/2F7548 are the same
// exact native trig already tested by the project's sprite math fixture.
inline std::optional<float> nativePauseMapAngle(float angle)noexcept{
 using namespace nativeSpriteMath;if(!std::isfinite(angle)||std::abs(angle)>65535.f)return {};
 const int q=int(mul(angle,bits(0x3ea2f983u)));const int half=(q+int(q>0))>>1;
 return sub(angle,mul(float(half),bits(0x40c90fdbu)));
}
inline std::optional<NativeSpriteCorners> nativePauseMapCorners(int32_t cx,int32_t cy,int32_t x,int32_t y,int32_t w,int32_t h,float angle,float scale)noexcept{
 using namespace nativeSpriteMath;auto rotated=nativePauseMapAngle(angle);if(!rotated||!std::isfinite(scale)||std::abs(scale)>64.f||w<=0||h<=0||w>4096||h>4096||std::abs(int64_t(x))>8192||std::abs(int64_t(y))>8192||std::abs(int64_t(cx))>8192||std::abs(int64_t(cy))>8192)return {};
 // 26FE48..26FE78 then 26F894. Vertex sequence TL,TR,BL,BR.
 // Two independent authored quantizations; not a new floating-point GPU transform.
 auto trig=sinCos(*rotated);if(!trig)return {};NativeSpriteCorners out{};
 for(unsigned i=0;i<4;i++){const int px=int(add(float(cx),mul(float(x+(i&1?w:0)-cx),scale))),py=int(add(float(cy),mul(float(y+(i&2?h:0)-cy),scale)));const float dx=float(px-cx),dy=float(py-cy);out.x[i]=float(int(add(add(mul(trig->c,dx),mul(trig->s,dy)),float(cx))));out.y[i]=float(int(add(add(mul(neg(trig->s),dx),mul(trig->c,dy)),float(cy))));}
 return out;
}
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
 auto corners=nativePauseMapCorners(int32_t(g[6]),int32_t(g[7]),int32_t(g[9]),int32_t(g[10]),dw,dh,angle,scale);if(!corners||sw<=0||sh<=0||uint32_t(sw)>src.width||uint32_t(sh)>src.height)return {};
 NativePauseMapPanel out{g[31],branch,seal,154u,depth,0x48u,test,*corners,{}};auto& d=out.draw;d.sourceFunction=0x26f9d8u;d.gameCaller=g[31];d.archive=std::move(archive);d.contentId=id;d.rect.destination={float(int32_t(g[9])),float(int32_t(g[10])),float(dw),float(dh)};d.rect.source={0,0,float(sw),float(sh)};d.rect.rgbaScale={1,1,1,g[11]/128.f};const auto&t=d.archive->textures[0];d.rect.texture={t.texelOffset,t.paletteOffset,t.bitsPerTexel,t.width};d.rect.textureHeight=t.height;d.rect.depth=depth;out.pivotX=int32_t(g[6]);out.pivotY=int32_t(g[7]);out.angle=angle;out.scale=scale;return out;
}
// fn26F894 is an original typed geometry operation. Its inputs are the
// original evaluated integer vertex, original pivot, reduced angle and two
// output local pointers; they are not vertices decoded from a GS packet.
// Keep an exact native second-stage computation and verify the original
// returned local words. The source-stage integer inputs are authoritative:
// they preserve the recomp's original authored layout during migration.
inline bool nativePauseMapCornerInput(NativePauseMapPanel& p,std::span<const uint8_t>b,std::span<const uint32_t,32>g,float angle,float liveScale,float liveCx,float liveCy,unsigned corner)noexcept{
 using namespace nativeSpriteMath;constexpr std::array<uint32_t,4> ret{0x26fe84u,0x26ff14u,0x26ffa0u,0x270010u};const uint32_t sp=g[29];
 if(corner>=4||p.cornerSp||p.cornerReceipts!=((1u<<corner)-1u)||g[31]!=ret[corner]||!nativeHudRange(sp,0x58,b.size())||g[4]!=sp+0x18||g[5]!=sp+0x1c||int32_t(g[8])!=p.pivotX||int32_t(g[9])!=p.pivotY||liveCx!=float(p.pivotX)||liveCy!=float(p.pivotY)||std::bit_cast<uint32_t>(liveScale)!=std::bit_cast<uint32_t>(p.scale))return false;
 const auto reduced=nativePauseMapAngle(p.angle);if(!reduced||std::bit_cast<uint32_t>(angle)!=std::bit_cast<uint32_t>(*reduced))return false;
 const auto& d=p.draw.rect.destination;const int32_t left=int32_t(nativeHudU32(b,sp+0x28)),top=int32_t(nativeHudU32(b,sp+0x2c)),right=int32_t(nativeHudU32(b,sp+0x48)),bottom=int32_t(nativeHudU32(b,sp+0x50));
 // Actual 26FA3C..26FA4C: +20 pivot Y, +24 original t0/depth,
 // +28 original t1/left, +2c original t2/top, +30 t3/alpha.
 // +48/+50 are the authored right/bottom endpoints at 26FC40/48.
 if(left!=int32_t(d[0])||top!=int32_t(d[1])||right!=int32_t(d[0]+d[2])||bottom!=int32_t(d[1]+d[3])||int32_t(nativeHudU32(b,sp+0x20))!=p.pivotY||nativeHudU32(b,sp+0x24)!=p.depth||nativeHudU32(b,sp+0x30)!=uint32_t(p.draw.rect.rgbaScale[3]*128.f)){static unsigned samples{};if(samples++<24)std::fprintf(stderr,"[native-pause-map-local-reject] caller=%x corner=%u local_pivot_y=%d local_depth=%u expected_depth=%u local_alpha=%u expected_alpha=%u local=%d,%d,%d,%d expected=%g,%g,%g,%g\n",p.caller,corner,int32_t(nativeHudU32(b,sp+0x20)),nativeHudU32(b,sp+0x24),p.depth,nativeHudU32(b,sp+0x30),uint32_t(p.draw.rect.rgbaScale[3]*128.f),left,top,right,bottom,d[0],d[1],d[0]+d[2],d[1]+d[3]);return false;}
 const int32_t px=int32_t(g[6]),py=int32_t(g[7]);if(std::abs(int64_t(px))>1000000||std::abs(int64_t(py))>1000000)return false;
 const int32_t expectedX=int32_t(add(float(p.pivotX),mul(float((corner&1?right:left)-p.pivotX),p.scale))),expectedY=int32_t(add(float(p.pivotY),mul(float((corner&2?bottom:top)-p.pivotY),p.scale)));const auto trig=sinCos(angle);if(!trig)return false;
 // Exact original 26F894 order, independently recomputed from actual source
 // integers rather than assuming that parent floating-point intermediates
 // are identical to the compact high-level host expression.
 const float dx=float(px-p.pivotX),dy=float(py-p.pivotY);const float nx=float(int32_t(add(add(mul(trig->c,dx),mul(trig->s,dy)),float(p.pivotX)))),ny=float(int32_t(add(add(mul(neg(trig->s),dx),mul(trig->c,dy)),float(p.pivotY))));
 if(px!=expectedX||py!=expectedY||nx!=p.corners.x[corner]||ny!=p.corners.y[corner]){static unsigned samples{};if(samples<24)std::fprintf(stderr,"[native-pause-map-source-geometry] caller=%x corner=%u pivot=%d,%d source=%d,%d pre_expected=%d,%d native=%g,%g old_prediction=%g,%g angle=%08x scale=%08x\n",p.caller,corner,p.pivotX,p.pivotY,px,py,expectedX,expectedY,nx,ny,p.corners.x[corner],p.corners.y[corner],std::bit_cast<uint32_t>(angle),std::bit_cast<uint32_t>(liveScale));++samples;}
 p.corners.x[corner]=nx;p.corners.y[corner]=ny;p.cornerSp=sp;p.cornerReturn=ret[corner];p.cornerStores=0;p.cornerInputX=px;p.cornerInputY=py;return true;
}
// The original typed geometry leaf's two actual integer stores are the
// authoritative current source, not a reconstruction from GS packet bytes.
// Bind each exact store to the previously checked parent arguments and to
// the real saved return PC in the leaf's 0x50-byte call frame.
inline bool nativePauseMapCornerStore(NativePauseMapPanel& p,std::span<const uint8_t>b,uint32_t leafSp,uint32_t pc,uint32_t address,uint32_t word,unsigned corner)noexcept{
 if(corner>=4||!p.cornerSp||p.cornerReceipts!=((1u<<corner)-1u)||uint64_t(leafSp)+0x50u!=p.cornerSp||!nativeHudRange(leafSp,0x50,b.size())||nativeHudU32(b,leafSp+0x20)!=p.cornerReturn||nativeHudU32(b,leafSp+0x24)!=0)return false;
 const bool x=pc==0x26f910u,y=pc==0x26f960u;if((!x&&!y)||p.cornerStores!=(x?0u:1u)||address!=p.cornerSp+(x?0x18u:0x1cu)||!nativeHudRange(address,4,b.size()))return false;
 const int32_t value=std::bit_cast<int32_t>(word);const int64_t radius=std::abs(int64_t(p.cornerInputX)-p.pivotX)+std::abs(int64_t(p.cornerInputY)-p.pivotY);
 // With finite sin/cos in [-1,1], integer output must lie in this exact
 // conservative source-derived interval. It is not a prediction tolerance.
 if(std::abs(int64_t(value)-(x?p.pivotX:p.pivotY))>radius)return false;
 if(x)p.cornerSourceX=value;else p.cornerSourceY=value;++p.cornerStores;return true;
}
inline bool nativePauseMapCornerReceipt(NativePauseMapPanel& p,std::span<const uint8_t>b,uint32_t sp,uint32_t returnPc,unsigned corner)noexcept{
 constexpr std::array<uint32_t,4> ret{0x26fe84u,0x26ff14u,0x26ffa0u,0x270010u};
 if(corner>=4||p.cornerReceipts!=((1u<<corner)-1u)||!p.cornerSp||sp!=p.cornerSp||returnPc!=ret[corner]||returnPc!=p.cornerReturn||p.cornerStores!=2||!nativeHudRange(sp,0x58,b.size()))return false;
 const auto& d=p.draw.rect.destination;
 if(int32_t(nativeHudU32(b,sp+0x20))!=p.pivotY||nativeHudU32(b,sp+0x24)!=p.depth||int32_t(nativeHudU32(b,sp+0x28))!=int32_t(d[0])||int32_t(nativeHudU32(b,sp+0x2c))!=int32_t(d[1])||nativeHudU32(b,sp+0x30)!=uint32_t(p.draw.rect.rgbaScale[3]*128.f)||int32_t(nativeHudU32(b,sp+0x48))!=int32_t(d[0]+d[2])||int32_t(nativeHudU32(b,sp+0x50))!=int32_t(d[1]+d[3]))return false;
 if(std::bit_cast<int32_t>(nativeHudU32(b,sp+0x18))!=p.cornerSourceX||std::bit_cast<int32_t>(nativeHudU32(b,sp+0x1c))!=p.cornerSourceY)return false;
 // Independent host prediction is diagnostic only. The exact original
 // semantic stores and matching return locals define the native vertices.
 if(int32_t(p.corners.x[corner])!=p.cornerSourceX||int32_t(p.corners.y[corner])!=p.cornerSourceY){static unsigned samples{};if(samples++<24)std::fprintf(stderr,"[native-pause-map-corner-source-return] caller=%x corner=%u return=%x source=%d,%d predicted=%g,%g exact_stores=2\n",p.caller,corner,returnPc,p.cornerSourceX,p.cornerSourceY,p.corners.x[corner],p.corners.y[corner]);}
 p.corners.x[corner]=float(p.cornerSourceX);p.corners.y[corner]=float(p.cornerSourceY);p.cornerReceipts|=1u<<corner;p.cornerSp=p.cornerReturn=p.cornerStores=0;return true;
}
}

#pragma once
#include "native_aerial_effect_bridge.h"
#include "native_aerial_effect_full_source.h"
#include "native_hud_guest.h"
#include "native_scene_mode.h"
#include <cstdlib>
#include "native_hud_alternate.h"
#include <algorithm>
#include <bit>
#include <array>
#include <cstdio>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

namespace drakengard {
// Immutable host-owned original disk resource. Neither guest pointers nor
// transient packet state survive into a render submission.
struct NativeHudSceneArchive {
    const uint32_t rootIndex;
    const std::vector<uint8_t> bytes;
    const std::vector<NativeHudTexture> textures;
    const std::vector<uint64_t> identities;
};
using NativeHudArchiveRef=std::shared_ptr<const NativeHudSceneArchive>;
// Private role tags, never claimed as IMAGE.BIN root indexes. The second
// tag is issued only when the exact original player-health cap selects
// row 6 from the live map FPK through the verified source chain below.
inline constexpr uint32_t NativeHudLiveSourceRoot=0x53505254u,NativeHudLiveMapCapRoot=0x4d415006u,NativeHudLiveAerialEffectRoot=0x41455253u;
inline bool nativeHudRuntimeAssetsEnabled() noexcept {
    static const bool enabled=[](){const char* q=std::getenv("DRAKENGARD_NATIVE_HUD_LIVE_ASSETS");return q&&q[0]=='1'&&q[1]=='\0';}();return enabled&&nativeRenderMode()==NativeRenderMode::Exclusive;
}
// Diagnostic-only until the direct procedural primitives of fn1CBB94 are
// translated too. Do not silently treat this Aerial special effect as HUD.
inline bool nativeHudAerialEffectSpritePilotEnabled()noexcept{static const bool on=[](){const char* q=std::getenv("DRAKENGARD_NATIVE_AERIAL_EFFECT_SPRITE");return q&&q[0]=='1'&&q[1]=='\0';}();return on&&nativeHudRuntimeAssetsEnabled();}
inline bool nativeHudAerialEffectDirectEnabled()noexcept{static const bool on=[](){const char* q=std::getenv("DRAKENGARD_NATIVE_AERIAL_EFFECT_DIRECT");return q&&q[0]=='1'&&q[1]=='\0';}();return on&&nativeHudRuntimeAssetsEnabled();}
inline bool nativeHudAerialEffectCaptureEnabled()noexcept{return nativeHudAerialEffectDirectEnabled()||nativeHudAerialEffectSpritePilotEnabled();}
inline bool nativeHudAerialEffectCaller(uint32_t pc,uint32_t caller)noexcept{return pc==0x2a9754u&&caller==0x1cc3b4u;}
inline bool nativeHudAerialEffectSource(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr,const NativeHudTexture& src,const NativeHudRectArgs& a,float scale)noexcept{
 // fn211390 passes s6=s3+10 as descriptor into fn1CBB94 at2115E4;
 // callee saves caller s3/s6 and RA before original projected draw.
 const uint32_t sp=gpr[29];if(gpr[31]!=0x1cc3b4u||!nativeHudRange(sp,0x170,ram.size())||nativeHudU32(ram,sp+0x158)!=0x2115ecu)return false;
 const uint32_t object=nativeHudU32(ram,sp+0x128),descriptor=nativeHudU32(ram,sp+0x140);
 if(object<0x10000u||!nativeHudRange(object,0x4c,ram.size())||descriptor!=object+0x10||gpr[4]!=descriptor||nativeHudU32(ram,descriptor)!=src.entryOffset)return false;
 return a.zimAddress==src.entryOffset&&a.depth==0&&a.alpha==64&&a.red==128&&a.green==128&&a.blue==128&&a.w>0&&a.h>0&&a.sx==0&&a.sy==0&&a.sw==-1&&a.sh==-1&&a.updateBinding==1&&scale==1.f&&src.width==128&&src.height==56&&src.bitsPerTexel==8;
}
inline bool nativeHudLiveTextureMatches(std::span<const uint8_t> ram,const NativeHudTexture& src,const NativeHudArchiveRef& a,uint32_t role,uint64_t id) noexcept {
    if(!a||a->rootIndex!=role||a->textures.size()!=1||a->identities.size()!=1||a->identities[0]!=id)return false;
    const auto& t=a->textures[0];return src.width==t.width&&src.height==t.height&&src.bitsPerTexel==t.bitsPerTexel&&src.texelBytes==t.texelBytes&&src.paletteBytes==t.paletteBytes&&
        nativeHudRange(src.texelOffset,src.texelBytes,ram.size())&&nativeHudRange(src.paletteOffset,src.paletteBytes,ram.size())&&nativeHudRange(t.texelOffset,t.texelBytes,a->bytes.size())&&nativeHudRange(t.paletteOffset,t.paletteBytes,a->bytes.size())&&
        std::equal(ram.begin()+src.texelOffset,ram.begin()+src.texelOffset+src.texelBytes,a->bytes.begin()+t.texelOffset)&&std::equal(ram.begin()+src.paletteOffset,ram.begin()+src.paletteOffset+src.paletteBytes,a->bytes.begin()+t.paletteOffset);
}
inline NativeHudArchiveRef nativeHudFreezeLiveSource(std::span<const uint8_t> ram,const NativeHudTexture& src,uint32_t role,uint64_t id) {
    if((role!=NativeHudLiveSourceRoot&&role!=NativeHudLiveMapCapRoot&&role!=NativeHudLiveAerialEffectRoot)||!id||!nativeHudRange(src.texelOffset,src.texelBytes,ram.size())||!nativeHudRange(src.paletteOffset,src.paletteBytes,ram.size()))return {};
    std::vector<uint8_t> b;b.reserve(size_t(src.texelBytes)+src.paletteBytes);b.insert(b.end(),ram.begin()+src.texelOffset,ram.begin()+src.texelOffset+src.texelBytes);b.insert(b.end(),ram.begin()+src.paletteOffset,ram.begin()+src.paletteOffset+src.paletteBytes);
    NativeHudTexture t{0,uint32_t(b.size()),0,src.texelBytes,src.texelBytes,src.paletteBytes,src.width,src.height,src.bitsPerTexel};uint64_t check{};if(!nativeHudContentIdentity(b,t,check)||check!=id)return {};
    return std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{role,std::move(b),{t},{id}});
}
// fn2BAB40 loads map pack through s1=s5+1368, +14 table offset and
// row 6 from +60 at 2BAF14 before JAL2A9D98. The wrapper saves s1/s5/RA
// at SP+68/88/A0, passes the source through to plain leaf2A931C.
inline bool nativeHudMapCapSource(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr,const NativeHudTexture& guest,const NativeHudRectArgs& a)noexcept {
    const uint32_t sp=gpr[29];if(gpr[31]!=0x2a9e60u||!nativeHudRange(sp,0xb0,ram.size())||nativeHudU32(ram,sp+0xa0)!=0x2baf40u||a.depth!=0xffffu||guest.width!=16||guest.height!=16||guest.bitsPerTexel!=4)return false;
    const uint32_t object=nativeHudU32(ram,sp+0x88),slot=nativeHudU32(ram,sp+0x68);if(object<0x10000||!nativeHudRange(object,0x136c,ram.size())||slot!=object+0x1368)return false;
    const uint32_t base=nativeHudU32(ram,slot);if(base<0x10000||!nativeHudRange(base,0x80,ram.size()))return false;const auto pack=ram.subspan(base);
    const uint32_t count=nativeHudU32(pack,8),table=nativeHudU32(pack,0x14),data=nativeHudU32(pack,0x28),payload=nativeHudU32(pack,0x2c);
    if(nativeHudU32(pack,0)!=0x006b7066u||nativeHudU32(pack,0xc)!=16||count<7||count>4096||table!=nativeHudU32(pack,0x10)||table<0x80||data<table||uint64_t(count)*16>data-table||!nativeHudRange(data,payload,pack.size()))return false;
    const size_t row=size_t(table)+6*16;const uint32_t relative=nativeHudU32(pack,row+4),size=nativeHudU32(pack,row+8);
    return nativeHudU32(pack,row)==guest.entryOffset&&nativeHudU32(pack,row+12)==0x007a696du&&uint64_t(base)+data+relative==guest.entryOffset&&size>=guest.entrySize&&nativeHudRange(relative,size,payload);
}
// PAL RU counter widget uses d2d[44]. Preserve independently verified original
// table/shape, allowing only a bounded game-authored live material variant.
inline bool nativeHudCounterTextureLayout(const NativeHudArchiveRef& a) noexcept {
    if(!a||a->rootIndex!=1028||a->textures.size()!=80||a->identities.size()!=80)return false;
    const auto& t=a->textures[44];return t.width==184&&t.height==20&&t.bitsPerTexel==4&&t.entryOffset==0x10b40&&
        t.texelBytes==1840&&t.paletteBytes==64&&nativeHudRange(t.texelOffset,t.texelBytes,a->bytes.size())&&nativeHudRange(t.paletteOffset,64,a->bytes.size());
}
inline bool nativeHudKnownCounterTexture(const NativeHudArchiveRef& a) noexcept {return nativeHudCounterTextureLayout(a)&&a->identities[44]==0x729e7796f74cde6full;}
// fn2B60BC: object+1384 is d2d, object+C14 selects the original ELF
// table 4FB128. Exact mode4 maps row44 (184x20 indexed4). Two plain
// 2A9D98 wrappers save outer RA+0xa0 and producer object(s2)+0x70.
// First loop digit uses caller's stack string byte before saved s1;
// suffix caller's saved s1 is object+1384. Only admit that real atlas.
inline bool nativeHudBonusCounterCaller(uint32_t pc,uint32_t caller)noexcept{return pc==0x2a931cu&&(caller==0x2b6a98u||caller==0x2b6b2cu);}
inline bool nativeHudBonusCounterSourceMatches(std::span<const uint8_t> ram,uint32_t pc,uint32_t caller,std::span<const uint32_t,32> gpr,const NativeHudTexture& guest,const NativeHudRectArgs& a)noexcept{
 if(!nativeHudBonusCounterCaller(pc,caller)||gpr[31]!=0x2a9e60u||guest.width!=184||guest.height!=20||guest.bitsPerTexel!=4||guest.entryOffset!=a.zimAddress||guest.entryOffset<0x10b40u||a.y!=393||a.depth!=0xffffu||a.red!=128||a.green!=128||a.blue!=128||a.h!=-1||a.sh!=-1||a.sy||a.bindingHint!=-1||a.updateBinding!=1)return false;
 const uint32_t sp=gpr[29];if(sp<0x10000u||!nativeHudRange(sp,0xb0+0x70,ram.size())||nativeHudU32(ram,sp+0xa0)!=caller)return false;
 const uint32_t object=nativeHudU32(ram,sp+0x70);if(object<0x10000u||!nativeHudRange(object,0x1388,ram.size())||!nativeHudRange(0x4fb138u,4,ram.size())||nativeHudU32(ram,object+0xc14)!=4||nativeHudU32(ram,0x4fb138u)!=44||a.alpha!=ram[object+0x12d8])return false;
 const uint32_t base=nativeHudU32(ram,object+0x1384);if(base!=guest.entryOffset-0x10b40u||base<0x10000u||!nativeHudRange(base,0x80,ram.size()))return false;
 const auto pack=ram.subspan(base);const uint32_t table=nativeHudU32(pack,0x14),data=nativeHudU32(pack,0x28),payload=nativeHudU32(pack,0x2c);
 if(nativeHudU32(pack,0)!=0x006b7066u||nativeHudU32(pack,8)!=80||nativeHudU32(pack,0xc)!=16||table!=nativeHudU32(pack,0x10)||table<0x80||data<table||uint64_t(80)*16>data-table||!nativeHudRange(data,payload,pack.size()))return false;
 const size_t row=size_t(table)+44*16;const uint32_t relative=nativeHudU32(pack,row+4),size=nativeHudU32(pack,row+8);if(nativeHudU32(pack,row)!=guest.entryOffset||nativeHudU32(pack,row+12)!=0x007a696du||uint64_t(base)+data+relative!=guest.entryOffset||size<guest.entrySize||!nativeHudRange(relative,size,payload))return false;
 const uint32_t savedS1=nativeHudU32(ram,sp+0x68);
 if(caller==0x2b6a98u){if(savedS1<=sp+0x100u||savedS1>sp+0x120u)return false;const uint8_t digit=ram[savedS1-1];return digit>='0'&&digit<='9'&&a.w==14&&a.sw==14&&a.sx==14*(digit-'0');}
 return savedS1==object+0x1384u&&a.w==28&&a.sw==30&&a.sx==139;
}
inline NativeHudArchiveRef nativeHudCounterTextureVariant(NativeHudArchiveRef original,std::span<const uint8_t> texels,std::span<const uint8_t> palette) {
    if(!nativeHudKnownCounterTexture(original)||texels.size()!=1840||palette.size()!=64)return {};
    const auto& t=original->textures[44];const auto disk=std::span<const uint8_t>(original->bytes);
    if(std::equal(texels.begin(),texels.end(),disk.begin()+t.texelOffset)&&
       std::equal(palette.begin(),palette.end(),disk.begin()+t.paletteOffset))return original;
    auto bytes=original->bytes;auto identities=original->identities;
    std::copy(texels.begin(),texels.end(),bytes.begin()+t.texelOffset);
    std::copy(palette.begin(),palette.end(),bytes.begin()+t.paletteOffset);
    if(!nativeHudContentIdentity(bytes,t,identities[44]))return {};
    return std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{1028,std::move(bytes),original->textures,std::move(identities)});
}
inline NativeHudArchiveRef nativeHudCounterPaletteVariant(NativeHudArchiveRef original,std::span<const uint8_t> palette) {
    if(!nativeHudKnownCounterTexture(original))return {};
    const auto& t=original->textures[44];return nativeHudCounterTextureVariant(original,std::span<const uint8_t>(original->bytes).subspan(t.texelOffset,t.texelBytes),palette);
}

// Verified dynamic bonus digit atlas: d2d[1], original disk160x24 indexed4.
// Exact live material identity observed on both bonus callers 2b6310/2b63a4.
inline constexpr uint32_t NativeHudDigitIndex=1,NativeHudDigitTexelBytes=1920,NativeHudDigitPaletteBytes=64;
inline constexpr uint64_t NativeHudDigitOriginalIdentity=0x1b7a1a41e28b9683ull;
inline bool nativeHudDigitCaller(uint32_t pc,uint32_t caller)noexcept{return pc==0x2c04c8u&&(caller==0x2b6310u||caller==0x2b63a4u||caller==0x2b66a8u||caller==0x2b6730u);}
inline bool nativeHudDigitTextureLayout(const NativeHudArchiveRef& a)noexcept{
 if(!a||a->rootIndex!=1028||a->textures.size()!=80||a->identities.size()!=80)return false;
 const auto& t=a->textures[NativeHudDigitIndex];return t.width==160&&t.height==24&&t.bitsPerTexel==4&&t.entryOffset==0x9c0u&&t.texelBytes==NativeHudDigitTexelBytes&&t.paletteBytes==NativeHudDigitPaletteBytes&&nativeHudRange(t.texelOffset,t.texelBytes,a->bytes.size())&&nativeHudRange(t.paletteOffset,t.paletteBytes,a->bytes.size());
}
inline bool nativeHudKnownDigitTexture(const NativeHudArchiveRef& a)noexcept{return nativeHudDigitTextureLayout(a)&&a->identities[NativeHudDigitIndex]==NativeHudDigitOriginalIdentity;}
inline NativeHudArchiveRef nativeHudDigitTextureVariant(NativeHudArchiveRef original,std::span<const uint8_t> texels,std::span<const uint8_t> palette){
 if(!nativeHudKnownDigitTexture(original)||texels.size()!=NativeHudDigitTexelBytes||palette.size()!=NativeHudDigitPaletteBytes)return {};
 const auto& t=original->textures[NativeHudDigitIndex];const auto b=std::span<const uint8_t>(original->bytes);
 if(std::equal(texels.begin(),texels.end(),b.begin()+t.texelOffset)&&std::equal(palette.begin(),palette.end(),b.begin()+t.paletteOffset))return original;
 auto bytes=original->bytes;auto identities=original->identities;std::copy(texels.begin(),texels.end(),bytes.begin()+t.texelOffset);std::copy(palette.begin(),palette.end(),bytes.begin()+t.paletteOffset);
 if(!nativeHudContentIdentity(bytes,t,identities[NativeHudDigitIndex]))return {};
 return std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{1028,std::move(bytes),original->textures,std::move(identities)});
}
// 2C1130 saves producer's s2 on stack+70, overwrites s2 with builder,
// and saves producer RA at +a8. 2B60BC sets s2=HUD object @2B60C4.
// All four exact digit calls load object+1384 -> FPK table offset+14 ->
// row1 pointer: 2B62C0/2B6368, plus 2B6648/2B66FC (via fp=s2+1384).
// This extra source proof prevents treating a foreign matching header or
// arbitrary guest memory as a game-authored dynamic resource.
template<class ReadWord> inline bool nativeHudDigitSourceMatches(uint32_t pc,uint32_t caller,std::span<const uint32_t,32> gpr,const NativeHudTexture& guest,ReadWord&& word,uint32_t& pack)noexcept{
 if(!nativeHudDigitCaller(pc,caller)||gpr[31]!=0x2c1218u||gpr[29]<0x10000u||gpr[29]>UINT32_MAX-0xa8u||guest.entryOffset<0x9c0u)return false;
 uint32_t outer{},object{},base{},table{},entry{};if(!word(gpr[29]+0xa8u,outer)||outer!=caller||!word(gpr[29]+0x70u,object)||object<0x10000u||object>UINT32_MAX-0x1384u||!word(object+0x1384u,base)||base!=guest.entryOffset-0x9c0u||base<0x10000u||base>UINT32_MAX-0x14u||!word(base+0x14u,table)||table>UINT32_MAX-base-16u||!word(base+table+16u,entry)||entry!=guest.entryOffset)return false;
 pack=base;return true;
}

// Immutable after source capture/join. These are observed original semantic
// arguments and receipts, NOT draw vertices and NOT a GPU authorization.
// A raster owner must validate the geometric relationship independently.
// Observed receipts and a truly retired source are disjoint proof kinds.
enum class NativePausePanelSourceKind:uint32_t { ObservedCornerReceipts=1, DirectSemanticSource=2 };
struct NativePausePanelDirectSource {
    uint32_t authoredWidth{},authoredHeight{};
    uint32_t claimPc{},callPc{},entryRa{},setupSkipPc{},resumePc{},parentSp{};
    uint32_t tailBefore{},tailAfter{},allocatorBefore{},allocatorAfter{};
};
struct NativePausePanelEvidence {
    NativePausePanelSourceKind sourceKind{NativePausePanelSourceKind::ObservedCornerReceipts};
    std::optional<NativePausePanelDirectSource> directSource;
    uint64_t frameId{}, generation{}, contentId{};
    uint32_t ordinal{}, caller{}, branch{}, root{}, seal{}, depth{}, test{};
    uint32_t originalAngleBits{}, reducedAngleBits{}, scaleBits{}, receiptMask{};
    uint32_t sourceWidth{}, sourceHeight{}, textureAddress{}, panelSp{};
    int32_t pivotX{}, pivotY{}, left{}, top{}, right{}, bottom{};
    std::array<int32_t,4> inputX{}, inputY{}, storeX{}, storeY{}, returnX{}, returnY{};
    std::array<uint32_t,4> returnPc{}, parentSp{}, storeAddressX{}, storeAddressY{};
};

struct NativeHudSceneSubmission {
    uint32_t ordinal{}, sourceFunction{}, gameCaller{}, entryIndex{};
    uint64_t contentId{};
    NativeHudArchiveRef archive;
    NativeHudRect rect;
    bool alternateQuad{};
    std::array<float,2> alternateAnchorOffset{},alternateScaleXY{1,1};
    float alternateAngle{};
    bool alternateRotate{};
    uint32_t magicCoreWidth{UINT32_MAX}; // live green MP solid immediately before first pip
    uint32_t magicChargeWidthAfter{UINT32_MAX}; // second live fill, after D86 flash but before D1078 pulse
    std::shared_ptr<const AerialPlan> aerialPlan;
    std::array<float,4> pausePanelX{},pausePanelY{};
    uint32_t pausePanelTest{}; // typed fn26F9D8 simple map only
    std::optional<NativePausePanelEvidence> pausePanelEvidence;
};

// Actual special-effect sprite has source ALPHA48 and TEST51001 (alpha
// NEVER/FB_ONLY with shared world GEQUAL), source Z=0, no depth write.
inline bool nativeHudAerialEffectSprite(const NativeHudSceneSubmission& d)noexcept{
 if(!nativeHudAerialEffectCaller(d.sourceFunction,d.gameCaller)||!d.archive||d.archive->rootIndex!=NativeHudLiveAerialEffectRoot||d.entryIndex||d.archive->textures.size()!=1||d.archive->identities.size()!=1||d.archive->identities[0]!=d.contentId||d.rect.depth!=0||d.alternateQuad)return false;
 const auto& t=d.archive->textures[0];return t.width==128&&t.height==56&&t.bitsPerTexel==8&&d.rect.source==std::array<float,4>{0,0,128,56}&&d.rect.rgbaScale==std::array<float,4>{1,1,1,0.5f}&&d.rect.transform[0]==1.f&&d.rect.transform[2]==1.f;
}

// Original MP producer fn2BBB18, PAL RU. The 20 pulsing pips are ordinary
// ALPHA44/TEST50000 draws; its later green glow is ALPHA48/TEST21001.
// First pip carries the preceding green solid (not a synthetic clock or
// texture recoloring). Width is the same live s6 used by original 2BC1C4.
inline constexpr uint32_t NativeHudMagicNoCore=UINT32_MAX;
// Original green core coordinates at 2BC1C4/2BC314/2BC5BC/2BC974:
// first 60px x80..140, second x152..212, third x224..284, fourth x296+.
// Partial endpoints include the previous band's 12px gap offsets.
inline constexpr std::array<uint32_t,4> nativeHudMagicCoreBands(uint32_t width)noexcept{
 std::array<uint32_t,4> bands{};
 for(uint32_t i=0;i<4;++i)if(width>60*i)bands[i]=i<3?std::min(60u,width-60*i):width-60*i;
 return bands;
}
inline bool nativeHudBonusSpriteCaller(uint32_t pc,uint32_t caller)noexcept{
 if(pc==0x2c04c8u){switch(caller){case 0x2b6310:case 0x2b63a4:case 0x2b6448:case 0x2b64e0:case 0x2b656c:case 0x2b65dc:case 0x2b66a8:case 0x2b6730:case 0x2b67e4:case 0x2b684c:case 0x2b68d4:case 0x2b695c:return true;default:return false;}}
 return (pc==0x2c0c28u&&caller==0x2b69c4u)||(pc==0x2a931cu&&(caller==0x2b6a98u||caller==0x2b6b2cu||caller==0x2b6b84u));
}
inline bool nativeHudMagicPipCaller(uint32_t pc,uint32_t caller)noexcept{return pc==0x2c0c28u&&caller==0x2bcc60u;}
inline bool nativeHudMagicGlowCaller(uint32_t pc,uint32_t caller)noexcept{return pc==0x2c04c8u&&(caller==0x2bbb0cu||caller==0x2bd160u);}
inline bool nativeHudMagicMaterial(const NativeHudSceneSubmission& d,uint32_t row,uint64_t id,uint32_t w,uint32_t h)noexcept{
 if(!d.archive||d.archive->rootIndex!=1028||d.entryIndex!=row||d.contentId!=id||row>=d.archive->textures.size()||row>=d.archive->identities.size()||d.archive->identities[row]!=id||d.rect.depth!=0xffffu||!d.alternateQuad||d.alternateRotate&&d.alternateAngle!=0)return false;
 const auto& t=d.archive->textures[row];return t.width==w&&t.height==h&&t.bitsPerTexel==4&&d.rect.source==std::array<float,4>{0,0,float(w),float(h)};
}
inline bool nativeHudMagicPip(const NativeHudSceneSubmission& d)noexcept{
 return nativeHudMagicPipCaller(d.sourceFunction,d.gameCaller)&&nativeHudMagicMaterial(d,53,0x65e67932bffeb812ull,16,10)&&!d.alternateRotate&&d.rect.destination[1]==425.f&&d.rect.destination[2]==16.f&&d.rect.destination[3]==10.f&&d.rect.rgbaScale[0]==1.f&&d.rect.rgbaScale[1]==1.f&&d.rect.rgbaScale[2]==1.f&&d.rect.rgbaScale[3]>=0.f&&d.rect.rgbaScale[3]<=0.5f;
}
inline bool nativeHudMagicGlow(const NativeHudSceneSubmission& d)noexcept{
 return nativeHudMagicGlowCaller(d.sourceFunction,d.gameCaller)&&nativeHudMagicMaterial(d,38,0xb8aa36424168c5a3ull,8,20)&&d.alternateRotate&&d.rect.destination[1]==415.f&&d.rect.destination[2]==8.f&&d.rect.destination[3]==20.f&&d.rect.rgbaScale[0]==18.f/128.f&&d.rect.rgbaScale[1]==80.f/128.f&&d.rect.rgbaScale[2]==18.f/128.f&&d.rect.rgbaScale[3]>0.f&&d.rect.rgbaScale[3]<=0.5f;
}
inline bool nativeHudMagicChargeAnchor(const NativeHudSceneSubmission& d)noexcept{return (nativeHudMagicGlow(d)&&d.gameCaller==0x2bbb0cu)||(nativeHudMagicPip(d)&&d.rect.destination[0]==352.f);}
inline bool nativeHudMagicCoreMetadata(const NativeHudSceneSubmission& d)noexcept{return (d.magicCoreWidth==NativeHudMagicNoCore||(nativeHudMagicPip(d)&&d.rect.destination[0]==88.f&&d.magicCoreWidth<=400u))&&(d.magicChargeWidthAfter==NativeHudMagicNoCore||(nativeHudMagicChargeAnchor(d)&&d.magicChargeWidthAfter<=400u));}
inline bool captureNativeHudMagicPipState(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr,const NativeHudRectArgs& a,float scale,uint32_t& core)noexcept{
 core=NativeHudMagicNoCore;
 // 2C1250 saves producer s0/s1/s2/s6/fp at sp+50/58/60/80/90.
 // s2 was incremented BEFORE JAL 2BCC58; exact index and game-owned
 // alpha/scale of each pip survive independently of any old packets.
 const uint32_t sp=gpr[29];if(gpr[31]!=0x2c131cu||!nativeHudRange(sp,0xb0,ram.size()))return false;
 const uint32_t builder=nativeHudU32(ram,sp+0x50),object=nativeHudU32(ram,sp+0x58),index=nativeHudU32(ram,sp+0x60);
 const uint32_t width=nativeHudU32(ram,sp+0x80),fp=nativeHudU32(ram,sp+0x90);
 constexpr std::array<int,20> x{88,100,112,124,136,160,172,184,196,208,234,246,258,270,282,304,316,328,340,352};
 if(!builder||builder>UINT32_MAX-12u||fp!=uint32_t(width<61u)||gpr[18]!=builder||index<1||index>20||width>400u||object<0x10000u||!nativeHudRange(object,0xe90u,ram.size())||a.x!=x[index-1]||a.y!=425||a.alpha>64u)return false;
 const size_t p=size_t(object)+0xd90u+12u*(index-1);
 if(nativeHudU32(ram,p+0x10)!=a.alpha||nativeHudU32(ram,p+0x14)!=std::bit_cast<uint32_t>(scale))return false;
 // 2BC15C overwrites fp with (s6<61); the four branches 2BC1BC,
 // 2BC204, 2BC37C, 2BC604 build 60px bands separated by 12px gaps.
 if(index==1)core=width;
 return true;
}
inline bool captureNativeHudMagicGlowState(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr,uint32_t caller,const NativeHudRectArgs& a)noexcept{
 const uint32_t sp=gpr[29];if(gpr[31]!=0x2c1218u||!nativeHudRange(sp,0x118,ram.size()))return false;
 // original s1 (game HUD object) saved by wrapper 2C1130.
 const uint32_t object=nativeHudU32(ram,sp+0x68);if(object<0x10000u||!nativeHudRange(object,0x1388u,ram.size()))return false;
 if(caller==0x2bbb0cu){const uint32_t outer=nativeHudU32(ram,sp+0x110);switch(outer){case 0x2bcdf4u:case 0x2bce28u:case 0x2bce74u:case 0x2bce8cu:case 0x2bcec8u:case 0x2bceecu:case 0x2bcf04u:case 0x2bcf1cu:case 0x2bcf54u:break;default:return false;}
 return a.alpha>0&&a.alpha<=64&&a.alpha==ram[object+0xd86u];}
 return caller==0x2bd160u&&a.alpha>0&&a.alpha<=64&&a.alpha==nativeHudU32(ram,object+0x1078u);
}
// CPU integer reference used by the private test and same normalized factors
// in native dual-source blending. Fixed function may round RGB one byte.
inline std::array<uint8_t,4> nativeHudMagicBlendReference(std::array<uint8_t,4> dst,std::array<uint8_t,4> tex,std::array<uint8_t,4> mod,bool additive)noexcept{
 const int a=std::min(255,int(tex[3])*int(mod[3])/128);
 for(size_t i=0;i<3;++i){const int c=std::min(255,int(tex[i])*int(mod[i])/128);int product=(c-(additive?0:int(dst[i])))*a;const int term=product>=0?product/128:-((-product+127)/128);dst[i]=uint8_t(std::clamp(int(dst[i])+term,0,255));}dst[3]=uint8_t(a);return dst;
}

struct NativeHudSceneFrame {
    uint64_t frameId{};
    std::vector<NativeHudSceneSubmission> draws;
};
// Like actor collector, publication is atomic, only completed frames are
// visible. A new complete empty frame clears stale overlays. Limits are
// independent safety capacity, not diagnostic dedup/caps; no silently dropped
// otherwise-valid submissions, any rejected draw prevents publication.
class NativeHudSceneCollector {
    static constexpr size_t MaxDraws=8192;
    mutable std::mutex mutex_;
    uint64_t lastStarted_{},pendingId_{};
    bool poisoned_{};
    std::vector<NativeHudSceneSubmission> pending_;
    std::shared_ptr<const NativeHudSceneFrame> latest_;
    void discardPending(){pending_.clear();pendingId_=0;poisoned_=false;}
public:
    bool begin(uint64_t frameId){
        std::lock_guard lock(mutex_);if(!frameId||frameId<=lastStarted_)return false;
        discardPending();lastStarted_=pendingId_=frameId;return true;
    }
    bool add(uint64_t frameId,NativeHudSceneSubmission draw){
        std::lock_guard lock(mutex_);if(!pendingId_||pendingId_!=frameId||poisoned_)return false;
        if(draw.ordinal!=pending_.size()||pending_.size()>=MaxDraws||!draw.archive||draw.entryIndex>=draw.archive->textures.size()||
           draw.entryIndex>=draw.archive->identities.size()||draw.contentId!=draw.archive->identities[draw.entryIndex]||!nativeHudMagicCoreMetadata(draw)){poisoned_=true;return false;}
        pending_.push_back(std::move(draw));return true;
    }
    bool annotateAerial(uint64_t frameId,std::shared_ptr<const AerialPlan> plan){
        std::lock_guard lock(mutex_);if(!pendingId_||pendingId_!=frameId||poisoned_||pending_.empty()||!plan||plan->frame!=frameId)return false;
        auto& d=pending_.back();if(!nativeHudAerialEffectSprite(d)||d.aerialPlan||plan->textureId!=d.contentId){poisoned_=true;return false;}d.aerialPlan=std::move(plan);return true;
    }
    bool annotateMagicCharge(uint64_t frameId,uint32_t width){
        std::lock_guard lock(mutex_);if(!pendingId_||pendingId_!=frameId||poisoned_||pending_.empty()||width>400u)return false;
        auto& d=pending_.back();if(!nativeHudMagicChargeAnchor(d)||d.magicChargeWidthAfter!=NativeHudMagicNoCore)return false;
        d.magicChargeWidthAfter=width;return true;
    }
    bool end(uint64_t frameId,size_t attempted){
        std::lock_guard lock(mutex_);if(!pendingId_||pendingId_!=frameId)return false;
        if(poisoned_||pending_.size()!=attempted){discardPending();return false;}
        latest_=std::make_shared<const NativeHudSceneFrame>(NativeHudSceneFrame{frameId,std::move(pending_)});discardPending();return true;
    }
    bool abort(uint64_t frameId){std::lock_guard lock(mutex_);if(!pendingId_||pendingId_!=frameId)return false;discardPending();return true;}
    std::shared_ptr<const NativeHudSceneFrame> latest() const{std::lock_guard lock(mutex_);return latest_;}
};
struct NativeHudSceneCaptureStats {uint64_t frameId{};size_t attempted{},captured{},rejected{};};
struct NativeHudMaterialCacheStats {size_t resident{};uint64_t created{},hits{},evicted{};};
// Adapter is invoked by one producer at independently verified begin/end
// boundaries. Guest memory is inspected only to match original immutable
// resource content and decode game arguments. Consumer does not need RAM.
class NativeHudSceneBridge {
    struct Match {NativeHudArchiveRef archive;uint32_t index{};};
    struct CachedMatch {uint32_t address{};Match match;};
    NativeHudSceneCollector collector_;
    NativeAerialEffectBridge aerial_;
    std::vector<NativeHudArchiveRef> archives_;
    // Bounded immutable source texture cache, separate from shared d2d rows.
    std::vector<NativeHudArchiveRef> liveSources_;
    Match resolveLiveSource(std::span<const uint8_t> ram,const NativeHudTexture& guest,uint32_t role){
        uint64_t id{};if(!nativeHudContentIdentity(ram,guest,id))return {};
        for(auto it=liveSources_.begin();it!=liveSources_.end();++it)if(nativeHudLiveTextureMatches(ram,guest,*it,role,id)){auto found=*it;std::rotate(it,it+1,liveSources_.end());return {found,0};}
        auto fresh=nativeHudFreezeLiveSource(ram,guest,role,id);if(!fresh)return {};
        if(liveSources_.size()>=96)liveSources_.erase(liveSources_.begin());liveSources_.push_back(fresh);
        static unsigned notes=0;if(notes++<128)std::fprintf(stderr,"[native-hud-live-source] role=%x address=%x id=%016llx dimensions=%u,%u,%u\n",role,guest.entryOffset,(unsigned long long)id,unsigned(guest.width),unsigned(guest.height),unsigned(guest.bitsPerTexel));
        return {std::move(fresh),0};
    }
    std::vector<CachedMatch> addressCache_;
    struct CounterVersion {NativeHudArchiveRef original,variant;uint32_t slot{};uint64_t id{};};
    // Oldest to newest; eviction drops the cache's reference only. Published
    // frames and the render thread retain their immutable shared references.
    std::vector<CounterVersion> counterVersions_;
    NativeHudMaterialCacheStats counterStats_{};
    static constexpr size_t MaxCounterVersions=32;
    uint64_t active_{};
    NativeHudSceneCaptureStats stats_{};
    unsigned bonusRejectLogs_{};
    unsigned generalRejectLogs_{};
    std::array<std::array<uint32_t,4>,32> generalRejectKeys_{};
    static constexpr size_t MaxArchives=32,MaxArchiveBytes=8*1024*1024;
    bool reject() noexcept{++stats_.rejected;return false;}
    // Exact match archive record layout at derived guest base (including the
    // documented relocated pointer or zero). Two equal map variants are
    // interchangeable for matching texture content, not level identity.
    static bool matchesEntryLayout(std::span<const uint8_t> ram,const NativeHudTexture& guest,const Match& m) noexcept {
        const auto& archive=*m.archive;const auto& disk=archive.textures[m.index];
        if(guest.entryOffset<disk.entryOffset||guest.width!=disk.width||guest.height!=disk.height||guest.bitsPerTexel!=disk.bitsPerTexel||
           guest.texelBytes!=disk.texelBytes||guest.paletteBytes!=disk.paletteBytes||guest.texelOffset-guest.entryOffset!=disk.texelOffset-disk.entryOffset||
           guest.paletteOffset-guest.entryOffset!=disk.paletteOffset-disk.entryOffset)return false;
        const uint32_t base=guest.entryOffset-disk.entryOffset;
        if(base<0x10000||!nativeHudRange(base,archive.bytes.size(),ram.size()))return false;
        const auto fpk=ram.subspan(base,archive.bytes.size());const auto diskBytes=std::span<const uint8_t>(archive.bytes);
        if(nativeHudU32(fpk,0)!=0x006b7066||nativeHudU32(fpk,8)!=archive.textures.size()||nativeHudU32(fpk,0xc)!=16||
           nativeHudU32(fpk,0x10)!=nativeHudU32(diskBytes,0x10)||nativeHudU32(fpk,0x28)!=nativeHudU32(diskBytes,0x28))return false;
        const auto table=nativeHudU32(diskBytes,0x10);const size_t row=table+size_t(m.index)*16;
        const auto relocated=nativeHudU32(fpk,row);
        if((relocated!=0&&relocated!=guest.entryOffset)||nativeHudU32(fpk,row+4)!=nativeHudU32(diskBytes,row+4)||
           nativeHudU32(fpk,row+8)!=disk.entrySize||nativeHudU32(fpk,row+12)!=0x007a696d)return false;
        return true;
    }
    static bool matchesEntry(std::span<const uint8_t> ram,const NativeHudTexture& guest,const Match& m) noexcept {
        if(!matchesEntryLayout(ram,guest,m))return false;
        const auto& disk=m.archive->textures[m.index];const auto diskBytes=std::span<const uint8_t>(m.archive->bytes);
        // Validate even cache hits, avoiding stale address reuse. No repeat
        // hashing or CPU image decode. When bytes differ, resolve again.
        const auto gp=ram.subspan(guest.texelOffset,guest.texelBytes),dp=diskBytes.subspan(disk.texelOffset,disk.texelBytes);
        const auto gc=ram.subspan(guest.paletteOffset,guest.paletteBytes),dc=diskBytes.subspan(disk.paletteOffset,disk.paletteBytes);
        return std::equal(gp.begin(),gp.end(),dp.begin())&&std::equal(gc.begin(),gc.end(),dc.begin());
    }
    bool rejectBonus(std::span<const uint8_t> ram,uint32_t pc,uint32_t caller,unsigned stage,const NativeHudRectArgs& a,const NativeHudTexture& guest,float angle,float scale) noexcept {
        const std::array<uint32_t,4> key{pc,caller,stage,a.zimAddress};
        const bool seen=std::find(generalRejectKeys_.begin(),generalRejectKeys_.begin()+generalRejectLogs_,key)
            !=generalRejectKeys_.begin()+generalRejectLogs_;
        if(!nativeHudDigitCaller(pc,caller)&&!seen&&generalRejectLogs_<generalRejectKeys_.size()) {
            generalRejectKeys_[generalRejectLogs_++]=key;
            uint64_t id{};nativeHudContentIdentity(ram,guest,id);
            std::fprintf(stderr,"[native-hud-capture-reject] frame=%llu attempt=%zu stage=%u pc=%x caller=%x zim=%x dims=%u,%u,%u dst=%d,%d,%d,%d src=%d,%d,%d,%d depth=%x angle=%g scale=%g id=%016llx\n",
                (unsigned long long)active_,stats_.attempted,stage,pc,caller,a.zimAddress,
                unsigned(guest.width),unsigned(guest.height),unsigned(guest.bitsPerTexel),
                a.x,a.y,a.w,a.h,a.sx,a.sy,a.sw,a.sh,a.depth,double(angle),double(scale),(unsigned long long)id);
        }
        if(nativeHudDigitCaller(pc,caller)&&bonusRejectLogs_<16){++bonusRejectLogs_;uint64_t id{};nativeHudContentIdentity(ram,guest,id);
            std::fprintf(stderr,"[native-hud-bonus-reject] frame=%llu attempt=%zu stage=%u pc=%x caller=%x zim=%x dims=%u,%u,%u dst=%d,%d,%d,%d src=%d,%d,%d,%d depth=%x angle=%g scale=%g id=%016llx\n",(unsigned long long)active_,stats_.attempted,stage,pc,caller,a.zimAddress,unsigned(guest.width),unsigned(guest.height),unsigned(guest.bitsPerTexel),a.x,a.y,a.w,a.h,a.sx,a.sy,a.sw,a.sh,a.depth,double(angle),double(scale),(unsigned long long)id);
            if(stage==3)for(const auto& archive:archives_){for(uint32_t i=0;i<archive->textures.size();++i){const auto& disk=archive->textures[i];if(!matchesEntryLayout(ram,guest,{archive,i}))continue;const auto b=std::span<const uint8_t>(archive->bytes);const bool texels=std::equal(ram.begin()+guest.texelOffset,ram.begin()+guest.texelOffset+guest.texelBytes,b.begin()+disk.texelOffset);const bool palette=std::equal(ram.begin()+guest.paletteOffset,ram.begin()+guest.paletteOffset+guest.paletteBytes,b.begin()+disk.paletteOffset);std::fprintf(stderr,"[native-hud-bonus-material] frame=%llu root=%u row=%u original=%016llx live=%016llx texels_exact=%u palette_exact=%u\n",(unsigned long long)active_,archive->rootIndex,i,(unsigned long long)archive->identities[i],(unsigned long long)id,unsigned(texels),unsigned(palette));}}
        }return reject();
    }
    void touchCounterVersion(const NativeHudArchiveRef& variant){
        auto it=std::find_if(counterVersions_.begin(),counterVersions_.end(),[&](const auto& v){return v.variant==variant;});
        if(it!=counterVersions_.end()){++counterStats_.hits;std::rotate(it,it+1,counterVersions_.end());}
    }
    NativeHudArchiveRef counterVersion(const NativeHudArchiveRef& original,uint32_t slot,uint64_t id,std::span<const uint8_t> pixels,std::span<const uint8_t> palette){
        const auto& t=original->textures[slot];
        auto it=std::find_if(counterVersions_.begin(),counterVersions_.end(),[&](const CounterVersion& v){
            // Same preloaded original object is a verified stable identity;
            // digest narrows search, exact payload bytes guard collisions.
            return v.original==original&&v.slot==slot&&v.id==id&&std::equal(pixels.begin(),pixels.end(),v.variant->bytes.begin()+t.texelOffset)&&
                std::equal(palette.begin(),palette.end(),v.variant->bytes.begin()+t.paletteOffset);
        });
        if(it!=counterVersions_.end()){auto result=it->variant;++counterStats_.hits;std::rotate(it,it+1,counterVersions_.end());return result;}
        auto result=slot==44?nativeHudCounterTextureVariant(original,pixels,palette):slot==NativeHudDigitIndex?nativeHudDigitTextureVariant(original,pixels,palette):NativeHudArchiveRef{};if(!result||result->identities[slot]!=id)return {};
        if(result==original)return result;
        if(counterVersions_.size()>=MaxCounterVersions){counterVersions_.erase(counterVersions_.begin());++counterStats_.evicted;}
        counterVersions_.push_back({original,result,slot,id});++counterStats_.created;counterStats_.resident=counterVersions_.size();
        return result;
    }
    Match resolve(std::span<const uint8_t> ram,const NativeHudTexture& guest,bool counterCaller,uint32_t digitPack){
        const uint32_t dynamicSlot=counterCaller?44u:digitPack?NativeHudDigitIndex:UINT32_MAX;
        auto existing=std::find_if(addressCache_.begin(),addressCache_.end(),[&](const auto& c){return c.address==guest.entryOffset;});
        if(existing!=addressCache_.end()&&matchesEntry(ram,guest,existing->match)){
            const auto& a=existing->match.archive;
            const auto slot=existing->match.index;const bool variant=a->rootIndex==1028&&((slot==44&&!nativeHudKnownCounterTexture(a))||(slot==NativeHudDigitIndex&&!nativeHudKnownDigitTexture(a)));
            if(!variant||dynamicSlot==slot){if(variant)touchCounterVersion(a);return existing->match;}
        }
        uint64_t id{};if(!nativeHudContentIdentity(ram,guest,id))return {};
        for(const auto& archive:archives_)for(uint32_t i=0;i<archive->identities.size();++i){
            if(archive->identities[i]!=id)continue;Match m{archive,i};if(!matchesEntry(ram,guest,m))continue;
            if(existing!=addressCache_.end())existing->match=m;else addressCache_.push_back({guest.entryOffset,m});return m;
        }
        if(dynamicSlot!=UINT32_MAX)for(const auto& archive:archives_){
            if(!(dynamicSlot==44?nativeHudKnownCounterTexture(archive):nativeHudKnownDigitTexture(archive))||!matchesEntryLayout(ram,guest,{archive,dynamicSlot}))continue;
            const auto& d=archive->textures[dynamicSlot];if(dynamicSlot==NativeHudDigitIndex&&digitPack!=guest.entryOffset-d.entryOffset)continue;const auto disk=std::span<const uint8_t>(archive->bytes);
            const auto gp=ram.subspan(guest.texelOffset,guest.texelBytes),dp=disk.subspan(d.texelOffset,d.texelBytes);
            const auto gc=ram.subspan(guest.paletteOffset,guest.paletteBytes),dc=disk.subspan(d.paletteOffset,d.paletteBytes);
            const bool texelsChanged=!std::equal(gp.begin(),gp.end(),dp.begin());
            const bool paletteChanged=!std::equal(gc.begin(),gc.end(),dc.begin());
            auto hash=[](std::span<const uint8_t> b){uint64_t h=14695981039346656037ull;for(uint8_t v:b)h=(h^v)*1099511628211ull;return h;};
            const auto priorCreated=counterStats_.created;
            auto variant=counterVersion(archive,dynamicSlot,id,gp,gc);if(!variant||variant->identities[dynamicSlot]!=id)return {};
            // Only first observation after creation/eviction, not once per frame.
            if(counterStats_.created!=priorCreated)std::fprintf(stderr,"[native-hud-%s] dynamic material frame=%llu texelsChanged=%u paletteChanged=%u texelsOriginal=%016llx texelsLive=%016llx paletteOriginal=%016llx paletteLive=%016llx content=%016llx\n",
                dynamicSlot==44?"counter":"digit",static_cast<unsigned long long>(active_),unsigned(texelsChanged),unsigned(paletteChanged),
                static_cast<unsigned long long>(hash(dp)),static_cast<unsigned long long>(hash(gp)),static_cast<unsigned long long>(hash(dc)),static_cast<unsigned long long>(hash(gc)),static_cast<unsigned long long>(id));
            Match m{std::move(variant),dynamicSlot};
            if(existing!=addressCache_.end())existing->match=m;else addressCache_.push_back({guest.entryOffset,m});return m;
        }
        return {};
    }
public:
    // Register validated disk FPKs before collecting. Each resource is copied
    // exactly once; immutable references survive subsequent frames.
    NativeHudArchiveRef preload(uint32_t rootIndex,std::span<const uint8_t> bytes){
        if(active_||bytes.empty()||bytes.size()>MaxArchiveBytes)return {};
        for(const auto& a:archives_)if(a->rootIndex==rootIndex){
            if(a->bytes.size()==bytes.size()&&std::equal(bytes.begin(),bytes.end(),a->bytes.begin()))return a;return {};
        }
        if(archives_.size()>=MaxArchives)return {};
        std::vector<NativeHudTexture> textures;std::vector<uint64_t> ids;
        if(!parseNativeHudPack(bytes,textures))return {};
        for(const auto& t:textures){uint64_t id{};if(!nativeHudContentIdentity(bytes,t,id))return {};ids.push_back(id);}
        auto archive=std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{rootIndex,{bytes.begin(),bytes.end()},std::move(textures),std::move(ids)});
        archives_.push_back(archive);return archive;
    }
    bool begin(uint64_t id) noexcept{if(active_||!id)return false;try{if(!collector_.begin(id))return false;aerial_.reset();active_=id;stats_={id};addressCache_.clear();return true;}catch(...){return false;}}
    bool capture(std::span<const uint8_t> ram,uint32_t pc,std::span<const uint32_t,32> gpr,float angle=0,float scale=1) noexcept {
        if(!active_)return false;++stats_.attempted;
        try{
            auto word=[&](uint32_t p,uint32_t& v){if(!nativeHudRange(p,4,ram.size()))return false;v=nativeHudU32(ram,p);return true;};
            NativeHudRectArgs a{};NativeHudAlternateArgs alternate{};NativeHudTexture live{};
            const bool isAlternate=pc==0x2c04c8||pc==0x2c0c28;
            const uint32_t caller=isAlternate?nativeHudAlternateOuterCaller(gpr,word):nativeHudOuterCaller(gpr,word);
            if(isAlternate){if(!captureNativeHudAlternateArgs(pc,gpr,word,angle,scale,alternate))return rejectBonus(ram,pc,caller,1,a,live,angle,scale);a=alternate.rect;}
            else if((pc!=0x2a931c&&pc!=0x2a9754)||!captureNativeHudRectArgs(gpr,word,a))return rejectBonus(ram,pc,caller,1,a,live,angle,scale);
            if(!readNativeHudGuestTexture(ram,a.zimAddress,live))return rejectBonus(ram,pc,caller,2,a,live,angle,scale);
            NativeHudSceneSubmission draw{};draw.ordinal=uint32_t(stats_.captured);draw.sourceFunction=pc;
            draw.gameCaller=caller;
            uint32_t digitPack{};nativeHudDigitSourceMatches(pc,caller,gpr,live,word,digitPack);
            const bool runtime=nativeHudRuntimeAssetsEnabled();const bool capCaller=pc==0x2a931cu&&caller==0x2baf40u;
            const bool counter=(pc==0x2c04c8u&&caller==0x2be370u)||nativeHudBonusCounterSourceMatches(ram,pc,caller,gpr,live,a);
            Match m;
            if(nativeHudAerialEffectCaller(pc,caller)){
                if(!nativeHudAerialEffectCaptureEnabled()||!nativeHudAerialEffectSource(ram,gpr,live,a,scale))return rejectBonus(ram,pc,caller,3,a,live,angle,scale);
                m=resolveLiveSource(ram,live,NativeHudLiveAerialEffectRoot);
                static bool noted=false;if(!nativeHudAerialEffectDirectEnabled()&&!noted&&m.archive){noted=true;std::fprintf(stderr,"[native-aerial-sprite-pilot] fn1cbb94 original sprite admitted; direct procedural primitives still unported\n");}
            }
            else if(runtime&&capCaller){if(!nativeHudMapCapSource(ram,gpr,live,a))return rejectBonus(ram,pc,caller,3,a,live,angle,scale);m=resolveLiveSource(ram,live,NativeHudLiveMapCapRoot);}
            else {m=resolve(ram,live,counter,digitPack);
                // The exact original draw leaf supplies actual current source
                // texels and CLUT. Keep all special/shared d2d semantics strict;
                // only ordinary screen-depth sprites use the generic source.
                if(!m.archive&&runtime&&a.depth==0xffffu&&!counter&&!nativeHudDigitCaller(pc,caller)&&!nativeHudBonusSpriteCaller(pc,caller)&&!nativeHudMagicPipCaller(pc,caller)&&!nativeHudMagicGlowCaller(pc,caller)&&caller!=0x2bb604u&&caller!=0x2b12f0u)m=resolveLiveSource(ram,live,NativeHudLiveSourceRoot);}
            if(!m.archive)return rejectBonus(ram,pc,caller,3,a,live,angle,scale);
            draw.archive=m.archive;draw.entryIndex=m.index;draw.contentId=m.archive->identities[m.index];const auto& t=m.archive->textures[m.index];
            bool valid=false;
            if(isAlternate){NativeHudAlternateQuad q{};valid=decodeNativeHudAlternateQuad(alternate,t,q);if(valid){draw.rect=q.rect;draw.alternateQuad=true;
                draw.alternateAnchorOffset=q.anchorOffset;draw.alternateScaleXY=q.scaleXY;draw.alternateAngle=q.angle;draw.alternateRotate=q.rotate;}}
            else valid=pc==0x2a931c?decodeNativeHudRect(a,t,draw.rect):decodeNativeHudTransformedRect(a,t,angle,scale,draw.rect);
            if(!valid)return rejectBonus(ram,pc,caller,4,a,live,angle,scale);
            if(nativeHudMagicPipCaller(pc,caller)&&(!nativeHudMagicPip(draw)||!captureNativeHudMagicPipState(ram,gpr,a,alternate.scale,draw.magicCoreWidth)))return rejectBonus(ram,pc,caller,6,a,live,angle,scale);
            if(nativeHudMagicGlowCaller(pc,caller)&&(!nativeHudMagicGlow(draw)||!captureNativeHudMagicGlowState(ram,gpr,caller,a)))return rejectBonus(ram,pc,caller,7,a,live,angle,scale);
            if(nativeHudAerialEffectDirectEnabled()&&nativeHudAerialEffectCaller(pc,caller)&&(!nativeHudAerialEffectSprite(draw)||!aerial_.sourceSprite(active_,gpr,draw.contentId)))return rejectBonus(ram,pc,caller,8,a,live,angle,scale);
            if(nativeAerialFullReferenceEnabled()&&nativeHudAerialEffectCaller(pc,caller)){auto& audit=nativeAerialFullAudit;NativeHudRect expected{};audit.spriteMatch=audit.candidate&&audit.candidate->frame==active_&&audit.candidate->plan->textureId==draw.contentId&&decodeNativeHudTransformedRect(audit.candidate->sprite,t,audit.candidate->angle,1.f,expected)&&expected.destination==draw.rect.destination&&expected.source==draw.rect.source&&expected.rgbaScale==draw.rect.rgbaScale&&expected.transform==draw.rect.transform&&expected.depth==draw.rect.depth;}
            if(!collector_.add(active_,std::move(draw)))return rejectBonus(ram,pc,caller,5,a,live,angle,scale);++stats_.captured;return true;
        }catch(...){return reject();}
    }
    // 2BD098 MFC1 has already converted the real charge/status returned by
    // fn2E87C4 to the width the original second green solid uses. Its source
    // follows the D86 flash calls (or last pip if D86=0, 2BCC70),
    // and precedes the D1078 flash call.
    bool aerialFullSource(std::span<const uint8_t> ram,const NativeAerialFullSource& source) noexcept{
        if(!active_||source.frame!=active_||!source.plan||source.plan->frame!=active_)return false;++stats_.attempted;
        try{auto m=resolveLiveSource(ram,source.texture,NativeHudLiveAerialEffectRoot);if(!m.archive||m.archive->identities[m.index]!=source.plan->textureId)return reject();NativeHudSceneSubmission d{};d.ordinal=uint32_t(stats_.captured);d.sourceFunction=0x2a9754;d.gameCaller=0x1cc3b4;d.archive=m.archive;d.entryIndex=m.index;d.contentId=m.archive->identities[m.index];
            if(!decodeNativeHudTransformedRect(source.sprite,m.archive->textures[m.index],source.angle,1.f,d.rect)||!nativeHudAerialEffectSprite(d)||!collector_.add(active_,std::move(d))||!collector_.annotateAerial(active_,source.plan))return reject();++stats_.captured;
            std::fprintf(stderr,"[native-aerial-direct-source] frame=%llu slot=143 ops=43 texture=%016llx\n",(unsigned long long)active_,(unsigned long long)source.plan->textureId);return true;
        }catch(...){return reject();}
    }
    bool aerialSource(std::span<const uint8_t> ram,uint32_t pc,std::span<const uint32_t,32> regs) noexcept{
        if(!active_||!nativeHudAerialEffectDirectEnabled())return false;try{auto plan=aerial_.source(pc,active_,ram,regs);if(aerial_.rejected()){static unsigned errors{};if(errors++<24)std::fprintf(stderr,"[native-aerial-direct-reject] frame=%llu source=%x\n",(unsigned long long)active_,pc);reject();return false;}if(plan){if(nativeAerialFullReferenceEnabled()){auto& a=nativeAerialFullAudit;a.planMatch=a.candidate&&a.candidate->frame==active_&&nativeAerialPlansEqual(*a.candidate->plan,*plan);if(a.candidate&&!a.planMatch)reportNativeAerialPlanMismatch(*a.candidate->plan,*plan);}if(!collector_.annotateAerial(active_,plan)){reject();return false;}static const bool flightProof=[]{const char* q=std::getenv("DRAKENGARD_NATIVE_FLIGHT_PROOF");return q&&q[0]=='1'&&q[1]=='\0';}();static unsigned samples{};if(flightProof||samples<16||samples%120==0)std::fprintf(stderr,"[native-aerial-direct-source] frame=%llu slot=143 ops=43 texture=%016llx\n",(unsigned long long)active_,(unsigned long long)plan->textureId);++samples;return true;}}catch(...){reject();}return false;
    }
    bool magicCharge(std::span<const uint32_t,32> regs) noexcept{
        if(!active_)return false;const uint32_t width=regs[2],percent=regs[12];
        if(width>400u||percent>100u||!collector_.annotateMagicCharge(active_,width))return reject();return true;
    }
    bool end(uint64_t id,size_t attempts) noexcept{if(!active_||active_!=id)return false;active_=0;addressCache_.clear();try{if((nativeHudAerialEffectDirectEnabled()&&(aerial_.active()||aerial_.rejected()))||stats_.rejected||stats_.attempted!=attempts||stats_.captured!=attempts){collector_.abort(id);return false;}return collector_.end(id,attempts);}catch(...){collector_.abort(id);return false;}}
    bool abort(uint64_t id) noexcept{if(!active_||active_!=id)return false;active_=0;addressCache_.clear();try{return collector_.abort(id);}catch(...){return false;}}
    uint64_t activeFrame()const noexcept{return active_;}
    NativeHudSceneCaptureStats stats()const noexcept{return stats_;}
    NativeHudMaterialCacheStats materialCacheStats()const noexcept{return counterStats_;}
    std::shared_ptr<const NativeHudSceneFrame> latest()const{return collector_.latest();}
};
} // namespace drakengard

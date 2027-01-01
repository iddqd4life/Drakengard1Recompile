#pragma once
// Isolated opt-in exact retained first water full-write proof. The first
// original GS sprite is still executed; no native omission or consumer
// claim. Source proof must be obtained from actual DMA/GS ownership and
// completed host uploads, not inferred from a similar draw shape.
#include "native_water_backend_receipt.h"
#include <bit>
#include "native_blur_scratch_release.h"
namespace drakengard {
struct WaterOverwriteSourceProof {
 WaterPhysicalKey key{};uint64_t issue{},epoch{};uint32_t physicalPort{};
 bool exactDma{},fullCntCopy{},uploadChain{},returnChain{},fourCompletedSourceUploads{},noForeignSourceWrite{},actualClutLoaded{};
 bool valid()const noexcept{return key&&issue&&epoch&&physicalPort==WaterSpriteCompletionOffsets[0]&&exactDma&&fullCntCopy&&uploadChain&&returnChain&&fourCompletedSourceUploads&&noForeignSourceWrite&&actualClutLoaded;}
};
struct WaterOverwriteCandidate {WaterOverwriteSourceProof source{};NativeWaterClosureReceipt semantic{};};
struct WaterOverwritePlan {
 WaterOverwriteSourceProof source{};NativeScratchBlocks before{},target{};std::bitset<512> targetPages{};
 bool valid()const noexcept{return source.valid()&&target.count()==1024&&targetPages.count()==32&&(before&target).any();}
};
inline bool waterOverwriteInheritedExact(const GSDrawState& s)noexcept {
 const auto a=waterInherited(s);
 return a.tex1==0x60&&a.linear&&a.clamp==0&&a.texa==0x8000000000ull&&!a.scanmsk&&!a.dthe&&a.colclamp==1&&!a.fba&&!a.pabe;
}
inline std::optional<WaterOverwritePlan> makeWaterOverwritePlan(const WaterOverwriteSourceProof& source,const NativeWaterClosureReceipt& r,const GSPrimitiveBatch& b,const NativeScratchTaint& scratch)noexcept {
 if(!source.valid()||r.status!=NativeWaterClosure::Closed||r.frame!=source.key.frame||r.root.generation!=source.key.generation||r.root.root!=source.key.root||r.assetDigest!=nativeWaterZimDigest||!r.consumers||
    !waterSpriteExact(b,r.animation,0,source.physicalPort)||!waterOverwriteInheritedExact(b.state))return {};
 // Exact PRIM156/ALPHA88 = (Cs - 0) * As / 128 + 0. TEST30000
 // disables alpha/DATE and uses depth ALWAYS, Z mask1. CT32 FBMSK0.
 // Source color/alpha do not depend on old destination. Full half-open
 // [0,256)x[0,256) clipped to identical scissor, no mask/dither/PABE.
 const auto& c=b.state.context;const auto& t=c.tex0;
 const auto image=nativeScratchBlocks(t.tbp0,t.tbw,t.psm,0,0,b.state.textureWidth,b.state.textureHeight);
 const auto palette=nativeScratchBlocks(t.cbp,1,t.cpsm,0,0,16,16);
 const auto target=nativeScratchBlocks(c.frame.fbp*32,c.frame.fbw,c.frame.psm,0,0,256,256);
 if(!image.exact||image.blocks.count()!=16||!palette.exact||palette.blocks.count()!=4||!target.exact||target.blocks.count()!=1024||!scratch.clean(image)||!scratch.clean(palette)||(target.blocks&(image.blocks|palette.blocks)).any())return {};
 WaterOverwritePlan p{source,scratch.stale,target.blocks,{}};for(unsigned i=315;i<=346;++i)p.targetPages.set(i);
 for(unsigned i=0;i<16384;++i)if(target.blocks[i]!=(i/32>=315&&i/32<=346))return {};
 return p.valid()?std::optional<WaterOverwritePlan>{p}:std::nullopt;
}
// Compare actual backend CSM1 CT32 palette against the immutable original
// upload. CSM1 swaps index bits 3 and 4; CT32 TEXA leaves bytes unchanged.
inline bool waterOverwritePaletteExact(const uint32_t* palette,const NativeWaterAsset& asset)noexcept {
 if(!palette||asset.zim.size()!=nativeWaterZimSize||nativeWaterDigest(asset.zim)!=nativeWaterZimDigest)return false;
 const auto base=WaterUploadShapes[3].sourceOffset;
 for(uint32_t i=0;i<256;++i){const auto j=(i&~0x18u)|((i&8u)<<1)|((i&16u)>>1);const auto* b=asset.zim.data()+base+4*j;
  const uint32_t expected=uint32_t(b[0])|(uint32_t(b[1])<<8)|(uint32_t(b[2])<<16)|(uint32_t(b[3])<<24);
  if(palette[i]!=expected)return false;}
 return true;
}
// Verify actual built GS compute command, not just its frontend batch.
// This also rejects a clipped/partial/foreign command before dispatch.
template<class Command> bool waterOverwriteGpuCommandExact(const Command& c,const GSPrimitiveBatch& batch)noexcept {
 const auto& t=batch.state.context.tex0;
 return c[0]==0&&c[1]==0&&c[30]==255&&c[31]==255&&c[2]==315u*32&&c[3]==4&&c[4]==0&&c[5]==0&&c[6]==0&&c[7]==0x3a&&c[8]==0x30000&&c[9]==0x88&&c[11]==1&&
    c[12]==0x2ba0&&c[13]==2&&c[14]==19&&c[15]==64&&c[16]==64&&c[17]==0&&c[22]==0&&c[23]==128&&c[24]==0&&c[25]==1&&c[26]==11&&c[27]==6&&c[28]==(unsigned(t.tfx)|(unsigned(t.tcc)<<2))&&
    c[32]==std::bit_cast<uint32_t>(0.f)&&c[33]==std::bit_cast<uint32_t>(0.f)&&c[40]==std::bit_cast<uint32_t>(256.f)&&c[41]==std::bit_cast<uint32_t>(256.f)&&c[34]==0&&c[42]==0&&c[35]==0x80808080&&c[43]==0x80808080&&
    c[36]==std::bit_cast<uint32_t>(std::floor(batch.vertices[0].u/16.f))&&c[37]==std::bit_cast<uint32_t>(std::floor(batch.vertices[0].v/16.f))&&c[44]==std::bit_cast<uint32_t>(std::floor(batch.vertices[1].u/16.f))&&c[45]==std::bit_cast<uint32_t>(std::floor(batch.vertices[1].v/16.f));
}
struct WaterOverwriteGpuCommit {
 WaterOverwriteSourceProof source{};std::bitset<512> gpuWrittenPages{};
 bool uniqueActualCommand{},normalGpuMode{},queueDrainedInOrder{},dispatchAccepted{},barrierIssued{},noCpuReadback{},noFallback{};
};
inline bool releaseWaterOverwrite(NativeScratchTaint& scratch,const WaterOverwritePlan& p,const WaterOverwriteGpuCommit& c)noexcept {
 if(!p.valid()||p.before!=scratch.stale||!c.source.valid()||c.source.key!=p.source.key||c.source.issue!=p.source.issue||c.source.epoch!=p.source.epoch||c.source.physicalPort!=p.source.physicalPort||!c.uniqueActualCommand||!c.normalGpuMode||!c.queueDrainedInOrder||!c.dispatchAccepted||!c.barrierIssued||!c.noCpuReadback||!c.noFallback||(p.targetPages&~c.gpuWrittenPages).any())return false;
 scratch.stale&=~p.target;return true;
}
}

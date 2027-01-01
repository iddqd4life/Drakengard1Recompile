#pragma once
// PRIVATE isolated future fail-stop trial model. NO canonical skip gate.
#include "native_water_retained_overwrite.h"
#include "native_water_packet_shape.h"
#include "native_water_ready_trace.h"
namespace drakengard::water_omit_trial_proposal {
struct InheritedBeforeTag {bool prmodecont{},linear{};uint64_t tex1{},texa{},scanmsk{},dthe{},colclamp{},fba{},pabe{};
 bool exact()const noexcept{return prmodecont&&linear&&tex1==0x60&&texa==0x8000000000ull&&!scanmsk&&!dthe&&colclamp==1&&!fba&&!pabe;}};
struct ReadyAuthority {
 WaterPhysicalKey key{};std::shared_ptr<const void> exactPublication;std::array<NativeWaterReadyDrawKey,16> expected{};size_t count{};
 NativeWaterReadyTexture texture{};uint64_t prepared{},presented{},ready{},query{};bool actualParserGpuReady{},orderedMainArmed{};
 bool valid(const WaterPhysicalRecord& r)const noexcept {
  if(!key||key!=r.key||!exactPublication||!actualParserGpuReady||!orderedMainArmed||!prepared||!(prepared<presented&&presented<ready&&ready<query)||!texture.valid()||texture.animation.uv!=r.receipt.animation.uv||!count||count!=r.receipt.consumers||count>expected.size())return false;
  for(size_t n=0;n<count;++n){if(!expected[n].resource||expected[n].pass!=1)return false;for(size_t j=0;j<n;++j)if(expected[j]==expected[n])return false;}return true;
 }
};
struct PairCopyAuthority {
 WaterPhysicalKey key{};uint64_t issue{},epoch{};bool actualPath2BeforeFirstTag{},bothCopiedBySameVifWorker{},exactReturnChain{};
 bool valid(const WaterPhysicalRecord& r)const noexcept{return key==r.key&&issue&&epoch&&actualPath2BeforeFirstTag&&bothCopiedBySameVifWorker&&exactReturnChain;}
};
inline bool paletteExact(const uint32_t* palette,const NativeWaterAsset& asset,unsigned layer)noexcept {
 if(!palette||layer>1||asset.zim.size()!=nativeWaterZimSize||nativeWaterDigest(asset.zim)!=nativeWaterZimDigest)return false;
 const auto base=WaterUploadShapes[1+layer*2].sourceOffset;
 for(uint32_t i=0;i<256;++i){const auto j=(i&~0x18u)|((i&8u)<<1)|((i&16u)>>1);const auto* b=asset.zim.data()+base+4*j;
  const uint32_t expected=uint32_t(b[0])|(uint32_t(b[1])<<8)|(uint32_t(b[2])<<16)|(uint32_t(b[3])<<24);if(palette[i]!=expected)return false;}
 return true;
}
inline NativeScratchBlocks waterTarget()noexcept{NativeScratchBlocks b;for(unsigned i=315*32;i<347*32;++i)b.set(i);return b;}
inline bool sourceClean(const NativeScratchTaint& scratch)noexcept {
 for(const auto& a:WaterUploadShapes){auto f=nativeScratchBlocks(a.dbp,a.dbw,a.psm,0,0,a.w,a.h);if(!f.exact||f.blocks.count()!=a.blocks||(waterTarget()&f.blocks).any()||!scratch.clean(f))return false;}return true;
}
struct ConsumerAuthority {
 WaterPhysicalKey water{};uint64_t path1Issue{},actualTerrainRootGeneration{};uint32_t actualTerrainRoot{};uint64_t actualFrame{};NativeWaterReadyDrawKey selected{};
 bool sameRootBound{},actualPath1ParserOwned{},nativeMainOmissionPermission{};
};
class Trial {
 enum class Phase:uint8_t{Idle,Preflight,Omitting,AwaitRestore,Restore,Complete,Rejected,Fatal};Phase phase_{Phase::Idle};
 ReadyAuthority ready_{};PairCopyAuthority copy_{};uint64_t restoreIssue_{};uint32_t ordinal_{},clutLoads_{},restores_{};bool tainted_{};
 bool reject()noexcept{phase_=tainted_?Phase::Fatal:Phase::Rejected;return false;}
 bool same(WaterPhysicalKey k,uint64_t issue,uint64_t epoch)const noexcept{return k==copy_.key&&issue==copy_.issue&&epoch==copy_.epoch;}
public:
 bool parserPreflight(const WaterPhysicalRecord& r,const ReadyAuthority& ready,const PairCopyAuthority& copy,const InheritedBeforeTag& inherited,
     std::span<const uint8_t> actualCnt,std::span<const uint8_t> actualRestore)noexcept {
  if(phase_!=Phase::Idle||!ready.valid(r)||!copy.valid(r)||!inherited.exact()||r.receipt.status!=NativeWaterClosure::Closed||!r.uploadChainVerified.load()||!r.returnVerified.load()||
   actualCnt.size()!=r.bytes.size()||actualRestore.size()!=r.restore.size()||!std::equal(actualCnt.begin(),actualCnt.end(),r.bytes.begin())||!std::equal(actualRestore.begin(),actualRestore.end(),r.restore.begin())||
   nativeWaterDigest(actualCnt)!=r.key.hash||nativeWaterDigest(actualRestore)!=r.restoreHash||!water_packet_shape::producerShapeExact(actualCnt,r.receipt.animation)||!water_packet_shape::restoreShapeExact(actualRestore))return reject();
  ready_=ready;copy_=copy;phase_=Phase::Preflight;return true;
 }
 // Immediately before actual first suppression return, after actual CLD1
 // post-load palette proof and completed source uploads. Taint is a union,
 // never reset or a replacement for existing blur stale blocks.
 bool start(const WaterPhysicalRecord& r,const WaterOverwriteCandidate& source,const GSPrimitiveBatch& first,const uint32_t* actualPalette,NativeScratchTaint& scratch)noexcept {
  if(phase_!=Phase::Preflight||r.key!=copy_.key||!r.asset||!source.source.valid()||source.semantic.status!=NativeWaterClosure::Closed||source.semantic.frame!=r.key.frame||source.semantic.root!=r.receipt.root||
    source.semantic.animation.uv!=r.receipt.animation.uv||source.source.physicalPort!=0xf8||!same(source.source.key,source.source.issue,source.source.epoch)||
    !waterSpriteExact(first,r.receipt.animation,0,0xf8)||!waterOverwriteInheritedExact(first.state)||!paletteExact(actualPalette,*r.asset,1)||!sourceClean(scratch))return reject();
  scratch.stale|=waterTarget();tainted_=true;phase_=Phase::Omitting;ordinal_=1;return true; // actual first raster omitted
 }
 // Actual retained CLUT load at next REG_LIST TEX0, before corresponding
 // sprite, no GL texture readback; use actual backend m_clut values.
 bool clut(WaterPhysicalKey key,uint64_t issue,uint64_t epoch,uint32_t port,const GSTex0Reg& tex,const uint32_t* packed,const NativeWaterAsset& asset,const NativeScratchTaint& scratch)noexcept {
  if(phase_!=Phase::Omitting||!same(key,issue,epoch)||clutLoads_>=2||ordinal_!=clutLoads_+1||port!=(clutLoads_?0x160u:0x130u)||
   waterPackedTex0(tex)!=0x20057c059930ab60ull||!paletteExact(packed,asset,0)||!sourceClean(scratch))return reject();
  ++clutLoads_;return true;
 }
 bool raster(WaterPhysicalKey k,uint64_t issue,uint64_t epoch,uint32_t port,const GSPrimitiveBatch& b,const NativeWaterClosureReceipt& semantic)noexcept {
  if(phase_!=Phase::Omitting||!same(k,issue,epoch)||ordinal_>=7||clutLoads_!=std::min(ordinal_,2u)||port!=WaterSpriteCompletionOffsets[ordinal_]||
    semantic.frame!=k.frame||semantic.root.generation!=k.generation||semantic.root.root!=k.root||semantic.animation.uv!=ready_.texture.animation.uv||
    !waterSpriteExact(b,semantic.animation,ordinal_,port)||!waterOverwriteInheritedExact(b.state))return reject();
  if(++ordinal_==7)phase_=Phase::AwaitRestore;return true;
 }
 bool restoreParser(WaterPhysicalKey k,uint64_t issue,uint64_t epoch,std::span<const uint8_t> bytes,const WaterPhysicalRecord& r)noexcept {
  if(phase_!=Phase::AwaitRestore||k!=copy_.key||!issue||issue==copy_.issue||epoch!=copy_.epoch||bytes.size()!=r.restore.size()||!std::equal(bytes.begin(),bytes.end(),r.restore.begin())||
    nativeWaterDigest(bytes)!=r.restoreHash||!water_packet_shape::restoreShapeExact(bytes))return reject();restoreIssue_=issue;phase_=Phase::Restore;return true;
 }
 bool restoreRegister(WaterPhysicalKey k,uint64_t issue,uint64_t epoch,uint32_t port,uint64_t address,uint64_t value)noexcept {
  if(phase_!=Phase::Restore||k!=copy_.key||issue!=restoreIssue_||epoch!=copy_.epoch||!waterRestoreWriteExact(restores_,WaterCntBytes+port,address,value))return reject();
  if(++restores_==8)phase_=Phase::Complete;return true;
 }
 bool foreignWork()noexcept {if(phase_==Phase::Preflight||phase_==Phase::Omitting||phase_==Phase::AwaitRestore||phase_==Phase::Restore)return reject();return phase_!=Phase::Fatal;}
 bool consumer(const ConsumerAuthority& p,const GSPrimitiveBatch& batch)noexcept {
  // Only for actual direct water CT32 reads after this omitted producer.
  // A candidate main draw is not proof by itself. Any unknown selected
  // consumer fails before retained OR omitted raster in this narrow trial.
  if(phase_!=Phase::Complete||p.water!=copy_.key||!p.sameRootBound||p.actualFrame!=copy_.key.frame||p.actualTerrainRoot!=copy_.key.root||!p.actualTerrainRootGeneration||!p.path1Issue||!p.actualPath1ParserOwned||!p.nativeMainOmissionPermission||!waterWorldConsumerState(batch))return reject();
  for(size_t i=0;i<ready_.count;++i)if(ready_.expected[i]==p.selected)return true;return reject();
 }
 bool completed()const noexcept{return phase_==Phase::Complete&&ordinal_==7&&restores_==8;}
 bool fatal()const noexcept{return phase_==Phase::Fatal;}
 bool tainted()const noexcept{return tainted_;}
};
}


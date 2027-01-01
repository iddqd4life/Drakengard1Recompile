#pragma once
// PRIVATE: connects the existing isolated Trial to actual current-generation
// receipts. No canonical hooks, skip authorization or production alias claim.
#include "native_water_omit_trial.h"
#include "native_water_current_publication.h"
namespace drakengard::water_current_omit_private {
using namespace water_omit_trial_proposal;
struct BoundField {
 WaterPhysicalKey key{};std::shared_ptr<const void> publication;
 std::array<NativeWaterReadyDrawKey,16> expected{};size_t count{};
 uint64_t armSerial{},afterFrame{},terrainGeneration{},epoch{};
 uint32_t terrainRoot{};
 bool valid()const noexcept{return key&&publication&&armSerial&&afterFrame<key.frame&&terrainGeneration&&epoch&&terrainRoot==key.root&&count&&count<=expected.size();}
};
inline bool sameOwner(const std::shared_ptr<const void>& a,const std::shared_ptr<const void>& b)noexcept{return a&&b&&a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);}
inline bool samePair(const WaterPairCopyProof& a,const WaterPairCopyProof& b)noexcept{return a.valid()&&b.valid()&&a.key==b.key&&a.workerSerial==b.workerSerial&&a.chainBytes==b.chainBytes&&a.producerOffset==b.producerOffset&&a.restoreOffset==b.restoreOffset;}
struct ActualPort {
 WaterPhysicalKey key{};WaterPairCopyProof pair{};uint64_t issue{},epoch{};uint32_t port{},path{},kind{};
 bool exactSource{};
 bool exact(const NativeWaterCurrentProducerReceipt& r,uint64_t e,unsigned k)const noexcept{return exactSource&&key==r.key&&samePair(pair,r.pairCopy)&&issue&&epoch==e&&path==2&&kind==k;}
};
// Only invoked at the actual first backend sprite, AFTER pre-tag receipt
// and actual source-commit+CLUT proof, BEFORE any retained or omitted raster.
class ProducerSession {
 Trial trial_;BoundField field_{};
 std::shared_ptr<const NativeWaterCurrentProducerReceipt> current_;
 std::shared_ptr<const WaterPhysicalRecord> source_;
 bool failed_{},restoreStarted_{};unsigned sprites_{},cluts_{},restoreRegs_{};
 bool reject()noexcept{failed_=true;return false;}
 bool sourcePort(const ActualPort& p,unsigned kind)const noexcept{return current_&&p.exact(*current_,field_.epoch,kind);}
public:
 bool start(BoundField f,std::shared_ptr<const NativeWaterCurrentProducerReceipt> current,std::shared_ptr<const WaterPhysicalRecord> source,
   const ActualPort& p,const WaterOverwriteCandidate& committed,const GSPrimitiveBatch& batch,const uint32_t* actualClut,
   std::span<const uint8_t> actualParserCnt,NativeScratchTaint& scratch,bool actualOrderedMainArmed)noexcept{
  if(failed_||current_||!f.valid()||!current||!source||source->key!=f.key||current->key!=f.key||!current->gpuReadyBeforeParser()||
     !sameOwner(f.publication,current->authority.exact)||f.count!=current->authority.count||
     !std::equal(f.expected.begin(),f.expected.begin()+f.count,current->authority.expected.begin())||
     !p.exact(*current,f.epoch,2)||p.issue!=current->issue||p.port!=WaterSpriteCompletionOffsets[0]||
     !current->inheritedBeforeTagSeen.load(std::memory_order_acquire)||!current->inheritedBeforeTagExact.load(std::memory_order_acquire)||
     !current->firstSeen.load(std::memory_order_acquire)||current->restoreParserSeen.load(std::memory_order_acquire)||
     current->restoreComplete.load(std::memory_order_acquire)||!actualOrderedMainArmed)return reject();
  const auto& a=current->authority;const auto& snap=a.snapshot;
  ReadyAuthority ready{f.key,f.publication,f.expected,f.count,snap.texture,snap.prepared,snap.presented,snap.ready,snap.query,true,true};
  PairCopyAuthority copy{f.key,p.issue,f.epoch,true,true,true};
  // This is the exact inherited state attested at parser entry: never
  // synthesize from later draw state without inheritedBeforeTagExact.
  InheritedBeforeTag inherited{true,true,0x60,0x8000000000ull,0,0,1,0,0};
  if(!trial_.parserPreflight(*source,ready,copy,inherited,actualParserCnt,source->restore)||
     !trial_.start(*source,committed,batch,actualClut,scratch))return reject();
  field_=std::move(f);current_=std::move(current);source_=std::move(source);sprites_=1;return true;
 }
 bool clut(const ActualPort& p,const GSTex0Reg& tex,const uint32_t* actualClut,const NativeScratchTaint& scratch)noexcept{
  if(!allowsClut(p)||!source_->asset||!trial_.clut(p.key,p.issue,p.epoch,p.port,tex,actualClut,*source_->asset,scratch))return reject();
  ++cluts_;return true;
 }
 bool sprite(const ActualPort& p,const GSPrimitiveBatch& batch)noexcept{
  if(failed_||!sourcePort(p,2)||!trial_.raster(p.key,p.issue,p.epoch,p.port,batch,source_->receipt))return reject();++sprites_;return true;
 }
 bool restoreParser(const ActualPort& p,std::span<const uint8_t> actualRestore)noexcept{
  if(failed_||sprites_!=7||restoreStarted_||!sourcePort(p,3)||p.port!=0||!current_->restoreParserSeen.load(std::memory_order_acquire)||
     !trial_.restoreParser(p.key,p.issue,p.epoch,actualRestore,*source_))return reject();restoreStarted_=true;return true;
 }
 bool restoreRegister(const ActualPort& p,uint64_t address,uint64_t value)noexcept{
  if(failed_||!sourcePort(p,3)||!trial_.restoreRegister(p.key,p.issue,p.epoch,p.port,address,value))return reject();++restoreRegs_;return true;
 }
 bool allowsClut(const ActualPort& p)const noexcept{return !failed_&&sourcePort(p,2)&&p.issue==current_->issue&&sprites_>=1&&sprites_<=2&&cluts_+1==sprites_&&p.port==(sprites_==1?0x130u:0x160u);}
 bool spanOpen()const noexcept{return tainted()&&!producerComplete();}
 bool awaitingRestore()const noexcept{return spanOpen()&&sprites_==7&&!restoreStarted_;}
 bool inRestore()const noexcept{return spanOpen()&&restoreStarted_;}
 unsigned spriteCount()const noexcept{return sprites_;}unsigned restoreCount()const noexcept{return restoreRegs_;}
 const NativeWaterCurrentProducerReceipt* receipt()const noexcept{return current_.get();}
 const BoundField& bound()const noexcept{return field_;}
 bool producerComplete()const noexcept{return !failed_&&trial_.completed()&&current_&&current_->restoreComplete.load(std::memory_order_acquire);}
 bool guardConsumer(const ConsumerAuthority& p,const GSPrimitiveBatch& actual)noexcept{
  if(!producerComplete()||p.actualTerrainRootGeneration!=field_.terrainGeneration||!trial_.consumer(p,actual))return reject();return true;
 }
 bool foreignWork()noexcept{if(failed_||!trial_.foreignWork())return reject();return true;}
 bool fatal()const noexcept{return trial_.fatal()||(failed_&&trial_.tainted());}
 bool tainted()const noexcept{return trial_.tainted();}
};
}




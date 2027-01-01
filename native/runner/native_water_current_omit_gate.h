#pragma once
// PRIVATE integration helper. Must be called under the original GS
// suppression observer mutex and same actual backend owner, never standalone.
#include "native_water_current_omit_alias.h"
#include "native_water_current_omit_live_port.h"
namespace drakengard::water_current_omit_private {
class ProducerGate {
 std::optional<ProducerSession> session_;
 std::optional<PaletteSnapshot> firstPalette_;
 const void* owner_{},*paletteOwner_{};
 bool everOmitted_{},completionLogged_{};
 static void note(const char* stage,const ProducerSession& s,unsigned count,size_t before,size_t after)noexcept{
  const auto* r=s.receipt();if(!r)return;const auto& k=r->key;const auto& f=s.bound();
  std::fprintf(stderr,"[native-water-experimental-skip] stage=%s serial=%llu frame=%llu root_gen=%llu terrain_gen=%llu root=%x tag=%x hash=%016llx issue=%llu epoch=%llu worker=%llu count=%u target_blocks=1024 stale_before=%zu stale_after=%zu exact_current=1\n",stage,(unsigned long long)f.armSerial,(unsigned long long)k.frame,(unsigned long long)k.generation,(unsigned long long)f.terrainGeneration,k.root,k.tag,(unsigned long long)k.hash,(unsigned long long)r->issue,(unsigned long long)f.epoch,(unsigned long long)r->pairCopy.workerSerial,count,before,after);
 }
public:
 bool active()const noexcept{return session_.has_value();}
 const BoundField* bound()const noexcept{return session_?&session_->bound():nullptr;}
 bool spanOpen()const noexcept{return session_&&session_->spanOpen();}
 bool everOmitted()const noexcept{return everOmitted_;}
 bool beforeClut(const void* owner,uint64_t epoch,const GSTex0Reg& t)noexcept{
  if(!spanOpen())return true;auto p=currentActualPort(epoch,2);
  return owner==owner_&&p&&session_->allowsClut(*p)&&waterPaletteLoadExact(*p,t,p->port);
 }
 template<class Clut> bool afterClut(const void* owner,uint64_t epoch,const GSTex0Reg& t,const Clut& actual,const NativeScratchTaint& scratch)noexcept{
  auto p=currentActualPort(epoch,2);
  if(spanOpen()){
   if(owner!=owner_||!p||!session_->allowsClut(*p))return false;
   auto snapshot=capturePalette(*p,t,actual);return snapshot&&session_->clut(*p,t,snapshot->rgba.data(),scratch);
  }
  firstPalette_.reset();paletteOwner_=nullptr;
  if(!p||p->port!=0xd0)return true;
  auto current=waterCurrentProducerReceipt(p->key);
  if(!current||!current->gpuReadyBeforeParser()||!p->exact(*current,epoch,2)||p->issue!=current->issue)return true;
  firstPalette_=capturePalette(*p,t,actual);if(firstPalette_)paletteOwner_=owner;return true;
 }
 bool start(const void* owner,BoundField field,const std::shared_ptr<const NativeWaterCurrentProducerReceipt>& current,const WaterOverwriteCandidate& committed,
      const GSPrimitiveBatch& batch,NativeScratchTaint& scratch,bool actualArmed)noexcept{
  if(session_||!owner||!firstPalette_||paletteOwner_!=owner||firstPalette_->port!=0xd0||!current)return false;
  auto p=currentActualPort(field.epoch,2);auto source=waterPhysicalLookup(current->key);
  if(!p||!source||!firstPalette_->matches(*p))return false;
  const auto& c=gsCapturePacketMetadata;if(!c.data||c.bytes!=WaterCntBytes)return false;
  const auto old=scratch.count();ProducerSession candidate;
  if(!candidate.start(std::move(field),current,source,*p,committed,batch,firstPalette_->rgba.data(),{c.data,c.bytes},scratch,actualArmed))return false;
  session_=std::move(candidate);owner_=owner;everOmitted_=true;completionLogged_=false;firstPalette_.reset();paletteOwner_=nullptr;
  note("first_omitted",*session_,1,old,scratch.count());return true;
 }
 bool sprite(const void* owner,uint64_t epoch,const GSPrimitiveBatch& b,const NativeScratchTaint& scratch)noexcept{
  if(!spanOpen()||owner!=owner_||session_->spriteCount()>=7)return false;
  auto p=currentActualPort(epoch,2);if(!p||!session_->sprite(*p,b))return false;
  note("sprite_omitted",*session_,session_->spriteCount(),scratch.count(),scratch.count());return true;
 }
 // Invoked at actual locked PATH2 parser entry, AFTER original physical/current
 // receipt update but BEFORE any fast image parser or first tag.
 bool parserBegin(uint64_t epoch,const uint8_t* bytes,uint32_t n)noexcept{
  if(!spanOpen())return true;
  if(!session_->awaitingRestore())return false;
  auto p=currentActualPort(epoch,3,true);
  return p&&bytes&&n==WaterRestoreBytes&&session_->restoreParser(*p,{bytes,n});
 }
 // Invoked at actual original AD dispatch, following source observation.
 // Producer state writes remain untouched; raw CNT preflight covers all words.
 bool registerWrite(uint64_t epoch,uint32_t address,uint64_t value)noexcept{
  if(!spanOpen())return true;
  const auto* r=session_->receipt();if(!r)return false;
  if(!session_->inRestore()){
   const auto& c=gsCapturePacketMetadata;
   return c.path==2&&c.issue==r->issue&&c.waterPath2&&samePair(c.waterPath2->pairCopy,r->pairCopy);
  }
  auto p=currentActualPort(epoch,3);
  return p&&session_->restoreRegister(*p,address,value);
 }
 // Call only AFTER the final original register dispatch actually returned
 // (e.g. post-write scope), not at the pre-dispatch observer.
 bool registerReturned(const NativeScratchTaint& scratch)noexcept{
  if(!session_||!session_->producerComplete()||completionLogged_)return true;
  completionLogged_=true;note("restore_complete",*session_,session_->restoreCount(),scratch.count(),scratch.count());return true;
 }
 bool closedForConsumers()const noexcept{return session_&&session_->producerComplete()&&completionLogged_;}
 bool foreignWork()noexcept{return !spanOpen();}
 bool guardConsumer(const void* owner,const ConsumerAuthority& p,const GSPrimitiveBatch& b)noexcept{
  return owner==owner_&&closedForConsumers()&&session_->guardConsumer(p,b);
 }
 bool retireEpoch(uint64_t epoch)noexcept{
  if(session_){if(session_->bound().epoch!=epoch||!closedForConsumers())return false;session_.reset();owner_=nullptr;}
  firstPalette_.reset();paletteOwner_=nullptr;completionLogged_=false;return true;
 }
};
}



#pragma once
// Read-only source eligibility audit. Exact immutable publication and a real
// signaled renderer fence only. No waiting, guest writes, queue/IRQ changes or
// manager omission; legacy path remains authoritative for every transaction.
#include "native_field_scene_publication.h"
#include "native_display_transaction_completion.h"
#include <array>
#include <mutex>
namespace drakengard {
inline bool nativeDisplayEnvReadyAuditEnabled()noexcept{static const bool on=[](){const auto* p=std::getenv("DRAKENGARD_NATIVE_DISPLAY_ENV_READY_AUDIT");return p&&p[0]=='1'&&!p[1];}();return on&&nativeFieldEnvConsumerEnabled();}
template<class Publication> class NativeEnvFenceReceiptMailbox {
 struct Entry {std::weak_ptr<const Publication> pub;uint64_t identity{},serial{};};std::mutex mutex_;std::array<Entry,8> entries_{};uint64_t serial_{};
public:
 uint64_t signal(const std::shared_ptr<const Publication>& p,bool applied,uint32_t status)noexcept{
  if(!p||!applied||(status!=0x911au&&status!=0x911cu)||!p->nativeEnv||p->nativeEnv->frame!=p->frameId||!p->nativeEnv->sourceIdentity)return 0;
  try{std::lock_guard lock(mutex_);for(const auto& e:entries_)if(e.pub.lock()==p&&e.identity==p->nativeEnv->sourceIdentity)return e.serial;const auto n=++serial_;entries_[(n-1)%entries_.size()]={p,p->nativeEnv->sourceIdentity,n};return n;}catch(...){return 0;}
 }
 uint64_t ready(const std::shared_ptr<const Publication>& p)noexcept{
  if(!p||!p->nativeEnv)return 0;try{std::lock_guard lock(mutex_);for(const auto& e:entries_)if(e.pub.lock()==p&&e.identity==p->nativeEnv->sourceIdentity)return e.serial;return 0;}catch(...){return 0;}
 }
};
inline NativeEnvFenceReceiptMailbox<NativeFieldScenePublished> nativeEnvFenceReceipts;
inline void nativeDisplayEnvReadyFence(const std::shared_ptr<const NativeFieldScenePublished>& pub,bool baselineApplied,uint32_t status)noexcept{if(nativeDisplayEnvReadyAuditEnabled())nativeEnvFenceReceipts.signal(pub,baselineApplied,status);}
struct NativeDisplayEnvReadyCandidate {NativeDisplayKey key;std::shared_ptr<const NativeFieldScenePublished> pub;uint64_t fence;uint32_t displaySp;};
class NativeDisplayEnvReadyAudit {
 NativeDisplayKey key_{};std::shared_ptr<const NativeFieldScenePublished> pub_;uint64_t submitReady_{};uint32_t displaySp_{},object_{};uint64_t displayFrame_{};bool priorIdle_{},ended_{},omitted_{};uint64_t count_{},rejects_{};
 static bool active(const NativeDisplayObjectSnapshot& s,const NativeDisplayKey& k)noexcept{if(!k||s.object!=k.object||s.stage!=0||s.done)return false;for(size_t i=0;i<nativeDisplayRanges.size();++i)if(s.activeRoots[i]!=k.root+nativeDisplayRanges[i].first*16u)return false;return true;}
 void reset()noexcept{key_={};pub_.reset();submitReady_=0;displaySp_=object_=0;displayFrame_=0;priorIdle_=ended_=omitted_=false;}
 void reject(const char* reason)noexcept{const auto n=++rejects_;if(n<=8||n%128==0)std::fprintf(stderr,"[native-display-env-ready-reject] occurrence=%llu frame=%llu source_frame=%llu reason=%s original_queue_retained=1\n",(unsigned long long)n,(unsigned long long)displayFrame_,(unsigned long long)key_.frame,reason);reset();}
public:
 std::optional<NativeDisplayEnvReadyCandidate> cutCandidate()noexcept{if(!key_||!pub_||!submitReady_||!priorIdle_||ended_||omitted_||nativeEnvFenceReceipts.ready(pub_)!=submitReady_)return {};return NativeDisplayEnvReadyCandidate{key_,pub_,submitReady_,displaySp_};}
 void markOmitted()noexcept{omitted_=true;}
 void begin(uint64_t frame,uint32_t object,uint32_t sp,uint32_t ra)noexcept{if(!nativeDisplayEnvReadyAuditEnabled())return;reset();if(frame&&object&&sp>0x10020u&&sp<0x2000000u&&!(sp&15u)&&ra==0x27f288u){displayFrame_=frame;object_=object;displaySp_=sp;}}
 void offer(const NativeDisplayKey& k,const std::shared_ptr<const NativeFieldScenePublished>& pub,const NativeDisplayObjectSnapshot& s,uint64_t df,uint32_t manager,uint32_t phase,uint32_t aux,bool pairSealed,bool resolves,bool clear,std::span<const uint8_t> ram)noexcept{
  if(!nativeDisplayEnvReadyAuditEnabled()||!displayFrame_||!pub||!pub->nativeEnv)return;
  if(key_||df!=displayFrame_||df!=k.frame+1||object_!=k.object||manager!=0x4f57d0u||phase>1||aux||s.root!=k.root||!active(s,k)||!pairSealed||!resolves||!clear||pub->frameId!=k.frame||!pub->coherent()||pub->pause||pub->pauseSimple||pub->cinematicMapBypass||!nativeFieldEnvMatchesActualDisplay(*pub->nativeEnv,ram)){key_=k;reject("source-eligibility");return;}
  key_=k;pub_=pub;submitReady_=nativeEnvFenceReceipts.ready(pub);
 }
 void idle(const uint8_t* mem,uint32_t channel,uint32_t busy,uint32_t ra,uint32_t parent)noexcept{
  if(!key_||channel!=0x10009000u||ra!=0x2fdcd8u||parent!=0x28c0a8u)return;
  const auto s=readNativeDisplayObjectSnapshot(std::span<const uint8_t>(mem,0x2000000u),object_);if(!s||busy||!active(*s,key_)||priorIdle_){reject("prior-idle");return;}priorIdle_=true;
 }
 void end(const uint8_t* mem,uint32_t sp,uint32_t ra)noexcept{
  if(!key_||!pub_)return;const auto s=readNativeDisplayObjectSnapshot(std::span<const uint8_t>(mem,0x2000000u),object_);
  if(!s||uint64_t(sp)+16u!=displaySp_||ra!=0x27f288u||!priorIdle_){reject("source-return");return;}
  ended_=true;
 }
 void after(const uint8_t* mem,uint32_t owner,uint32_t sp,uint32_t pc)noexcept{
  if(!key_||!pub_)return;const auto s=readNativeDisplayObjectSnapshot(std::span<const uint8_t>(mem,0x2000000u),object_);
  if(!ended_||!s||owner!=object_||sp!=displaySp_||pc!=0x27f288u){reject("source-resume");return;}
  // Some original callbacks run before source return. Such a frame is not
  // eligible for the later normal continuation even when the host is ready.
  const bool late=active(*s,key_);const auto endReady=nativeEnvFenceReceipts.ready(pub_);const auto n=++count_;
  if(n<=32||n%128==0||(submitReady_&&late))std::fprintf(stderr,"[native-display-env-ready-audit] occurrence=%llu frame=%llu source_frame=%llu root_gen=%llu root=%x object=%x source_identity=%016llx submit_ready=%u return_ready=%u submit_fence_serial=%llu return_fence_serial=%llu prior_idle=1 late_stage0=%u native_callback_candidate=%u original_queue_retained=%u\n",(unsigned long long)n,(unsigned long long)displayFrame_,(unsigned long long)key_.frame,(unsigned long long)key_.generation,key_.root,key_.object,(unsigned long long)pub_->nativeEnv->sourceIdentity,unsigned(bool(submitReady_)),unsigned(bool(endReady)),(unsigned long long)submitReady_,(unsigned long long)endReady,unsigned(late),unsigned(late&&submitReady_&&submitReady_==endReady),unsigned(!omitted_));reset();
 }
};
inline thread_local NativeDisplayEnvReadyAudit nativeDisplayEnvReadyAudit;
}

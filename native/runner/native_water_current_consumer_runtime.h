#pragma once
// Private staged, ordinary diagnostic only. This never changes raster decisions.
#include "native_water_current_consumer_protocol.h"
#include "native_water_current_publication.h"
#include "native_gs_experimental_gate.h"
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <new>
namespace drakengard {
inline bool currentWaterCaptureEnabled()noexcept{
 static const bool e=gsWaterCurrentConsumerTraceEnabled()&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_TERRAIN_VIF_LINEAGE")&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_TERRAIN_PATH1_ADMISSION")&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_SUPPRESSION_DRYRUN")&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_SCENE_NO_GS_SCANOUT")&&!gsCaptureTraceEnv("DRAKENGARD_CPU_GS_WORKER")&&(!gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SKIP")||gsExperimentalWaterSkipEnabled())&&std::getenv("DRAKENGARD_NATIVE_WATER_CURRENT_CONSUMER_REQUEST");return e;
}
namespace water_current_runtime {
using namespace water_current_consumer;
struct Ee {Arm arm{};uint64_t frame{},actualArmFrame{};uint32_t attempts{};bool rejected{};WaterPhysicalKey key{};std::shared_ptr<const void> publication;std::array<NativeWaterReadyDrawKey,16> expected{};size_t count{};};
inline Ee& ee(){static Ee value;return value;} // serial original EE owner only
struct Session {Arm arm{};WaterPhysicalKey key{};Frame terrain{};std::shared_ptr<const void> publication;std::array<NativeWaterReadyDrawKey,16> expected{};size_t count{};std::shared_ptr<const NativeWaterCurrentProducerReceipt> producer;Ledger proof;std::array<uint32_t,16> kicks{};uint64_t epoch{},producerIssue{},lastQueue{},actualArmFrame{};uint32_t queues{},direct{},unknown{},closedPackets{},zeroPackets{};bool ready{},failed{},strictExperimental{},sourceOmitted{};};
struct Handoff {std::mutex mutex;std::array<std::unique_ptr<Session>,3> slots;};
inline Handoff& handoff(){static Handoff v;return v;}
inline Session*& active(){static thread_local Session* p=nullptr;return p;} // constant TLS; pointer owned by actual GS parser/backend owner
struct TrialClosure {WaterPhysicalKey key{};uint64_t epoch{},armSerial{};uint32_t direct{},packets{},zeroPackets{};explicit operator bool()const noexcept{return key&&epoch&&armSerial&&direct&&packets;}};
inline TrialClosure& closedTrial(){static thread_local TrialClosure r{};return r;} // same actual GS owner, one-shot receipt
inline void note(const char* stage,const char* status,const Session& s)noexcept{
 std::fprintf(stderr,"[native-water-current-consumer] stage=%s status=%s serial=%llu frame=%llu root_gen=%llu terrain_gen=%llu root=%x tag=%x hash=%016llx epoch=%llu issue=%llu ready=%u keys=%zu queues=%u direct=%u unknown=%u packets=%u zero_packets=%u guarded=%zu omission_proof=0 alias_unknown=1\n",stage,status,(unsigned long long)s.arm.serial,(unsigned long long)s.key.frame,(unsigned long long)s.key.generation,(unsigned long long)s.terrain.generation,s.key.root,s.key.tag,(unsigned long long)s.key.hash,(unsigned long long)s.epoch,(unsigned long long)s.producerIssue,unsigned(s.ready),s.count,s.queues,s.direct,s.unknown,s.closedPackets,s.zeroPackets,s.proof.draws());
}
inline void reject(Session& s,const char* reason)noexcept{if(!s.failed)note("reject",reason,s);s.failed=true;if(s.sourceOmitted)nativeGsExperimentalFail(reason);}
inline void finish(uint64_t epoch)noexcept{
 auto*& p=active();if(!p)return;auto& s=*p;
 const bool ok=!s.failed&&!s.unknown&&s.producer&&s.producer->restoreComplete.load(std::memory_order_acquire)&&s.proof.closeDirectObservation(s.arm,s.key,epoch,std::span<const uint32_t>(s.kicks.data(),s.count),s.queues!=0,s.direct==s.proof.draws());
 note("close",ok?"exact_direct":"partial",s);if(s.sourceOmitted){note("trial_close",ok?"exact_direct":"partial",s);if(!ok||closedTrial())nativeGsExperimentalFail("water omitted producer consumer census incomplete or stale closure");else closedTrial()={s.key,s.epoch,s.arm.serial,s.direct,s.closedPackets,s.zeroPackets};}for(size_t i=0;i<s.count;++i)std::fprintf(stderr,"[native-water-current-consumer] stage=key_close serial=%llu frame=%llu root_gen=%llu ordinal=%u resource=%llu descriptor=%u kicks=%u\n",(unsigned long long)s.arm.serial,(unsigned long long)s.key.frame,(unsigned long long)s.key.generation,s.expected[i].ordinal,(unsigned long long)s.expected[i].resource,s.expected[i].descriptor,s.kicks[i]);delete p;p=nullptr;
}
}
inline bool currentWaterCaptureBegin(uint64_t frame)noexcept{
 if(!currentWaterCaptureEnabled())return false;using namespace water_current_runtime;auto& e=ee();if(e.rejected||e.attempts>=3)return false;const bool strict=gsExperimentalWaterSkipEnabled();const auto armFrame=strict?nativeGsExperimentalArmNativeFrame():0;if(strict&&(!nativeGsExperimentalArmed()||!armFrame))return false;if(e.arm&&e.actualArmFrame!=armFrame)return false;
 if(!e.arm){const char* path=std::getenv("DRAKENGARD_NATIVE_WATER_CURRENT_CONSUMER_REQUEST");if(!path||!*path)return false;auto* f=std::fopen(path,"rb");if(!f)return false;char line[96]{};const auto got=std::fgets(line,sizeof(line),f);const int extra=std::fgetc(f);std::fclose(f);unsigned long long serial{},anchor{};int consumed{};const auto ready=nativeWaterCurrentLastReadyQueryFrame.load(std::memory_order_acquire);
  if(!got||extra!=EOF||std::sscanf(line,"D1WATER1 %llu %llu%n",&serial,&anchor,&consumed)!=2||!serial||!anchor||line[consumed]!='\n'||line[consumed+1]!='\0'||anchor>ready||(strict&&anchor<armFrame)||frame<=anchor||frame-anchor>120){e.rejected=true;std::fprintf(stderr,"[native-water-current-consumer] stage=request status=rejected serial=%llu after_frame=%llu ready_anchor=%llu frame=%llu\n",serial,anchor,(unsigned long long)ready,(unsigned long long)frame);return false;}
  e.arm={serial,anchor};e.actualArmFrame=armFrame;std::fprintf(stderr,"[native-water-current-consumer] stage=request status=accepted serial=%llu after_frame=%llu ready_anchor=%llu frame=%llu\n",serial,anchor,(unsigned long long)ready,(unsigned long long)frame);
 }
 if(frame<=e.arm.afterFrame||frame==e.frame)return false;e.frame=frame;e.key={};e.publication.reset();e.count=0;++e.attempts;std::fprintf(stderr,"[native-water-current-consumer] stage=begin status=current serial=%llu frame=%llu attempt=%u\n",(unsigned long long)e.arm.serial,(unsigned long long)frame,e.attempts);return true;
}
inline void currentWaterCommitExpected(WaterPhysicalKey key,const std::shared_ptr<const void>& publication,const std::array<NativeWaterReadyDrawKey,16>& expected,size_t n)noexcept{
 if(!currentWaterCaptureEnabled())return;using namespace water_current_runtime;auto& e=ee();if(!e.arm||e.frame!=key.frame||!key||e.key||!publication||!n||n>expected.size())return;e.key=key;e.publication=publication;e.expected=expected;e.count=n;
}
inline void currentWaterBindTerrain(uint64_t frame,const std::shared_ptr<const void>& publication,const std::shared_ptr<const terrain_lineage::Ledger>& sealed)noexcept{
 if(!currentWaterCaptureEnabled())return;using namespace water_current_runtime;auto& e=ee();if(!e.arm||e.frame!=frame)return;
 auto p=std::unique_ptr<Session>(new(std::nothrow) Session);if(!p)return;p->arm=e.arm;p->actualArmFrame=e.actualArmFrame;p->strictExperimental=gsExperimentalWaterSkipEnabled();p->key=e.key;p->publication=e.publication;p->expected=e.expected;p->count=e.count;if(sealed)p->terrain=sealed->frame;
 if(!sealed||!p->proof.bind(e.arm,e.key,sealed->frame,e.publication,publication,std::span<const NativeWaterReadyDrawKey>(e.expected.data(),e.count),*sealed)){note("bind","rejected",*p);return;}
 auto& h=handoff();std::lock_guard lock(h.mutex);auto& slot=h.slots[e.attempts-1];if(slot){note("bind","duplicate",*p);return;}note("bind","exact",*p);slot=std::move(p);
}
inline void currentWaterProducer(const std::shared_ptr<const NativeWaterCurrentProducerReceipt>& receipt,uint64_t epoch)noexcept{
 if(!currentWaterCaptureEnabled()||!receipt)return;const auto key=receipt->key;const auto scopeIssue=receipt->issue;const bool ready=receipt->gpuReadyBeforeParser();using namespace water_current_runtime;std::unique_ptr<Session> p;auto& h=handoff();{std::lock_guard lock(h.mutex);for(auto&slot:h.slots)if(slot&&slot->key==key){p=std::move(slot);break;}}
 if(!p)return;if(active()){const bool omitted=active()->sourceOmitted;reject(*active(),"producer_before_close");finish(active()->epoch);if(omitted)return;}p->epoch=epoch;p->producerIssue=scopeIssue;p->ready=ready;p->producer=receipt;
 const bool source=receipt->sourceExact()&&receipt->firstSeen.load(std::memory_order_acquire);const bool accepted=p->strictExperimental?(nativeGsExperimentalArmed()&&p->actualArmFrame==nativeGsExperimentalArmNativeFrame()&&p->proof.producer(p->arm,key,scopeIssue,epoch,receipt->authority.exact,ready,source)):p->proof.observeOrdinaryProducer(p->arm,key,scopeIssue,epoch,receipt->authority.exact,source);if(!accepted){note("producer","rejected",*p);return;}note("producer",ready?"ready":"not_ready",*p);active()=p.release();
}
inline bool currentWaterDirect(const water_current_consumer::BackendCheck& d)noexcept{
 if(!currentWaterCaptureEnabled())return false;using namespace water_current_runtime;auto* s=active();if(!s)return false;++s->direct;
 if(s->failed||!s->producer||!s->producer->restoreComplete.load(std::memory_order_acquire)||!s->proof.beforeQuery(s->arm,s->key,d)){++s->unknown;reject(*s,"direct_unknown");return false;}
 std::fprintf(stderr,"[native-water-current-consumer] stage=direct status=packet_local serial=%llu frame=%llu root_gen=%llu terrain_gen=%llu queue=%llu run=%llu draw=%u token=%llu parser=%llu scope_issue=%llu ordinal=%llu epoch=%llu\n",(unsigned long long)s->arm.serial,(unsigned long long)s->key.frame,(unsigned long long)s->key.generation,(unsigned long long)s->terrain.generation,(unsigned long long)d.origin.run.queueIssue,(unsigned long long)d.origin.run.runId,d.origin.run.owner.key.ordinal,(unsigned long long)d.origin.id,(unsigned long long)d.parser,(unsigned long long)d.scopeIssue,(unsigned long long)d.ordinal,(unsigned long long)d.epoch);return true;
}
inline void currentWaterPacket(const water_current_consumer::ParserClose& r)noexcept{
 if(!currentWaterCaptureEnabled()||!r.origin.water)return;using namespace water_current_runtime;auto* s=active();if(!s)return;
 if(s->failed||!s->proof.closePacket(r)){reject(*s,"packet_close_unknown");return;}++s->closedPackets;s->zeroPackets+=r.waterDraws==0;std::fprintf(stderr,"[native-water-current-consumer] stage=packet_close status=exact serial=%llu frame=%llu root_gen=%llu draw=%u token=%llu parser=%llu scope_issue=%llu water_draws=%u zero=%u\n",(unsigned long long)s->arm.serial,(unsigned long long)s->key.frame,(unsigned long long)s->key.generation,r.origin.run.owner.key.ordinal,(unsigned long long)r.origin.id,(unsigned long long)r.parser,(unsigned long long)r.scopeIssue,r.waterDraws,unsigned(r.waterDraws==0));
}
inline void currentWaterQueue(const terrain_lineage::Frame& frame,uint64_t queue,std::span<const uint32_t> draws,bool exact,uint64_t unknownKicks)noexcept{
 if(!currentWaterCaptureEnabled())return;using namespace water_current_runtime;auto* s=active();if(!s)return;
 if(s->failed||frame!=s->terrain||!queue||queue<=s->lastQueue||!exact||unknownKicks){reject(*s,"queue_close_unknown");return;}
 for(size_t i=0;i<s->count;++i){const auto ord=s->expected[i].ordinal;if(ord>=draws.size()||UINT32_MAX-s->kicks[i]<draws[ord]){reject(*s,"queue_key_unknown");return;}s->kicks[i]+=draws[ord];}s->lastQueue=queue;++s->queues;std::fprintf(stderr,"[native-water-current-consumer] stage=queue_close status=exact serial=%llu frame=%llu root_gen=%llu queue=%llu unknown_kicks=%llu\n",(unsigned long long)s->arm.serial,(unsigned long long)s->key.frame,(unsigned long long)s->key.generation,(unsigned long long)queue,(unsigned long long)unknownKicks);
}
inline bool currentWaterExperimentalBound(const std::shared_ptr<const NativeWaterCurrentProducerReceipt>& receipt,uint64_t epoch)noexcept{
 if(!gsExperimentalWaterSkipEnabled()||!nativeGsExperimentalArmed()||nativeGsExperimentalFatal())return false;using namespace water_current_runtime;const auto* s=active();return s&&s->strictExperimental&&!s->failed&&!s->sourceOmitted&&s->ready&&s->producer==receipt&&receipt&&!s->producer.owner_before(receipt)&&!receipt.owner_before(s->producer)&&!closedTrial()&&s->key==receipt->key&&s->epoch==epoch&&s->actualArmFrame==nativeGsExperimentalArmNativeFrame()&&receipt->gpuReadyBeforeParser()&&receipt->firstSeen.load(std::memory_order_acquire)&&receipt->inheritedBeforeTagSeen.load(std::memory_order_acquire)&&receipt->inheritedBeforeTagExact.load(std::memory_order_acquire)&&!receipt->restoreComplete.load(std::memory_order_acquire);
}
inline bool currentWaterMarkSourceOmitted(const std::shared_ptr<const NativeWaterCurrentProducerReceipt>& receipt,uint64_t epoch)noexcept{
 if(!currentWaterExperimentalBound(receipt,epoch)){nativeGsExperimentalFail("water source omission current consumer authority lost");return false;}using namespace water_current_runtime;auto* s=active();s->sourceOmitted=true;note("source_omitted","exact",*s);return true;
}
inline void currentWaterCompleteEpoch(uint64_t epoch)noexcept{if(currentWaterCaptureEnabled())water_current_runtime::finish(epoch);}
inline water_current_runtime::TrialClosure currentWaterTakeTrialClosure(WaterPhysicalKey key,uint64_t epoch)noexcept{using namespace water_current_runtime;auto& r=closedTrial();if(!gsExperimentalWaterSkipEnabled()||!key||!r||r.key!=key||r.epoch!=epoch)return {};auto out=r;r={};return out;}
}

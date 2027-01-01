#pragma once
// Ordinary current-generation source diagnostic, no omission/taint permission.
#include "native_water_ready_trace.h"
#include "native_water_packet_shape.h"
#include "native_water_vif1_path2.h"
namespace drakengard {
struct NativeWaterCurrentProducerReceipt {
 WaterPhysicalKey key{};NativeWaterReadyMailbox::Authority authority{};WaterPairCopyProof pairCopy{};uint64_t issue{};
 bool producerShapeExact{},restoreShapeExact{};
 mutable std::atomic<bool> inheritedBeforeTagSeen{},inheritedBeforeTagExact{},firstSeen{},restoreParserSeen{},restoreComplete{};
 bool sourceExact()const noexcept{return key&&issue&&pairCopy.valid()&&pairCopy.key==key&&producerShapeExact&&restoreShapeExact;}
 bool gpuReadyBeforeParser()const noexcept{return sourceExact()&&authority.key==key&&authority.readyBeforeQuery();}
};
namespace water_current_publication_detail {
inline std::mutex mutex;
inline std::array<std::shared_ptr<const NativeWaterCurrentProducerReceipt>,16> records;
inline std::atomic<uint64_t> logs{};
inline void note(const char* stage,const NativeWaterCurrentProducerReceipt& r,const char* status)noexcept {
 const auto n=++logs;if(n>64&&n%60)return;const auto& a=r.authority.snapshot;
 std::fprintf(stderr,"[native-water-current] stage=%s status=%s frame=%llu root_gen=%llu root=%x tag=%x hash=%016llx issue=%llu worker=%llu chain_bytes=%u cnt_offset=%u ret_offset=%u raw_cnt=%u raw_ret=%u authority_status=%s exact_publication=%u consumers=%zu ready=%llu query=%llu occurrence=%llu\n",stage,status,(unsigned long long)r.key.frame,(unsigned long long)r.key.generation,r.key.root,r.key.tag,(unsigned long long)r.key.hash,(unsigned long long)r.issue,(unsigned long long)r.pairCopy.workerSerial,r.pairCopy.chainBytes,r.pairCopy.producerOffset,r.pairCopy.restoreOffset,unsigned(r.producerShapeExact),unsigned(r.restoreShapeExact),nativeWaterReadyStatusName(a.status),unsigned(bool(r.authority.exact)),r.authority.count,(unsigned long long)a.ready,(unsigned long long)a.query,(unsigned long long)n);
}
}
inline std::shared_ptr<const NativeWaterCurrentProducerReceipt> waterCurrentProducerReceipt(WaterPhysicalKey k)noexcept {
 if(!gsWaterCurrentConsumerTraceEnabled()||!k)return {};using namespace water_current_publication_detail;try{std::unique_lock lock(mutex,std::try_to_lock);if(!lock.owns_lock())return {};auto r=records[k.generation%records.size()];return r&&r->key==k?r:nullptr;}catch(...){return {};}
}
inline bool nativeWaterCurrentPublish(const WaterPhysicalRecord& source,NativeWaterReadyMailbox::Authority authority,WaterPairCopyProof pair,uint64_t issue,std::span<const uint8_t> actualCnt)noexcept {
 if(!gsWaterCurrentConsumerTraceEnabled()||!source.key||!issue)return false;using namespace water_current_publication_detail;
 try{auto r=std::make_shared<NativeWaterCurrentProducerReceipt>();r->key=source.key;r->authority=std::move(authority);r->pairCopy=pair;r->issue=issue;
  r->producerShapeExact=actualCnt.size()==source.bytes.size()&&std::equal(actualCnt.begin(),actualCnt.end(),source.bytes.begin())&&nativeWaterDigest(actualCnt)==source.key.hash&&water_packet_shape::producerShapeExact(actualCnt,source.receipt.animation);
  r->restoreShapeExact=source.returnVerified.load(std::memory_order_acquire)&&water_packet_shape::restoreShapeExact(source.restore)&&nativeWaterDigest(source.restore)==source.restoreHash;
  if(!source.uploadChainVerified.load(std::memory_order_acquire)||!r->sourceExact()||r->authority.key!=source.key){note("parser_preflight",*r,"rejected");return false;}
  {std::unique_lock lock(mutex,std::try_to_lock);if(!lock.owns_lock())return false;auto& slot=records[source.key.generation%records.size()];if(slot&&slot->key.generation>=source.key.generation)return false;slot=r;}
  if(r->gpuReadyBeforeParser())nativeWaterCurrentMax(nativeWaterCurrentLastReadyQueryFrame,r->key.frame);
  note("parser_preflight",*r,r->gpuReadyBeforeParser()?"exact_gpu_ready":"exact_source_not_ready");return true;
 }catch(...){return false;}
}
inline void nativeWaterCurrentObserveRestore(const WaterPhysicalRecord& source,WaterPairCopyProof pair,uint64_t issue,std::span<const uint8_t> actualRestore)noexcept {
 if(!gsWaterCurrentConsumerTraceEnabled())return;auto r=waterCurrentProducerReceipt(source.key);if(!r)return;using namespace water_current_publication_detail;
 if(!r->sourceExact()||!pair.valid()||pair.key!=r->key||pair.workerSerial!=r->pairCopy.workerSerial||pair.chainBytes!=r->pairCopy.chainBytes||pair.producerOffset!=r->pairCopy.producerOffset||pair.restoreOffset!=r->pairCopy.restoreOffset||!issue||issue==r->issue||actualRestore.size()!=source.restore.size()||!std::equal(actualRestore.begin(),actualRestore.end(),source.restore.begin())||nativeWaterDigest(actualRestore)!=source.restoreHash||!water_packet_shape::restoreShapeExact(actualRestore)){
  note("restore_parser",*r,"rejected");return;}
 r->restoreParserSeen.store(true,std::memory_order_release);note("restore_parser",*r,"exact");
}
inline void nativeWaterCurrentRestoreComplete(WaterPhysicalKey k)noexcept {
 if(!gsWaterCurrentConsumerTraceEnabled())return;auto r=waterCurrentProducerReceipt(k);if(!r||!r->restoreParserSeen.load(std::memory_order_acquire))return;
 r->restoreComplete.store(true,std::memory_order_release);water_current_publication_detail::note("restore_complete",*r,"exact");
}
}

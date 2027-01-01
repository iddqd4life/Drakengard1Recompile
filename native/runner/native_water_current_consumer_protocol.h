#pragma once
// Private CPU protocol prototype only. No runtime hook, no suppression API.
#include "native_water_ready_types.h"
#include "native_water_physical_source.h"
#include "native_terrain_path1_provenance.h"
#include <array>
#include <memory>
namespace drakengard::water_current_consumer {
using terrain_lineage::Frame;using terrain_lineage::Key;using terrain_path1::Origin;
struct Arm {uint64_t serial{},afterFrame{};explicit operator bool()const{return serial&&afterFrame;}bool operator==(const Arm&)const=default;};
inline NativeWaterReadyDrawKey convert(const Key&k)noexcept{return {k.resource,k.cluster,k.descriptor,k.pass,k.lod,k.ordinal};}
inline bool same(const std::shared_ptr<const void>&a,const std::shared_ptr<const void>&b)noexcept{return a&&b&&a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);}
struct BackendCheck {Origin origin{};uint64_t parser{},scopeIssue{},ordinal{},epoch{};const void* backend{},*batch{};bool structural{},packetLocal{},path1{},worldState{},mainCandidate{},exactMetadata{};};
struct ParserClose {Origin origin{};uint64_t parser{},scopeIssue{};uint32_t waterDraws{},exclusiveWaterDraws{};bool complete{},structural{},registryClosed{};};
class Ledger {
 static constexpr size_t MaxPackets=256,MaxKeys=16,MaxDraws=4096;
 struct Packet {uint64_t token{},parser{},issue{};Origin origin{};uint32_t draws{},lastOrdinal{};bool closed{};};
 Arm arm_{};WaterPhysicalKey key_{};Frame terrain_{};std::shared_ptr<const void> publication_;std::array<NativeWaterReadyDrawKey,MaxKeys> keys_{};std::array<uint32_t,MaxKeys> packetCounts_{};size_t keyCount_{};
 std::array<Packet,MaxPackets> packets_{};size_t packetCount_{};uint64_t producerIssue_{},epoch_{};size_t drawCount_{};bool failed_{},active_{},finished_{};
 bool reject()noexcept{failed_=true;return false;}
 size_t find(const Key& k)const noexcept{for(size_t i=0;i<keyCount_;++i)if(convert(k)==keys_[i])return i;return MaxKeys;}
 bool source(const Origin&o)const noexcept{return o&&o.water&&o.run.frame==terrain_&&find(o.run.owner.key)<keyCount_;}
 Packet* packet(const Origin& o,uint64_t parser,uint64_t issue)noexcept {
  if(!source(o)||!parser||issue<=producerIssue_)return nullptr;
  for(size_t i=0;i<packetCount_;++i){auto& p=packets_[i];if(p.token==o.id||p.parser==parser||p.issue==issue){if(p.token==o.id&&p.parser==parser&&p.issue==issue&&p.origin.run==o.run&&p.origin.hash==o.hash&&p.origin.bytes==o.bytes&&p.origin.issueCycle==o.issueCycle&&p.origin.submitCycle==o.submitCycle&&p.origin.source==o.source&&p.origin.issuePc==o.issuePc&&p.origin.submitPc==o.submitPc)return &p;return nullptr;}}
  if(packetCount_>=MaxPackets)return nullptr;auto&p=packets_[packetCount_++];p={o.id,parser,issue,o};++packetCounts_[find(o.run.owner.key)];return &p;
 }
 public:
 bool bind(Arm a,WaterPhysicalKey k,Frame terrain,const std::shared_ptr<const void>& waterPublication,const std::shared_ptr<const void>& terrainPublication,std::span<const NativeWaterReadyDrawKey> expected,const terrain_lineage::Ledger& sealed)noexcept{
  if(active_||finished_||key_||!a||!k||!terrain||k.frame<=a.afterFrame||terrain.id!=k.frame||terrain.root!=k.root||sealed.frame!=terrain||!sealed.sealed||sealed.bad||!same(waterPublication,terrainPublication)||expected.empty()||expected.size()>MaxKeys)return reject();
  size_t n=0;for(const auto&r:sealed.ranges)if(r.water){if(n>=expected.size()||r.slot!=5||r.key.pass!=1||convert(r.key)!=expected[n])return reject();++n;}
  if(n!=expected.size())return reject();for(size_t i=0;i<n;++i){if(!expected[i].resource||expected[i].pass!=1)return reject();for(size_t j=0;j<i;++j)if(expected[j]==expected[i])return reject();keys_[i]=expected[i];}
  arm_=a;key_=k;terrain_=terrain;publication_=waterPublication;keyCount_=n;return true;
 }
 private:
 bool startProducer(Arm current,WaterPhysicalKey k,uint64_t issue,uint64_t epoch,const std::shared_ptr<const void>& readyPublication,bool admittedReady,bool exactCurrentProducer)noexcept{
  if(failed_||active_||finished_||!key_||current!=arm_||k!=key_||!issue||!epoch||!admittedReady||!exactCurrentProducer||!same(publication_,readyPublication))return reject();producerIssue_=issue;epoch_=epoch;active_=true;return true;
 }
 public:
 bool producer(Arm current,WaterPhysicalKey k,uint64_t issue,uint64_t epoch,const std::shared_ptr<const void>& readyPublication,bool actualGpuReady,bool exactCurrentProducer)noexcept{return startProducer(current,k,issue,epoch,readyPublication,actualGpuReady,exactCurrentProducer);}
 // Ordinary diagnostic-only start; readiness status is separately logged, no omission API.
 bool observeOrdinaryProducer(Arm current,WaterPhysicalKey k,uint64_t issue,uint64_t epoch,const std::shared_ptr<const void>& publication,bool exactCurrentProducer)noexcept{return startProducer(current,k,issue,epoch,publication,true,exactCurrentProducer);}
 // Called for EVERY actual direct TBP2760 backend candidate while this target generation is active, before any raster or omission decision.
 // Source metadata and structural check were established at actual parser entry; caller checks exact actual batch/world state and main classification.
 bool beforeQuery(Arm current,WaterPhysicalKey k,const BackendCheck& d)noexcept{
  if(failed_||!active_||finished_||current!=arm_||k!=key_||d.epoch!=epoch_||!d.backend||!d.batch||!d.structural||!d.packetLocal||!d.path1||!d.worldState||!d.mainCandidate||!d.exactMetadata||!d.ordinal||d.ordinal>UINT32_MAX||drawCount_>=MaxDraws)return reject();
  auto*p=packet(d.origin,d.parser,d.scopeIssue);if(!p||p->closed||d.ordinal<=p->lastOrdinal)return reject();p->lastOrdinal=uint32_t(d.ordinal);++p->draws;++drawCount_;return true;
 }
 // Every selected-water admitted parser token, including explicit zero direct reads, must close exactly.
 bool closePacket(const ParserClose&r)noexcept{
  if(failed_||!active_||finished_||!r.complete||!r.structural||!r.registryClosed)return reject();auto*p=packet(r.origin,r.parser,r.scopeIssue);if(!p||p->closed||r.waterDraws!=p->draws||r.exclusiveWaterDraws!=r.waterDraws)return reject();p->closed=true;return true;
 }
 private:
 bool finish(Arm current,WaterPhysicalKey k,uint64_t epoch,std::span<const uint32_t> exactSelectedKicks,bool exactQueueEnd,bool allRelevantReadsGuarded,bool aliasRequirement)noexcept{
  if(failed_||!active_||finished_||current!=arm_||k!=key_||epoch!=epoch_||!drawCount_||exactSelectedKicks.size()!=keyCount_||!exactQueueEnd||!allRelevantReadsGuarded||!aliasRequirement)return reject();
  for(size_t i=0;i<packetCount_;++i)if(!packets_[i].closed)return reject();for(size_t i=0;i<keyCount_;++i)if(!packetCounts_[i]||packetCounts_[i]!=exactSelectedKicks[i])return reject();finished_=true;active_=false;return true;
 }
 public:
 bool close(Arm current,WaterPhysicalKey k,uint64_t epoch,std::span<const uint32_t> counts,bool exactQueueEnd,bool guarded,bool noForeignAlias)noexcept{return finish(current,k,epoch,counts,exactQueueEnd,guarded,noForeignAlias);}
 // Ordinary observation closes ONLY direct target census, never alias/taint permission.
 bool closeDirectObservation(Arm current,WaterPhysicalKey k,uint64_t epoch,std::span<const uint32_t> counts,bool exactQueueEnd,bool guarded)noexcept{return finish(current,k,epoch,counts,exactQueueEnd,guarded,true);}
 bool failed()const noexcept{return failed_;}size_t draws()const noexcept{return drawCount_;}size_t packets()const noexcept{return packetCount_;}
};
}

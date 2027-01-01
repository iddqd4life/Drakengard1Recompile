#pragma once
// Private isolated experimental adapter. It supplies current identity only;
// actual producer transaction and global taint/alias guard remain independent.
#include "native_water_current_consumer_runtime.h"
#include "native_terrain_path1_runtime.h"
#include "native_water_backend_trace.h"
#include "native_water_current_omit_producer.h" // proposed staged producer transaction header
namespace drakengard {
struct CurrentWaterBackendObservation {
 std::shared_ptr<const NativeWaterCurrentProducerReceipt> producer;
 std::optional<water_current_omit_private::BoundField> bound;
 std::optional<water_omit_trial_proposal::ConsumerAuthority> consumer;
 bool direct{},stop{};
};
inline CurrentWaterBackendObservation currentWaterBackendBeforeQuery(const void* backend,const GSPrimitiveBatch& batch,uint64_t epoch,bool mainCandidate)noexcept {
 CurrentWaterBackendObservation out{};if(!currentWaterCaptureEnabled())return out;
 if(auto receipt=waterCurrentTakeProducerFirstBatch(batch)){
  currentWaterProducer(receipt,epoch);
  if(currentWaterExperimentalBound(receipt,epoch)){const auto*s=water_current_runtime::active();out.producer=receipt;out.bound=water_current_omit_private::BoundField{s->key,s->publication,s->expected,s->count,s->arm.serial,s->arm.afterFrame,s->terrain.generation,s->epoch,s->terrain.root};}
 }
 const auto& t=batch.state.context.tex0;
 out.direct=batch.state.prim.tme&&unsigned(t.psm)==0&&t.tbp0==0x2760;
 if(out.direct){const auto& p=terrain_path1::parsing;const auto& m=gsCapturePacketMetadata;
  water_current_consumer::BackendCheck d{};d.origin=p.proof.origin;d.parser=p.proof.parserId;d.scopeIssue=p.scopeIssue;d.ordinal=uint64_t(p.draws)+1;d.epoch=epoch;d.backend=backend;d.batch=&batch;d.structural=p.active&&p.structural;d.packetLocal=p.active&&p.exclusive;d.path1=p.active&&p.path==1;d.worldState=waterWorldConsumerState(batch);d.mainCandidate=mainCandidate;d.exactMetadata=p.active&&p.proof&&m.path==1&&m.issue&&m.issue==p.scopeIssue&&m.bytes==p.bytes&&m.kick.terrainPath1Token==p.proof.origin.id;
  const bool exact=currentWaterDirect(d);const auto* s=water_current_runtime::active();
  if(s&&s->sourceOmitted&&exact&&!s->failed&&s->strictExperimental&&nativeGsExperimentalArmed()&&s->actualArmFrame==nativeGsExperimentalArmNativeFrame()&&mainCandidate&&!nativeGsExperimentalFatal()){
   out.consumer=water_omit_trial_proposal::ConsumerAuthority{s->key,d.scopeIssue,d.origin.run.frame.generation,d.origin.run.frame.root,d.origin.run.frame.id,water_current_consumer::convert(d.origin.run.owner.key),true,true,true};
  }else if(s&&s->sourceOmitted){nativeGsExperimentalFail("water omitted producer direct consumer authority lost");}
 }
 out.stop=nativeGsExperimentalFatal();return out;
}
}

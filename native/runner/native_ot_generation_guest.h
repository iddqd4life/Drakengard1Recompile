#pragma once
#include "native_ot_generation_trace.h"
#include "native_field_scene_publication.h"
#include "native_prepared_receipt_trace.h"
#include "native_water_ready_trace.h"
#include "native_water_current_consumer_runtime.h"
namespace drakengard {
inline void traceNativeOtFrameCommit(const uint8_t* ram,uint64_t frame)noexcept{
 if(!gsOtGenerationTraceEnabled()&&!gsWaterReadyTraceEnabled())return;
 const auto f=nativeFieldScenePublication.latestLive();
 if(gsWaterReadyTraceEnabled()&&ram&&f&&f->frameId==frame&&f->coherent()&&f->waterAsset&&f->terrain->waterAnimation){
    const auto record=water_physical_source_detail::state.committed;const auto& source=native_water_trace_detail::state;
    if(record&&record->key.frame==frame&&record->receipt.status==NativeWaterClosure::Closed&&record->key.root==::native_terrain::read32({ram,0x2000000},0x4f9250)&&
       source.current==record->receipt.root&&source.active==0&&source.count==record->receipt.consumers&&source.count==f->terrain->waterDraws&&
       f->terrain->waterAnimation->uv==record->receipt.animation.uv&&nativeWaterDigest(f->waterAsset->zim)==nativeWaterZimDigest){
       std::array<NativeWaterReadyDrawKey,16> expected{};size_t n=0;bool valid=true;
       for(const auto& d:f->terrain->draws){if(!d.resource||d.descriptor>=d.resource->mesh.descriptors.size()){valid=false;break;}
          const auto pair=native_terrain_scene_detail::selectedWaterPair(*d.resource,d.materialListOffset,d.materialListBOffset,d.resource->mesh.descriptors[d.descriptor].type,d.pass);
          if(pair==native_terrain_scene_detail::WaterPair::None)continue;
          if(pair!=native_terrain_scene_detail::WaterPair::Original||n>=source.count){valid=false;break;}
          const auto& c=source.consumers[n];if(c.resource!=d.resource->id||c.cluster!=d.cluster||c.descriptor!=d.descriptor||c.lod!=d.lod){valid=false;break;}
          expected[n++]={d.resource->id,d.cluster,d.descriptor,d.pass,d.lod,d.ordinal};
       }
       if(valid&&n==source.count){const bool committed=nativeWaterReadyMailbox.commit(record->key,f,f->terrain.get(),expected,n,record->receipt.animation);if(committed)currentWaterCommitExpected(record->key,f,expected,n);}
    }
 }
 if(!gsOtGenerationTraceEnabled())return;
 if(!f||f->frameId!=frame||!f->coherent()||!f->blur||!f->blur->enabled||f->blur->following||!validNativeFieldBlurSceneFrame(*f->blur)){
    nativeOtGenerationTrace.commit(ram,frame,0,0,0,false);return;
 }
 const auto& p=f->blur->provenance;
 const bool ok=nativeOtGenerationTrace.commit(ram,frame,p.otRoot,p.packetStart,p.packetHash,true); if(ok&&gsNativePreparedTraceEnabled()){const auto k=nativeOtGenerationTrace.committedIdentity();nativePreparedTraceMailbox.commit({k.generation,k.frame,k.hash,k.root,k.tag},f);}
 static std::atomic<uint64_t> good{},bad{};const auto n=++(ok?good:bad);
 if(n<=8||n%60==0)std::fprintf(stderr,"[native-ot-generation] stage=commit frame=%llu hash=0x%llx root=0x%x tag=0x%x status=%s occurrence=%llu\n",
    (unsigned long long)frame,(unsigned long long)p.packetHash,p.otRoot,p.packetStart,ok?"exact":"rejected",(unsigned long long)n);
}
}

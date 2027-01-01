#pragma once
// Narrow water-only VIF1/PATH2 diagnostic. Never changes GS raster,
// VRAM taint, scheduling, or worker ownership; no runtime source replay.
#include "native_water_physical_source.h"
#include <array>
#include <memory>
#include <mutex>
#include <new>
#include <vector>
namespace drakengard {
struct WaterVifSpan {
    uint32_t offset{},source{},bytes{},tag{};bool scratch{};WaterDmaStamp water{};
    std::vector<uint8_t> exactBytes;
};
struct WaterPairCopyProof {
 WaterPhysicalKey key{};uint64_t workerSerial{};uint32_t chainBytes{},producerOffset{},restoreOffset{};
 bool valid()const noexcept{return key&&workerSerial&&chainBytes&&producerOffset<=chainBytes&&WaterCntBytes<=chainBytes-producerOffset&&restoreOffset>=producerOffset+WaterCntBytes&&restoreOffset<=chainBytes&&WaterRestoreBytes<=chainBytes-restoreOffset;}
};
struct WaterVifMap {
    uint32_t bytes{};std::vector<WaterVifSpan> spans;WaterPairCopyProof pairCopy{};
    bool matches(const uint8_t* data,uint32_t n)const noexcept {
        if(!data||n!=bytes||spans.empty())return false;
        uint32_t previousEnd=0;
        for(const auto& s:spans){if(!s.bytes||s.offset<previousEnd||s.offset>n||s.bytes>n-s.offset||s.exactBytes.size()!=s.bytes||
            !std::equal(s.exactBytes.begin(),s.exactBytes.end(),data+s.offset))return false;previousEnd=s.offset+s.bytes;}
        return true;
    }
};
namespace water_vif_detail {
struct Pending {const uint8_t* key{};uint32_t bytes{};std::shared_ptr<const WaterVifMap> map;};
struct Builder {bool active{},bad{};WaterDmaStamp stamp{};uint32_t tag{},total{};std::vector<WaterVifSpan> spans;std::array<Pending,8> pending{};size_t next{};};
inline Builder* builder()noexcept{static thread_local Builder* b=nullptr;if(!b)b=new(std::nothrow) Builder;return b;}
struct Context {const uint8_t* data{};uint32_t bytes{};const WaterVifMap* map{};WaterPairCopyProof pairCopy{};};
inline thread_local Context vif{},offer{}; // POD: no nontrivial inline TLS init
inline std::mutex pathMutex;
inline std::array<Pending,64> pathPending;
inline size_t pathNext{};
inline std::atomic<uint64_t> pairWorkerSerial{};
inline std::atomic<uint32_t> logs{};
inline void note(const char* stage,const char* status,uint32_t bytes,size_t spans)noexcept{
 const auto n=logs.fetch_add(1,std::memory_order_relaxed);if(n<256)std::fprintf(stderr,"[native-water-vif-path2] stage=%s status=%s bytes=%u spans=%zu\n",stage,status,bytes,spans);
}
}
inline void waterVifBegin()noexcept {
 if(!gsWaterPhysicalTraceEnabled())return;auto* b=water_vif_detail::builder();if(!b)return;
 b->active=true;b->bad=false;b->stamp={};b->tag=b->total=0;b->spans.clear();
}
inline void waterVifTag(uint32_t tag,WaterDmaStamp stamp)noexcept {
 if(!gsWaterPhysicalTraceEnabled())return;auto* b=water_vif_detail::builder();if(!b||!b->active)return;b->tag=tag;b->stamp=stamp;
}
// Before actual chainBuf.insert; input pointer is exact translated RAM or
// scratch. Chain offset already includes any TTE command words.
inline void waterVifAppend(size_t offset,uint32_t source,uint32_t bytes,bool scratch,const uint8_t* data)noexcept {
 if(!gsWaterPhysicalTraceEnabled())return;auto* b=water_vif_detail::builder();if(!b||!b->active||b->bad||!b->stamp.key)return;
 if(!data||!bytes||scratch||offset>UINT32_MAX||bytes>UINT32_MAX-offset||b->spans.size()>=64||bytes>65536||b->total>65536-bytes){b->bad=true;return;}
 try{WaterVifSpan s{uint32_t(offset),source,bytes,b->tag,scratch,b->stamp};s.exactBytes.assign(data,data+bytes);b->spans.push_back(std::move(s));b->total+=bytes;}catch(...){b->bad=true;}
}
// At actual PendingTransfer publication, after vector move, validate copied
// bytes and bind to its stable allocation. Same EE owner takes before moving
// to worker; immutable shared_ptr travels in lambda, not EE thread-local map.
inline void waterVifQueue(const uint8_t* data,size_t bytes)noexcept {
 if(!gsWaterPhysicalTraceEnabled())return;using namespace water_vif_detail;auto* b=builder();if(!b||!b->active)return;b->active=false;
 for(auto& q:b->pending)if(q.key==data)q={};
 if(b->bad||b->spans.empty()||bytes>UINT32_MAX){b->spans.clear();return;}
 try{auto m=std::make_shared<WaterVifMap>();m->bytes=uint32_t(bytes);m->spans=std::move(b->spans);if(!m->matches(data,m->bytes)){note("queue","rejected_copy",m->bytes,m->spans.size());return;}
   auto& q=b->pending[b->next++%b->pending.size()];if(q.key)note("queue","evicted",q.bytes,q.map?q.map->spans.size():0);q={data,m->bytes,m};note("queue","exact",m->bytes,m->spans.size());
 }catch(...){note("queue","exception",0,0);}
}
inline std::shared_ptr<const WaterVifMap> waterVifTake(const uint8_t* data,size_t bytes)noexcept {
 if(!gsWaterPhysicalTraceEnabled())return {};using namespace water_vif_detail;auto* b=builder();if(!b)return {};
 for(auto& q:b->pending)if(q.key==data){auto m=std::move(q.map);q={};if(m&&m->bytes==bytes&&m->matches(data,m->bytes))return m;return {};}
 return {};
}
// Exact whole copied VIF chain, on ACTUAL worker owner, before parsing.
// This diagnostic neither changes ordering nor creates replay bytes.
inline WaterPairCopyProof waterPairFromWorker(const WaterVifMap& map,const uint8_t* data,uint32_t bytes)noexcept {
    if(!gsWaterCurrentConsumerTraceEnabled()||!map.matches(data,bytes))return {};
    const WaterVifSpan* cnt=nullptr;const WaterVifSpan* ret=nullptr;
    for(const auto& span:map.spans){if(span.water.kind==2){if(cnt)return {};cnt=&span;}else if(span.water.kind==3){if(ret)return {};ret=&span;}}
    if(!cnt||!ret||cnt->scratch||ret->scratch||!cnt->water.key||cnt->water.key!=ret->water.key||cnt->offset+cnt->bytes>ret->offset)return {};
    auto record=waterPhysicalLookup(cnt->water.key);if(!record||!record->uploadChainVerified.load(std::memory_order_acquire)||!record->returnVerified.load(std::memory_order_acquire))return {};
    if(cnt->source!=record->key.tag+16||cnt->water.payloadTag!=record->key.tag||cnt->water.payloadHash!=record->key.hash||cnt->bytes!=WaterCntBytes||
       ret->source!=WaterRestoreTag+16||ret->water.payloadTag!=WaterRestoreTag||ret->water.payloadHash!=record->restoreHash||ret->bytes!=WaterRestoreBytes||
       !std::equal(cnt->exactBytes.begin(),cnt->exactBytes.end(),record->bytes.begin())||!std::equal(ret->exactBytes.begin(),ret->exactBytes.end(),record->restore.begin())||
       nativeWaterDigest(cnt->exactBytes)!=record->key.hash||nativeWaterDigest(ret->exactBytes)!=record->restoreHash)return {};
    return {record->key,water_vif_detail::pairWorkerSerial.fetch_add(1,std::memory_order_relaxed)+1,bytes,cnt->offset,ret->offset};
}
class WaterVifScope {
 water_vif_detail::Context previous_{};std::shared_ptr<const WaterVifMap> owner_;
 bool active_{};
public:
 WaterVifScope(const uint8_t* data,uint32_t n,std::shared_ptr<const WaterVifMap> map)noexcept {
  if(!gsWaterPhysicalTraceEnabled())return;active_=true;previous_=water_vif_detail::vif;owner_=std::move(map);
  water_vif_detail::vif={data,n,owner_&&owner_->matches(data,n)?owner_.get():nullptr,{}};
  if(water_vif_detail::vif.map&&gsWaterCurrentConsumerTraceEnabled())water_vif_detail::vif.pairCopy=waterPairFromWorker(*owner_,data,n);
 }
 ~WaterVifScope(){if(active_)water_vif_detail::vif=previous_;}
};
// Actual interpreter DIRECT or synthesized pending-image submission. Source
// range maps into the currently owned VIF job; generated image tag prefix
// is intentionally not mapped. CNT35 and RET9 require full exact DIRECT
// commands, no truncated/partial/guessed generation.
class WaterVifPath2Scope {
 water_vif_detail::Context previous_{};std::shared_ptr<const WaterVifMap> owner_;bool active_{};
public:
 WaterVifPath2Scope(const uint8_t* input,uint32_t inputBytes,const uint8_t* packet,uint32_t packetBytes,
                    uint32_t prefix,uint32_t cmd,bool truncated)noexcept {
  if(!gsWaterPhysicalTraceEnabled())return;using namespace water_vif_detail;active_=true;previous_=offer;offer={packet,packetBytes,nullptr};
  const auto& c=vif;if(!c.map||!input||!packet||truncated||prefix>packetBytes||inputBytes!=packetBytes-prefix)return;
  const auto a=reinterpret_cast<uintptr_t>(input),b=reinterpret_cast<uintptr_t>(c.data);
  if(a<b||a-b>c.bytes||inputBytes>c.bytes-(a-b))return;const uint32_t start=uint32_t(a-b),end=start+inputBytes;
  try{auto m=std::make_shared<WaterVifMap>();m->bytes=packetBytes;
   for(const auto& s:c.map->spans){const uint32_t lo=std::max(start,s.offset),hi=std::min(end,s.offset+s.bytes);if(lo>=hi)continue;
    if(s.water.kind==2||s.water.kind==3){const bool ret=s.water.kind==3;const uint32_t expect=ret?0x50000009u:0x50000023u;const uint32_t size=ret?WaterRestoreBytes:WaterCntBytes;
      if(prefix||cmd!=expect||start!=s.offset||inputBytes!=size||s.bytes!=size||s.source!=s.water.payloadTag+16||nativeWaterDigest(s.exactBytes)!=s.water.payloadHash){note("direct","wrong_extent_or_command",inputBytes,1);continue;}}
    WaterVifSpan t{prefix+lo-start,s.source+lo-s.offset,hi-lo,s.tag,s.scratch,s.water};t.exactBytes.assign(s.exactBytes.begin()+lo-s.offset,s.exactBytes.begin()+hi-s.offset);m->spans.push_back(std::move(t));
   }
   if(!m->spans.empty()&&m->matches(packet,packetBytes)){if(c.pairCopy.valid())for(const auto& t:m->spans)if((t.water.kind==2||t.water.kind==3)&&t.water.key==c.pairCopy.key){m->pairCopy=c.pairCopy;break;}owner_=m;offer.map=m.get();note(prefix?"image":"direct","exact",packetBytes,m->spans.size());}
  }catch(...){note("direct","exception",packetBytes,0);}
 }
 ~WaterVifPath2Scope(){if(active_)water_vif_detail::offer=previous_;}
};
// At actual GifArbiter::submit copy, attach exact owned span map to the
// new packet allocation; bounded global registry allows delayed drain on
// another thread, same pointer+size and exact span bytes required on take.
inline void relayWaterPath2(const uint8_t* source,uint32_t bytes,const uint8_t* copy)noexcept {
 if(!gsWaterPhysicalTraceEnabled()||!copy)return;using namespace water_vif_detail;
 try{std::lock_guard lock(pathMutex);for(auto& q:pathPending)if(q.key==copy)q={};
  if(offer.data!=source||offer.bytes!=bytes||!offer.map||!offer.map->matches(source,bytes)||!offer.map->matches(copy,bytes))return;
  auto m=std::make_shared<const WaterVifMap>(*offer.map);auto& q=pathPending[pathNext++%pathPending.size()];if(q.key)note("relay","evicted",q.bytes,q.map?q.map->spans.size():0);q={copy,bytes,m};offer.map=nullptr; // actual copy consumes the source offer
 }catch(...){note("relay","exception",bytes,0);}
}
inline std::shared_ptr<const WaterVifMap> takeWaterPath2(const uint8_t* data,uint32_t bytes)noexcept {
 if(!gsWaterPhysicalTraceEnabled())return {};using namespace water_vif_detail;
 try{
  // Direct callback without arbiter, still within the actual submission scope.
  if(offer.data==data&&offer.bytes==bytes&&offer.map&&offer.map->matches(data,bytes)){auto m=std::make_shared<const WaterVifMap>(*offer.map);offer.map=nullptr;return m;}
  std::lock_guard lock(pathMutex);for(auto& q:pathPending)if(q.key==data){auto m=std::move(q.map);q={};return m&&m->bytes==bytes&&m->matches(data,bytes)?m:nullptr;}
 }catch(...){}return {};
}
} // namespace drakengard

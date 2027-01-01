#pragma once
// Opt-in diagnostics only; never consulted by native rendering or skip gate.
#include "native_water_closure.h"
#include "native_water_physical_source.h"
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
namespace drakengard {
inline bool nativeWaterClosureTraceEnabled() noexcept {
    static const bool enabled=[] {const char* v=std::getenv("DRAKENGARD_NATIVE_WATER_CLOSURE_TRACE");return v&&v[0]=='1'&&v[1]=='\0';}();static const bool paired=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_TERRAIN_PAIRED_DIRECT");return v&&v[0]=='1'&&!v[1];}();return enabled||paired||gsExperimentalWaterOverwriteEnabled();
}
namespace native_water_trace_detail {
struct Consumer {uint64_t resource{};uint32_t cluster{},descriptor{},lod{};};
struct State {
    NativeWaterRoot current{},root{};uint64_t active{};bool armed{};
    NativeWaterClosureCollector collector;NativeWaterClosureReceipt lastReceipt;
    std::array<Consumer,16> consumers{};size_t count{};
    const char* rejection{};
    void reject(const char* why)noexcept {if(!rejection)rejection=why;}
};
inline thread_local State state;
inline std::atomic<uint64_t> generation{};
inline std::atomic<uint32_t> logs{};
inline constexpr size_t RamSize=0x2000000;
inline std::span<const uint8_t> ramSpan(const uint8_t* ram)noexcept{return ram?std::span<const uint8_t>(ram,RamSize):std::span<const uint8_t>{};}
inline bool validRoot(uint32_t root)noexcept{return root>=0x10000u&&!(root&15u)&&root<=RamSize-164u*16u;}
inline const NativeWaterAsset* asset() noexcept {
    // Opt-in source verification only. Field renderer's asset ownership is
    // independent; load once and validate exact revision (no source export).
    static const auto a=[]() noexcept {try{const char* path=std::getenv("DRAKENGARD_NATIVE_FIELD_WATER_BUNDLE");
        if(!path||!*path)return std::unique_ptr<NativeWaterAsset>{};
        auto p=std::make_unique<NativeWaterAsset>();if(!loadNativeWaterBundle(path,*p))p.reset();return p;
    }catch(...){return std::unique_ptr<NativeWaterAsset>{};}}();return a.get();
}
inline bool sameRoot(State& s,std::span<const uint8_t> ram)noexcept {
    if(!s.armed||s.current!=s.root||ram.size()<0x4f9254u||native_terrain::read32(ram,0x4f9250u)!=s.root.root){s.reject("root_generation_or_pointer");return false;}
    return true;
}
inline const char* name(NativeWaterClosure s)noexcept {switch(s){case NativeWaterClosure::Absent:return "absent";case NativeWaterClosure::ProducerOnly:return "producer_only";case NativeWaterClosure::Closed:return "closed";default:return "rejected";}}
} // namespace native_water_trace_detail
// These are post-store hooks for the two verified PAL root writers. Never
// infer generation from a recycled root pointer or frame/tick coincidence.
inline void traceNativeWaterRootWrite(const uint8_t* ram,uint32_t pc) noexcept {
    if(!nativeWaterClosureTraceEnabled())return;
    using namespace native_water_trace_detail;
    auto& s=state;s.current={};if(s.active)s.reject("root_rewritten_during_capture");
    if((pc!=0x27f4f8u&&pc!=0x284df4u)||!ram)return;
    const auto root=native_terrain::read32(ramSpan(ram),0x4f9250u);
    if(validRoot(root))s.current={generation.fetch_add(1,std::memory_order_relaxed)+1,root};
    waterPhysicalRoot(s.current);
}
inline void traceNativeWaterClosureBegin(uint64_t frame) noexcept {
    if(!nativeWaterClosureTraceEnabled()||!frame)return;
    using namespace native_water_trace_detail;auto& s=state;
    if(s.active){s.reject("duplicate_begin");return;}
    s.lastReceipt={};s.active=frame;s.root=s.current;s.count=0;s.consumers={};s.rejection=nullptr;s.armed=false;
    try{if(s.root.generation&&validRoot(s.root.root))s.armed=s.collector.begin(frame,s.root);}catch(...){}
    if(!s.armed)s.reject("missing_root_generation");
}
inline void traceNativeWaterProducerEntry(const uint8_t* ram,uint32_t ra,uint32_t gp,uint32_t object,uint32_t cursor,uint32_t tbp) noexcept {
    if(!nativeWaterClosureTraceEnabled())return;
    using namespace native_water_trace_detail;auto& s=state;if(!s.active)return;
    const auto b=ramSpan(ram);if(!sameRoot(s,b))return;
    try{const auto* a=asset();if(!a){s.reject("private_source_unavailable");return;}
        if(!s.collector.producerEntry(s.active,s.root,b,ra,gp,object,cursor,tbp,*a))s.reject("producer_entry_or_source_identity");
    }catch(...){s.reject("entry_exception");}
}
inline void traceNativeWaterPhysicalSeal(const uint8_t* ram,uint32_t tag,uint32_t end)noexcept {
    if(!gsWaterPhysicalTraceEnabled())return;using namespace native_water_trace_detail;auto& s=state;
    if(s.active&&s.armed&&!s.rejection)waterPhysicalSeal(ram,s.active,s.root,tag,end);
}
inline void traceNativeWaterProducerReturn(const uint8_t* ram,uint32_t ra,uint32_t cursor) noexcept {
    if(!nativeWaterClosureTraceEnabled())return;
    using namespace native_water_trace_detail;auto& s=state;if(!s.active)return;
    const auto b=ramSpan(ram);if(!sameRoot(s,b))return;
    try{if(!s.collector.producerReturn(s.active,s.root,b,ra,cursor))s.reject("producer_return");else if(!s.rejection)waterPhysicalSealRestore(ram,s.active,s.root,cursor);}catch(...){s.reject("return_exception");}
}
inline void traceNativeWaterSlotCommit(const uint8_t* ram,uint32_t pass,uint32_t tailPointer,uint32_t tail) noexcept {
    if(!nativeWaterClosureTraceEnabled()||pass!=1)return;
    using namespace native_water_trace_detail;auto& s=state;if(!s.active)return;
    const auto b=ramSpan(ram);if(!sameRoot(s,b))return;
    try{if(!s.collector.commitSlot5(s.active,s.root,b,pass,tailPointer,tail))s.reject("slot5_commit");}catch(...){s.reject("commit_exception");}
}
inline void traceNativeWaterClosureConsume(std::span<const uint8_t> ram,uint64_t frame,uint32_t pass,bool originalPair,
    const native_terrain::WaterAnimation& animation,uint64_t resource,uint32_t cluster,uint32_t descriptor,uint32_t lod) noexcept {
    if(!nativeWaterClosureTraceEnabled())return;
    using namespace native_water_trace_detail;auto& s=state;if(!s.active||s.active!=frame)return;
    if(!sameRoot(s,ram))return;
    if(s.count>=s.consumers.size()){s.reject("consumer_limit");return;}
    s.consumers[s.count++]={resource,cluster,descriptor,lod};
    try{if(!s.collector.consume(frame,s.root,pass==1?5u:UINT32_MAX,originalPair,animation))s.reject("consumer_pair_animation_order");}catch(...){s.reject("consumer_exception");}
}
inline void traceNativeWaterClosureEnd(uint64_t frame,size_t expected,bool coherent) noexcept {
    if(!nativeWaterClosureTraceEnabled())return;
    using namespace native_water_trace_detail;auto& s=state;if(s.active!=frame||!frame)return;
    if(s.current!=s.root)s.reject("root_generation_changed");
    NativeWaterClosureReceipt receipt;try{if(s.armed)receipt=s.collector.finish(frame,s.root,expected,coherent&&!s.rejection);}catch(...){s.reject("finish_exception");}
    s.lastReceipt=receipt;if(gsWaterPhysicalTraceEnabled()&&receipt.status==NativeWaterClosure::Closed)waterPhysicalBind(receipt,asset());
    if(receipt.status==NativeWaterClosure::Rejected&&!s.rejection)s.reject(coherent?"incomplete_dependency":"terrain_capture_incomplete");
    const uint32_t index=logs.fetch_add(1,std::memory_order_relaxed);
    if(index<256){
        std::fprintf(stderr,"[native-water-closure] frame=%llu root_gen=%llu root=%x status=%s expected=%zu observed=%zu verified_consumers=%u digest=%016llx producer=%x..%x slot5=%x..%x sampler_verified=0 reason=%s uv=",
            (unsigned long long)frame,(unsigned long long)s.root.generation,s.root.root,name(receipt.status),expected,s.count,receipt.consumers,
            (unsigned long long)receipt.assetDigest,receipt.packetBegin,receipt.packetEnd,receipt.slotBegin,receipt.slotTail,s.rejection?s.rejection:"none");
        for(const auto& uv:receipt.animation.uv)std::fprintf(stderr,"%u,%u;",unsigned(uv[0]),unsigned(uv[1]));
        const auto& entry=receipt.entry;
        std::fprintf(stderr," entry_reason=%s entry_ra=%x gp=%x object=%x cursor=%x tbp=%x wrapper=%x data=%x source_mode=%u mismatch=%x init_flag=%u metadata_word_valid=%u expected_word=%x live_word=%x tex0=%016llx,%016llx",
            entry.reason,entry.ra,entry.gp,entry.object,entry.cursor,entry.tbp,entry.wrapper,entry.data,unsigned(entry.sourceMode),entry.mismatch,entry.initFlag,unsigned(entry.metadataWordValid),entry.expectedWord,entry.liveWord,
            (unsigned long long)entry.tex0[0],(unsigned long long)entry.tex0[1]);
        std::fprintf(stderr," consumers=");for(size_t i=0;i<s.count;++i){const auto& c=s.consumers[i];std::fprintf(stderr,"%llx:%u:%u:%u;",(unsigned long long)c.resource,c.cluster,c.descriptor,c.lod);}std::fprintf(stderr,"\n");
    }else if(index==256)std::fprintf(stderr,"[native-water-closure] diagnostic log limit reached\n");
    s.active=0;s.armed=false;s.root={};
}
} // namespace drakengard

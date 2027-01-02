#pragma once
// Diagnostic-only registry, never used to authorize raster omission.
#include "gs_capture_trace_mode.h"
#include "gs_dma_source.h"
#include "hard_native_vif_path2_source.h"
#include "native_water_vif1_path2.h"
#include "gs_path1_capture.h"
#include "native_gs_experimental_gate.h"
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <optional>
#include <span>
#include <utility>
namespace drakengard {
struct GsCapturePacketMetadata {
    uint64_t issue{};uint32_t path{},bytes{};const uint8_t* data{};GsDmaSource* source{};GsKickOrigin kick{};const WaterVifMap* waterPath2{};const HardVifDirectSource* hardPath2{};
};
// Only semantic proof/token registry remains alive after main omission in
// the explicit blur trial. Raw geometry/capture/readback gates stay closed.
inline bool gsBlurProofAccessAllowed()noexcept {return !nativeGsExperimentalFatal()&&(!nativeGsExperimentalTainted()||gsExperimentalBlurSkipEnabled());}
inline std::atomic<uint64_t> gsCapturePacketIssueSequence{};
inline thread_local GsCapturePacketMetadata gsCapturePacketMetadata{};
class GsCapturePacketMetadataScope {
    GsCapturePacketMetadata previous_{};bool active_{};GsDmaSource* source_{};std::shared_ptr<const WaterVifMap> waterPath2_;std::shared_ptr<const HardVifDirectSource> hardPath2_;
public:
    GsCapturePacketMetadataScope(unsigned path,const uint8_t* data,uint32_t bytes,const GsKickOrigin& kick){
        if(!gsCapturePacketProvenanceEnabled()||!gsBlurProofAccessAllowed())return;
        active_=true;previous_=gsCapturePacketMetadata;source_=path==3?findGsDmaSource(data,bytes):nullptr;
        if(path==2&&gsWaterPhysicalTraceEnabled())waterPath2_=takeWaterPath2(data,bytes);
        if(path==2&&hardNativeIngressProvenanceEnabled())hardPath2_=hardVifTakeDirect(data,bytes);
        gsCapturePacketMetadata={gsCapturePacketIssueSequence.fetch_add(1,std::memory_order_relaxed)+1,path,bytes,data,source_,kick,waterPath2_.get(),hardPath2_.get()};
    }
    ~GsCapturePacketMetadataScope(){if(active_){if(source_)source_->active=false;gsCapturePacketMetadata=previous_;}}
};
inline bool gsCaptureMetadataScopeActive()noexcept{return gsCapturePacketMetadata.issue!=0;}
struct GsBlurSealedTrace {uint64_t frame{},hash{};uint32_t root{},tag{};std::array<uint8_t,154*16> payload{};};
struct GsBlurTraceMatch {uint32_t candidates{},offset{},source{},tag{};uint64_t frame{},hash{};bool known{},addressExact{};NativeOtSourceToken ot{};bool otExact{};};
class GsBlurSourceTraceRegistry {
    std::mutex mutex_;std::deque<GsBlurSealedTrace> pending_;
    static constexpr size_t Size=154*16;
public:
    bool offer(uint64_t frame,uint64_t hash,uint32_t root,uint32_t tag,std::span<const uint8_t> bytes){
        if(!frame||!hash||!root||!tag||bytes.size()!=Size)return false;std::lock_guard lock(mutex_);
        if(pending_.size()==32){std::fprintf(stderr,"[native-blur-source] stale sealed frame=%llu dropped\n",(unsigned long long)pending_.front().frame);pending_.pop_front();}
        GsBlurSealedTrace e{frame,hash,root,tag,{}};std::memcpy(e.payload.data(),bytes.data(),Size);pending_.push_back(std::move(e));return true;
    }
    GsBlurTraceMatch match(std::span<const uint8_t> packet,const GsDmaSource* source){
        std::lock_guard lock(mutex_);GsBlurTraceMatch result{};size_t chosen=0;uint32_t exactCount=0;GsBlurTraceMatch exact{};size_t exactChosen=0;
        if(packet.size()<Size||packet.size()>UINT32_MAX||pending_.empty())return result;
        // Scan only qword offsets with the exact first GIF header word(s),
        // then compare complete sealed command bytes; no raw data logged.
        for(size_t off=0;off+Size<=packet.size();off+=16){
            // Every reviewed level0 packet begins the same GIF A+D header.
            uint64_t lo,hi;std::memcpy(&lo,packet.data()+off,8);std::memcpy(&hi,packet.data()+off+8,8);
            if(lo!=0x1000000000000007ull||hi!=0xe)continue;
            const auto mapped=source&&!source->overflow?resolveGsDmaAddress(source,uint32_t(off),Size):GsDmaAddress{};
            for(size_t i=0;i<pending_.size();++i){const auto& e=pending_[i];if(std::memcmp(packet.data()+off,e.payload.data(),Size)!=0)continue;
                ++result.candidates;chosen=i;result.offset=uint32_t(off);result.frame=e.frame;result.hash=e.hash;result.known=mapped.known&&!mapped.scratch;result.source=mapped.address;result.tag=mapped.tag;
                result.addressExact=result.known&&mapped.address==e.tag+16&&mapped.tag==e.tag;
                if(result.addressExact){++exactCount;exact=result;exactChosen=i;}
            }
        }
        if(exactCount==1){exact.candidates=result.candidates;pending_.erase(pending_.begin()+exactChosen);return exact;}
        if(!exactCount&&result.candidates==1){pending_.erase(pending_.begin()+chosen);return result;}
        if(result.candidates>1){result.frame=0;result.hash=0;result.addressExact=false;}
        return result;
    }
};
inline GsBlurSourceTraceRegistry gsBlurSourceTraceRegistry;
inline void gsBlurTraceOffer(uint64_t frame,uint64_t hash,uint32_t root,uint32_t tag,std::span<const uint8_t> bytes)noexcept{
    if(gsBlurSourceTraceEnabled()&&gsBlurProofAccessAllowed())try{gsBlurSourceTraceRegistry.offer(frame,hash,root,tag,bytes);}catch(...){}
}
// Call on actual GS parser owner after frontend state lock and GIF worker
// fence; matching this proves bytes reached parser entry, not 60 draw kicks.
inline GsBlurTraceMatch gsBlurTraceObserve(const uint8_t* data,uint32_t bytes)noexcept{
    if(!gsBlurSourceTraceEnabled()||!gsBlurProofAccessAllowed()||!data||bytes<154*16)return {};
    try{const auto& context=gsCapturePacketMetadata;const bool scoped=context.data==data&&context.bytes==bytes;
        auto m=gsBlurSourceTraceRegistry.match({data,bytes},scoped?context.source:nullptr);
        if(m.candidates&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_BLUR_SOURCE_TRACE"))std::fprintf(stderr,"[native-blur-source] stage=parser frame=%llu hash=0x%llx issue=%llu path=%u packet_bytes=%u offset=%u candidates=%u dma_known=%u dma_source=0x%x dma_tag=0x%x address_exact=%u tadr=0x%x\n",(unsigned long long)m.frame,(unsigned long long)m.hash,(unsigned long long)(scoped?context.issue:0),scoped?context.path:0,bytes,m.offset,m.candidates,unsigned(m.known),m.source,m.tag,unsigned(m.addressExact),scoped&&context.source?context.source->tadr:0u);
        if(gsOtGenerationTraceEnabled()&&m.candidates){
            NativeOtSourceToken token{};unsigned spans=0;
            if(scoped&&context.path==3&&context.source&&!context.source->overflow&&m.candidates==1&&m.addressExact){
                for(size_t n=0;n<context.source->count;++n){const auto& s=context.source->spans[n];
                    if(s.offset==m.offset&&s.bytes==154*16&&s.source==m.source&&s.tag==m.tag&&!s.scratch){++spans;token=s.ot;}}
            }
            const bool exact=spans==1&&token&&token.frame==m.frame&&token.hash==m.hash&&token.tag==m.tag&&token.tadr==(context.source?context.source->tadr:0)&&token.tadr==token.root+0xd0; m.ot=token;m.otExact=exact;
            static std::atomic<uint64_t> success{},failure{};const auto n=++(exact?success:failure);
            if(n<=8||n%60==0)std::fprintf(stderr,"[native-ot-generation] stage=parser status=%s frame=%llu hash=0x%llx generation=%llu root=0x%x tag=0x%x tadr=0x%x issue=%llu path=%u offset=%u spans=%u occurrence=%llu\n",
                exact?"exact":"rejected",(unsigned long long)m.frame,(unsigned long long)m.hash,(unsigned long long)token.generation,token.root,m.tag,token.tadr,(unsigned long long)context.issue,context.path,m.offset,spans,(unsigned long long)n);
        }
        return m;
    }catch(...){return {};}
}
}

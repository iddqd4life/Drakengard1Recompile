#pragma once
#include "native_blur_backend_receipt.h"
#include "native_field_scene_publication.h"
#include "native_blur_packet_preflight.h"
namespace drakengard {
class BlurBackendParserScope {
    BlurBackendReceiptObserver observer_; PreparedTraceAtDraw prepared_{};
    std::shared_ptr<const NativeFieldScenePublished> publication_;
    bool active_{},closed_{},preflightSeen_{},preflightOk_{};
    static void report(const BlurBackendReceipt& r,const char* status)noexcept{
        static std::atomic<uint64_t> success{},failure{};
        const bool ok=r.complete;const uint64_t count=++(ok?success:failure);
        if(count>8&&count%60!=0)return;
        std::fprintf(stderr,"[native-blur-backend] status=%s frame=%llu hash=0x%llx issue=%llu epoch=%llu ot_root=0x%x tag=0x%x tadr=0x%x offset=%u bytes=%u draws=%u occurrence=%llu\n",
            status,(unsigned long long)r.frame,(unsigned long long)r.hash,(unsigned long long)r.issue,(unsigned long long)r.epoch,r.root,r.tag,r.tadr,r.offset,r.bytes,r.draws,(unsigned long long)count);
    }
public:
    BlurBackendParserScope(const uint8_t* data,uint32_t bytes)noexcept {
        const auto m=gsBlurTraceObserve(data,bytes);
        if((!gsBlurBackendReceiptEnabled()&&!gsNativePreparedTraceEnabled())||!m.candidates)return;
        const auto& c=gsCapturePacketMetadata;
        const uint32_t tadr=c.source?c.source->tadr:0;
        publication_=nativeFieldScenePublication.latestLive();
        if(blurBackendActive||!publication_||publication_->frameId!=m.frame||!publication_->blur||
           !observer_.start(*publication_->blur,m,c.issue,c.path,tadr,bytes,publication_->coherent())){
            BlurBackendReceipt rejected{m.frame,m.hash,c.issue,0,publication_&&publication_->blur?publication_->blur->provenance.otRoot:0,m.tag,tadr,m.offset,bytes,0,false,true};
            report(rejected,"rejected");if(gsExperimentalBlurSkipEnabled()&&nativeGsExperimentalArmed())nativeGsExperimentalFail("blur source receipt rejected after main arm");return;
        }
        blurBackendActive=&observer_;active_=true; if(gsNativePreparedTraceEnabled()){prepared_={{m.ot.generation,m.ot.frame,m.ot.hash,m.ot.root,m.ot.tag},publication_,c.issue,m.frame,m.offset+nativeBlurSpritePortOffset(0),m.otExact,false};nativePreparedAtDraw=&prepared_;}
    }
    // Actual generic tag boundary after preceding GIF writes. Strictly
    // observational; no authorization, waiting or modification of GS state.
    void tagBoundary(const uint8_t* data,uint32_t bytes,uint32_t offset,const BlurPreflightInherited& inherited)noexcept {
        if(!active_||closed_||!gsNativePreparedTraceEnabled()||offset!=observer_.receipt().offset)return;
        const auto& r=observer_.receipt();const auto& c=gsCapturePacketMetadata;
        const bool sourceExact=prepared_.generationExact&&c.data==data&&c.bytes==bytes&&c.issue==r.issue&&c.path==3&&offset<=bytes&&154*16<=bytes-offset;
        const bool inheritedOk=blurPreflightInheritedValid(inherited);
        const bool rawOk=sourceExact&&publication_&&publication_->blur&&blurPacketPreflight({data+offset,154*16},publication_->blur->input,inherited);
        preflightOk_=!preflightSeen_&&rawOk;preflightSeen_=true;prepared_.preflightSeen=true;prepared_.preflightOk=preflightOk_;
        const auto atTag=sourceExact?nativePreparedTraceMailbox.query(prepared_.key,publication_):NativePreparedTraceMailbox::Snapshot{};
        if(gsExperimentalBlurSkipEnabled()&&nativeGsExperimentalArmed()){
            prepared_.skipTagAuthorized=preflightOk_&&blurReadyBeforeQuery(atTag)&&nativeSceneSkipLegacyHostScanout()&&nativeGsExperimentalFreshPresentation(500000000ull)&&!nativeGsExperimentalFatal();
            if(!prepared_.skipTagAuthorized)nativeGsExperimentalFail("blur tag preflight/generation/GPU-ready proof rejected");
        }
        static std::atomic<uint64_t> success{},failure{};const auto n=++(preflightOk_?success:failure);
        if(n<=8||n%60==0)std::fprintf(stderr,"[native-blur-preflight] status=%s reason=%s frame=%llu hash=0x%llx generation=%llu issue=%llu root=0x%x tag=0x%x offset=%u bytes=2464 source_exact=%u inherited_ok=%u prmodecont=%u alpha2=0x%llx scanmsk=%llu dthe=%llu fba2=%llu pabe=%u tag_ready=%s tag_ready_order=%llu tag_query_order=%llu occurrence=%llu\n",
            preflightOk_?"exact":"rejected",preflightOk_?"none":!sourceExact?"source":!inheritedOk?"inherited":"packet_or_duplicate",(unsigned long long)r.frame,(unsigned long long)r.hash,(unsigned long long)prepared_.key.generation,(unsigned long long)r.issue,r.root,r.tag,offset,unsigned(sourceExact),unsigned(inheritedOk),unsigned(inherited.prmodecont),(unsigned long long)inherited.alpha2,(unsigned long long)inherited.scanmsk,(unsigned long long)inherited.dthe,(unsigned long long)inherited.fba2,unsigned(inherited.pabe),nativePreparedTraceStatusName(atTag.status),(unsigned long long)atTag.readyOrder,(unsigned long long)atTag.queryOrder,(unsigned long long)n);
    }
    ~BlurBackendParserScope(){
        if(active_){if(!closed_){report(observer_.receipt(),"parser-incomplete");if(prepared_.skipTagAuthorized||(gsExperimentalBlurSkipEnabled()&&nativeGsExperimentalArmed()&&preflightSeen_))nativeGsExperimentalFail("blur parser ended without exact completion");}
            if(nativeBlurSkipPermit.valid()){nativeBlurSkipPermit={};nativeGsExperimentalFail("unconsumed blur command permit");}
            blurBackendActive=nullptr;if(nativePreparedAtDraw==&prepared_)nativePreparedAtDraw=nullptr;}

    }
    // Called after the actual parser loop has consumed complete tags. A
    // malformed early return cannot close. Require the exact sealed span.
    void finish(uint32_t consumed)noexcept{
        if(!active_||closed_)return;
        const auto& r=observer_.receipt();
        const bool ok=observer_.finish(gsCapturePacketMetadata.issue,consumed>=r.offset+154*16);
        report(observer_.receipt(),ok?"complete":"draw-mismatch");closed_=true;
        if(prepared_.skipTagAuthorized&&!ok)nativeGsExperimentalFail("blur omitted span failed exact completion");
    }
    BlurBackendParserScope(const BlurBackendParserScope&)=delete;
};
}

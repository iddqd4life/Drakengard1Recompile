#pragma once
#include "native_gs_suppression_dryrun.h"
#include "native_gs_experimental_gate.h"
#include "native_blur_skip_permit.h"
#include "native_blur_scratch_release.h"
#include "native_water_retained_overwrite.h"
#include "native_short_palette_restore.h"
#include "native_scratch_gpu_readback_audit.h"
#include "native_water_backend_trace.h"
#include "native_water_current_consumer_adapter.h"
#include "native_water_current_omit_gate.h"
#include <cstdio>
#include <cstdlib>
#include <mutex>

namespace drakengard {
// Real GS clear-to-clear intervals; FINISH precedes last copies. No native
// producer/GS same-frame identity is inferred. Default dry-run never skips.
class NativeGsSuppressionObserver {
    std::mutex mutex_;
    const void* owner_{};
    uint64_t sequence_{};
    uint64_t frames_{}, structurallyConsistent_{}, hostPresentations_{},consecutiveClean_{};
    uint64_t omitted_{},omittedMain_{},omittedCopy_{},omittedFrames_{};
    uint64_t omittedBlurScratch_{},omittedBlurComposite_{},completedBlurSpans_{};
    bool blurSpanActive_{};NativeScratchTaint scratch_;NativeScratchReleaseTransaction scratchUpload_;uint64_t scratchUploadSerial_{},scratchReleasedTotal_{};
    ScratchPaletteValidity shortPalette_;uint64_t shortPalettePending_{},shortPaletteSerial_{},shortPaletteCommits_{},shortPaletteLoads_{};
    std::optional<WaterOverwritePlan> waterOverwrite_;const void* waterOverwriteOwner_{};const GSPrimitiveBatch* waterOverwriteBatch_{};bool waterOverwriteClaimed_{};uint64_t waterOverwriteCommits_{},waterReleasedTotal_{};
    water_current_omit_private::ProducerGate waterOmit_;uint64_t omittedWater_{},completedWaterSpans_{};
    uint64_t blurIssue_{},blurBackendEpoch_{},blurGeneration_{},blurFrame_{},blurHash_{},blurAuditEpoch_{};
    uint32_t blurOrdinal_{},blurStartOffset_{};

    NativeGsAuditViolation lastReason_{};
    NativeGsSuppressionDryRun audit_;
    static bool enabled() noexcept {
        static const bool on=nativeGsExperimentalEnv("DRAKENGARD_NATIVE_GS_SUPPRESSION_DRYRUN");
        return on;
    }
    bool ours(const void* backend)const noexcept {return backend==owner_&&audit_.active();}
    void fail(const char* reason) {
        nativeGsExperimentalFail(reason,unsigned(audit_.report().firstViolation));
        nativeGsExperimentalRequireHealthy();
    }
    void requireOwner(const void* backend) {
        nativeGsExperimentalRequireHealthy();
        if(nativeGsExperimentalArmed()&&!ours(backend))fail("unowned/unknown GS backend access");
    }
    void check(const char* reason) {
        if(nativeGsExperimentalArmed()&&audit_.report().firstViolation!=NativeGsAuditViolation::None)fail(reason);
    }
    void requireNoOpenWaterSpan(const char* reason){if(waterOmit_.spanOpen())fail(reason);}
    void requireNoOpenBlurSpan(const char* reason){if(blurSpanActive_)fail(reason);}
    void requireNoScratchUpload(const char* reason){if(scratchUpload_.pending()||waterOverwrite_||shortPalettePending_)fail(reason);}
    bool scratchClutClean(const GSTex0Reg& t,const GSTexClutReg& c)const noexcept {
        if(!scratch_.any()||(t.psm!=GS_PSM_T4&&t.psm!=GS_PSM_T8&&t.psm!=GS_PSM_T8H&&t.psm!=GS_PSM_T4HL&&t.psm!=GS_PSM_T4HH))return true;
        if(gsExperimentalShortPaletteEnabled()&&shortPalette_.allows(t,c,scratch_.stale))return true;
        if(t.cpsm!=GS_PSM_CT32&&t.cpsm!=GS_PSM_CT24&&t.cpsm!=GS_PSM_CT16&&t.cpsm!=GS_PSM_CT16S)return false;
        if(t.csm==0)return scratch_.clean(nativeScratchBlocks(t.cbp,1,t.cpsm,0,0,16,16));
        if(t.csm==1)return scratch_.clean(nativeScratchBlocks(t.cbp,std::max<unsigned>(c.cbw,1),t.cpsm,unsigned(c.cou)<<4,c.cov,256,1));
        return false;
    }
    bool scratchDrawClean(const GSPrimitiveBatch& b)const noexcept {
        if(!scratch_.any())return true;const auto& c=b.state.context;const auto& t=c.tex0;
        if(c.scissor.x1<c.scissor.x0||c.scissor.y1<c.scissor.y0)return false;
        unsigned x=c.scissor.x0,y=c.scissor.y0,w=c.scissor.x1-x+1,h=c.scissor.y1-y+1;
        if(!scratch_.clean(nativeScratchBlocks(c.frame.fbp*32,c.frame.fbw,c.frame.psm,x,y,w,h)))return false;
        const bool zreads=((c.test>>16)&1u)&&((c.test>>17)&3u)>=2u;
        if((zreads||!c.zbuf.zmask)&&!scratch_.clean(nativeScratchBlocks(c.zbuf.zbp*32,c.frame.fbw,c.zbuf.psm|48u,x,y,w,h)))return false;
        if(!b.state.prim.tme)return true;
        return ((c.tex1>>2)&7u)==0&&scratch_.clean(nativeScratchBlocks(t.tbp0,t.tbw,t.psm,0,0,b.state.textureWidth,b.state.textureHeight))&&scratchClutClean(t,b.state.texclut);
    }
    bool scratchTransferClean(const GSTransferCommand& c)const noexcept {
        if(!scratch_.any()||c.direction==3)return true;if(c.direction>3)return false;
        const auto& b=c.bitbltbuf;const auto& p=c.trxpos;const auto& s=c.trxreg;
        if((c.direction==1||c.direction==2)&&!scratch_.clean(nativeScratchBlocks(b.sbp,b.sbw,b.spsm,p.ssax,p.ssay,s.rrw,s.rrh)))return false;
        if((c.direction==0||c.direction==2)&&!scratch_.clean(nativeScratchBlocks(b.dbp,b.dbw,b.dpsm,p.dsax,p.dsay,s.rrw,s.rrh)))return false;return true;
    }
    void rejectScratchTransfer(const GSTransferCommand& c){
        std::fprintf(stderr,"[native-blur-experimental] scratch dependency transfer epoch=%llu dir=%u sbp=0x%x sbw=%u spsm=%u dbp=0x%x dbw=%u dpsm=%u src=%u,%u dst=%u,%u extent=%u,%u scratch_blocks=%zu\n",(unsigned long long)sequence_,unsigned(c.direction),c.bitbltbuf.sbp,unsigned(c.bitbltbuf.sbw),unsigned(c.bitbltbuf.spsm),c.bitbltbuf.dbp,unsigned(c.bitbltbuf.dbw),unsigned(c.bitbltbuf.dpsm),unsigned(c.trxpos.ssax),unsigned(c.trxpos.ssay),unsigned(c.trxpos.dsax),unsigned(c.trxpos.dsay),unsigned(c.trxreg.rrw),unsigned(c.trxreg.rrh),scratch_.count());
        fail("retained transfer touches omitted blur scratch");
    }
    void checkBlurDirect(uint32_t base,uint32_t bw,uint32_t psm,uint32_t x,uint32_t y){
        requireNoOpenWaterSpan("foreign direct GS access during water omission");
        requireNoOpenBlurSpan("direct memory access inside omitted blur span");requireNoScratchUpload("direct memory access inside pending scratch upload");
        if(scratch_.any()&&!scratch_.clean(nativeScratchBlocks(base,bw,psm,x,y,1,1)))fail("direct access touches omitted blur scratch");
    }
    bool omitBlur(const void* backend,const GSPrimitiveBatch& b,const NativeBlurSkipPermit& p){
        if(!gsExperimentalBlurSkipEnabled()||!nativeGsExperimentalArmed()||!nativeSceneSkipLegacyHostScanout()||!ours(backend)||!p.valid()||p.owner!=backend||p.batch!=&b)fail("invalid blur omission permit");
        if(!p.ordinal){
            if(blurSpanActive_||p.offset<0x128u||audit_.report().blurScratchDraws||audit_.report().blurCompositeDraws)fail("duplicate or foreign blur sequence");
            blurSpanActive_=true;blurIssue_=p.issue;blurBackendEpoch_=p.epoch;blurGeneration_=p.generation;blurFrame_=p.frame;blurHash_=p.hash;blurAuditEpoch_=sequence_;blurStartOffset_=p.offset-0x128u;blurOrdinal_=0;
        }
        const unsigned n=p.ordinal;const uint32_t relative=n<20?0x128+32*n:n<40?0x3d8+32*(n-20):n<50?0x6e8+32*(n-40):0x858+32*(n-50);
        const unsigned mismatch=(!blurSpanActive_?1u:0u)|(p.issue!=blurIssue_?2u:0u)|(p.epoch!=blurBackendEpoch_?4u:0u)|(p.generation!=blurGeneration_?8u:0u)|(p.frame!=blurFrame_?16u:0u)|(p.hash!=blurHash_?32u:0u)|(sequence_!=blurAuditEpoch_?64u:0u)|(n!=blurOrdinal_?128u:0u)|(uint64_t(p.offset)!=uint64_t(blurStartOffset_)+relative?256u:0u);
        if(mismatch){std::fprintf(stderr,"[native-blur-experimental-permit-reject] mismatch=0x%x issue=%llu/%llu backend_epoch=%llu/%llu generation=%llu/%llu frame=%llu/%llu hash=0x%llx/0x%llx audit_epoch=%llu/%llu ordinal=%u/%u offset=%u/%llu\n",mismatch,(unsigned long long)p.issue,(unsigned long long)blurIssue_,(unsigned long long)p.epoch,(unsigned long long)blurBackendEpoch_,(unsigned long long)p.generation,(unsigned long long)blurGeneration_,(unsigned long long)p.frame,(unsigned long long)blurFrame_,(unsigned long long)p.hash,(unsigned long long)blurHash_,(unsigned long long)sequence_,(unsigned long long)blurAuditEpoch_,n,blurOrdinal_,p.offset,(unsigned long long)blurStartOffset_+relative);fail("blur omission order/epoch proof lost");}
        if(!audit_.verifiedBlurOmission(sequence_,b,n))fail("blur omission display audit rejected");
        // Taint BEFORE returning to raster caller. Never clear at subsequent
        // GS FINISH, field clear, transfer, or native publication rollover.
        if(n==0){scratch_.taintBlur();shortPalette_.invalidateAll();nativeScratchReadbackUpdate(scratch_.stale);}nativeGsExperimentalState.tainted.store(true,std::memory_order_release);++omitted_;
        if(n<40)++omittedBlurScratch_;else{++omittedBlurComposite_;++omittedMain_;}
        if(++blurOrdinal_==60){blurSpanActive_=false;++completedBlurSpans_;std::fprintf(stderr,"[native-blur-experimental] omitted_span frame=%llu hash=0x%llx generation=%llu issue=%llu gs_epoch=%llu backend_epoch=%llu offset=%u draws=60 scratch=40 composite=20 scratch_blocks=2048 completed_spans=%llu omitted_scratch_total=%llu omitted_composite_total=%llu\n",(unsigned long long)blurFrame_,(unsigned long long)blurHash_,(unsigned long long)blurGeneration_,(unsigned long long)blurIssue_,(unsigned long long)sequence_,(unsigned long long)blurBackendEpoch_,blurStartOffset_,(unsigned long long)completedBlurSpans_,(unsigned long long)omittedBlurScratch_,(unsigned long long)omittedBlurComposite_);}
        return true;
    }
    void descriptor(const GSPrimitiveBatch& b) noexcept {
        const auto& c=b.state.context;const auto& t=c.tex0;
        std::fprintf(stderr,"[native-gs-experimental] dependency gs_epoch=%llu fbp=%u fbw=%u fpsm=%u fbmsk=0x%x zbp=%u zpsm=%u zmask=%u test=0x%llx tbp=0x%x tbw=%u tpsm=%u tw=%u th=%u tex_w=%u tex_h=%u cbp=0x%x cpsm=%u csm=%u tex1=0x%llx clamp=0x%llx violation=%u\n",
            (unsigned long long)sequence_,c.frame.fbp,c.frame.fbw,unsigned(c.frame.psm),c.frame.fbmsk,
            c.zbuf.zbp,unsigned(c.zbuf.psm),unsigned(c.zbuf.zmask),(unsigned long long)c.test,
            t.tbp0,unsigned(t.tbw),unsigned(t.psm),unsigned(t.tw),unsigned(t.th),
            unsigned(b.state.textureWidth),unsigned(b.state.textureHeight),t.cbp,unsigned(t.cpsm),unsigned(t.csm),
            (unsigned long long)c.tex1,(unsigned long long)c.clamp,unsigned(audit_.report().firstViolation));
    }
    void complete() {
        if(!audit_.active())return;
        requireNoOpenBlurSpan("GS boundary during omitted blur span");
        const auto report=audit_.end(sequence_,false,false);
        currentWaterCompleteEpoch(sequence_);nativeGsExperimentalRequireHealthy();
        if(gsExperimentalWaterSkipEnabled()){
            if(const auto* bound=waterOmit_.bound()){
                auto closure=currentWaterTakeTrialClosure(bound->key,sequence_);
                if(!waterOmit_.closedForConsumers()||!closure||closure.armSerial!=bound->armSerial||omittedWater_!=7*(completedWaterSpans_+1))fail("current water omitted producer lacks exact consumer closure");
                ++completedWaterSpans_;std::fprintf(stderr,"[native-water-experimental-skip] stage=epoch_closed serial=%llu frame=%llu root_gen=%llu terrain_gen=%llu root=%x tag=%x hash=%016llx epoch=%llu sprites=7 restore=8 direct=%u packets=%u zero_packets=%u unknown=0 exact_current=1 stale_after=%zu omitted_water_total=%llu water_spans=%llu omitted_total=%llu\n",(unsigned long long)bound->armSerial,(unsigned long long)bound->key.frame,(unsigned long long)bound->key.generation,(unsigned long long)bound->terrainGeneration,bound->key.root,bound->key.tag,(unsigned long long)bound->key.hash,(unsigned long long)sequence_,closure.direct,closure.packets,closure.zeroPackets,scratch_.count(),(unsigned long long)omittedWater_,(unsigned long long)completedWaterSpans_,(unsigned long long)omitted_);
            }
            if(!waterOmit_.retireEpoch(sequence_))fail("current water epoch closed before source restore");
        }
        ++frames_;structurallyConsistent_+=report.gsSequenceConsistent;
        consecutiveClean_=report.gsSequenceConsistent?consecutiveClean_+1u:0u;
        const auto reason=report.firstViolation;
        if(frames_<=3||frames_%60u==0||reason!=lastReason_) {
            std::fprintf(stderr,
              "[native-gs-dryrun] gs_epoch=%llu main=%u final_copy=%u retained=%u uploads=%u local_reads=%u clut=%u finish=%u full_clear=%u sequence_ok=%u native_epoch_correlated=0 eligible=0 violation=%u frames=%llu sequence_ok_total=%llu host_latches=%llu\n",
              (unsigned long long)report.epoch,report.mainDraws,report.copies,report.retained,report.uploads,
              report.localReads,report.clutLoads,report.finishes,unsigned(report.fullClear),
              unsigned(report.gsSequenceConsistent),unsigned(reason),(unsigned long long)frames_,
              (unsigned long long)structurallyConsistent_,(unsigned long long)hostPresentations_);
        }
        lastReason_=reason;hostPresentations_=0;
        if(nativeGsExperimentalArmed()) {
            if(!report.gsSequenceConsistent)fail("incomplete or unsafe omitted GS interval");
            if(!nativeGsExperimentalFreshPresentation(1500000000ull))fail("native presentation stale");
            ++omittedFrames_;
            if(omittedFrames_<=3||omittedFrames_%30u==0)
                std::fprintf(stderr,"[native-gs-experimental] completed gs_epoch=%llu omitted=%llu omitted_main=%llu omitted_copy=%llu omitted_frames=%llu retained=%u uncorrelated=1 omitted_blur_scratch=%llu omitted_blur_composite=%llu blur_spans=%llu scratch_blocks=%u omitted_water=%llu water_spans=%llu\n",
                    (unsigned long long)report.epoch,(unsigned long long)omitted_,
                    (unsigned long long)omittedMain_,(unsigned long long)omittedCopy_,
                    (unsigned long long)omittedFrames_,report.retained,(unsigned long long)omittedBlurScratch_,(unsigned long long)omittedBlurComposite_,(unsigned long long)completedBlurSpans_,unsigned(scratch_.count()),(unsigned long long)omittedWater_,(unsigned long long)completedWaterSpans_);
        }
    }
public:
    // Only this function can authorize omission; all other operations remain.
    // Called after ordinary draw tracing and BEFORE old palette/raster work.
    bool draw(const void* backend,const GSPrimitiveBatch& b) {
        nativeGsExperimentalRequireHealthy();
        if(!enabled())return false;
        std::lock_guard lock(mutex_);
        requireNoScratchUpload("raster inside pending scratch upload");
        const auto blurPermit=takeNativeBlurSkipPermit();
        if(blurPermit.valid()){requireNoOpenWaterSpan("blur entered unfinished water producer");return omitBlur(backend,b,blurPermit);}
        requireNoOpenBlurSpan("foreign raster inside omitted blur span");
        if(NativeGsSuppressionDryRun::observedColorClear(b)){
            requireNoOpenWaterSpan("GS clear during unfinished water producer");
            if(owner_&&owner_!=backend&&audit_.active()){
                if(nativeGsExperimentalArmed())fail("different GS backend clear");
                return false;
            }
            if(ours(backend))complete();
            owner_=backend;
            if(!nativeGsExperimentalArmed()&&consecutiveClean_>=60u&&nativeGsExperimentalArmReady()) {
                const uint64_t armFrame=nativeGsExperimentalState.lastNativeFrame.load(std::memory_order_acquire);
                nativeGsExperimentalState.armedNativeFrame.store(armFrame,std::memory_order_release);
                nativeGsExperimentalState.armed.store(true,std::memory_order_release);
                std::fprintf(stderr,"[native-gs-experimental] armed gs_epoch=%llu clean_prior=%llu native_frame=%llu uncorrelated=1 keep_full_clear=1\n",
                    (unsigned long long)(sequence_+1u),(unsigned long long)consecutiveClean_,
                    (unsigned long long)armFrame);
            }
            if(!audit_.begin(++sequence_,true,true)&&nativeGsExperimentalArmed())fail("new GS interval rejected");
        }
        if(!ours(backend)){if(nativeGsExperimentalArmed())fail("unknown GS raster backend");return false;}
        const auto classification=audit_.draw(sequence_,b);
        const bool currentMain=classification==NativeGsAuditDraw::MainDisplayCandidate&&audit_.report().mainDraws!=1u;
        const bool actualMain=currentMain&&nativeGsExperimentalArmed()&&audit_.report().firstViolation==NativeGsAuditViolation::None;
        const bool actualCopy=classification==NativeGsAuditDraw::FinalCopyCandidate&&nativeGsExperimentalArmed()&&audit_.report().firstViolation==NativeGsAuditViolation::None;
        auto waterObs=currentWaterBackendBeforeQuery(backend,b,sequence_,gsExperimentalWaterSkipEnabled()?actualMain:currentMain);
        if(waterObs.stop)fail("current water direct/source proof rejected");
        nativeGsExperimentalRequireHealthy();
        if(nativeGsExperimentalArmed()&&audit_.report().firstViolation!=NativeGsAuditViolation::None){
            descriptor(b);fail("raster dependency");
        }
        if(gsExperimentalWaterSkipEnabled()&&nativeGsExperimentalArmed()){
            using namespace water_current_omit_private;
            if(waterOmit_.spanOpen()){
                if(classification!=NativeGsAuditDraw::Retained||b.state.context.frame.fbp!=315||!waterOmit_.sprite(backend,sequence_,b,scratch_))fail("unexpected raster during current water producer omission");
                ++omitted_;++omittedWater_;return true;
            }
            if(waterObs.bound){
                if(classification!=NativeGsAuditDraw::Retained||b.state.context.frame.fbp!=315||!waterObs.producer)fail("unexpected current water source");
                auto committed=waterTakeRetainedOverwriteCandidate(b,sequence_);
                if(!committed||!waterOmit_.start(backend,*waterObs.bound,waterObs.producer,*committed,b,scratch_,true))fail("current water first source/palette proof rejected");
                nativeScratchReadbackUpdate(scratch_.stale);
                nativeGsExperimentalState.tainted.store(true,std::memory_order_release);
                if(!currentWaterMarkSourceOmitted(waterObs.producer,sequence_))fail("current water source/consumer binding lost after taint");
                ++omitted_;++omittedWater_;const auto& k=waterObs.producer->key;std::fprintf(stderr,"[native-water-experimental-skip] stage=source_omitted serial=%llu frame=%llu root_gen=%llu terrain_gen=%llu root=%x tag=%x hash=%016llx issue=%llu epoch=%llu worker=%llu count=1 target_blocks=1024 stale_after=%zu exact_current=1 omitted_water_total=%llu omitted_total=%llu\n",(unsigned long long)waterObs.bound->armSerial,(unsigned long long)k.frame,(unsigned long long)k.generation,(unsigned long long)waterObs.bound->terrainGeneration,k.root,k.tag,(unsigned long long)k.hash,(unsigned long long)waterObs.producer->issue,(unsigned long long)sequence_,(unsigned long long)waterObs.producer->pairCopy.workerSerial,scratch_.count(),(unsigned long long)omittedWater_,(unsigned long long)omitted_);
                return true;
            }
            bool directOwner=false;
            if(waterObs.consumer){
                if(!waterOmit_.guardConsumer(backend,*waterObs.consumer,b))fail("current water direct consumer lost producer restore/owner");
                directOwner=true;
            }
            if(waterOmit_.everOmitted()&&waterAliasDraw(scratch_.stale&waterTarget(),b,classification,actualMain||actualCopy,directOwner)==AliasResult::RejectUnknown){descriptor(b);fail("unowned alias of omitted water target");}
        }
        if(classification==NativeGsAuditDraw::Retained&&!scratchDrawClean(b)){
            if(gsExperimentalWaterOverwriteEnabled()&&nativeGsExperimentalArmed()&&b.state.context.frame.fbp==315){
                if(auto proof=waterTakeRetainedOverwriteCandidate(b,sequence_)){
                    auto plan=makeWaterOverwritePlan(proof->source,proof->semantic,b,scratch_);
                    if(plan){waterOverwrite_=std::move(plan);waterOverwriteOwner_=backend;waterOverwriteBatch_=&b;waterOverwriteClaimed_=false;return false;}
                }
            }
            descriptor(b);fail("retained raster touches omitted blur scratch");
        }
        if(!nativeGsExperimentalArmed()||classification==NativeGsAuditDraw::Retained)return false;
        // Keep the proven real full color + Z clear on every interval.
        if(classification==NativeGsAuditDraw::MainDisplayCandidate&&audit_.report().mainDraws==1u)return false;
        nativeGsExperimentalState.tainted.store(true,std::memory_order_release);
        ++omitted_;
        if(classification==NativeGsAuditDraw::MainDisplayCandidate)++omittedMain_;
        else ++omittedCopy_;
        return true;
    }
    // Current water private trial hooks. No default-path work.
    bool forceWaterClut(const void* backend,const GSTex0Reg& t){
        if(!gsExperimentalWaterSkipEnabled()||!nativeGsExperimentalArmed())return false;
        std::lock_guard lock(mutex_);if(!ours(backend)||!waterOmit_.spanOpen())return false;
        auto p=water_current_omit_private::currentActualPort(sequence_,2);
        return p&&(p->port==0x130||p->port==0x160)&&waterOmit_.beforeClut(backend,sequence_,t);
    }
    template<class Clut> void waterClutReturned(const void* backend,const GSTex0Reg& t,const Clut& clut){
        if(!gsExperimentalWaterSkipEnabled()||!nativeGsExperimentalArmed())return;
        nativeGsExperimentalRequireHealthy();std::lock_guard lock(mutex_);requireOwner(backend);
        if(!waterOmit_.afterClut(backend,sequence_,t,clut,scratch_))fail("current water actual CLUT rejected");
    }
    void waterParserBegin(const uint8_t* data,uint32_t bytes){
        if(!gsExperimentalWaterSkipEnabled()||!nativeGsExperimentalArmed())return;
        nativeGsExperimentalRequireHealthy();std::lock_guard lock(mutex_);
        if(!waterOmit_.parserBegin(sequence_,data,bytes))fail("foreign parser before exact water restore");
    }
    void waterRegisterWrite(uint32_t address,uint64_t value){
        if(!gsExperimentalWaterSkipEnabled()||!nativeGsExperimentalArmed())return;
        nativeGsExperimentalRequireHealthy();std::lock_guard lock(mutex_);
        if(!waterOmit_.registerWrite(sequence_,address,value))fail("foreign water restore register");
    }
    void waterRegisterReturned()noexcept{
        if(!gsExperimentalWaterSkipEnabled()||!nativeGsExperimentalArmed())return;
        std::lock_guard lock(mutex_);waterOmit_.registerReturned(scratch_);
    }
    // Called immediately on same SubmitImmediate backend after draw().
    // Never use a plan from another command/owner or retain it for fallback.
    std::optional<WaterOverwritePlan> takeWaterOverwrite(const void* backend,const GSPrimitiveBatch& batch){
        nativeGsExperimentalRequireHealthy();if(!gsExperimentalWaterOverwriteEnabled())return {};std::lock_guard lock(mutex_);
        if(!waterOverwrite_)return {};
        if(waterOverwriteClaimed_||!ours(backend)||waterOverwriteOwner_!=backend||waterOverwriteBatch_!=&batch||waterOverwrite_->source.epoch!=sequence_)fail("foreign water overwrite command");
        waterOverwriteClaimed_=true;return waterOverwrite_;
    }
    void completeWaterOverwrite(const void* backend,const GSPrimitiveBatch& batch,const WaterOverwriteGpuCommit& receipt){
        nativeGsExperimentalRequireHealthy();std::lock_guard lock(mutex_);requireOwner(backend);
        const auto old=scratch_.count();if(!waterOverwrite_||!waterOverwriteClaimed_||waterOverwriteOwner_!=backend||waterOverwriteBatch_!=&batch||waterOverwrite_->source.epoch!=sequence_||!releaseWaterOverwrite(scratch_,*waterOverwrite_,receipt))fail("retained water overwrite GPU completion proof lost");
        nativeScratchReadbackUpdate(scratch_.stale);
        const auto released=old-scratch_.count();++waterOverwriteCommits_;waterReleasedTotal_+=released;
        const auto& k=receipt.source.key;
        std::fprintf(stderr,"[native-water-experimental-overwrite] committed frame=%llu generation=%llu hash=0x%016llx root=0x%x tag=0x%x issue=%llu epoch=%llu port=0x%x target_fbp=315 target_blocks=1024 target_pages=32 gpu_barrier=1 no_readback=1 retained_draw=1 ordered_dispatch=1 gpu_complete=0 palette_exact=1 released=%zu remaining=%zu released_total=%llu commits=%llu\n",(unsigned long long)k.frame,(unsigned long long)k.generation,(unsigned long long)k.hash,k.root,k.tag,(unsigned long long)receipt.source.issue,(unsigned long long)sequence_,receipt.source.physicalPort,released,scratch_.count(),(unsigned long long)waterReleasedTotal_,(unsigned long long)waterOverwriteCommits_);
        waterOverwrite_.reset();waterOverwriteOwner_=nullptr;waterOverwriteBatch_=nullptr;waterOverwriteClaimed_=false;
    }
    void clut(const void* backend,const GSTex0Reg& t,const GSTexClutReg& c) {
        nativeGsExperimentalRequireHealthy();if(!enabled())return;std::lock_guard lock(mutex_);
        requireOwner(backend);
        if(gsExperimentalWaterSkipEnabled()&&!waterOmit_.beforeClut(backend,sequence_,t))fail("foreign CLUT during omitted water producer");
        requireNoOpenBlurSpan("foreign CLUT inside omitted blur span");requireNoScratchUpload("CLUT inside pending scratch upload");
        if(!scratchClutClean(t,c)){std::fprintf(stderr,"[native-blur-experimental] scratch dependency CLUT cbp=0x%x cpsm=%u csm=%u cbw=%u cou=%u cov=%u\n",t.cbp,unsigned(t.cpsm),unsigned(t.csm),unsigned(c.cbw),unsigned(c.cou),unsigned(c.cov));fail("retained CLUT touches omitted blur scratch");}
        if(ours(backend)){audit_.auditClut(sequence_,t,c);check("CLUT dependency");}
    }
    void transfer(const void* backend,const GSTransferCommand& c) {
        nativeGsExperimentalRequireHealthy();if(!enabled())return;std::lock_guard lock(mutex_);
        requireOwner(backend);
        requireNoOpenWaterSpan("foreign transfer during omitted water producer");
        requireNoOpenBlurSpan("foreign transfer inside omitted blur span");requireNoScratchUpload("new transfer before pending scratch upload completion");
        if(gsWaterPhysicalTraceEnabled()&&c.direction==2){const auto f=nativeScratchBlocks(c.bitbltbuf.dbp,c.bitbltbuf.dbw,c.bitbltbuf.dpsm,c.trxpos.dsax,c.trxpos.dsay,c.trxreg.rrw,c.trxreg.rrh);if(f.exact)waterPhysicalObserveSourceWrite(f.blocks);else waterPhysicalInvalidateSourceWrites();}
        if(ours(backend)){audit_.auditTransfer(sequence_,c);check("transfer dependency");}
        if(gsExperimentalShortPaletteEnabled()&&shortPalette_.valid&&(c.direction==0||c.direction==2)){
            const auto& d=c.bitbltbuf;const auto& p=c.trxpos;const auto& z=c.trxreg;
            shortPalette_.invalidateWrite(nativeScratchBlocks(d.dbp,d.dbw,d.dpsm,p.dsax,p.dsay,z.rrw,z.rrh));
        }
        if(!scratchTransferClean(c)){
            if(gsExperimentalShortPaletteEnabled()&&nativeGsExperimentalArmed()&&scratchPaletteShape(c)&&scratchPaletteWholePageStale(scratch_.stale)){
                shortPalette_.invalidateAll();shortPalettePending_=++shortPaletteSerial_;return;
            }
            auto s=gsExperimentalBlurScratchReleaseEnabled()?nativeScratchFullUploadShape(c):std::optional<NativeScratchUploadShape>{};
            if(!s||!scratchUpload_.begin(*s,++scratchUploadSerial_,sequence_))rejectScratchTransfer(c);
        }
    }
    std::optional<ScratchPalettePlan> shortPaletteUpload(const void* backend,const GSTransferCommand& c,const uint8_t* data,uint32_t bytes,uint32_t direction,uint32_t copied,uint32_t total,uint32_t x,uint32_t y){
        nativeGsExperimentalRequireHealthy();if(!gsExperimentalShortPaletteEnabled()||!nativeGsExperimentalArmed())return {};std::lock_guard lock(mutex_);requireOwner(backend);
        if(!shortPalettePending_)return {};
        requireNoOpenWaterSpan("foreign palette upload during omitted water producer");
        requireNoOpenBlurSpan("short palette inside omitted blur span");audit_.auditTransfer(sequence_,c);check("short palette dependency");
        const auto& m=gsCapturePacketMetadata;
        auto source=scratchPaletteExactSource(c,shortPalettePending_,sequence_,m.issue,m.path,m.data,m.bytes,m.source,data,bytes);
        if(direction||copied||total!=16||x||y||!source){std::fprintf(stderr,"[native-short-palette] rejected epoch=%llu serial=%llu issue=%llu path=%u bytes=%u direction=%u copied=%u total=%u cursor=%u,%u source_exact=%u\n",(unsigned long long)sequence_,(unsigned long long)shortPalettePending_,(unsigned long long)m.issue,m.path,bytes,direction,copied,total,x,y,unsigned(bool(source)));fail("short palette exact source/cursor rejected");}
        auto plan=scratchPaletteStage(*source,data,bytes,scratch_.stale);if(!plan)fail("short palette stage rejected");return plan;
    }
    void completeShortPalette(const void* backend,const ScratchPalettePlan& p,bool orderedUpload,uint32_t direction,uint32_t copied,uint32_t total){
        nativeGsExperimentalRequireHealthy();std::lock_guard lock(mutex_);requireOwner(backend);
        if(!shortPalettePending_||p.source.serial!=shortPalettePending_||p.source.epoch!=sequence_||!shortPalette_.commit(p,scratch_.stale,orderedUpload,orderedUpload,direction,copied,total))fail("short palette ordered commit proof lost");
        shortPalettePending_=0;++shortPaletteCommits_;const auto& s=p.source;
        std::fprintf(stderr,"[native-short-palette] committed epoch=%llu serial=%llu issue=%llu variant=%u source=0x%x tag=0x%x hash=0x%016llx page=383 block=0x2fe0 words=16 bytes=64 released_blocks=0 remaining=%zu ordered_upload=1 no_readback=1 commits=%llu\n",(unsigned long long)sequence_,(unsigned long long)s.serial,(unsigned long long)s.issue,s.variant,s.address,s.tag,(unsigned long long)s.hash,scratch_.count(),(unsigned long long)shortPaletteCommits_);
    }
    template<class Clut> void completeShortPaletteClut(const void* backend,const GSTex0Reg& t,const GSTexClutReg& c,const Clut& palette){
        if(!gsExperimentalShortPaletteEnabled()||!nativeGsExperimentalArmed()||t.cbp!=0x2fe0)return;nativeGsExperimentalRequireHealthy();std::lock_guard lock(mutex_);requireOwner(backend);
        if(!scratch_.stale[0x2fe0])return;
        if(!shortPalette_.allows(t,c,scratch_.stale)||!shortPalette_.actualPaletteExact(palette))fail("short palette actual CLUT values rejected");
        const auto& s=shortPalette_.source;++shortPaletteLoads_;
        std::fprintf(stderr,"[native-short-palette] clut_loaded epoch=%llu serial=%llu issue=%llu variant=%u tex0=0x%016llx entries=16 palette_exact=1 no_readback=1 loads=%llu\n",(unsigned long long)sequence_,(unsigned long long)s.serial,(unsigned long long)s.issue,s.variant,(unsigned long long)(s.variant==1?0x2005fc051940b000ull:0x2005fc0561413000ull),(unsigned long long)shortPaletteLoads_);
    }
    // A transfer can span the arm boundary. Re-audit before each write.
    // A tainted-block overwrite is only staged for one complete image packet
    // matching the actual BeginTransfer and cursor; no incremental release.
    std::optional<NativeScratchOverwritePlan> upload(const void* backend,const GSTransferCommand& c,const uint8_t* data,uint32_t bytes,uint32_t direction,uint32_t copied,uint32_t total,uint32_t x,uint32_t y) {
        nativeGsExperimentalRequireHealthy();if(!nativeGsExperimentalArmed())return {};std::lock_guard lock(mutex_);
        requireOwner(backend);requireNoOpenWaterSpan("foreign image upload during omitted water producer");requireNoOpenBlurSpan("image upload inside omitted blur span");audit_.auditTransfer(sequence_,c);check("active image upload dependency");
        if(!scratchUpload_.pending()){if(!scratchTransferClean(c))rejectScratchTransfer(c);return {};}
        try{auto plan=scratchUpload_.prepare(c,data,bytes,direction,copied,total,x,y,sequence_);if(!plan){std::fprintf(stderr,"[native-blur-scratch-release-reject] epoch=%llu transaction=%llu bytes=%u expected=%llu direction=%u copied=%u total=%u cursor=%u,%u\n",(unsigned long long)sequence_,(unsigned long long)scratchUpload_.id,bytes,(unsigned long long)scratchUpload_.shape->bytes,direction,copied,total,x,y);fail("scratch upload incomplete or foreign payload");}plan->bindDiscardProof(scratch_.stale);return plan;}
        catch(...){nativeGsExperimentalFail("scratch upload staging failed");throw;}
    }
    void completeScratchUpload(const void* backend,const NativeScratchOverwritePlan& plan,uint32_t direction,uint32_t copied,uint32_t total,bool gpuCommitted){
        nativeGsExperimentalRequireHealthy();std::lock_guard lock(mutex_);requireOwner(backend);
        const auto old=scratch_.count();if(!plan.validDiscardProof()||plan.taintAtPrepare!=scratch_.stale||!scratchUpload_.completed(plan,direction,copied,total,sequence_,gpuCommitted)||!scratch_.release(plan,true))fail("scratch upload completion proof lost");
        shortPalette_.invalidateRestored(plan);nativeScratchReadbackUpdate(scratch_.stale);
        const auto released=old-scratch_.count();scratchReleasedTotal_+=released;scratchUpload_.reset();
        std::fprintf(stderr,"[native-blur-scratch-release] committed epoch=%llu transaction=%llu dbp=0x%x dbw=%u dpsm=%u dst=%u,%u extent=%u,%u bytes=%llu fnv=0x%016llx blocks=%zu released=%zu remaining=%zu released_total=%llu pages=%zu whole_pages=%zu discardable_pages=%zu\n",(unsigned long long)sequence_,(unsigned long long)plan.transaction,plan.shape.base,plan.shape.bw,plan.shape.psm,plan.shape.x,plan.shape.y,plan.shape.w,plan.shape.h,(unsigned long long)plan.shape.bytes,(unsigned long long)plan.payloadFnv,plan.shape.blocks.count(),released,scratch_.count(),(unsigned long long)scratchReleasedTotal_,plan.pages.count(),plan.wholePages.count(),plan.discardablePages.count());
    }
    void read(const void* backend,uint32_t base,uint32_t bw,uint32_t psm,uint32_t x,uint32_t y) {
        nativeGsExperimentalRequireHealthy();if(!enabled())return;std::lock_guard lock(mutex_);
        requireOwner(backend);
        checkBlurDirect(base,bw,psm,x,y);if(ours(backend)){audit_.auditDirectRead(sequence_,base,bw,psm,x,y);check("direct GS read dependency");}
    }
    void write(const void* backend,uint32_t base,uint32_t bw,uint32_t psm,uint32_t x,uint32_t y) {
        nativeGsExperimentalRequireHealthy();if(!enabled())return;std::lock_guard lock(mutex_);
        requireOwner(backend);
        if(gsWaterPhysicalTraceEnabled()){const auto f=nativeScratchBlocks(base,bw,psm,x,y,1,1);if(f.exact)waterPhysicalObserveSourceWrite(f.blocks);else waterPhysicalInvalidateSourceWrites();}
        if(gsExperimentalShortPaletteEnabled()&&shortPalette_.valid)shortPalette_.invalidateWrite(nativeScratchBlocks(base,bw,psm,x,y,1,1));
        checkBlurDirect(base,bw,psm,x,y);if(ours(backend)){audit_.auditDirectWrite(sequence_,base,bw,psm,x,y);check("direct GS write dependency");}
    }
    void sync(const void* backend,GSSyncReason reason) {
        nativeGsExperimentalRequireHealthy();if(!enabled())return;std::lock_guard lock(mutex_);
        requireOwner(backend);if(!ours(backend))return;
        requireNoOpenWaterSpan("foreign sync during omitted water producer");
        requireNoOpenBlurSpan("foreign sync inside omitted blur span");requireNoScratchUpload("sync inside pending scratch upload");
        switch(reason){
        case GSSyncReason::Finish:audit_.auditFinish(sequence_);break;
        case GSSyncReason::Presentation:
            ++hostPresentations_;if(nativeGsExperimentalArmed())fail("legacy host scanout requested");break;
        case GSSyncReason::Reset:
            audit_.auditUnknownAccess(sequence_);check("GS reset requested");complete();owner_=nullptr;break;
        default:audit_.auditUnknownAccess(sequence_);check("unsupported GS sync/read");break;
        }
    }
    void unknown(const void* backend) {
        nativeGsExperimentalRequireHealthy();if(gsWaterPhysicalTraceEnabled())waterPhysicalInvalidateSourceWrites();if(!enabled())return;std::lock_guard lock(mutex_);
        requireOwner(backend);
        requireNoOpenWaterSpan("unknown GS access during omitted water producer");
        shortPalette_.invalidateAll();if(ours(backend)){audit_.auditUnknownAccess(sequence_);check("unknown GS memory access");}
    }
    void reset(const void* backend) {
        nativeGsExperimentalRequireHealthy();if(gsWaterPhysicalTraceEnabled())waterPhysicalInvalidateSourceWrites();if(!enabled())return;std::lock_guard lock(mutex_);
        requireOwner(backend);
        requireNoOpenWaterSpan("GS reset during omitted water producer");
        shortPalette_.invalidateAll();if(ours(backend)){audit_.auditUnknownAccess(sequence_);check("GS reset/backing change");complete();owner_=nullptr;}
    }
    // Destruction must not throw, materialize omitted pixels, or attempt
    // another frame. Existing GPU detach only discards pending backing.
    void detach(const void* backend) noexcept {
        if(!enabled())return;std::lock_guard lock(mutex_);
        if(waterOmit_.spanOpen())nativeGsExperimentalFail("GS detached before water producer restoration");
        if(ours(backend))owner_=nullptr;
    }
};
inline NativeGsSuppressionObserver nativeGsSuppressionObserver;
} // namespace drakengard


#pragma once
// Evidence only. No omissions, VRAM taint clearing, or renderer decisions.
#include "native_water_backend_receipt.h"
#include "native_water_retained_overwrite.h"
#include "native_water_ready_trace.h"
#include "native_water_current_publication.h"
#include "native_water_source_overlap_cache.h"
#include "gs_capture_trace_meta.h"
#include <new>
namespace drakengard {
namespace water_backend_trace_detail {
struct Mapping {WaterDmaStamp stamp{};uint32_t address{};bool exact{};};
inline Mapping map(uint32_t offset,uint32_t bytes)noexcept {
    const auto& c=gsCapturePacketMetadata;Mapping out{};bool found=false;
    auto visit=[&](const auto& s){if(s.offset<=offset&&uint64_t(offset)+bytes<=uint64_t(s.offset)+s.bytes){
        if(found){out={};return false;}found=true;out={s.water,s.source+(offset-s.offset),!s.scratch};}return true;};
    if(c.path==3&&c.source&&!c.source->overflow){for(size_t i=0;i<c.source->count;++i)if(!visit(c.source->spans[i]))return {};}
    else if(c.path==2&&c.waterPath2){for(const auto& s:c.waterPath2->spans)if(!visit(s))return {};}
    return out;
}
// Source writes are tracked across all backend owners, not by the VIF
// parser's TLS. Each verified whole source upload records the current
// revision of its exact 16/4-block range. Any later touching write invalidates
// that receipt (including other owners), and must be replaced exactly.
inline std::array<std::atomic<uint64_t>,4> sourceRevision{};
inline std::atomic<uint64_t> clutRevision{};
inline uint64_t revision(unsigned index)noexcept{return sourceRevision[index].load(std::memory_order_acquire);}
struct PendingUpload {WaterPhysicalKey key{};uint64_t issue{},revision{};const uint8_t* data{};size_t bytes{};uint32_t address{},index{};bool active{};};
struct Observation {
    std::shared_ptr<const WaterPhysicalRecord> record;
    uint64_t copied{};unsigned uploads{},uploadsExact{},sprites{},spritesExact{},restores{},restoresExact{},unknownSprites{},consumers{},consumerShape{},unownedUploads{};
    std::array<WaterInheritedState,7> producer{};
    std::array<WaterInheritedState,8> consumer{};size_t consumerStates{};
    bool mismatch{},producerLogged{};
    std::array<uint64_t,4> completedSource{};PendingUpload pendingUpload{};
    uint64_t clutCommit{},clutIssue{},firstIssue{};bool candidateConsumed{},currentFirstTaken{};
    bool sourceComplete()const noexcept {
        if(pendingUpload.active||uploads!=4||uploadsExact!=4)return false;
        for(unsigned n=0;n<4;++n)if(!completedSource[n]||completedSource[n]!=revision(n))return false;
        return true;
    }
};
// LLVM-MinGW inline nontrivial TLS initialization can produce an unresolved
// initializer across ThinLTO static archives. A single function-local,
// constant-initialized pointer has no dynamic TLS initializer. Allocate
// lazily on the already opt-in observer thread and fail closed on OOM.
inline Observation* observation() noexcept {
    static thread_local Observation* value=nullptr;
    if(!value)value=new(std::nothrow) Observation;
    return value;
}
inline std::atomic<uint32_t> logs{};
inline void note(const char* stage)noexcept {
    auto* state=observation();if(!state)return;auto& o=*state;if(!o.record)return;const auto n=logs.fetch_add(1,std::memory_order_relaxed);if(n>=512)return;
    const auto& k=o.record->key;const bool producer=o.uploads==4&&o.uploadsExact==4&&o.sprites==7&&o.spritesExact==7&&o.restores==8&&o.restoresExact==8&&o.copied==((uint64_t(1)<<WaterCombinedQwc)-1)&&o.record->returnVerified.load(std::memory_order_acquire)&&o.record->uploadChainVerified.load(std::memory_order_acquire)&&!o.mismatch;
    std::fprintf(stderr,"[native-water-physical-backend] stage=%s status=%s frame=%llu root_gen=%llu root=%x tag=%x hash=%016llx cnt_qwc=35 restore_qwc=9 call_tag=%x restore_tag=%x return_verified=%u upload_chain_verified=%u copied_mask=%llx uploads=%u exact=%u blocks=%u unknown_uploads=%u sprites=%u exact_sprites=%u unknown_sprites=%u restore=%u exact_restore=%u consumer_reads=%u shape_matches=%u consumer_ownership=unknown filter=",stage,producer?"producer_exact_consumer_unknown":"partial",(unsigned long long)k.frame,(unsigned long long)k.generation,k.root,k.tag,(unsigned long long)k.hash,o.record->callTag,WaterRestoreTag,unsigned(o.record->returnVerified.load(std::memory_order_acquire)),unsigned(o.record->uploadChainVerified.load(std::memory_order_acquire)),(unsigned long long)o.copied,o.uploads,o.uploadsExact,o.uploadsExact==4?40u:0u,o.unownedUploads,o.sprites,o.spritesExact,o.unknownSprites,o.restores,o.restoresExact,o.consumers,o.consumerShape);
    for(unsigned i=0;i<std::min(o.sprites,7u);++i){auto& a=o.producer[i];std::fprintf(stderr,"%llx/%u/%llx/%llu/%llu/%llu/%llu/%u;",(unsigned long long)a.tex1,unsigned(a.linear),(unsigned long long)a.texa,(unsigned long long)a.scanmsk,(unsigned long long)a.dthe,(unsigned long long)a.colclamp,(unsigned long long)a.fba,unsigned(a.pabe));}
    std::fprintf(stderr," consumer_filter=");for(size_t i=0;i<o.consumerStates;++i){auto& a=o.consumer[i];std::fprintf(stderr,"%llx/%u/%llx;",(unsigned long long)a.tex1,unsigned(a.linear),(unsigned long long)a.clamp);}std::fprintf(stderr,"\n");
}
inline bool select(WaterPhysicalKey k)noexcept {
    if(!k)return false;auto* state=observation();if(!state)return false;auto& observed=*state;if(observed.record&&observed.record->key==k)return true;
    auto r=waterPhysicalLookup(k);if(!r)return false;
    if(observed.record)note("next_generation");observed={};observed.record=std::move(r);return true;
}
}
// After actual parser scope/owner acquisition. Observe immutable copied
// CNT spans before parsing; no raw payload scan to infer generation.
inline void waterPhysicalParserBegin(const uint8_t* data,uint32_t bytes)noexcept {
    if(!gsWaterPhysicalTraceEnabled())return;using namespace water_backend_trace_detail;auto* state=observation();if(!state)return;auto& observed=*state;
    const auto& c=gsCapturePacketMetadata;if(c.data!=data||c.bytes!=bytes)return;
    auto visit=[&](const auto& s){if(!s.water.key||s.scratch||!select(s.water.key))return;
        if(s.water.kind!=2&&s.water.kind!=3)return;auto& o=observed;const bool ret=s.water.kind==3;
        const auto tag=ret?WaterRestoreTag:o.record->key.tag;const auto hash=ret?o.record->restoreHash:o.record->key.hash;
        const uint32_t base=tag+16,extent=ret?WaterRestoreBytes:WaterCntBytes;
        if(s.water.payloadTag!=tag||s.water.payloadHash!=hash||s.source<base||s.source-base>extent||!s.bytes||(s.bytes&15)||(s.source-base)&15||s.bytes>extent-(s.source-base)||s.offset>bytes||s.bytes>bytes-s.offset){o.mismatch=true;return;}
        const uint32_t off=s.source-base;const auto payload=std::span<const uint8_t>(data+s.offset,s.bytes);
        const uint8_t* original=ret?o.record->restore.data():o.record->bytes.data();
        if(!std::equal(payload.begin(),payload.end(),original+off)){o.mismatch=true;return;}
        const uint64_t mask=((uint64_t(1)<<(s.bytes/16))-1)<<((ret?WaterCntQwc:0)+off/16);if(o.copied&mask)o.mismatch=true;else o.copied|=mask;
        if(!off&&c.path==2&&!o.mismatch&&c.waterPath2){
            if(!ret&&s.bytes==WaterCntBytes&&c.bytes==WaterCntBytes){auto authority=nativeWaterReadyParserQuery(o.record->key,c.issue);
                if(gsWaterCurrentConsumerTraceEnabled())nativeWaterCurrentPublish(*o.record,std::move(authority),c.waterPath2->pairCopy,c.issue,{data,bytes});}
            else if(ret&&s.bytes==WaterRestoreBytes&&c.bytes==WaterRestoreBytes)nativeWaterCurrentObserveRestore(*o.record,c.waterPath2->pairCopy,c.issue,{data,bytes});
        }
    };
    if(c.path==3&&c.source&&!c.source->overflow){for(size_t i=0;i<c.source->count;++i)visit(c.source->spans[i]);}
    else if(c.path==2&&c.waterPath2){for(const auto& s:c.waterPath2->spans)visit(s);}

}
// Invalidate on every potentially writing operation, even under another
// backend owner. Unknown footprint conservatively invalidates all regions.
inline void waterPhysicalObserveSourceWrite(const NativeScratchBlocks& touched)noexcept {
    if(!gsExperimentalWaterOverwriteEnabled())return;
    for(unsigned n=0;n<4;++n){const auto& shape=WaterUploadShapes[n];bool overlap=false;
        for(unsigned b=0;b<shape.blocks;++b)overlap|=touched.test(shape.dbp+b);
        if(overlap)water_backend_trace_detail::sourceRevision[n].fetch_add(1,std::memory_order_acq_rel);
    }
}
inline void waterPhysicalInvalidateSourceWrites()noexcept {
    if(!gsExperimentalWaterOverwriteEnabled())return;
    for(auto& n:water_backend_trace_detail::sourceRevision)n.fetch_add(1,std::memory_order_acq_rel);
    water_backend_trace_detail::clutRevision.fetch_add(1,std::memory_order_acq_rel);
}
inline void waterPhysicalApplySourceOverlap(WaterSourceOverlap overlap)noexcept {
    if(overlap.unknown){waterPhysicalInvalidateSourceWrites();return;}
    for(unsigned n=0;n<4;++n)if(overlap.mask&(1u<<n))water_backend_trace_detail::sourceRevision[n].fetch_add(1,std::memory_order_acq_rel);
}
inline void waterPhysicalObserveDrawSourceWrites(const GSPrimitiveBatch& batch)noexcept {
    if(!gsExperimentalWaterOverwriteEnabled())return;const auto& c=batch.state.context;
    if(c.scissor.x1<c.scissor.x0||c.scissor.y1<c.scissor.y0){waterPhysicalInvalidateSourceWrites();return;}
    const uint32_t x=c.scissor.x0,y=c.scissor.y0,w=c.scissor.x1-x+1,h=c.scissor.y1-y+1;
    // Scissor rectangle is a conservative superset of every raster write.
    if(c.frame.fbmsk!=0xffffffffu)waterPhysicalApplySourceOverlap(waterSourceOverlap({c.frame.fbp*32,c.frame.fbw,c.frame.psm,x,y,w,h}));
    if(!c.zbuf.zmask)waterPhysicalApplySourceOverlap(waterSourceOverlap({c.zbuf.zbp*32,c.frame.fbw,c.zbuf.psm|48u,x,y,w,h}));
}
inline void waterPhysicalObserveUpload(const GSTransferCommand& command,const uint8_t* data,size_t bytes,uint32_t copiedPixels)noexcept {
    if(!gsWaterPhysicalTraceEnabled())return;using namespace water_backend_trace_detail;
    if(gsExperimentalWaterOverwriteEnabled()){
        const auto& d=command.bitbltbuf;const auto& p=command.trxpos;const auto& r=command.trxreg;
        waterPhysicalApplySourceOverlap(waterSourceOverlap({d.dbp,d.dbw,d.dpsm,p.dsax,p.dsay,r.rrw,r.rrh}));
    }
    auto* state=observation();if(!state)return;auto& observed=*state;
    const auto dbp=command.bitbltbuf.dbp;bool knownTarget=false;unsigned uploadIndex=0;
    for(unsigned n=0;n<4;++n)if(WaterUploadShapes[n].dbp==dbp){knownTarget=true;uploadIndex=n;break;}if(!knownTarget)return;
    const auto& c=gsCapturePacketMetadata;const auto addr=reinterpret_cast<uintptr_t>(data),begin=reinterpret_cast<uintptr_t>(c.data);
    if(!data||!c.data||addr<begin||addr-begin>c.bytes||bytes>c.bytes-(addr-begin)||bytes>UINT32_MAX){if(observed.record)++observed.unownedUploads;return;}
    const auto m=map(uint32_t(addr-begin),uint32_t(bytes));if(!m.exact||m.stamp.kind!=1||!select(m.stamp.key)){if(observed.record)++observed.unownedUploads;return;}
    auto& o=observed;const bool order=o.uploads==uploadIndex;++o.uploads;
    if(order&&!copiedPixels&&o.record->asset&&waterUploadExact(uploadIndex,command,{data,bytes},*o.record->asset,o.record->receipt.entry.data,m.address,false)){
        ++o.uploadsExact;
        if(gsExperimentalWaterOverwriteEnabled()){
            if(o.pendingUpload.active)o.mismatch=true;
            o.pendingUpload={o.record->key,c.issue,revision(uploadIndex),data,bytes,m.address,uploadIndex,true};
        }
    }else o.mismatch=true;
}
// Called only after actual ordered upload completion, on the same parser
// scope. Queue/CPU fallback status is supplied by the actual backend seam.
inline void waterPhysicalCommitUpload(const GSTransferCommand& command,const uint8_t* data,size_t bytes,uint32_t copiedPixelsBefore,bool committed)noexcept {
    if(!gsExperimentalWaterOverwriteEnabled())return;using namespace water_backend_trace_detail;auto* o=observation();if(!o||!o->pendingUpload.active)return;
    const auto p=o->pendingUpload;o->pendingUpload={};const auto& c=gsCapturePacketMetadata;
    if(!committed||!o->record||p.key!=o->record->key||p.issue!=c.issue||!c.issue||p.data!=data||p.bytes!=bytes||copiedPixelsBefore||!p.revision||p.revision!=revision(p.index)||
       !o->record->asset||!waterUploadExact(p.index,command,{data,bytes},*o->record->asset,o->record->receipt.entry.data,p.address,false)){o->mismatch=true;return;}
    o->completedSource[p.index]=p.revision;
}
// Actual CLD load, not a TEX0 state guess or a cache hit. The first water
// TEX0 is REGLIST port +0xd0 in the verified producer CNT35; CLD1 always loads.
inline void waterPhysicalCommitClut(const GSTex0Reg& tex,const GSTexClutReg&)noexcept {
    if(!gsExperimentalWaterOverwriteEnabled())return;using namespace water_backend_trace_detail;
    const auto rev=clutRevision.fetch_add(1,std::memory_order_acq_rel)+1;
    auto* o=observation();if(!o||!o->record||!o->sourceComplete()||waterPackedTex0(tex)!=0x20057c859930aba0ull)return;
    const auto m=map(gsCurrentGifDataOffset,8);const auto& c=gsCapturePacketMetadata;
    if(c.path==2&&c.issue&&m.exact&&m.stamp.kind==2&&m.stamp.key==o->record->key&&m.address==o->record->key.tag+16+0xd0){o->clutCommit=rev;o->clutIssue=c.issue;}
}
inline void waterPhysicalObserveDraw(const GSPrimitiveBatch& batch)noexcept {
    if(!gsWaterPhysicalTraceEnabled())return;using namespace water_backend_trace_detail;
    waterPhysicalObserveDrawSourceWrites(batch);auto* state=observation();if(!state)return;auto& observed=*state;
    const auto& st=batch.state;const auto& tex=st.context.tex0;
    if(st.prim.tme&&unsigned(tex.psm)==0&&tex.tbp0==0x2760){if(observed.record){++observed.consumers;observed.consumerShape+=waterWorldConsumerState(batch);const auto a=waterInherited(st);bool seen=false;for(size_t i=0;i<observed.consumerStates;++i)seen|=observed.consumer[i]==a;if(!seen&&observed.consumerStates<observed.consumer.size())observed.consumer[observed.consumerStates++]=a;}return;}
    if(st.context.frame.fbp!=315)return;
    const auto m=map(gsCurrentGifDataOffset,8);if(!m.exact||m.stamp.kind!=2||!select(m.stamp.key)){if(observed.record)++observed.unknownSprites;return;}
    auto& o=observed;const auto base=o.record->key.tag+16;const unsigned n=o.sprites++;
    if(n<7)o.producer[n]=waterInherited(st);
    if(m.address>=base&&waterSpriteExact(batch,o.record->receipt.animation,n,m.address-base)){
        ++o.spritesExact;if(!n&&gsExperimentalWaterOverwriteEnabled())o.firstIssue=gsCapturePacketMetadata.issue;
    }else o.mismatch=true;
}
// Actual parser inherited state before first GIF tag, not inferred from
// the later batch. Called in current ordinary diagnostic only.
inline void waterCurrentObserveInheritedBeforeTag(bool prmodecont,uint64_t tex1,uint64_t texa,uint64_t scanmsk,uint64_t dthe,uint64_t colclamp,uint64_t fba,bool pabe)noexcept {
    if(!gsWaterCurrentConsumerTraceEnabled())return;using namespace water_backend_trace_detail;const auto& c=gsCapturePacketMetadata;
    if(c.path!=2||c.bytes!=WaterCntBytes||!c.issue)return;const auto m=map(0,8);
    if(!m.exact||m.stamp.kind!=2||m.address!=m.stamp.key.tag+16)return;auto receipt=waterCurrentProducerReceipt(m.stamp.key);
    if(!receipt||receipt->issue!=c.issue)return;
    const bool exact=prmodecont&&tex1==0x60&&texa==0x8000000000ull&&!scanmsk&&!dthe&&colclamp==1&&!fba&&!pabe;
    receipt->inheritedBeforeTagExact.store(exact,std::memory_order_release);receipt->inheritedBeforeTagSeen.store(true,std::memory_order_release);
    water_current_publication_detail::note("inherited_before_tag",*receipt,exact?"exact":"rejected");
}
// One-shot actual source-owned first producer raster receipt for ordinary
// current-generation consumer diagnostic. Readiness is an independent bit;
// source-exact but late/missing publication is not falsely marked ready.
inline std::shared_ptr<const NativeWaterCurrentProducerReceipt> waterCurrentTakeProducerFirstBatch(const GSPrimitiveBatch& batch)noexcept {
    if(!gsWaterCurrentConsumerTraceEnabled())return {};using namespace water_backend_trace_detail;auto* o=observation();
    if(!o||!o->record||o->currentFirstTaken||o->sprites!=1||o->spritesExact!=1||o->uploads!=4||o->uploadsExact!=4||o->unownedUploads||o->mismatch)return {};
    const auto& c=gsCapturePacketMetadata;const auto m=map(gsCurrentGifDataOffset,8);auto receipt=waterCurrentProducerReceipt(o->record->key);
    if(!receipt||!receipt->sourceExact()||!receipt->inheritedBeforeTagSeen.load(std::memory_order_acquire)||!receipt->inheritedBeforeTagExact.load(std::memory_order_acquire)||c.path!=2||c.issue!=receipt->issue||!m.exact||m.stamp.key!=receipt->key||m.stamp.kind!=2||m.address!=receipt->key.tag+16+WaterSpriteCompletionOffsets[0]||
       !waterSpriteExact(batch,o->record->receipt.animation,0,WaterSpriteCompletionOffsets[0])||!waterOverwriteInheritedExact(batch.state))return {};
    o->currentFirstTaken=true;receipt->firstSeen.store(true,std::memory_order_release);water_current_publication_detail::note("producer_first",*receipt,receipt->gpuReadyBeforeParser()?"exact_gpu_ready":"exact_source_not_ready");return receipt;
}
// One-shot source proof for the retained first actual water raster. Does
// not itself authorize any skip or restore. The caller still proves exact
// non-aliasing full GPU command and successful ordered dispatch.
inline std::optional<WaterOverwriteCandidate> waterTakeRetainedOverwriteCandidate(const GSPrimitiveBatch& batch,uint64_t epoch)noexcept {
    if(!gsExperimentalWaterOverwriteEnabled())return {};using namespace water_backend_trace_detail;
    auto* o=observation();if(!o||!o->record||o->candidateConsumed||o->sprites!=1||o->spritesExact!=1)return {};
    const auto& c=gsCapturePacketMetadata;const auto m=map(gsCurrentGifDataOffset,8);
    if(c.path!=2||!c.issue||c.issue!=o->firstIssue||!m.exact||m.stamp.kind!=2||m.stamp.key!=o->record->key||
       m.address!=o->record->key.tag+16+WaterSpriteCompletionOffsets[0])return {};
    o->candidateConsumed=true;
    const bool full=(o->copied&((uint64_t(1)<<WaterCntQwc)-1))==((uint64_t(1)<<WaterCntQwc)-1);
    const bool source=o->sourceComplete();const bool clut=o->clutCommit&&o->clutCommit==clutRevision.load(std::memory_order_acquire)&&o->clutIssue==c.issue;
    const bool chain=o->record->uploadChainVerified.load(std::memory_order_acquire),ret=o->record->returnVerified.load(std::memory_order_acquire);
    WaterOverwriteSourceProof proof{o->record->key,c.issue,epoch,WaterSpriteCompletionOffsets[0],true,full,chain,ret,source,source,clut};
    if(!proof.valid()||o->mismatch||o->unownedUploads||!waterSpriteExact(batch,o->record->receipt.animation,0,proof.physicalPort)||!waterOverwriteInheritedExact(batch.state)){
        static std::atomic<unsigned> logs{};if(logs.fetch_add(1,std::memory_order_relaxed)<32)std::fprintf(stderr,"[native-water-overwrite-source] status=rejected issue=%llu full=%u chain=%u ret=%u uploads=%u clut=%u mismatch=%u unknown_uploads=%u\n",(unsigned long long)c.issue,unsigned(full),unsigned(chain),unsigned(ret),unsigned(source),unsigned(clut),unsigned(o->mismatch),o->unownedUploads);
        return {};
    }
    return WaterOverwriteCandidate{proof,o->record->receipt};
}
// Actual register dispatch, not preflight parsing or inferred next state.
inline void waterPhysicalObserveRegister(uint32_t address,uint64_t value)noexcept {
    if(!gsWaterPhysicalTraceEnabled())return;using namespace water_backend_trace_detail;auto* state=observation();if(!state)return;auto& observed=*state;
    const auto m=map(gsCurrentGifDataOffset,8);if(!m.exact||m.stamp.kind!=3||!select(m.stamp.key))return;
    auto& o=observed;const uint32_t base=WaterRestoreTag+16;if(m.address<base+16||m.address>=base+WaterRestoreBytes)return;
    const unsigned n=o.restores++;if(waterRestoreWriteExact(n,WaterCntBytes+m.address-base,address,value))++o.restoresExact;else o.mismatch=true;
    if(n==7&&!o.producerLogged){o.producerLogged=true;note("producer_restore");if(o.restoresExact==8&&o.sprites==7&&o.spritesExact==7&&o.uploads==4&&o.uploadsExact==4&&o.copied==((uint64_t(1)<<WaterCombinedQwc)-1)&&!o.mismatch)nativeWaterCurrentRestoreComplete(o.record->key);}
}
} // namespace drakengard

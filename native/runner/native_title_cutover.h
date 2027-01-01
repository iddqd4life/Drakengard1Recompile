#pragma once
// Retires exactly one complete, semantically native-rendered title Path3 DMA
// after GIF arbitration and before calling the old raster/parser callback.
// DMAC transfer/completion/IRQ and arbitration remain the existing engine.
#include "native_title_wire_contract.h"
#include "native_title_source_receipt.h"
#include "native_scene_mode.h"
#include "gs_capture_trace_meta.h"
#include <mutex>
namespace drakengard {
class NativeTitleCutoverReady {
    std::mutex mutex_;std::shared_ptr<const NativeTitleLiveFrame> gpuReady_;
    uint64_t lastRetiredCycle_{};
public:
    void gpuReady(const std::shared_ptr<const NativeTitleLiveFrame>& frame) noexcept {
        if(!gsTitleCutoverEnabled()||!frame||!frame->ui||!nativeTitleLiveMailbox.isCurrent(frame))return;
        std::lock_guard lock(mutex_);if(!gpuReady_||frame->source.cycle>gpuReady_->source.cycle){gpuReady_=frame;static unsigned n=0;if(++n<=256||n%120==0)std::fprintf(stderr,"[native-title-cutover] gpu_ready generation=%llu outer=%llu cycle=%llu sub=%u\n",(unsigned long long)frame->source.generation,(unsigned long long)frame->source.outer,(unsigned long long)frame->source.cycle,unsigned(frame->ui->substate));}
    }
    bool has(const std::shared_ptr<const NativeTitleLiveFrame>& f) noexcept {
        std::lock_guard lock(mutex_);return f&&gpuReady_==f&&f->source.cycle>lastRetiredCycle_&&nativeTitleLiveMailbox.isCurrent(f);
    }
    bool retire(const std::shared_ptr<const NativeTitleLiveFrame>& f) noexcept {
        std::lock_guard lock(mutex_);
        if(!f||gpuReady_!=f||f->source.cycle<=lastRetiredCycle_||!nativeTitleLiveMailbox.isCurrent(f))return false;
        lastRetiredCycle_=f->source.cycle;return true;
    }
};
inline NativeTitleCutoverReady nativeTitleCutoverReady;
inline bool tryRetireNativeTitleDma(unsigned path,const uint8_t* bytes,uint32_t size) noexcept {
    if(!gsTitleCutoverEnabled()||nativeRenderMode()!=NativeRenderMode::Exclusive||path!=3||!bytes||!size)return false;
    const auto& m=gsCapturePacketMetadata;
    if(m.path!=path||m.data!=bytes||m.bytes!=size||!m.issue||!m.source||!m.source->title)return false;
    auto* source=m.source;auto ticket=source->title; // one-shot from exact display/IRQ/MMIO
    auto reject=[&](const char* reason,unsigned code=0){static unsigned n=0;if(++n<=16||n%120==0)std::fprintf(stderr,"[native-title-cutover] reject=%s code=%u generation=%llu cycle=%llu issue=%llu\n",reason,code,(unsigned long long)ticket->key.generation,(unsigned long long)ticket->key.cycle,(unsigned long long)m.issue);return false;};
    if(!ticket->key||!ticket->frame||!ticket->frame->ui||!ticket->arena||source->overflow||source->count>580||source->tadr!=ticket->key.tadr||source->chcr!=0x70000105u)return reject("source");
    const auto& f=ticket->frame;const auto& k=ticket->key;const auto& ui=*f->ui;
    if(f->source.generation!=k.generation||f->source.cycle!=k.cycle||f->source.outer!=k.outer||f->source.root!=k.root||ui.frameId!=k.outer||!coherentNativeTitleUiFrame(ui)||!nativeTitleCutoverReady.has(f))return reject("not_gpuReady_current");
    try{
        std::vector<NativeTitleDmaSpan> spans;spans.reserve(source->count);
        for(size_t i=0;i<source->count;++i){const auto& s=source->spans[i];spans.push_back({s.offset,s.source,s.bytes,s.tag,s.scratch});}
        const auto own=validateNativeTitleDmaOwnership(ui,k.root,k.pack,k.arenaEnd,source->tadr,source->chcr,spans,{bytes,size},*ticket->arena);
        if(!own||own.reservedBegin)return reject("ownership_or_unregpuReady_footer",own.failReason);
        unsigned verts=0;for(const auto& d:ui.ordered->draws)verts+=d.alternateQuad?4u:2u;
        const auto wire=nativeTitleVisualWireContract({bytes,size},unsigned(ui.ordered->draws.size()),verts,unsigned(ui.sprites*2+ui.glyphAttempts-ui.sentinels));
        if(!wire)return reject("visual_wire",wire.reason);
        if(!nativeTitleCutoverReady.retire(f))return reject("stale_or_repeated");
        // Metadata scope is still responsible for source retirement. This
        // only consumes the admitted title ticket and suppresses legacy parser.
        source->title.reset();
        static unsigned n=0;if(++n<=16||n%120==0)std::fprintf(stderr,"[native-title-cutover] retired generation=%llu outer=%llu cycle=%llu sub=%u issue=%llu bytes=%u spans=%zu draws=%u images=%u image_qw=%u total=%u legacy_parser=0\n",(unsigned long long)k.generation,(unsigned long long)k.outer,(unsigned long long)k.cycle,unsigned(ui.substate),(unsigned long long)m.issue,size,own.spans,wire.draws,wire.images,wire.imageQw,n);
        return true;
    }catch(...){return reject("exception");}
}
} // namespace drakengard



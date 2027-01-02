#pragma once
#include "native_render_backend.h"
#include "gs_capture_trace_meta.h"
// Read only the metadata that followed the actual arbiter delivery, not a
// guessed latest EE scene. A micro-VU submit PC is explicitly distinguished
// from an EE DMA write PC. OT/root/frame only when carried by exact token.
namespace drakengard {
inline void hardNativeLegacyIngressSource(const char* stage,unsigned prim,unsigned elements){
#if defined(DRAKENGARD_HARD_NATIVE_GRAPHICS) && DRAKENGARD_HARD_NATIVE_GRAPHICS
 if(hardNativeIngressProvenanceEnabled()){
    const auto& c=gsCapturePacketMetadata;const auto* d=c.issue?c.source:nullptr;const uint32_t offset=gsCurrentGifDataOffset;
    GsDmaAddress address{};NativeOtSourceToken ot{};if(d&&!d->overflow){address=resolveGsDmaAddress(d,offset,1);if(address.known)for(size_t i=0;i<d->count;++i){const auto& s=d->spans[i];if(s.offset<=offset&&uint64_t(offset)<uint64_t(s.offset)+s.bytes&&s.ot){ot=s.ot;break;}}}
    const auto* title=d&&d->title?&d->title->key:nullptr;const bool titleKnown=title&&bool(*title);const auto& kick=c.kick;const bool known=c.issue!=0;
    if(c.issue&&c.path==2u){
        const auto* v=c.hardPath2;const auto* ch=v?v->chain.get():nullptr;
        const auto loc=v?v->address(offset):HardVifSourceAddress{};const auto cmd=ch?ch->address(v->commandOffset,4):HardVifSourceAddress{};
        static std::atomic<uint64_t> vifLogs{};const auto k=vifLogs.fetch_add(1,std::memory_order_relaxed)+1;
        if(k<=32||k%100000==0||gsCaptureTraceEnv("DRAKENGARD_HARD_NATIVE_REQUIRE_NO_GS_PRIMITIVE"))std::fprintf(stderr,"[hard-native-path2-origin] issue=%llu exact_direct=%u vif_transfer=%llu cpu_known=%u ee_pc=%x ee_ra=%x ee_sp=%x tadr=%x chcr=%x command_offset=%u command=%08x command_addr_known=%u command_addr=%x command_tag=%x command_tte=%u payload_offset=%u packet_bytes=%u gif_offset=%u source_addr_known=%u source_addr=%x tag=%x scratch=%u tte=%u\n",(unsigned long long)c.issue,unsigned(v!=nullptr),(unsigned long long)(ch?ch->serial:0),unsigned(ch&&ch->cpu.known),ch&&ch->cpu.known?ch->cpu.pc:0,ch&&ch->cpu.known?ch->cpu.ra:0,ch&&ch->cpu.known?ch->cpu.sp:0,ch?ch->tadr:0,ch?ch->chcr:0,v?v->commandOffset:0,v?v->code:0,unsigned(cmd.known),cmd.physical,cmd.tag,unsigned(cmd.tte),v?v->payloadOffset:0,v?v->bytes:0,offset,unsigned(loc.known),loc.physical,loc.tag,unsigned(loc.scratch),unsigned(loc.tte));
    }
    static std::atomic<uint64_t> count{};const auto n=count.fetch_add(1,std::memory_order_relaxed)+1;
    if(n<=32||n%100000==0||gsCaptureTraceEnv("DRAKENGARD_HARD_NATIVE_REQUIRE_NO_GS_PRIMITIVE"))std::fprintf(stderr,"[hard-native-ingress-source] stage=%s prim=%u elements=%u issue_known=%u issue=%llu path=%u offset=%u dma_known=%u tadr=%x dma_addr_known=%u source_addr=%x tag=%x scratch=%u ee_pc_known=%u ee_pc=%x ee_ra=%x vu_known=%u vu_submit_pc=%x vu_addr=%x vu_issue_cycle=%llu terrain_token=%llu ot_known=%u ot_frame=%llu ot_gen=%llu ot_root=%x title_ticket=%u title_outer=%llu title_gen=%llu title_root=%x\n",stage,prim,elements,unsigned(known),(unsigned long long)c.issue,c.path,offset,unsigned(d!=nullptr),d?d->tadr:0,unsigned(address.known),address.address,address.tag,unsigned(address.scratch),unsigned(d&&d->cpu.known),d&&d->cpu.known?d->cpu.pc:0,d&&d->cpu.known?d->cpu.ra:0,unsigned(kick.known),kick.known?kick.submitPc:0,kick.known?kick.vuAddress:0,(unsigned long long)(kick.known?kick.issueCycle:0),(unsigned long long)kick.terrainPath1Token,unsigned(bool(ot)),(unsigned long long)ot.frame,(unsigned long long)ot.generation,ot.root,unsigned(titleKnown),(unsigned long long)(titleKnown?title->outer:0),(unsigned long long)(titleKnown?title->generation:0),titleKnown?title->root:0);
 }
#endif
 hardNativeLegacyIngress(stage,prim,elements);
}
}

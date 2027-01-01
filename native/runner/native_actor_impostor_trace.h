#pragma once
#include "native_actor_impostor_plan.h"
#include "native_actor_impostor_early_audit.h"
#include "native_actor_impostor_consumer_direct.h"
#include "native_scene_mode.h"
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <span>
namespace drakengard {
inline bool nativeActorImpostorEnabled() noexcept {
    static const bool enabled=[] {const auto* v=std::getenv("DRAKENGARD_NATIVE_ACTOR_IMPOSTOR");return v&&v[0]=='1'&&v[1]=='\0';}();return enabled;
}
inline NativeActorImpostorCollector nativeActorImpostorCollector;
// All guest reads are bounded and immediately copied. No pointer in output.
inline bool nativeActorImpostorRead(const uint8_t* ram,size_t bytes,uint32_t address,void* out,size_t count) noexcept {
    if(!ram||address>bytes||count>bytes-address)return false;
    std::memcpy(out,ram+address,count);return true;
}
inline void nativeActorImpostorProducerHook(uint64_t id,uint32_t slot,uint32_t width,uint32_t height) noexcept {
    if(!nativeActorImpostorEnabled()||!id)return;
    auto& c=nativeActorImpostorCollector;
    try {const bool ok=c.producer(id,slot,width,height);if(nativeSceneVerboseCapture())std::fprintf(stderr,"[native-impostor-producer] frame=%llu slot=%u size=%ux%u ok=%u\n",(unsigned long long)id,slot,width,height,unsigned(ok));}
    catch(...){c.invalidate(id);}
}
inline void nativeActorImpostorProducer256Hook(uint64_t id,uint32_t slot,uint32_t width,uint32_t height) noexcept {
    if(!nativeActorImpostorEnabled()||!id)return;
    try {nativeActorImpostorCollector.producer256(id,slot,width,height,0x19e214u);}
    catch(...){nativeActorImpostorCollector.invalidate(id);}
}
inline void nativeActorImpostor192ProducerHook(uint64_t id,uint32_t caller,uint32_t slot,uint32_t width,uint32_t height)noexcept{
 if(!nativeActorImpostorEnabled()||!id||(width!=192&&height!=192))return;try{const bool ok=nativeActorImpostorCollector.producer192(id,slot,width,height,caller);static unsigned n{};if(n++<24)std::fprintf(stderr,"[native-impostor192-producer] frame=%llu caller=%x slot=%u size=%u,%u ok=%u\n",(unsigned long long)id,caller,slot,width,height,unsigned(ok));}catch(...){nativeActorImpostorCollector.invalidate(id);}
}
// Only exact original state-only terminal stores feed this proof. A later
// original or native consumer invalidates empty admission through calls/tail.
inline void nativeActorImpostor192UnusedTailHook(uint64_t id,const uint8_t* ram,size_t bytes,uint32_t tableAddress,uint32_t expectedTail,bool final)noexcept{
    if(!nativeActorImpostorEnabled()||!id||tableAddress<0x4f9258u||tableAddress>=0x4f94f0u||(tableAddress&3u))return;
    const uint32_t slot=(tableAddress-0x4f9258u)/4u;if(slot<17||!(slot&1))return;
    uint32_t root{},tail{};std::array<uint64_t,2> tag{};
    if(!nativeActorImpostorRead(ram,bytes,0x4f9250u,&root,4)||!nativeActorImpostorRead(ram,bytes,tableAddress,&tail,4)||!root||!tail||(tail&15u)||(!final&&tail!=expectedTail)||!nativeActorImpostorRead(ram,bytes,tail,tag.data(),sizeof(tag)))return;
    if(final)nativeActorImpostorCollector.unused192Finish(id,slot,root,tail,tag);
    else nativeActorImpostorCollector.unused192Baseline(id,slot,root,tail,tag);
}
inline void nativeActorImpostor192UnusedFinishHook(uint64_t id,const uint8_t* ram,size_t bytes)noexcept{
    if(!nativeActorImpostorEnabled()||!id)return;
    for(uint32_t slot=17;slot<142;slot+=2)nativeActorImpostor192UnusedTailHook(id,ram,bytes,0x4f9258u+slot*4,0,true);
}
inline bool nativeActorImpostor192KnownCaller(uint32_t caller){return caller==0x1cfee4u||caller==0x1cfd1cu;}
inline void nativeActorImpostor192Hook(uint64_t id,const uint8_t* ram,size_t bytes,uint32_t pc,uint32_t sp,uint32_t caller,std::span<const uint32_t,32> g,bool taken=false)noexcept{
 if(!nativeActorImpostorEnabled()||!id)return;auto& c=nativeActorImpostorCollector;uint32_t slot{},mode{};if(pc==0x290760u){if(g[4]!=192||g[5]!=192)return;if(!nativeActorImpostorRead(ram,bytes,sp,&slot,4)||!nativeActorImpostorRead(ram,bytes,sp+8,&mode,4)){c.invalidate(id);return;}try{const bool ok=c.consumer192Begin(id,slot,g[11],caller,mode);static unsigned n{};if(n++<24)std::fprintf(stderr,"[native-impostor192-begin] frame=%llu caller=%x slot=%u a=%u mode=%u ok=%u\n",(unsigned long long)id,caller,slot,g[11],mode,unsigned(ok));}catch(...){c.invalidate(id);}return;}
 if(!nativeActorImpostor192KnownCaller(caller))return;
 if(!nativeActorImpostorRead(ram,bytes,sp+0x80,&slot,4)){c.invalidate(id);return;}
 try{if(pc==0x290b84u){std::array<uint32_t,5> w{};if(!nativeActorImpostorRead(ram,bytes,sp+0x10,w.data(),sizeof(w))){c.invalidate(id);return;}const bool ok=c.consumer192Draw(id,slot,int32_t(w[0]),int32_t(g[30]),int32_t(g[16]),int32_t(g[7]),g[17],g[11],w[2],w[4],g[21],g[23],int32_t(g[22])*16,int32_t(g[20])*16);static unsigned n{};if(n++<32)std::fprintf(stderr,"[native-impostor192-sprite] frame=%llu slot=%u center=%d,%d half=%d,%d depth=%u fog=%u alpha=%u ok=%u\n",(unsigned long long)id,slot,int32_t(w[0]),int32_t(g[30]),int32_t(g[16]),int32_t(g[7]),g[17],g[11],g[23],unsigned(ok));}
 else if(pc==0x290d64u)c.consumer192End(id,slot);else if(taken)c.consumer192Clip(id,slot);}catch(...){c.invalidate(id);}
}
inline void nativeActorImpostorSourceHook(uint64_t id,const uint8_t* ram,size_t bytes,uint32_t fbp,uint32_t width,uint32_t height,uint32_t nearWord,uint32_t farWord,uint32_t slot,uint32_t caller) noexcept {
    if(!nativeActorImpostorEnabled()||!id)return;
    auto& c=nativeActorImpostorCollector;c.observeSource(id,fbp,width,height,nearWord,farWord,slot,caller);if(fbp!=320)return;
    try {
        // Same live field camera RGB proven by terrain fog capture. Original
        // offscreen setup changes near/far but not this scene color.
        std::array<uint32_t,3> rgb{};
        if(caller!=0x28fea4u||!nativeActorImpostorRead(ram,bytes,0x484f70u,rgb.data(),sizeof(rgb))||rgb[0]>255||rgb[1]>255||rgb[2]>255){c.invalidate(id,NativeActorImpostorReject::SourceHook);return;}
        const uint32_t fog=0x01000000u|rgb[0]|(rgb[1]<<8u)|(rgb[2]<<16u);
        const bool ok=c.sourceSetup(id,fbp,width,height,nearWord,farWord,slot,fog);
        if(nativeSceneVerboseCapture())std::fprintf(stderr,"[native-impostor-source] frame=%llu fbp=%u slot=%u size=%ux%u near=%08x far=%08x fog=%06x caller=%x ok=%u\n",(unsigned long long)id,fbp,slot,width,height,nearWord,farWord,fog&0xffffffu,caller,unsigned(ok));
    }catch(...){c.invalidate(id);}
}
inline bool nativeActorImpostorTextureHook(NativeActorImpostorCollector& c,uint64_t frameId,const uint8_t* ram,size_t ramSize,uint32_t tex0Address,uint32_t caller) noexcept {
    try {
        uint64_t tex0{};if(!nativeActorImpostorRead(ram,ramSize,tex0Address,&tex0,sizeof(tex0))){c.invalidate(frameId,NativeActorImpostorReject::TextureRead);return false;}
        nativeImpostorEarlyAuditTexture(frameId,caller,tex0);
        c.observeTextureRaw(frameId,tex0);
        if(tex0==nativeActorImpostorTexture&&caller!=0x19ea84u){c.invalidate(frameId,NativeActorImpostorReject::TextureCaller);return false;}
        if(tex0==nativeActorImpostorTexture256&&caller!=0x19e69cu&&caller!=0x19e4b0u){c.invalidate(frameId,NativeActorImpostorReject::TextureCaller);return false;}
        c.texture(frameId,tex0);return true;
    }catch(...){c.invalidate(frameId);return false;}
}
inline bool nativeActorImpostorSpriteHook(NativeActorImpostorCollector& c,uint64_t frameId,const uint8_t* ram,size_t ramSize,uint32_t sp,
    int32_t fp,int32_t s6,int32_t s1,int32_t s5,int32_t s2,int32_t s7,int32_t t6,uint32_t s3,uint32_t s4,uint32_t caller) noexcept {
    try {
        // Guest stack fields r,g,b at +0x10,+0x14,+0x18 and projected depth at +0x20.
        std::array<uint32_t,5> w{};if(sp>ramSize||ramSize-sp<0x24u||sp>0xffffffdbu||!nativeActorImpostorRead(ram,ramSize,sp+0x10,w.data(),sizeof(w))){c.invalidate(frameId,NativeActorImpostorReject::SpriteRead);return false;}
        uint32_t slot{};
        if(sp>ramSize||ramSize-sp<0x8cu||sp>0xffffff73u||!nativeActorImpostorRead(ram,ramSize,sp+0x88,&slot,sizeof(slot))){c.invalidate(frameId,NativeActorImpostorReject::SpriteRead);return false;}
        const bool hadVariant=c.rejectStats().hasVariantArgs;
        const NativeActorImpostorArgs source{fp,s6,s1,s5,s2,s7,t6,w[4],s3,w[0],w[1],w[2],s4,slot};
        nativeImpostorEarlyAuditLate(frameId,caller,sp,source);
        c.sprite(frameId,source);
        if(!hadVariant&&c.rejectStats().hasVariantArgs){
            // Sample the observed, still unsupported variant independently of
            // the ordinary reject log cap, which may have been exhausted.
            static unsigned reports=0;
            if(reports<16){
                ++reports;const auto& x=c.rejectStats();const auto& a=x.firstVariantArgs;
                std::fprintf(stderr,"[native-impostor-variant256] frame=%llu tex0=%llx caller=%x slot=%u center=%d,%d size=%dx%d tile=%d count=%d sourceH=%d z=%u fog=%u rgba=%u,%u,%u,%u setup_slot=%u setup_size=%ux%u producer_slot=%u producer_size=%ux%u\n",
                    (unsigned long long)frameId,(unsigned long long)nativeActorImpostorTexture256,caller,a.queueSlot,a.centerX,a.centerY,a.width,a.height,a.tileWidth,a.tiles,a.textureHeight,a.depth,a.fog,a.r,a.g,a.b,a.a,x.sourceSlot,x.sourceWidth,x.sourceHeight,x.producerSlot,x.producerWidth,x.producerHeight);
            }
        }
        if(caller==0x19ea84u&&nativeSceneVerboseCapture())std::fprintf(stderr,"[native-impostor-sprite] frame=%llu slot=%u center=%d,%d size=%dx%d tile=%d count=%d sourceH=%d z=%u fog=%u rgba=%u,%u,%u,%u\n",(unsigned long long)frameId,slot,fp,s6,s1,s5,s2,t6,s7,w[4],s3,w[0],w[1],w[2],s4);
        return true;
    }catch(...){c.invalidate(frameId);return false;}
}
// Passive diagnostics at exact original alpha/clip gates; never change
// eligibility or fabricate a sprite. 19EF64 skips the call on alpha==0.
inline void nativeActorImpostorAlphaGateHook(uint64_t id,const uint8_t* ram,size_t bytes,uint32_t gp,uint32_t alpha) noexcept {
    if(!nativeActorImpostorEnabled()||!id)return;uint32_t index{};
    if(gp!=0x572c70u||!nativeActorImpostorRead(ram,bytes,0x570538u,&index,sizeof(index))||index>73u){nativeActorImpostorCollector.observeAlpha(id,UINT32_MAX,alpha);return;}
    nativeActorImpostorCollector.observeAlpha(id,17u+2u*index,alpha);
}
inline void nativeActorImpostorClipGateHook(uint64_t id,uint32_t caller,uint32_t kind,bool taken,uint32_t raw,const uint8_t* ram,size_t bytes,uint32_t sp) noexcept {
    if(!nativeActorImpostorEnabled()||!id||caller!=0x19ea84u||!taken)return;
    auto& c=nativeActorImpostorCollector;c.observeClip(id,kind,raw);
    // Pre-texture branches 29001c, 2900ac and 2900b8 exit
    // directly to the epilogue. Bind actual incoming alpha/OT slot.
    if(kind!=0&&kind!=2&&kind!=3)return;uint32_t alpha{},slot{};
    if(sp>bytes||bytes-sp<0x8cu||sp>0xffffff73u||!nativeActorImpostorRead(ram,bytes,sp+0x80,&alpha,4)||!nativeActorImpostorRead(ram,bytes,sp+0x88,&slot,4)){c.invalidate(id,NativeActorImpostorReject::SpriteRead);return;}
    const bool ok=c.clipped(id,slot,alpha,raw,kind);
    static unsigned clippedReports=0;if(clippedReports++<64||nativeSceneVerboseCapture())std::fprintf(stderr,"[native-impostor-clipped] frame=%llu slot=%u alpha=%u raw=%u verified=%u\n",(unsigned long long)id,slot,alpha,raw,unsigned(ok));
}
inline void nativeActorImpostorLogReject(uint64_t id,const NativeActorImpostorRejectStats& x) noexcept {
    std::fprintf(stderr,"[native-impostor-reason] frame=%llu reason=%u producer=%u slot=%u size=%ux%u setup=%u fbp=%u slot=%u size=%ux%u near=%08x far=%08x caller=%x fog=%06x source_ok=%u textures=%u/%u last_tex0=%llx pending=%u sprites=%u/%u pairs=%u alpha_gate=%u zero=%u nonzero=%u min=%u max=%u foreign=%u alpha_slot=%u clip=%u,%u,%u,%u,%u clip_raw=%x,%x,%x,%x,%x actor_slots=%u/%u bad_consumer=%u\n",
        (unsigned long long)id,unsigned(x.reason),x.producerCalls,x.producerSlot,x.producerWidth,x.producerHeight,x.setupCalls,x.sourceFbp,x.sourceSlot,x.sourceWidth,x.sourceHeight,x.sourceNear,x.sourceFar,x.sourceCaller,x.sourceFog&0xffffffu,unsigned(x.hasSourceSetup),x.matchedTextures,x.textureCalls,(unsigned long long)x.lastTex0,unsigned(x.pendingTexture),x.matchedSprites,x.spriteCalls,x.acceptedPairs,x.alphaGateCalls,x.alphaZero,x.alphaNonzero,x.alphaMin,x.alphaMax,x.alphaForeign,x.lastAlphaSlot,x.clipTaken[0],x.clipTaken[1],x.clipTaken[2],x.clipTaken[3],x.clipTaken[4],x.clipLastValue[0],x.clipLastValue[1],x.clipLastValue[2],x.clipLastValue[3],x.clipLastValue[4],x.actorPrimary,x.actorSecondary,x.consumerSlot);
    if(x.hasBadArgs){const auto& a=x.firstBadArgs;std::fprintf(stderr,"[native-impostor-bad-sprite] frame=%llu mask=%x slot=%u center=%d,%d size=%dx%d tile=%d count=%d sourceH=%d z=%u fog=%u rgba=%u,%u,%u,%u\n",(unsigned long long)id,x.spriteRejectMask,a.queueSlot,a.centerX,a.centerY,a.width,a.height,a.tileWidth,a.tiles,a.textureHeight,a.depth,a.fog,a.r,a.g,a.b,a.a);}
}
inline bool finishNativeActorImpostorCapture(std::shared_ptr<const NativeActorSceneFrame> actors,std::shared_ptr<const NativeActorImpostorFrame>& out) noexcept {
    out.reset();if(!nativeActorImpostorEnabled())return true;
    if(!actors||!actors->frameId)return false;const uint64_t id=actors->frameId;
    auto& c=nativeActorImpostorCollector;
    try{
        const size_t sources=actors->draws.size()-nativeActorWorldDrawCount(*actors);
        if(!sources){const bool ok=c.finishEmpty(id);if(!ok){static unsigned emptyRejected=0;if(emptyRejected++<32||nativeSceneVerboseCapture()){std::fprintf(stderr,"[native-impostor-scene] frame=%llu rejected-empty=1\n",(unsigned long long)id);nativeActorImpostorLogReject(id,c.rejectStats());}}return ok;}
        auto value=c.end(id,actors);if(!value){static unsigned rejected=0;if(rejected++<32||nativeSceneVerboseCapture()){std::fprintf(stderr,"[native-impostor-scene] frame=%llu sources=%zu rejected=1\n",(unsigned long long)id,sources);nativeActorImpostorLogReject(id,c.rejectStats());}return false;}
        out=std::make_shared<const NativeActorImpostorFrame>(std::move(*value));
        static unsigned published=0;if(published++<32||nativeSceneVerboseCapture())std::fprintf(stderr,"[native-impostor-scene] frame=%llu sources=%zu slot=%u/%u sprites=%zu fog=%06x published=1\n",(unsigned long long)id,sources,out->sourcePrimarySlot,out->sourceSecondarySlot,out->sprites.size(),out->fogPacked&0xffffffu);
        static unsigned multiPublished=0;if(out->groups.size()>1&&(multiPublished++<32||nativeSceneVerboseCapture()))for(const auto& g:out->groups)std::fprintf(stderr,"[native-impostor-group] frame=%llu sources=%zu actor_ordinal=%u source_slot=%u consumer_slot=%u sprites=%u alpha_nonzero=%u clipped=%u fog=%06x published=1\n",(unsigned long long)id,out->groups.size(),g.sourceOrdinal,g.primarySlot,g.secondarySlot,g.spriteCount,g.nonzeroCalls,g.clippedCalls,g.fogPacked&0xffffffu);
        static unsigned emptyPublished=0;for(const auto& g:out->groups)if(!g.spriteCount&&(emptyPublished++<64||nativeSceneVerboseCapture()))std::fprintf(stderr,"[native-impostor-empty-group] frame=%llu source_slot=%u consumer_slot=%u nonzero=%u clipped=%u published=1\n",(unsigned long long)id,g.primarySlot,g.secondarySlot,g.nonzeroCalls,g.clippedCalls);
        static unsigned unusedPublished=0;for(const auto& g:out->groups)if(g.unused192&&(unusedPublished++<64||nativeSceneVerboseCapture()))std::fprintf(stderr,"[native-impostor192-unused] frame=%llu source_slot=%u consumer_slot=%u source=207d20 tail_unchanged=1 calls=0 published=1\n",(unsigned long long)id,g.primarySlot,g.secondarySlot);
        return true;
    }catch(...){c.invalidate(id);return false;}
}
}

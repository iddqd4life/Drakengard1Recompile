#pragma once
#include "native_actor_impostor_early_audit.h"
#include "native_scene_mode.h"
namespace drakengard {
// Repeat-only 128 consumer. Actual first legacy consumer owns a real old
// terminal. Keep that compact terminal and the idle builder untouched;
// never reserve bytes for a native semantic pair.
inline bool nativeImpostorConsumerDirectEnabled()noexcept {
#if defined(DRAKENGARD_HARD_NATIVE_GRAPHICS) && DRAKENGARD_HARD_NATIVE_GRAPHICS
    static const bool enabled=[](){const auto on=[](const char* n){const char* v=std::getenv(n);return v&&v[0]=='1'&&!v[1];};return on("DRAKENGARD_NATIVE_IMPOSTOR_CONSUMER_DIRECT")&&on("DRAKENGARD_NATIVE_ACTOR_IMPOSTOR")&&on("DRAKENGARD_NATIVE_ACTOR_OFFSCREEN_DIRECT")&&on("DRAKENGARD_NATIVE_ACTOR_DIRECT")&&on("DRAKENGARD_NATIVE_WORLD_OT")&&on("DRAKENGARD_NATIVE_ACTOR_FAST_PLAN");}();return enabled&&nativeRenderExclusive();
#else
    return false;
#endif
}
inline bool nativeImpostorCompactIdle128(const NativeImpostorEarlyAuditValue& v)noexcept {
    if(v.width!=128||v.caller!=0x19ea84u||v.tex!=nativeActorImpostorTexture||v.args.queueSlot<17||v.args.queueSlot>=142||!(v.args.queueSlot&1)||v.root<0x10000u||v.root>=0x2000000u||((v.root|v.cursor|v.tail)&15u)||v.cursor< v.root+164*16u+224u||v.cursor>=0x2000000u||v.tail!=v.cursor-16u)return false;
    if(v.builder[0]!=v.cursor-224u||v.builder[1]!=v.cursor||v.builder[2]!=v.tail||v.builder[3]!=UINT32_MAX||v.builder[4]!=1u)return false;
    for(size_t i=5;i<v.builder.size();++i)if(v.builder[i])return false;
    return true;
}
inline bool tryNativeImpostorConsumerDirect(NativeActorImpostorCollector& c,uint64_t id,const uint8_t* ram,size_t bytes,std::span<const uint32_t,32> g)noexcept {
    if(!nativeImpostorConsumerDirectEnabled()||!ram||bytes!=0x2000000u||g[31]!=0x19ea84u||g[28]!=0x572c70u||g[29]>UINT32_MAX-0xb8u)return false;
    const std::span<const uint8_t> r(ram,bytes);uint64_t owner{};
    if(!nativeImpostorEarlyAuditRead(r,g[29]+0xb0u,owner)||owner!=0x19ef8cu)return false;
    auto v=deriveNativeImpostorEarlyAudit(id,r,g);if(!v||!nativeImpostorCompactIdle128(*v)||!c.direct128Repeat(id,v->args,v->root,v->cursor,v->tail))return false;
    std::fprintf(stderr,"[native-impostor-consumer-direct] frame=%llu source=2900f8 caller=19ea84 owner=19ef8c slot=%u size=128 alpha=%u root=%x cursor=%x tail=%x legacy_packets=0 allocator_advance=0 builder_unchanged=1\n",(unsigned long long)id,v->args.queueSlot,v->args.a,v->root,v->cursor,v->tail);return true;
}
inline void noteNativeImpostorLegacy128Closed(NativeActorImpostorCollector& c,uint64_t id,const uint8_t* ram,size_t bytes,uint32_t sp,uint32_t caller)noexcept {
    if(!nativeImpostorConsumerDirectEnabled()||!id||!ram||bytes!=0x2000000u||caller!=0x19ea84u||sp>UINT32_MAX-0xb8u)return;
    const std::span<const uint8_t> r(ram,bytes);uint64_t owner{};NativeImpostorEarlyAuditValue v{};v.width=128;v.caller=caller;v.tex=nativeActorImpostorTexture;
    if(!nativeImpostorEarlyAuditRead(r,sp+0xb0u,owner)||owner!=0x19ef8cu||!nativeImpostorEarlyAuditRead(r,sp+0x88u,v.args.queueSlot)||v.args.queueSlot<17||v.args.queueSlot>=142||!(v.args.queueSlot&1)||!nativeImpostorEarlyAuditRead(r,0x4f9250u,v.root)||!nativeImpostorEarlyAuditRead(r,0x4f9254u,v.cursor)||!nativeImpostorEarlyAuditRead(r,0x4f9258u+v.args.queueSlot*4u,v.tail)||!nativeImpostorEarlyAuditRead(r,0x4f94f0u,v.builder)||!nativeImpostorCompactIdle128(v))return;
    c.noteLegacy128Closed(id,v.args.queueSlot,v.root,v.cursor,v.tail);
}
}

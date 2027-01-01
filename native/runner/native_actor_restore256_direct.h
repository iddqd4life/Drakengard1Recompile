#pragma once
#include "native_actor_impostor_trace.h"
#include "native_actor_scene_bridge.h"
#include <bit>
#include <cmath>
#include <cstring>
namespace drakengard {
// Source-specific dead hardware setup inside 19de80's 256 impostor scope.
// This helper does NOT recreate VU state or emulate a completed transaction.
// Original CPU camera/fog prefix has executed at 2a08a0..2a0974; original
// callee-saved restore and return at 2a0a4c..2a0a58 still execute.
inline bool nativeActorRestore256DirectEnabled()noexcept{static const bool on=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_ACTOR_RESTORE256_DIRECT");return v&&v[0]=='1'&&v[1]=='\0';}();return on&&nativeRenderExclusive()&&nativeActorImpostorEnabled();}
inline bool nativeActorRestore256CpuPrefix(std::span<const uint8_t> ram,uint32_t sp,uint32_t ra,uint32_t gp,uint32_t s4,uint32_t s7,float nearValue,float farValue)noexcept {
    if(ra!=0x19e24cu||gp!=0x572c70u||sp<0x10000u||(sp&15u)||s4<0x10000u||(s4&15u)||uint64_t(sp)+0x2100u!=s7||
       !std::isfinite(nearValue)||!std::isfinite(farValue)||nearValue<0.f||farValue<=nearValue)return false;
    // Parent 19de80 stores its camera in SP+20b0; child stack is 0x50 below.
    // Both 28fedc calls load matrix from that RAM and point from s4 RAM.
    if(!nativeMaterialRangeFits(sp,0x2150u,ram.size())||!nativeMaterialRangeFits(s4,64u,ram.size())||!nativeMaterialRangeFits(s7,64u,ram.size())||
       !nativeMaterialRangeFits(0x4f6ec0u,64u,ram.size())||!nativeMaterialRangeFits(0x4f8fd0u,8u,ram.size())||!nativeMaterialRangeFits(gp-0x1360u,16u,ram.size()))return false;
    if(nativeMaterialU64(ram,sp+0x48u)!=ra||std::memcmp(ram.data()+s4,ram.data()+0x4f6ec0u,64u))return false;
    // The original fog CPU outputs are independently consumed by original
    // composite functions; preserve them, never copy or synthesize VU state.
    return nativeMaterialU32(ram,0x4f8fd0u)==nativeMaterialU32(ram,gp-0x1360u)&&nativeMaterialU32(ram,0x4f8fd4u)==nativeMaterialU32(ram,gp-0x1354u);
}
inline bool nativeActorRestore256Direct(uint64_t frame,const uint8_t* mem,uint32_t sp,uint32_t ra,uint32_t gp,uint32_t s4,uint32_t s7,float nearValue,float farValue)noexcept {
    if(!nativeActorRestore256DirectEnabled()||!frame||!mem||!nativeActorRestore256CpuPrefix({mem,0x2000000u},sp,ra,gp,s4,s7,nearValue,farValue))return false;
    const auto slot=nativeActorImpostorCollector.source256RestoreSlot(frame);if(!slot)return false;
    const auto actor=nativeActorSceneBridge.stats();if(nativeActorSceneBridge.activeFrame()!=frame||actor.frameId!=frame||!actor.attempted||actor.captured!=actor.attempted||actor.rejectedCount())return false;
    static thread_local uint64_t previous{},total{},distinct{};++total;
    if(previous!=frame){previous=frame;++distinct;if(distinct<=8u||distinct%60u==0u)std::fprintf(stderr,"[native-actor-vif0-restore-omitted] frame=%llu source=2a08a0 caller=19e24c slot=%u size=256 cpu_ram_preserved=1 vu_writes=0 vif0_dma=0 reset=19e69c count=%llu\n",(unsigned long long)frame,*slot,(unsigned long long)total);}
    return true;
}
} // namespace drakengard

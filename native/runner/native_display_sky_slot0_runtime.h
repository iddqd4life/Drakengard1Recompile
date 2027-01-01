#pragma once
#include "native_display_sky_slot0.h"
#include "native_game_render_trace.h"
#include "runtime/ps2_memory.h"
namespace drakengard {
inline bool nativeDisplaySkyPacketDirectEnabled()noexcept {
    static const bool on=[](){const auto* p=std::getenv("DRAKENGARD_NATIVE_SKY_PACKET_DIRECT");return p&&p[0]=='1'&&!p[1];}();
    return on&&nativeRenderExclusive()&&nativeSkyRuntimeAssetsEnabled();
}
struct NativeDisplaySkyRoot {uint64_t generation{};uint32_t object{},root{};};
inline thread_local NativeDisplaySkyRoot nativeDisplaySkyRoot;
// 27f4f8 writes the next CDraTaskVSync source root on the original EE owner;
// initializer 284df4 is a foreign display root and invalidates admission.
inline void noteNativeDisplaySkyRoot(const uint8_t* mem,uint32_t pc,uint32_t object)noexcept {
    if(!nativeDisplaySkyPacketDirectEnabled())return;auto& state=nativeDisplaySkyRoot;
    ++state.generation;state.object=state.root=0;
    if(!mem||pc!=0x27f4f8u||object<0x10000u||object>0x2000000u-0x1a0u||(object&3u))return;
    const auto ram=std::span<const uint8_t>(mem,0x2000000u);
    if(nativeHudU32(ram,object+0x120u)!=0x53e148u)return;
    const auto root=nativeHudU32(ram,0x4f9250u);
    if(root<0x10000u||(root&15u)||root>0x2000000u-164u*16u)return;
    state.object=object;state.root=root;
}
inline bool tryNativeDisplaySkySlot0(const uint8_t* mem,const NativeDisplaySkyLeafSource& source)noexcept {
    if(!nativeDisplaySkyPacketDirectEnabled())return false;
    const auto frame=nativeGameRenderFrameCaptureId();const auto current=nativeDisplaySkyRoot;
    const NativeDisplayKey key{current.generation,frame,current.root,current.object};const auto* scratch=ps2GetScratchpadHostPtr();
    if(mem&&scratch&&key){const auto r=prepareNativeDisplaySkyLeaf(key,frame,source,{mem,0x2000000u},{scratch,0x4000u},nativeSkyLiveSlot);
        if(r&&submitNativeDisplaySkyLeaf(*r,key,frame,nativeSkySceneCollector)){
            static uint64_t count{};++count;if(count<=8||count%120==0)std::fprintf(stderr,"[native-sky-slot0-direct] frame=%llu generation=%llu root=%x object=%x slot=0 source=22d344 legacy_packets=0 secondary_gate=%u occurrence=%llu\n",
                (unsigned long long)frame,(unsigned long long)key.generation,key.root,key.object,unsigned(r->secondarySkyGate),(unsigned long long)count);
            return true;
        }
    }
    // Not admitted: preserve the prior source implementation during scoped
    // migration, never report cutover or synthesize missing native records.
    static uint64_t rejected{};if(++rejected<=8||rejected%120==0)std::fprintf(stderr,"[native-sky-slot0-reject] frame=%llu generation=%llu root=%x object=%x slot=%u pc=%x occurrence=%llu\n",
        (unsigned long long)frame,(unsigned long long)key.generation,key.root,key.object,source.slot,source.pc,(unsigned long long)rejected);
    return false;
}
}

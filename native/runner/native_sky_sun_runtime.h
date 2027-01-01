#pragma once
#include "native_sky_sun.h"
#include "native_display_sky_slot0_runtime.h"
namespace drakengard {
inline NativeDisplayKey nativeSkySunKey()noexcept{const auto k=nativeDisplaySkyRoot;return {k.generation,nativeGameRenderFrameCaptureId(),k.root,k.object};}
inline void noteNativeSkySunGate(const uint8_t* mem,uint32_t pc,uint32_t sp,uint32_t gp)noexcept{
    if(!nativeSkySunEnabled()||!nativeGameRenderFrameCaptureId())return;const auto k=nativeSkySunKey();
    const auto ram=mem?std::span<const uint8_t>(mem,0x2000000u):std::span<const uint8_t>{};bool wanted=false;
    if(pc!=0x22da64u||!nativeSkySunOwner(k,ram)||sp<0x10000u||(sp&15u)||!nativeHudRange(sp,16,ram.size())||nativeHudU64(ram,sp+8u)!=0x1a0050u||!nativeSkySunMapGate(ram,gp,wanted)||!nativeSkySunCollector.expect(k,wanted))nativeSkySunCollector.reject();
}
inline void noteNativeSkySunCulled(const uint8_t* mem,const NativeSkySunSource& s)noexcept{
    if(!nativeSkySunEnabled()||!nativeGameRenderFrameCaptureId()||!s.projectionResult)return;const auto k=nativeSkySunKey();const auto ram=mem?std::span<const uint8_t>(mem,0x2000000u):std::span<const uint8_t>{};
    if(s.pc!=0x22d8e8u||!nativeSkySunOwner(k,ram)||!nativeSkySunCaller(s,ram)||!nativeSkySunCollector.cull(k)){nativeSkySunCollector.reject();return;}
    static uint64_t n{};if(++n<=8||n%120==0)std::fprintf(stderr,"[native-sky-sun-cull] frame=%llu root=%x source=22d8e8 mask=%x\n",(unsigned long long)k.frame,k.root,s.projectionResult);
}
inline bool tryNativeSkySunDirect(const uint8_t* mem,const NativeSkySunSource& source)noexcept{
    if(!nativeSkySunEnabled()||!nativeGameRenderFrameCaptureId())return false;const auto k=nativeSkySunKey();const auto* scratch=ps2GetScratchpadHostPtr();
    if(mem&&scratch){auto f=prepareNativeSkySun(k,source,{mem,0x2000000u},{scratch,0x4000u},nativeSkySunLiveSlot);
        if(f&&nativeSkySunCollector.capture(std::move(*f))){static uint64_t n{};if(++n<=8||n%120==0)std::fprintf(stderr,"[native-sky-sun-direct] frame=%llu gen=%llu root=%x source=22d8f8 quads=2 id=%016llx legacy_packets=0\n",(unsigned long long)k.frame,(unsigned long long)k.generation,k.root,(unsigned long long)nativeSunContent);return true;}}
    nativeSkySunCollector.reject();static uint64_t n{};if(++n<=8||n%120==0)std::fprintf(stderr,"[native-sky-sun-reject] frame=%llu gen=%llu root=%x pc=%x projection=%x\n",(unsigned long long)k.frame,(unsigned long long)k.generation,k.root,source.pc,source.projectionResult);return false;
}
}

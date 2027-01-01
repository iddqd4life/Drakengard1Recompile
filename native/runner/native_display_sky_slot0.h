#pragma once
// Private exact source leaf: CDraTaskVSync first range, slot0 sky ring only.
// This does not certify the whole interval; other sky/effect producers remain.
#include "native_display_transaction_completion.h"
#include "native_sky_trace.h"
namespace drakengard {
struct NativeDisplaySkyLeafSource {
    uint32_t pc{},sp{},gp{},camera{},mapParams{},alpha{},slot{};
};
struct NativeDisplaySkyLeafReceipt {
    NativeDisplayKey owner;
    NativeSkyInput input;
    std::shared_ptr<const NativeSkyAsset> asset;
    bool secondarySkyGate{};
    static constexpr uint32_t sourceEntry=0x22d278u,skipBegin=0x22d344u,skipEnd=0x22d3e4u,slot=0u;
};
// Called on the original owning EE thread at 22d344, after original camera math
// and branch 22d330/33c have executed, BEFORE any sky packet/link allocation.
// Source args are the live s0/s1/s4/s5, GP and SP. No guest register changes.
inline std::optional<NativeDisplaySkyLeafReceipt> prepareNativeDisplaySkyLeaf(
    const NativeDisplayKey& key,uint64_t primaryFrame,const NativeDisplaySkyLeafSource& s,
    std::span<const uint8_t> ram,std::span<const uint8_t> scratch,NativeSkyLiveSlot& live)noexcept {
    if(!key||primaryFrame!=key.frame||s.pc!=0x22d344u||s.slot!=0||s.alpha>128||
       ram.size()!=0x2000000u||scratch.size()!=0x4000u||s.sp<0x10000u||(s.sp&15u)||
       !nativeHudRange(s.sp,0x40,ram.size())||s.gp<0x4770u||
       !nativeHudRange(s.gp-0x218cu,4,ram.size())||!nativeHudRange(s.gp-0x18ecu,4,ram.size())||
       nativeHudU64(ram,s.sp+0x30u)!=0x22da64u||
       nativeHudU32(ram,key.object+0x120u)!=0x53e148u||nativeHudU32(ram,0x4f9250u)!=key.root||
       !nativeHudRange(s.mapParams,0xc0,ram.size())||s.mapParams!=nativeHudU32(ram,s.gp-0x218cu)||
       s.camera!=nativeHudU32(ram,s.gp-0x18ecu)||!(nativeHudU32(ram,s.mapParams+0xb0u)&0x20u)||
       !nativeHudU32(ram,0x466cd8u))return {};
    auto asset=live.selected(ram);if(!asset||!nativeSkyTextureLayout(*asset))return {};
    // Existing semantic camera importer expects an argument-register view,
    // not the old packet. Populate only its explicit original leaf arguments.
    std::array<uint32_t,32> args{};args[5]=0x70000000u;args[7]=s.alpha;args[28]=s.gp;args[31]=0x22d370u;
    NativeSkyInput input;
    if(!captureNativeSkyInput(ram,scratch,args,input))return {};
    if(!(input.clip[2]>0.f)||!(input.clip[3]>0.f))return {};
    const bool secondary=(nativeHudU32(ram,s.mapParams+0xb0u)&0x10u)&&nativeHudU32(ram,0x466cf4u);
    return NativeDisplaySkyLeafReceipt{key,input,std::move(asset),secondary};
}
// Caller may jump to original 22d3e4 epilogue ONLY after success and ownership
// of this exact producer has been established by the current source root ledger.
// The positive receipt is not a six-range or slot0 complete authorization;
// secondarySkyGate explicitly reports a distinct unconverted sky producer.
inline bool submitNativeDisplaySkyLeaf(const NativeDisplaySkyLeafReceipt& r,
        const NativeDisplayKey& current,uint64_t primaryFrame,NativeSkySceneCollector& collector)noexcept {
    return r.owner==current&&primaryFrame==current.frame&&r.asset&&collector.capture(current.frame,r.input,r.asset);
}
}

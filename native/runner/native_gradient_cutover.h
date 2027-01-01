#pragma once
#include "native_field_gradient.h"
#include "native_scene_mode.h"
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>

namespace drakengard {
// The original producer is a pure 10x4 graphics operation. A private full
// reference run confirmed 40*176 bytes reserved and only known control
// locations written outside its local stack and old draw packet storage.
// Leave the physical slot untouched so the retired draw bytes are never
// linked into the mixed old chain. Reserve the prior span only until the
// remaining legacy allocator users have migrated.
struct NativeGradientRetirePlan {
    uint64_t frame{};
    uint32_t object{},root{},cursor{},end{},oldTail{};
    int32_t finalAlphaStep{};
};
inline constexpr uint32_t NativeGradientLegacyReservation=40*176;
inline bool nativeGradientDirectEnabled() noexcept {
    static const bool requested=[] {
        const char* v=std::getenv("DRAKENGARD_NATIVE_GRADIENT_DIRECT");
        return v&&v[0]=='1'&&v[1]=='\0';
    }();
    return requested&&nativeRenderExclusive();
}
inline std::optional<NativeGradientRetirePlan> prepareNativeGradientRetirement(
        std::span<const uint8_t> ram,uint64_t frame,uint32_t pc,uint32_t caller,
        uint32_t object,uint32_t enabled,uint32_t gp) noexcept {
    if(!frame||pc!=0x269608u||caller!=0x19ffe4u||object!=0x486910u||
       enabled!=1||gp!=0x572c70u||ram.size()<0x570554u||!(ram[0x570550]&4u))return {};
    NativeFieldGradientInput input;NativeFieldGradientQuads quads;
    if(!captureNativeFieldGradient(ram,pc,object,enabled,input)||!buildNativeFieldGradient(input,quads))return {};
    auto u32=[&](uint32_t a)noexcept{
        return uint32_t(ram[a])|uint32_t(ram[a+1])<<8|uint32_t(ram[a+2])<<16|uint32_t(ram[a+3])<<24;
    };
    const uint32_t root=u32(0x4f9250),cursor=u32(0x4f9254),oldTail=u32(0x4f94b8);
    const uint64_t rootEnd=uint64_t(root)+164u*16u,end=uint64_t(cursor)+NativeGradientLegacyReservation;
    if(!root||(root&15u)||(cursor&15u)||rootEnd>ram.size()||cursor<rootEnd||
       end>ram.size()||end>UINT32_MAX||oldTail!=uint64_t(root)+152u*16u)return {};
    // Actual graphics arenas must not overlap object or global scratch.
    auto overlaps=[&](uint32_t a,uint32_t size)noexcept{return root<uint64_t(a)+size&&a<end;};
    if(overlaps(object,0x68)||overlaps(0x4f9250,0x2d4)||overlaps(0x570550,4))return {};
    return NativeGradientRetirePlan{frame,object,root,cursor,uint32_t(end),oldTail,(input.lower[3]-input.upper[3])/4};
}
template<class Write32,class Write64>
void commitNativeGradientRetirement(const NativeGradientRetirePlan& p,Write32&& w32,Write64&& w64) {
    // Match original final common renderer scratch values. No tag/packet
    // writes to the retired arena or the existing physical OT tail.
    w32(p.object,0x4f94f0u);
    w32(0x4f94f0u,p.end-176u);
    w32(0x4f94f4u,p.end);
    w32(0x4f94f8u,p.end-16u);
    w32(0x4f94fcu,UINT32_MAX);
    w32(0x4f9500u,1u);
    w32(0x4f9510u,0u);
    w64(0x4f9518u,0u);
    w32(0x4f9520u,0u);
    w32(0x4f9254u,p.end);
}
}

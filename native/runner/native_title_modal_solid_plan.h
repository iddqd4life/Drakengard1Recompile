#pragma once
// PRIVATE CANDIDATE. Direct source plan, not a legacy primitive/packet receipt.
// No source cut is authorized by this type or by these static shape checks.
#include "native_display_authored_environment.h"
#include "native_title_modal_glyph_range.h"
#include <atomic>
#include <cstdlib>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
namespace drakengard {
inline bool nativeTitleModalSolidSourceRequested()noexcept{static const bool on=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_CARD_SOLID_CUT");return v&&v[0]=='1'&&!v[1];}();return on;}
inline bool nativeTitleModalSolidBootConflict()noexcept{static const bool boot=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_BOOT_ENV_CUT");return v&&v[0]=='1'&&!v[1];}();return nativeTitleModalSolidSourceRequested()&&boot;}
namespace native_title_modal_solid_detail{inline std::atomic<bool> rasterReady{false};}
inline bool nativeTitleModalSolidSourceGpuReady()noexcept{return nativeTitleModalSolidSourceRequested()&&!nativeTitleModalSolidBootConflict()&&nativeTitleModalGlyphSourceGpuReady()&&native_title_modal_solid_detail::rasterReady.load(std::memory_order_acquire);}
struct NativeTitleModalSolidGpuPlan {
    uint64_t frame{};
    uint32_t caller{},updateLink{},updateMode{},object{},slot{},width{},height{};
    uint32_t yBits{},innerYBits{},mode1{},mode2{};
    std::array<uint32_t,4> color{};
    std::array<uint32_t,3> edge{};
    NativeEnvRasterGlobal global{};
    NativeEnvContext context{};
    uint32_t terminalReturn{}; // actual closing updater V0/T7; source transaction owns proof
};
inline bool nativeTitleModalSolidRawYValid(uint32_t bits)noexcept{
    // Bounded positive float bits (+0/-0). Validation only; GPU derives
    // coordinates through original bounded CVT.W.S truncation.
    return bits<=std::bit_cast<uint32_t>(240.f)||bits==0x80000000u;
}
inline bool nativeTitleModalSolidGpuPlanValid(const NativeTitleModalSolidGpuPlan& p)noexcept{
    const auto& g=p.global;const auto& c=p.context;const auto& t=c.target;const auto& z=c.test;const auto& v=c.clip;
    constexpr uint32_t y144=std::bit_cast<uint32_t>(144.f),y168=std::bit_cast<uint32_t>(168.f),y228=std::bit_cast<uint32_t>(228.f),y240=std::bit_cast<uint32_t>(240.f);
    const uint32_t alpha=p.color[3];
    const bool opening=p.updateMode==0u&&p.updateLink==0x2c1650u&&p.mode2==0u&&p.mode1<=2u&&
        (p.mode1!=1u||alpha>=102u)&&(p.mode1!=2u||(p.yBits==y144&&p.innerYBits>y168&&alpha==102u));
    // Run935 closing link2C166C witnessed original C43=0 and C42=2.
    // Original fn2C152C keeps C42 unchanged, moves inner to240 (C43=1),
    // outer to228 (C43=3), then decrements alpha by16 to zero (C43=2).
    // Source transaction authenticates original V0/T7; run938 actual closing
    // C43=2 next update returns1, owner store observed separately. No fake draw.
    const bool closing=p.updateMode==1u&&p.updateLink==0x2c166cu&&p.mode1==2u&&(
        (p.mode2==0u&&p.yBits==y144&&p.innerYBits>y168&&p.innerYBits<y240&&alpha==102u)||
        (p.mode2==1u&&p.yBits>=y144&&p.yBits<y228&&p.innerYBits==y240&&alpha>=102u&&alpha<=128u)||
        (p.mode2==3u&&p.yBits==y228&&p.innerYBits==y240&&alpha>=16u&&alpha<=128u&&!(alpha&15u))||
        (p.mode2==2u&&p.yBits==y228&&p.innerYBits==y240&&alpha==0u));
    if(!p.frame||p.caller!=0x2eefdc||(!opening&&!closing)||p.terminalReturn>1u||(p.terminalReturn&&(!closing||p.mode2!=2u))||p.object!=0x4f9630u||p.slot!=158u||p.width!=640u||p.height!=480u||
       !nativeTitleModalSolidRawYValid(p.yBits)||!nativeTitleModalSolidRawYValid(p.innerYBits)||p.color[0]!=40u||p.color[1]!=30u||p.color[2]!=20u||alpha>128u||p.edge!=std::array<uint32_t,3>{170,108,70})return false;
    // Inherited authored context. Original leaf overwrites ALPHA_2 and TEST_2
    // to the fixed typed RGB-only equation; no legacy hardware state read.
    return !g.perPixelBlend&&!g.dither&&g.clampColor&&g.usePrimitiveAttrs&&!g.scanMask&&
        c.context==1u&&!c.forceAlphaHigh&&t.colorBase==80u&&t.depthBase==230u&&t.rowBlocks==10u&&t.colorFormat==0u&&t.depthFormat==10u&&!t.colorWriteMask&&!t.depthWriteDisabled&&
        !z.alphaTest&&!z.alphaCompare&&!z.alphaReference&&!z.alphaFail&&!z.destAlphaTest&&!z.destAlphaHigh&&z.depthTest&&z.depthCompare==2u&&
        v.x0==0u&&v.x1==639u&&v.y0==0u&&v.y1==479u&&v.originXq4==27648u&&v.originYq4==28928u;
}
inline std::optional<NativeTitleModalSolidGpuPlan> readNativeTitleModalSolidGpuPlan(std::span<const uint8_t> ram,uint64_t frame,uint32_t caller,uint32_t updateLink,uint32_t updateMode,uint32_t object,uint32_t slot,uint32_t terminalReturn=0u)noexcept{
    const auto a=readNativeEnvAuthoredState(ram,0x4f57d0u);
    if(!a||object!=0x4f9630u||!a->clearEnabled||a->clearRgba[3]!=128u||a->clearQ!=0x3f800000u)return {};
    constexpr uint32_t m=0x4f57d0u;
    if(nativeEnvWord(ram,m+0x1038)!=80u||nativeEnvWord(ram,m+0x103c)!=0u||nativeEnvWord(ram,m+0x1050)!=230u||nativeEnvWord(ram,m+0x1054)!=0x3au||
       nativeEnvWord(ram,m+0x1048)!=27648u||nativeEnvWord(ram,m+0x104c)!=28928u)return {};
    auto h=[&](uint32_t off){uint16_t w{};std::memcpy(&w,ram.data()+object+off,2);return uint32_t(w);};
    NativeTitleModalSolidGpuPlan p{frame,caller,updateLink,updateMode,object,slot,a->drawWidth,a->drawHeight,
        nativeEnvWord(ram,object+0xc48),nativeEnvWord(ram,object+0xc54),ram[object+0xc42],ram[object+0xc43],
        {h(0xc58),h(0xc5a),h(0xc5c),h(0xc64)},{h(0xc5e),h(0xc60),h(0xc62)},a->drawGlobal,a->draw1,terminalReturn};
    if(!nativeTitleModalSolidGpuPlanValid(p))return {};
    if(p.mode1==2u&&(nativeEnvWord(ram,object+0xc50)!=0x43100000u||nativeEnvWord(ram,object+0xc4c)!=0x404ec4ecu))return {};
    return p;
}
}

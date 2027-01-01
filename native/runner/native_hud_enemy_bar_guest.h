#pragma once
#include "native_hud_rect.h"
#include <optional>
#include <cstdlib>

namespace drakengard {
struct NativeHudEnemyBarTraceData {
    uint32_t record{},listIndex{},alpha{};
    int32_t x16{},y16{},projectedZ16{},projectedW16{};
    int32_t maxHp{},currentHp{},colorClass{},enemyClass{},totalWidth{},halfWidth{},filledWidth{};
};
// Original fn_2B0CE8 at 0x2b10f4: this code is reached only after original
// camera clipping and fill-width checks. s3 has not yet been reduced by s2
// (that happens in the later branch delay slot at 0x2b1104). No packet read.
inline bool decodeNativeHudEnemyBarTrace(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr,NativeHudEnemyBarTraceData& out) noexcept {
    NativeHudEnemyBarTraceData d{};d.record=gpr[17];d.listIndex=gpr[21];d.totalWidth=int32_t(gpr[4]);d.halfWidth=int32_t(gpr[18]);d.filledWidth=int32_t(gpr[19]);
    const uint64_t sp=gpr[29],vec=sp+0x90;
    if(d.record<0x10000||!nativeHudRange(d.record,0x1c,ram.size())||vec>SIZE_MAX||!nativeHudRange(size_t(vec),16,ram.size())){out=d;return false;}
    const auto fixedX=int64_t(int32_t(nativeHudU32(ram,size_t(vec))))-0x6c00,fixedY=int64_t(int32_t(nativeHudU32(ram,size_t(vec)+4)))-0x7100;
    if(fixedX<INT32_MIN||fixedX>INT32_MAX||fixedY<INT32_MIN||fixedY>INT32_MAX){out=d;return false;}
    d.x16=int32_t(fixedX);d.y16=int32_t(fixedY);d.projectedZ16=int32_t(nativeHudU32(ram,size_t(vec)+8));d.projectedW16=int32_t(nativeHudU32(ram,size_t(vec)+12));
    d.maxHp=int16_t(nativeHudU16(ram,d.record+0x10));d.currentHp=int16_t(nativeHudU16(ram,d.record+0x12));d.colorClass=int16_t(nativeHudU16(ram,d.record+0x14));d.enemyClass=int16_t(nativeHudU16(ram,d.record+0x16));d.alpha=nativeHudU32(ram,d.record+0x18);
    out=d;return d.maxHp>0&&d.currentHp>0&&(d.totalWidth==32||d.totalWidth==48)&&d.halfWidth==d.totalWidth/2&&d.filledWidth>0&&d.filledWidth<=d.totalWidth;
}
// Four common untextured bar quads are generated in 2B12F0..2B1654.
// This receipt joins the original accepted 2B10F4 source with the branch
// target or exact class>=2 marker return, never inferring missing sprites.
inline bool nativeEnemyBarSolidDirectEnabled()noexcept{static bool enabled=[](){auto*v=std::getenv("DRAKENGARD_NATIVE_ENEMYBAR_SOLIDS_DIRECT");return v&&v[0]=='1'&&!v[1];}();return enabled;}
struct NativeEnemyBarSolidReceipt {
 uint64_t frame{};uint32_t sp{},record{},index{},half{},fill{},enemyClass{};size_t hudAttempted{},hudCaptured{},glyphAttempted{};bool markerAccepted{};
 static std::optional<NativeEnemyBarSolidReceipt> prepare(uint64_t f,std::span<const uint8_t>b,std::span<const uint32_t,32>g,size_t ha,size_t hc,size_t ga)noexcept{
  NativeHudEnemyBarTraceData d{};const auto sp=g[29];if(!f||g[16]!=0x4f94f0u||!nativeHudRange(sp,0xf0,b.size())||nativeHudU64(b,sp+0xe8u)!=0x2b727cu||!decodeNativeHudEnemyBarTrace(b,g,d)||d.enemyClass<0||d.enemyClass>3||d.listIndex>=g[22]||g[22]>128||ha!=hc)return {};
  return NativeEnemyBarSolidReceipt{f,sp,d.record,d.listIndex,uint32_t(d.halfWidth),uint32_t(d.filledWidth),uint32_t(d.enemyClass),ha,hc,ga,false};
 }
 bool matches(uint64_t f,std::span<const uint8_t>b,std::span<const uint32_t,32>g,size_t ha,size_t hc,size_t ga)const noexcept{
  const size_t marker=enemyClass>=2?1u:0u;return frame&&f==frame&&g[16]==0x4f94f0u&&g[29]==sp&&g[17]==record&&g[21]==index&&g[18]==half&&g[19]==fill-half&&nativeHudRange(sp,0xf0,b.size())&&nativeHudU64(b,sp+0xe8u)==0x2b727cu&&nativeHudRange(record,0x1c,b.size())&&nativeHudU16(b,record+0x16u)==enemyClass&&ha==hudAttempted+marker&&hc==hudCaptured+marker&&ga==glyphAttempted&&markerAccepted==bool(marker);
 }
};
} // namespace drakengard

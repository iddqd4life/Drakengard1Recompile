#pragma once
#include "native_hud_enemy_bar_guest.h"
#include "native_game_render_trace.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <set>

namespace drakengard {
inline bool nativeHudEnemyBarRegularTraceEnabled() noexcept {
    static const bool enabled=[] {const char* v=std::getenv("DRAKENGARD_NATIVE_ENEMY_BAR_TRACE");return v&&v[0]=='1'&&v[1]=='\0';}();return enabled;
}
inline bool nativeHudEnemyBarTraceEnabled() noexcept{return nativeHudEnemyBarRegularTraceEnabled()||nativeGameRenderFrameCaptureId()!=0;}
inline void traceNativeHudEnemyBar(const uint8_t* rdram,std::span<const uint32_t,32> gpr) noexcept {
    if(!rdram||!nativeHudEnemyBarTraceEnabled())return;
    try{
        const uint64_t frame=nativeGameRenderFrameCaptureId();
        if(frame){nativeFieldSceneCapture.enemyBar(rdram,gpr);if(!nativeSceneVerboseCapture())return;}
        NativeHudEnemyBarTraceData d{};const bool valid=decodeNativeHudEnemyBarTrace(std::span<const uint8_t>(rdram,0x2000000),gpr,d);
        static std::mutex mutex;static uint64_t active=0,ordinal=0;static unsigned ordinary=0;static std::set<std::array<uint32_t,7>> seen;
        std::lock_guard lock(mutex);if(frame&&frame!=active){active=frame;ordinal=0;}
        uint64_t order=0;
        if(frame){order=ordinal++;if(order>=2048){if(order==2048)std::fprintf(stderr,"[native-enemy-bar-trace] frame=%llu limit=2048 incomplete=1\n",static_cast<unsigned long long>(frame));return;}}
        else{if(ordinary>=256||!seen.insert({d.record,d.listIndex,uint32_t(d.currentHp),uint32_t(d.totalWidth),uint32_t(d.enemyClass),d.alpha,unsigned(valid)}).second)return;order=ordinary++;}
        std::fprintf(stderr,"[native-enemy-bar-trace] frame=%llu ordinal=%llu valid=%u pc=2b10f4 caller=%x record=%x list=%u screen16=%d,%d z16=%d w16=%d hp=%d/%d widths=%d,%d,%d colorClass=%d enemyClass=%d alpha=%u\n",
            static_cast<unsigned long long>(frame),static_cast<unsigned long long>(order),unsigned(valid),gpr[31],d.record,d.listIndex,d.x16,d.y16,d.projectedZ16,d.projectedW16,
            d.currentHp,d.maxHp,d.totalWidth,d.halfWidth,d.filledWidth,d.colorClass,d.enemyClass,d.alpha);
    }catch(...){/* Optional metadata only; preserve original game logic. */}
}
} // namespace drakengard

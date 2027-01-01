#pragma once
#include "native_actor_draw_descriptor.h"
#include "native_game_render_trace.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <set>

namespace drakengard {
// Diagnostic only: discover live actor families without copying game assets or
// retaining guest RAM. Native scene IDs will be assigned by the scene owner.
inline void traceNativeActorDraw(const uint8_t* rdram, const NativeActorDrawHook& state) {
    static const bool enabled = [] {
        const auto* value = std::getenv("DRAKENGARD_NATIVE_ACTOR_TRACE");
        return value && value[0]=='1' && value[1]=='\0';
    }();
    if (!enabled || !rdram || (nativeSceneContinuousEnabled()&&!nativeSceneVerboseCapture())) return;
    try {
        NativeActorDrawDescriptor d{};
        const bool valid=decodeNativeActorDraw(std::span<const uint8_t>(rdram,0x2000000),state,d);
        static std::mutex mutex;
        static std::set<std::array<uint32_t,8>> seen;
        static std::set<std::array<uint32_t,5>> rejected;
        static uint64_t captureFrame{};
        static size_t captureOrdinal{};
        std::lock_guard lock(mutex);
        if(const auto capture=nativeSceneVerboseCapture()?nativeGameRenderFrameCaptureId():0) {
            if(capture!=captureFrame){captureFrame=capture;captureOrdinal=0;}
            const auto ordinal=captureOrdinal++;
            if(ordinal<8192) std::fprintf(stderr,"[native-actor-capture] frame=%llu ordinal=%zu valid=%u caller=%x resource=%x bank_offset=%x selector=%u group=%u/%u mesh=%x flags=%x pose=%x archive=%x light=%x color=%x\n",(unsigned long long)capture,ordinal,unsigned(valid),d.caller,state.resource,d.bankOffset,d.selectedIndex,d.groupIndex,d.groupCount,d.mesh,d.meshFlags,d.pose,d.textureArchive,d.lightMatrix,d.colorMatrix);
            else if(ordinal==8192) std::fprintf(stderr,"[native-actor-capture] frame=%llu overflow=1\n",(unsigned long long)capture);
        }
        if (!valid) {
            if (rejected.size()<32 &&
                rejected.insert({state.pc,state.resource,state.bankField,state.selectorOffset,state.ordinal}).second)
                std::fprintf(stderr,"[native-actor-trace] rejected frame=%llu pc=%x resource=%x bankField=%x selector=%u ordinal=%u\n",
                             static_cast<unsigned long long>(nativeGameRenderFrameId()),state.pc,state.resource,state.bankField,state.selectorOffset,state.ordinal);
            return;
        }
        constexpr size_t limit=2048;
        if (seen.size()>=limit) return;
        if (!seen.insert({d.caller,d.resource,d.bankOffset,d.selectedIndex,d.groupIndex,d.mesh,d.meshFlags,d.textureArchive}).second)
            return;
        std::fprintf(stderr,
            "[native-actor-trace] frame=%llu caller=%x resource=%x bank=%x bank_offset=%x selector=%u group=%u/%u mesh=%x flags=%x pose=%x archive=%x light=%x color=%x\n",
            static_cast<unsigned long long>(nativeGameRenderFrameId()),d.caller,d.resource,d.bank,d.bankOffset,d.selectedIndex,d.groupIndex,d.groupCount,d.mesh,d.meshFlags,d.pose,d.textureArchive,d.lightMatrix,d.colorMatrix);
        if(seen.size()==limit) std::fprintf(stderr,"[native-actor-trace] unique record limit reached\n");
    } catch (...) {
        // Never stop the transitional game for an optional observation.
    }
}
}


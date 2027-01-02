#pragma once
#include "native_field_scene_capture.h"
#include "native_pause_source.h"
#include "native_scene_mode.h"
#include "native_sky_trace.h"
#include "native_field_gradient_scene.h"
#include "native_engine_call_trace.h"
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <thread>

namespace drakengard {
enum class NativeGameRenderDrawKind : uint32_t { Actor, Terrain, Hud };
// Two independent candidates. Only the gameplay render callback can arm the
// one-shot diagnostic snapshot. Neither is asserted to be a complete frame.
namespace native_game_render_trace_detail {
inline bool regularTraceEnabled() noexcept {
    static const bool on=[] { const auto* v=std::getenv("DRAKENGARD_NATIVE_GAME_RENDER_TRACE"); return v && v[0]=='1' && v[1]=='\0'; }();
    return on;
}
inline bool enabled() noexcept {
    return nativeEngineCallFrameTrackingEnabled(
        regularTraceEnabled(), nativeSceneContinuousEnabled());
}
struct Invocation {
    uint64_t id{}; uint32_t sp{},ra{}; std::thread::id owner{};
    std::array<uint64_t,3> draws{}; uint64_t foreignDraws{}; bool capture{},verbose{};
};
struct Trace {
    std::mutex mutex; std::array<Invocation,2> frames{};
    uint64_t sequence{},outside{},unmatched{},suppressed{},primaryCount{}; uint32_t logged{};
    bool captured{};
    bool permitLog() noexcept {
        if(logged<65536) { ++logged; return true; }
        if(!suppressed++) std::fprintf(stderr,"[native-game-frame] trace event limit reached\n");
        return false;
    }
};
inline Trace& state() noexcept { static Trace value; return value; }
inline thread_local uint64_t primaryId{}, outerId{}, captureId{};
inline bool captureRequested() noexcept {
    static const auto* path=std::getenv("DRAKENGARD_NATIVE_SCENE_CAPTURE_TRIGGER");
    if(!path || !*path) return false;
    std::error_code ec; return std::filesystem::exists(path,ec) && !ec;
}
}
inline uint64_t nativeGameRenderFrameId() noexcept {
    using namespace native_game_render_trace_detail;
    return primaryId ? primaryId : outerId;
}
inline uint64_t nativeGameRenderFrameCaptureId() noexcept { return native_game_render_trace_detail::captureId; }
inline uint64_t nativeGameRenderTraceBegin(uint32_t pc,uint32_t sp,uint32_t ra) noexcept {
    using namespace native_game_render_trace_detail;
    if(!enabled() || (pc!=0x1409e8u && pc!=0x27f118u)) return 0;
    try {
        auto& t=state(); std::lock_guard lock(t.mutex);
        const bool primary=pc==0x1409e8u; auto& f=t.frames[primary?0:1];
        if(f.id) { ++t.unmatched; if(t.permitLog()) std::fprintf(stderr,"[native-game-frame] duplicate begin pc=%x active=%llu\n",pc,(unsigned long long)f.id); return 0; }
        f={}; f.id=++t.sequence; f.sp=sp; f.ra=ra; f.owner=std::this_thread::get_id();
        (primary?primaryId:outerId)=f.id;if(!primary)nativePauseCapture.outerBegin(f.id);
        if(primary) {
            ++t.primaryCount;
            const bool marker=!t.captured&&captureRequested();
            const bool continuous=nativeEngineCallContinuousCaptureEnabled(
                nativeSceneContinuousEnabled()) &&
                ((t.primaryCount-1)%nativeSceneContinuousInterval()==0);
            if(marker||continuous) {
                if(marker)t.captured=true;
                f.capture=true;f.verbose=marker||!nativeSceneContinuousEnabled();captureId=f.id;
                nativeSceneVerboseCaptureFlag=f.verbose;
                nativeSkySceneCollector.begin(f.id);if(nativeSkySunEnabled())nativeSkySunCollector.begin(f.id);if(nativeActorImpostorEnabled())nativeActorImpostorCollector.begin(f.id);nativeFieldGradientSceneCollector.begin(f.id);if(nativeFieldBlurEnabled())nativeFieldBlurCollector.begin(f.id);nativeFieldSceneCapture.begin(f.id);
            }
        }
        if(f.verbose || (regularTraceEnabled()&&t.permitLog())) std::fprintf(stderr,"[native-game-frame] begin id=%llu pc=%x sp=%x ra=%x capture=%u\n",(unsigned long long)f.id,pc,sp,ra,unsigned(f.capture));
        return f.capture ? f.id : 0;
    } catch(...) {return 0;}
}
inline uint64_t nativeGameRenderTraceDraw(NativeGameRenderDrawKind kind=NativeGameRenderDrawKind::Actor) noexcept {
    using namespace native_game_render_trace_detail;
    if(!enabled()) return 0;
    try {
        auto& t=state(); std::lock_guard lock(t.mutex); bool any=false;
        for(auto& f:t.frames) if(f.id) { any=true; ++f.draws[static_cast<size_t>(kind)]; if(f.owner!=std::this_thread::get_id()) ++f.foreignDraws; }
        if(!any) ++t.outside;
        return nativeGameRenderFrameId();
    } catch(...) {return 0;}
}
struct NativeGameRenderCaptureEnd { uint64_t id{},actors{}; bool matched{}; };
inline NativeGameRenderCaptureEnd nativeGameRenderTraceEnd(uint32_t pc,uint32_t sp,uint32_t ra) noexcept {
    using namespace native_game_render_trace_detail;
    if(!enabled() || (pc!=0x1419d8u && pc!=0x27f2f0u)) return {};
    try {
        auto& t=state(); std::lock_guard lock(t.mutex); const bool primary=pc==0x1419d8u;
        auto& f=t.frames[primary?0:1];
        if(!f.id || f.owner!=std::this_thread::get_id()) { ++t.unmatched; if(t.permitLog()) std::fprintf(stderr,"[native-game-frame] unmatched end pc=%x sp=%x ra=%x\n",pc,sp,ra); return {}; }
        const bool matched=uint64_t(sp)+(primary?0x1a0u:0x20u)==f.sp && ra==f.ra;
        if(!matched) ++t.unmatched;
        if(f.verbose || (regularTraceEnabled()&&t.permitLog())) std::fprintf(stderr,"[native-game-frame] end id=%llu pc=%x matched=%u sp=%x ra=%x actor=%llu terrain=%llu hud=%llu foreign=%llu outside=%llu unmatched=%llu capture=%u\n",(unsigned long long)f.id,pc,unsigned(matched),sp,ra,(unsigned long long)f.draws[0],(unsigned long long)f.draws[1],(unsigned long long)f.draws[2],(unsigned long long)f.foreignDraws,(unsigned long long)t.outside,(unsigned long long)t.unmatched,unsigned(f.capture));
        NativeGameRenderCaptureEnd result{f.capture?f.id:0,f.draws[0],matched && !f.foreignDraws};
        if(f.capture) {
            nativeSkySceneCollector.end(f.id,result.matched);
            const bool gradientOK=nativeFieldGradientSceneCollector.end(f.id,result.matched);
            if(f.verbose){const auto gradient=nativeFieldGradientSceneCollector.stats();std::fprintf(stderr,"[native-gradient-scene] frame=%llu published=%u enabled=%u gates=%u attempted=%u captured=%u rejected=%u foreign=%u\n",(unsigned long long)f.id,unsigned(gradientOK),unsigned(gradient.enabled),gradient.gates,gradient.attempted,gradient.captured,gradient.rejected,gradient.foreign);}
            nativeFieldSceneCapture.end(f.id,f.draws[1],f.draws[2],result.matched,finishNativeFieldBlurCapture(f.id,result.matched,f.verbose));captureId=0;nativeSceneVerboseCaptureFlag=false;
        }
        if(!primary)nativePauseCapture.outerEnd();(primary?primaryId:outerId)=0; f={}; return result;
    } catch(...) {return {};}
}
}

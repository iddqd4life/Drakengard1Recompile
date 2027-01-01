#pragma once
#include <cstdint>
#include <atomic>
#include <cstdlib>
#include <string_view>

namespace drakengard {
enum class NativeRenderMode { Default, Exclusive, Field };
inline NativeRenderMode nativeRenderMode() noexcept {
#if defined(DRAKENGARD_HARD_NATIVE_GRAPHICS) && DRAKENGARD_HARD_NATIVE_GRAPHICS
    return NativeRenderMode::Exclusive;
#else
    static const auto mode=[] {
        const char* v=std::getenv("DRAKENGARD_NATIVE_RENDER_ONLY");
        if(v&&std::string_view(v)=="1")return NativeRenderMode::Exclusive;
        if(v&&std::string_view(v)=="field")return NativeRenderMode::Field;
        return NativeRenderMode::Default;
    }();
    return mode;
#endif
}
inline std::atomic<bool> nativeFieldOwnership{false};
inline bool nativeRenderExclusive() noexcept {
    const auto mode=nativeRenderMode();
    return mode==NativeRenderMode::Exclusive ||
        (mode==NativeRenderMode::Field && nativeFieldOwnership.load(std::memory_order_acquire));
}
inline void nativeRenderFieldPresented() noexcept {
    if(nativeRenderMode()==NativeRenderMode::Field)
        nativeFieldOwnership.store(true,std::memory_order_release);
}
// Explicit test only: join exact original cinematic source, native blur FBO
// and post-EndDrawing receipt. No effect on admission or normal render path.
inline bool nativeCinematicProofEnabled()noexcept{static const bool on=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_CINEMATIC_PROOF");return v&&v[0]=='1'&&!v[1];}();return on&&nativeRenderExclusive();}
// Opt-in continuous diagnostic field compositor; original runtime remains the
// reference producer until native rendering covers all game effects.
inline bool nativeSceneContinuousEnabled() noexcept {
    if(nativeRenderMode()!=NativeRenderMode::Default)return true;
    static const bool on=[] { const char* v=std::getenv("DRAKENGARD_NATIVE_SCENE_CONTINUOUS");return v&&v[0]=='1'&&v[1]=='\0'; }();return on;
}
// Separate experimental switch: leave legacy scanout available to reference
// capture and profiling runs. Does not suppress guest GS raster or transfers.
inline bool nativeSceneSkipLegacyHostScanout() noexcept {
    static const bool enabled=[] {const char* v=std::getenv("DRAKENGARD_NATIVE_SCENE_NO_GS_SCANOUT"); return v&&v[0]=='1'&&v[1]=='\0';}();
    return enabled&&nativeSceneContinuousEnabled();
}
inline uint32_t nativeSceneContinuousInterval() noexcept {
    static const uint32_t interval=[] {const char* v=std::getenv("DRAKENGARD_NATIVE_SCENE_CONTINUOUS_INTERVAL");if(!v||!*v)return 1u;
        char* end=nullptr;const auto n=std::strtoul(v,&end,10);return end&&!*end&&n>=1&&n<=120?uint32_t(n):1u;}();return interval;
}
// Only the explicitly marker-selected diagnostic frame gets a full text trace.
// Live capture remains semantic (same data), without dumping thousands of rows
// every frame. Single-shot tests and resource validation remain unchanged.
inline thread_local bool nativeSceneVerboseCaptureFlag=true;
inline bool nativeSceneVerboseCapture() noexcept {return !nativeSceneContinuousEnabled()||nativeSceneVerboseCaptureFlag;}
}

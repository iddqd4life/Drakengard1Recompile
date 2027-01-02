#pragma once
#include "native_scene_mode.h"
#include "hard_native_failure.h"
#include "gs_capture_trace_mode.h"
#include "capture/gs_capture_stop_gate.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <stdexcept>

namespace drakengard {
// Isolated experimental mode only. No path restores legacy VRAM after a
// display raster omission. All cross-thread readers use these atomics.
struct NativeGsExperimentalShared {
    std::atomic<bool> tainted{false},fatal{false},armed{false};
    std::atomic<uint64_t> lastNativeFrame{},lastNativePresentedNs{},armedNativeFrame{};
    using Stop=void(*)(void*) noexcept;
    std::mutex stopMutex;
    Stop stop{};
    void* stopOwner{};
    std::atomic<bool> stopRegistered{false};
};
inline NativeGsExperimentalShared nativeGsExperimentalState;
inline bool nativeGsExperimentalEnv(const char* key) noexcept {
    const char* v=std::getenv(key);return v&&v[0]=='1'&&v[1]=='\0';
}
inline bool nativeGsExperimentalRequested() noexcept {
    static const bool on=nativeGsExperimentalEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SKIP");
    return on;
}
inline bool nativeGsExperimentalTainted() noexcept {
    return nativeGsExperimentalState.tainted.load(std::memory_order_acquire);
}
inline bool nativeGsExperimentalFatal() noexcept {
    return hardNativeFailureFatal()||nativeGsExperimentalState.fatal.load(std::memory_order_acquire);
}
inline bool nativeGsExperimentalArmed() noexcept {
    return nativeGsExperimentalState.armed.load(std::memory_order_acquire);
}
inline uint64_t nativeGsExperimentalArmNativeFrame() noexcept {
    return nativeGsExperimentalState.armedNativeFrame.load(std::memory_order_acquire);
}
// Register on the runtime owner before game start, clear only after GS/VIF
// workers joined. The callback must be nonblocking and not call back to GS.
inline void nativeGsExperimentalInstallStop(void* owner,NativeGsExperimentalShared::Stop fn) noexcept {
    std::lock_guard lock(nativeGsExperimentalState.stopMutex);
    nativeGsExperimentalState.stopOwner=owner;nativeGsExperimentalState.stop=fn;
    nativeGsExperimentalState.stopRegistered.store(owner&&fn,std::memory_order_release);
}
inline void nativeGsExperimentalFail(const char* reason,uint32_t violation=0) noexcept {
    if(!nativeGsExperimentalRequested())return;
    if(nativeGsExperimentalState.fatal.exchange(true,std::memory_order_acq_rel))return;
    std::fprintf(stderr,"[native-gs-experimental] fatal reason=%s violation=%u tainted=%u\n",
                 reason?reason:"unknown",violation,unsigned(nativeGsExperimentalTainted()));
    std::lock_guard lock(nativeGsExperimentalState.stopMutex);
    if(nativeGsExperimentalState.stop&&nativeGsExperimentalState.stopOwner)
        nativeGsExperimentalState.stop(nativeGsExperimentalState.stopOwner);
}
inline void nativeGsExperimentalRequireHealthy() {
    hardNativeRequireHealthy();
    if(nativeGsExperimentalFatal())throw std::runtime_error("native GS isolated experiment stopped");
}
inline uint64_t nativeGsExperimentalClockNs() noexcept {
    return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}
// Root calls only after actual native frame presentation, not attempted
// preparation, not GS tick, and not a repeatedly displayed stale frame.
inline void nativeGsExperimentalNoteNativePresented(uint64_t frame) noexcept {
    if(!nativeGsExperimentalRequested()||!frame)return;
    const auto previous=nativeGsExperimentalState.lastNativeFrame.exchange(frame,std::memory_order_acq_rel);
    if(frame==previous)return;
    if(frame<previous){nativeGsExperimentalFail("native publication regressed");return;}
    nativeGsExperimentalState.lastNativePresentedNs.store(nativeGsExperimentalClockNs(),std::memory_order_release);
}
inline bool nativeGsExperimentalFreshPresentation(uint64_t maxAgeNs) noexcept {
    const auto time=nativeGsExperimentalState.lastNativePresentedNs.load(std::memory_order_acquire);
    const auto now=nativeGsExperimentalClockNs();
    return time&&now>=time&&now-time<=maxAgeNs;
}
inline bool nativeGsExperimentalArmReady() noexcept {
    if(nativeGsExperimentalEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_BLUR_SKIP")&&!gsExperimentalBlurSkipEnabled())return false;
    if(nativeGsExperimentalEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SCRATCH_RELEASE")&&!gsExperimentalBlurScratchReleaseEnabled())return false;
    if(nativeGsExperimentalEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_WATER_OVERWRITE")&&!gsExperimentalWaterOverwriteEnabled())return false;
    if(nativeGsExperimentalEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SHORT_PALETTE")&&!gsExperimentalShortPaletteEnabled())return false;
    if(!nativeGsExperimentalRequested()||nativeGsExperimentalFatal()||
       !nativeGsExperimentalEnv("DRAKENGARD_NATIVE_GS_SUPPRESSION_DRYRUN")||
       !nativeGsExperimentalEnv("DRAKENGARD_NATIVE_GS_PRIVATE_SAVE_COPY")||
       !nativeSceneContinuousEnabled()||nativeSceneContinuousInterval()!=1u||
       !nativeSceneSkipLegacyHostScanout()||!gsDiagnosticReferenceCaptureStopped()||
       !nativeGsExperimentalState.stopRegistered.load(std::memory_order_acquire)||
       !nativeGsExperimentalFreshPresentation(500000000ull))return false;
    static const char* path=std::getenv("DRAKENGARD_NATIVE_GS_SKIP_ARM_FILE");
    if(!path||!*path)return false;
    try{std::error_code ec;return std::filesystem::is_regular_file(path,ec)&&!ec;}
    catch(...){return false;}
}
} // namespace drakengard



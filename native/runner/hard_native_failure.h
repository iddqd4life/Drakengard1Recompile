#pragma once
#include "strict_device_error.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <mutex>

namespace drakengard {
// The hard ingress assertion is a process-wide condition, never a guest
// address fault or a transient worker failure that can be consumed and lost.
inline bool hardNativeStrictEnabled()noexcept {
#if defined(DRAKENGARD_HARD_NATIVE_GRAPHICS) && DRAKENGARD_HARD_NATIVE_GRAPHICS
    static const bool enabled=[](){const char* v=std::getenv("DRAKENGARD_HARD_NATIVE_REQUIRE_NO_GS_PRIMITIVE");return v&&v[0]=='1'&&!v[1];}();
    return enabled;
#else
    return false;
#endif
}
struct HardNativeFailureState {
    using Stop=void(*)(void*)noexcept;
    std::atomic<bool> fatal{};
    // Serializes the transition with persistent save mirroring and stop-owner
    // registration. The stop callback may only signal, never wait on workers.
    std::mutex gate;
    Stop stop{};void* owner{};
};
inline HardNativeFailureState hardNativeFailureState;
inline bool hardNativeFailureFatal()noexcept{return hardNativeFailureState.fatal.load(std::memory_order_acquire);}
inline void hardNativeInstallStop(void* owner,HardNativeFailureState::Stop stop)noexcept{
    std::lock_guard lock(hardNativeFailureState.gate);
    hardNativeFailureState.owner=owner;hardNativeFailureState.stop=stop;
    if(owner&&stop&&hardNativeFailureFatal())stop(owner);
}
inline void hardNativeMarkFatal(const char* stage)noexcept{
    std::lock_guard lock(hardNativeFailureState.gate);
    if(hardNativeFailureState.fatal.exchange(true,std::memory_order_acq_rel))return;
    std::fprintf(stderr,"[hard-native-fail-stop] stage=%s no_continuation=1\n",stage?stage:"unknown");
    if(hardNativeFailureState.stop&&hardNativeFailureState.owner)hardNativeFailureState.stop(hardNativeFailureState.owner);
}
[[noreturn]] inline void hardNativeFail(const char* stage,const char* message){
    hardNativeMarkFatal(stage);throw StrictDeviceError(message);
}
inline void hardNativeRequireHealthy(){
    if(hardNativeFailureFatal())throw StrictDeviceError("hard native graphics stopped on unretired legacy transport");
}
inline void hardNativeCheckWorkerConfiguration(){
    if(!hardNativeStrictEnabled())return;
    // The old asynchronous VIF1 failure path calls jobFinished even when a
    // job throws, and MTVU has its own producer/consumer ownership. Until
    // their retirement/failure contracts are native, do not admit either
    // legacy configuration in strict acceptance runs.
    const auto one=[](const char* k){const char* v=std::getenv(k);return v&&v[0]=='1'&&!v[1];};
    if(one("DRAKENGARD_VIF1_THREAD")||one("DRAKENGARD_MTVU"))
        throw StrictDeviceError("Strict native graphics refuses legacy VIF1/MTVU worker mode");
}
}

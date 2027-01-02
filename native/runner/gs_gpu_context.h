#pragma once
#include <cstdlib>
#include <string_view>
#include <type_traits>
#include <utility>
#include <stdexcept>
#include <string>
#include <cstdio>
#include "native_raster_idle_service.h"
#include "hard_native_failure.h"

namespace drakengard {
inline constexpr bool hardNativeGraphicsBuild() noexcept {
#if defined(DRAKENGARD_HARD_NATIVE_GRAPHICS) && DRAKENGARD_HARD_NATIVE_GRAPHICS
    return true;
#else
    return false;
#endif
}
[[noreturn]] inline void hardNativeLegacyGpuForbidden(const char* stage) {
    std::fprintf(stderr,"[hard-native-legacy-gpu-forbidden] stage=%s\n",stage);
    if(hardNativeStrictEnabled())hardNativeFail(stage,"hard native graphics prohibits legacy GPU raster");
    throw std::runtime_error(std::string("hard native graphics prohibits legacy GPU raster: ")+stage);
}
inline bool useGpuRaster() {
    if constexpr(hardNativeGraphicsBuild())return true; // mandatory native host GL service
    static const bool enabled = [] {
        const auto* backend = std::getenv("DRAKENGARD_RENDERER");
        return !backend || std::string_view(backend) != "cpu";
    }();
    return enabled;
}

void initializeRasterDevice();
void* gpuProc(const char* name);
void runOnRasterThread(void (*fn)(void*), void* context);
// Register/remove only on persistent raster owner. GLX does not implement one.
bool nativeRasterIdleServiceSupported() noexcept;
bool installNativeRasterIdleService(NativeRasterServiceFn,void*) noexcept;
bool removeNativeRasterIdleService(NativeRasterServiceFn,void*) noexcept;
template<class F> void runGpuTask(F&& fn) {
    using Callable = std::remove_cvref_t<F>;
    Callable callable = std::forward<F>(fn);
    runOnRasterThread([](void* p) { (*static_cast<Callable*>(p))(); }, &callable);
}
class GpuContextScope final {
    void* previousDc{};
    void* previousContext{};
    void* previousSurface{};
public:
    GpuContextScope();
    ~GpuContextScope();
    GpuContextScope(const GpuContextScope&) = delete;
    GpuContextScope& operator=(const GpuContextScope&) = delete;
};
}

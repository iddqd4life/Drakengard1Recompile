#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>

namespace drakengard {

inline constexpr uint32_t kNativeEngineCallTraceDefaultLimit = 65536u;
inline constexpr uint32_t kNativeEngineCallTraceMaximumLimit = 1048576u;

// Selected native-render source-cut entries only; register fields are raw.
inline bool nativeEngineCallTraceEnabled() noexcept {
    static const bool enabled = [] {
        const char* value = std::getenv("DRAKENGARD_NATIVE_ENGINE_CALL_TRACE");
        return value && value[0] == '1' && value[1] == '\0';
    }();
    return enabled;
}

inline bool nativeEngineCallFrameTrackingEnabled(bool regularTrace,
                                                 bool continuousTrace) noexcept {
    return regularTrace || continuousTrace || nativeEngineCallTraceEnabled();
}

inline bool nativeEngineCallContinuousCaptureEnabled(
    bool continuousCapture) noexcept {
    return continuousCapture && !nativeEngineCallTraceEnabled();
}

inline uint32_t nativeEngineCallTraceLimit() noexcept {
    static const uint32_t limit = [] {
        const char* value = std::getenv("DRAKENGARD_NATIVE_ENGINE_CALL_TRACE_LIMIT");
        if (!value || !*value) return kNativeEngineCallTraceDefaultLimit;
        char* end = nullptr;
        const auto parsed = std::strtoul(value, &end, 10);
        if (!end || *end || parsed == 0 ||
            parsed > kNativeEngineCallTraceMaximumLimit) {
            return kNativeEngineCallTraceDefaultLimit;
        }
        return static_cast<uint32_t>(parsed);
    }();
    return limit;
}

inline void traceNativeEngineCall(uint64_t frame, uint32_t pc,
                                  const char* label, uint32_t a0,
                                  uint32_t a1, uint32_t a2, uint32_t a3,
                                  uint32_t sp, uint32_t ra,
                                  FILE* destination = stderr) noexcept {
    if (!nativeEngineCallTraceEnabled()) return;

    static std::mutex mutex;
    static uint32_t written{};
    static bool limitReported{};
    try {
        std::lock_guard lock(mutex);
        const uint32_t limit = nativeEngineCallTraceLimit();
        if (written >= limit) {
            if (!limitReported) {
                limitReported = true;
                std::fprintf(destination ? destination : stderr,
                    "[native-engine-call] TRUNCATED=1 reason=event_limit "
                    "limit=%u complete=0; further events suppressed\n", limit);
            }
            return;
        }
        ++written;
        std::fprintf(destination ? destination : stderr,
            "[native-engine-call] frame=%llu pc=0x%08x label=%s "
            "raw_a0=0x%08x raw_a1=0x%08x raw_a2=0x%08x raw_a3=0x%08x "
            "raw_sp=0x%08x raw_ra=0x%08x\n",
            static_cast<unsigned long long>(frame), pc, label ? label : "unknown",
            a0, a1, a2, a3, sp, ra);
    } catch (...) {
        // Diagnostic failures must not change game execution.
    }
}

} // namespace drakengard

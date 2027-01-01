#pragma once
#include "native_scene_mode.h"
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <stdexcept>

namespace drakengard {
// Hard target transport receipt, distinct from native source completion.
// A primitive reaching old transport is evidence of remaining work, never
// considered successfully translated simply because its raster is absent.
inline void hardNativeLegacyIngress(const char* stage,unsigned prim,unsigned elements) {
#if defined(DRAKENGARD_HARD_NATIVE_GRAPHICS) && DRAKENGARD_HARD_NATIVE_GRAPHICS
    static std::atomic<uint64_t> count{};const auto n=count.fetch_add(1,std::memory_order_relaxed)+1;
    static const bool fail=[](){const auto* v=std::getenv("DRAKENGARD_HARD_NATIVE_REQUIRE_NO_GS_PRIMITIVE");return v&&v[0]=='1'&&!v[1];}();
    if(n<=16||n%100000==0||fail)std::fprintf(stderr,"[hard-native-legacy-ingress] stage=%s prim=%u elements=%u events=%llu raster_compiled=0 transport_retired=0\n",stage,prim,elements,(unsigned long long)n);
    if(fail)throw std::runtime_error("hard native graphics encountered unretired legacy primitive transport");
#else
    (void)stage;(void)prim;(void)elements;
#endif
}
enum class NativeBackendOp : unsigned { Draw, Clear, Clut, Upload, LocalCopy, Readback, Count };

inline std::atomic<uint64_t>& nativeBackendCounter(NativeBackendOp op) noexcept
{
    static std::atomic<uint64_t> counts[static_cast<unsigned>(NativeBackendOp::Count)]{};
    return counts[static_cast<unsigned>(op)];
}

inline void nativeBackendRecord(NativeBackendOp op) noexcept
{
    const auto count = nativeBackendCounter(op).fetch_add(1, std::memory_order_relaxed) + 1;
    if (count == 1 || count == 1024 || count == 1048576) {
        static constexpr const char* names[] = {"draw", "clear", "clut", "upload", "local-copy", "readback"};
        std::fprintf(stderr, "[native-backend] %s count=%llu\n", names[static_cast<unsigned>(op)],
                     static_cast<unsigned long long>(count));
    }
}

[[noreturn]] inline void nativeBackendReadbackUnsupported()
{
    nativeBackendRecord(NativeBackendOp::Readback);
    throw std::runtime_error("native exclusive GS readback is unsupported");
}

// Advance transfer registers without unpacking or writing graphics data.
// A trailing incomplete pixel is handled the same way as the legacy uploader.
template<class State>
inline void nativeBackendSkipUpload(State& state, uint32_t width, uint32_t x0,
                                    uint32_t y0, uint32_t bytes, unsigned bits) noexcept
{
    if (!width || (bits != 4 && bits != 8 && bits != 16 && bits != 24 && bits != 32) ||
        state.direction != 0 || state.copiedPixels >= state.totalPixels) return;
    uint64_t pixels = bits == 4 ? uint64_t(bytes) * 2 : bytes / (bits / 8);
    const uint32_t remaining = state.totalPixels - state.copiedPixels;
    if (pixels > remaining) pixels = remaining;
    if (!pixels) return;
    state.copiedPixels += static_cast<uint32_t>(pixels);
    if (state.copiedPixels >= state.totalPixels) {
        const auto last = state.totalPixels - 1;
        state.x = x0 + last % width;
        state.y = y0 + last / width;
        state.direction = 3;
        state.totalPixels = 0;
    } else {
        state.x = x0 + state.copiedPixels % width;
        state.y = y0 + state.copiedPixels / width;
    }
}
}

#pragma once
#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <system_error>
#include <cstdio>

namespace drakengard {
// Opt-in one-way diagnostic gate. The headless driver writes this marker only
// after the final briefing image gate. Default runs preserve all capture paths.
// This gates reference pixel readback, not legacy GS emulation or host fallback.
inline bool gsDiagnosticReferenceCaptureStopped() noexcept {
    static const char* path=std::getenv("DRAKENGARD_GS_CAPTURE_STOP_FILE");
    if(!path||!*path)return false;
    static std::atomic<bool> stopped{false};
    if(stopped.load(std::memory_order_acquire))return true;
    try {
        std::error_code ec;
        if(!std::filesystem::is_regular_file(path,ec)||ec)return false;
        if(!stopped.exchange(true,std::memory_order_acq_rel))
            std::fprintf(stderr,"[guest-frame-capture] menu marker accepted; legacy diagnostic pixel readback stopped\n");
        return true;
    } catch(...) {return false;}
}
}

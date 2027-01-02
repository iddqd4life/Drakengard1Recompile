#include "native_engine_call_trace.h"

#include <cstdio>
#include <stdexcept>
#include <string>

namespace {
void check(bool value) {
    if (!value) throw std::runtime_error("native engine call trace regression");
}

void setTraceEnvironment() {
#if defined(_WIN32)
    _putenv_s("DRAKENGARD_NATIVE_ENGINE_CALL_TRACE", "1");
    _putenv_s("DRAKENGARD_NATIVE_ENGINE_CALL_TRACE_LIMIT", "1");
    _putenv_s("DRAKENGARD_NATIVE_GAME_RENDER_TRACE", "");
    _putenv_s("DRAKENGARD_NATIVE_SCENE_CONTINUOUS", "");
    _putenv_s("DRAKENGARD_NATIVE_SCENE_CAPTURE_TRIGGER", "");
    _putenv_s("DRAKENGARD_NATIVE_RENDER_ONLY", "");
#else
    setenv("DRAKENGARD_NATIVE_ENGINE_CALL_TRACE", "1", 1);
    setenv("DRAKENGARD_NATIVE_ENGINE_CALL_TRACE_LIMIT", "1", 1);
    unsetenv("DRAKENGARD_NATIVE_GAME_RENDER_TRACE");
    unsetenv("DRAKENGARD_NATIVE_SCENE_CONTINUOUS");
    unsetenv("DRAKENGARD_NATIVE_SCENE_CAPTURE_TRIGGER");
    unsetenv("DRAKENGARD_NATIVE_RENDER_ONLY");
#endif
}
} // namespace

int main() {
    setTraceEnvironment();
    check(drakengard::nativeEngineCallTraceEnabled());
    check(drakengard::nativeEngineCallFrameTrackingEnabled(false, false));
    check(!drakengard::nativeEngineCallContinuousCaptureEnabled(true));
    check(drakengard::nativeEngineCallTraceLimit() == 1);
    FILE* output = std::tmpfile();
    check(output != nullptr);
    drakengard::traceNativeEngineCall(7, 0x29e214, "actor_draw",
                                      0x10, 0x20, 0x30, 0x40,
                                      0x8000, 0x29e21c, output);
    drakengard::traceNativeEngineCall(7, 0x29e214, "actor_draw",
                                      0x10, 0x20, 0x30, 0x40,
                                      0x8000, 0x29e21c, output);
    std::fflush(output);
    std::rewind(output);
    char buffer[512]{};
    const auto count = std::fread(buffer, 1, sizeof(buffer) - 1, output);
    std::fclose(output);
    const std::string line(buffer, count);
    check(line.find("[native-engine-call]") != std::string::npos);
    check(line.find("frame=7 pc=0x0029e214 label=actor_draw") != std::string::npos);
    check(line.find("raw_a0=0x00000010") != std::string::npos);
    check(line.find("raw_ra=0x0029e21c") != std::string::npos);
    check(line.find("TRUNCATED=1 reason=event_limit limit=1 complete=0") !=
          std::string::npos);

    check(drakengard::nativeEngineCallFrameTrackingEnabled(true, false));
    check(drakengard::nativeEngineCallFrameTrackingEnabled(false, true));
    return 0;
}

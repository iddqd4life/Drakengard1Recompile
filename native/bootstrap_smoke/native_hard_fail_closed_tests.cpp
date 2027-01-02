#include "native_render_backend.h"
#include "gs_gpu_context.h"

#include <stdexcept>
#include <string_view>

namespace {
void check(bool value) {
    if (!value) throw std::runtime_error("hard-native fail-closed regression");
}

void enableFailClosed() {
#ifdef _WIN32
    _putenv_s("DRAKENGARD_HARD_NATIVE_REQUIRE_NO_GS_PRIMITIVE", "1");
#else
    setenv("DRAKENGARD_HARD_NATIVE_REQUIRE_NO_GS_PRIMITIVE", "1", 1);
#endif
}
} // namespace

int main() {
    enableFailClosed();
    check(drakengard::hardNativeGraphicsBuild());
    try {
        drakengard::hardNativeLegacyIngress("synthetic-smoke", 1, 3);
    } catch (const std::runtime_error& error) {
        check(std::string_view(error.what()).find(
                  "unretired legacy primitive transport") != std::string_view::npos);
        return 0;
    }
    return 1;
}

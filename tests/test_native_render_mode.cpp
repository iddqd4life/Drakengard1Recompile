#include "../native/runner/native_scene_mode.h"
#include <cassert>
#include <string_view>

// Run in separate processes with DRAKENGARD_NATIVE_RENDER_ONLY unset, 1,
// field, and an unrecognized value. The mode is cached at first use.
int main(int argc, char** argv) {
    using namespace drakengard;
    assert(argc == 2);
    const std::string_view expected(argv[1]);
    const auto mode = expected == "1" ? NativeRenderMode::Exclusive :
        expected == "field" ? NativeRenderMode::Field : NativeRenderMode::Default;
    assert(nativeRenderMode() == mode);
    assert(nativeRenderExclusive() == (mode == NativeRenderMode::Exclusive));
    nativeRenderFieldPresented();
    assert(nativeRenderExclusive() == (mode != NativeRenderMode::Default));
    nativeRenderFieldPresented();
    assert(nativeRenderExclusive() == (mode != NativeRenderMode::Default));
    if (mode != NativeRenderMode::Default) assert(nativeSceneContinuousEnabled());
}

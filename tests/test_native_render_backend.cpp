#include "../native/runner/native_render_backend.h"
#include <cassert>
#include <cstdint>

struct TransferState {
    uint32_t x, y, totalPixels, copiedPixels, direction;
};

int main()
{
    using namespace drakengard;
    TransferState s{10, 20, 6, 0, 0};
    nativeBackendSkipUpload(s, 3, 10, 20, 5, 16);
    assert(s.copiedPixels == 2 && s.x == 12 && s.y == 20 && s.direction == 0);
    nativeBackendSkipUpload(s, 3, 10, 20, 8, 16);
    assert(s.copiedPixels == 6 && s.totalPixels == 0 && s.direction == 3);
    assert(s.x == 12 && s.y == 21);
    s = {0, 0, 3, 0, 0};
    nativeBackendSkipUpload(s, 3, 0, 0, 1, 4);
    assert(s.copiedPixels == 2 && s.x == 2 && s.y == 0);
    nativeBackendSkipUpload(s, 3, 0, 0, 1, 4);
    assert(s.copiedPixels == 3 && s.direction == 3);
    s = {1, 2, 4, 0, 0};
    nativeBackendSkipUpload(s, 2, 1, 2, 2, 24);
    assert(s.copiedPixels == 0);
    nativeBackendSkipUpload(s, 0, 1, 2, 99, 32);
    assert(s.copiedPixels == 0);
    bool rejected = false;
    try { nativeBackendReadbackUnsupported(); }
    catch (const std::runtime_error&) { rejected = true; }
    assert(rejected && nativeBackendCounter(NativeBackendOp::Readback).load() == 1);
}

#pragma once

namespace drakengard::gpu_detail {
inline bool needsFinalDispatchBarrier(bool pendingDispatch, int testMode) {
    return pendingDispatch && testMode != 5;
}
}

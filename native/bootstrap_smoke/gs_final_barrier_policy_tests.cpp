#include "gs_final_barrier_policy.h"
#include <cstdlib>

namespace {
void check(bool value) { if (!value) std::abort(); }
}

int main() {
    using drakengard::gpu_detail::needsFinalDispatchBarrier;
    check(!needsFinalDispatchBarrier(false, 0));
    check(needsFinalDispatchBarrier(true, 0));
    check(!needsFinalDispatchBarrier(true, 5));
}

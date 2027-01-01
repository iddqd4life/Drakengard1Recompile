#include "native_field_gradient_renderer.h"

#include <cstdlib>

namespace {
void require(bool condition) {
    if (!condition) std::abort();
}
}

int main() {
    using drakengard::nativeFieldGradientDrawAccepted;

    require(nativeFieldGradientDrawAccepted(true, {40, 0, true, false}));
    require(!nativeFieldGradientDrawAccepted(true, {0, 0, false, false}));
    require(!nativeFieldGradientDrawAccepted(true, {40, 1, true, true}));
    require(nativeFieldGradientDrawAccepted(false, {0, 0, false, false}));
    require(!nativeFieldGradientDrawAccepted(false, {0, 1, false, true}));
    // A diagnostic flag alone does not invalidate a completed GPU submission.
    require(nativeFieldGradientDrawAccepted(true, {40, 0, true, true}));
}

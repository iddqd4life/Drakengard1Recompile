#include "gradient_command.h"

#include <array>
#include <cstdint>

int main() {
    using render_commands::GradientCommand;

    constexpr GradientCommand input{
        .upperColor = {-17, 0, 255, 1024},
        .lowerColor = {91, -2048, 7, 0},
        .yBegin = -123,
        .yEnd = 456,
    };
    constexpr GradientCommand copied = input;

    static_assert(copied.upperColor == std::array<std::int32_t, 4>{-17, 0, 255, 1024});
    static_assert(copied.lowerColor == std::array<std::int32_t, 4>{91, -2048, 7, 0});
    static_assert(copied.yBegin == -123);
    static_assert(copied.yEnd == 456);
    return 0;
}

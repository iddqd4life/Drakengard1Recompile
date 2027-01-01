#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace render_commands {

// Raw semantic inputs only. No channel order, value range, coordinate
// convention, or interpretation of the two vertical values is implied here.
using ColorComponents = std::array<std::int32_t, 4>;

struct GradientCommand {
    ColorComponents upperColor;
    ColorComponents lowerColor;
    std::int32_t yBegin;
    std::int32_t yEnd;
};

static_assert(std::is_standard_layout_v<GradientCommand>);
static_assert(std::is_trivially_copyable_v<GradientCommand>);
static_assert(sizeof(GradientCommand) == 40);
static_assert(offsetof(GradientCommand, upperColor) == 0);
static_assert(offsetof(GradientCommand, lowerColor) == 16);
static_assert(offsetof(GradientCommand, yBegin) == 32);
static_assert(offsetof(GradientCommand, yEnd) == 36);

} // namespace render_commands

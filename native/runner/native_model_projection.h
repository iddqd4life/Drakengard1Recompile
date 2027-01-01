#pragma once
#include <string_view>

namespace drakengard {
// PAL diagnostic: GS XY is bottom-to-top converted to GL; GS 24-bit depth is reversed.
inline constexpr std::string_view nativeModelProjectionGlsl = R"GLSL(
vec4 nativeModelClip(mat4 camera, mat4 scale, vec3 world, vec2 origin, vec2 size) {
    vec4 q = camera * scale * vec4(world * 255.0, 1.0);
    vec2 xy = (q.xy - origin * q.w) * (2.0 / size) - q.w;
    // Keep homogeneous W for clipping and perspective-correct interpolation.
    return vec4(xy.x, -xy.y, q.w - q.z * (32.0 / 16777215.0), q.w);
}
)GLSL";
}


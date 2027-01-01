#pragma once
#include <string_view>

namespace drakengard {
// PAL KVM type 0x400, static microprogram 0x559814 (PC 0x200).
// The caller supplies raw signed Q4 coordinates and per-cluster origin
// separately because mapScale applies only to the local vertex.
// Matrix columns are CPU floats from camera structure +0x100.
// Frame-specific viewportOrigin and viewportSize must come from the scene.
inline constexpr std::string_view nativeTerrainProjectionGlsl = R"GLSL(
vec4 nativeTerrainClip(mat4 projection, vec3 rawQ4, vec3 clusterOriginQ4,
                       vec3 mapScale, vec2 viewportOrigin, vec2 viewportSize) {
    vec3 world = (rawQ4 * (1.0 / 16.0)) * mapScale +
                 clusterOriginQ4 * (1.0 / 16.0);
    vec4 h = projection * vec4(world, 1.0);
    vec2 xy = (h.xy - viewportOrigin * h.w) * (2.0 / viewportSize) - h.w;
    // XYZF2 uses 24-bit reversed Z and FTOI4 for all xyz. Preserve W.
    return vec4(xy.x, -xy.y, h.w - h.z * (32.0 / 16777215.0), h.w);
}
)GLSL";
}

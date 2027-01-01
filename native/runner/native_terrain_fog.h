#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace native_terrain {
// Original CPU camera structure +0x29c/+0x2a0 and +0x2b0..+0x2b8.
// Verified for both static and instance terrain setup.
struct Fog {
    float nearDistance{},farDistance{};
    std::array<uint8_t,3> color{};
};
inline bool validFog(const Fog& f) noexcept {
    return std::isfinite(f.nearDistance) && std::isfinite(f.farDistance);
}
inline uint8_t fogFactor(const Fog& f,float perspectiveW) noexcept {
    if(!validFog(f) || !std::isfinite(perspectiveW))return 0;
    float range=f.farDistance-f.nearDistance;
    if(range==0)return 255; // original fn264D48/fn264D10 fallback 255/0
    float value=255.0f*(f.farDistance-perspectiveW)/range;
    return uint8_t(std::clamp(value,0.0f,255.0f));
}
inline uint8_t fogColorChannel(uint8_t rgb,uint8_t fogRgb,uint8_t factor) noexcept {
    // Match the existing validated GS integer formula, not a float lerp.
    return uint8_t((uint32_t(rgb)*factor>>8)+(uint32_t(fogRgb)*(255u-factor)>>8));
}

// Vertex: quantize fog before raster interpolation; declare the varying
// noperspective because the original screen-space weights interpolate F.
inline constexpr std::string_view nativeTerrainFogGlsl=R"GLSL(
float nativeTerrainFogFactor(float nearDistance,float farDistance,float hw) {
    float range=farDistance-nearDistance;
    if(range==0.0)return 255.0;
    return float(int(clamp(255.0*(farDistance-hw)/range,0.0,255.0)));
}
ivec3 nativeTerrainApplyFog(ivec3 rgb,ivec3 fogRgb,float interpolatedFog) {
    int f=int(clamp(interpolatedFog,0.0,255.0));
    return ((rgb*f)>>8)+((fogRgb*(255-f))>>8);
}
)GLSL";
} // namespace native_terrain


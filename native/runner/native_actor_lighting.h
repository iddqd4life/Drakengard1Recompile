#pragma once
#include <string_view>

namespace drakengard {
// Ordinary actor path (PAL CSFg flags 0x1, no color override). Inputs are
// column-major light/color matrices and raw bone-weighted normal (weights / 255).
// Keep the vertex output in RGBA8 byte units and interpolate noperspective.
inline constexpr std::string_view nativeActorLightingGlsl = R"GLSL(
vec4 nativeActorLightRgba8(mat4 lightMatrix, mat4 colorMatrix, vec3 posedNormal) {
    vec3 contribution = max((lightMatrix * vec4(posedNormal * 255.0, 1.0)).xyz, vec3(0.0));
    vec3 rgb = (colorMatrix * vec4(contribution, 1.0)).rgb;
    return vec4(trunc(clamp(rgb, vec3(0.0), vec3(255.0))), 128.0);
}

// TFX=MODULATE, TCC=RGBA. textureUnit is RGBA normalized from 8-bit palette;
// shadeRgba8 is the affine-interpolated result of nativeActorLightRgba8.
// Alpha returned is the modulated byte /255 for storage, NOT a GS blend factor.
vec4 nativeActorModulateRgba8(vec4 textureUnit, vec4 shadeRgba8) {
    ivec4 texel = ivec4(round(clamp(textureUnit, vec4(0.0), vec4(1.0)) * 255.0));
    ivec4 shade = ivec4(clamp(shadeRgba8, vec4(0.0), vec4(255.0)));
    return vec4(clamp((texel * shade) >> 7, ivec4(0), ivec4(255))) / 255.0;
}
)GLSL";
}


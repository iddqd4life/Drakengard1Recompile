#pragma once
#include <string_view>

namespace drakengard {
// Append after nativeMaterialGlsl in the fragment shader. Metadata is
// (texelByteOffset, paletteByteOffset, power-of-two width, height).
// UV is in texels, not normalized. Filter palette colors, not indices.
inline constexpr std::string_view nativeActorSamplingGlsl = R"GLSL(
vec4 nativeActorPaletteTexelRgba8(uvec4 t, ivec2 xy,uint bits) {
    uvec2 wrapped = uvec2(xy) & (t.zw - uvec2(1u));
    return round(sampleNativeMaterial(t.x, t.y, wrapped.y * t.z + wrapped.x,bits) * 255.0);
}
vec4 nativeActorPaletteTexelRgba8(uvec4 t,ivec2 xy){return nativeActorPaletteTexelRgba8(t,xy,8u);}
vec4 sampleNativeActorLinearRepeat(uvec4 t, vec2 uvTexels,uint bits) {
    vec2 p = uvTexels - 0.5;
    ivec2 i = ivec2(floor(p));
    vec2 d = fract(p);
    vec4 c00 = nativeActorPaletteTexelRgba8(t, i,bits);
    if (d.x == 0.0 && d.y == 0.0) return c00 / 255.0;
    vec4 c;
    if (d.x == 0.0)
        c = mix(c00, nativeActorPaletteTexelRgba8(t, i + ivec2(0, 1),bits), d.y);
    else if (d.y == 0.0)
        c = mix(c00, nativeActorPaletteTexelRgba8(t, i + ivec2(1, 0),bits), d.x);
    else
        c = mix(mix(c00, nativeActorPaletteTexelRgba8(t, i + ivec2(1, 0),bits), d.x),
                mix(nativeActorPaletteTexelRgba8(t, i + ivec2(0, 1),bits),
                    nativeActorPaletteTexelRgba8(t, i + ivec2(1, 1),bits), d.x), d.y);
    return floor(c + 0.5) / 255.0;
}
vec4 sampleNativeActorLinearRepeat(uvec4 t,vec2 uv){return sampleNativeActorLinearRepeat(t,uv,8u);}
)GLSL";
}

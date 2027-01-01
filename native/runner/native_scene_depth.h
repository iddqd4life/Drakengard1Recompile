#pragma once
#include <cstdint>
#include <string_view>

namespace drakengard {
// Original packed XYZF2 contains the FTOI4 result in its Z lane; the GS reads
// bits 4..27 (gs_frontend.cpp), not the raw fixed-point integer.
inline constexpr uint32_t nativeScenePackedXyzf2Z(int32_t fixedQ4) {
    return (uint32_t(fixedQ4) >> 4u) & 0x00ffffffu;
}

// Reference for PSMZ16S + GEQUAL. The incoming Z is compared at full width;
// only an authorized depth write stores its low 16 bits. Thus incoming >65535
// cannot in general be implemented with a single fixed-function depth test.
struct NativeSceneDepth16Result { bool pass; uint16_t stored; };
inline constexpr NativeSceneDepth16Result nativeSceneDepth16Reference(
    uint32_t incoming, uint16_t stored, bool writeDepth) {
    const bool pass = incoming >= stored;
    return {pass, pass && writeDepth ? uint16_t(incoming & 0xffffu) : stored};
}

// Append to the vertex and fragment shaders. For ordinary in-range triangles:
// VS: noperspective out float vGsZ = nativeSceneVertexGsZ(homogeneous);
// FS: uint z = nativeSceneIncomingZ(vGsZ);
//     if (!nativeSceneDepth16InRange(z)) handle the exceptional path;
//     gl_FragDepth = nativeSceneDepth16(z);
// Shared depth target: GL_LEQUAL, clear 1.0; depth mask follows AFAIL/ZMSK.
// The caller owns clipping/ADC suppression and exceptional out-of-range draws.
inline constexpr std::string_view nativeSceneDepthGlsl = R"GLSL(
uint nativeScenePackedXyzf2Z(int fixedQ4) {
    return (uint(fixedQ4) >> 4u) & 0x00ffffffu;
}
float nativeSceneVertexGsZ(vec4 homogeneous) {
    float fixedQ4 = trunc((homogeneous.z / homogeneous.w) * 16.0);
    // FTOI4 signed conversion saturates; invalid W is not an ordinary draw.
    if (homogeneous.w == 0.0 || isnan(fixedQ4)) return 16777215.0;
    if (fixedQ4 >= 2147483648.0) return float(nativeScenePackedXyzf2Z(int(0x7fffffffu)));
    if (fixedQ4 <= -2147483648.0) return float(nativeScenePackedXyzf2Z(int(0x80000000u)));
    return float(nativeScenePackedXyzf2Z(int(fixedQ4)));
}
uint nativeSceneIncomingZ(float affineGsZ) {
    // Triangle raster reference rounds the affine interpolation to nearest.
    return uint(clamp(floor(affineGsZ + 0.5), 0.0, 16777215.0));
}
bool nativeSceneDepth16InRange(uint incomingZ) {
    return incomingZ <= 65535u;
}
float nativeSceneDepth16(uint incomingZ) {
    // Precondition: nativeSceneDepth16InRange(incomingZ).
    return 1.0 - float(incomingZ) * (1.0 / 65535.0);
}
)GLSL";
}

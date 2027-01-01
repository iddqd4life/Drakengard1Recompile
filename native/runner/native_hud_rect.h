#pragma once
#include "native_hud_assets.h"
#include <array>
#include <cmath>
#include <string>

namespace drakengard {
// Scalar values at first entry to PAL function 0x2a931c, before any packet
// writes. No GS command buffer address, TEX0 or VRAM is required by this API.
struct NativeHudRectArgs {
    uint32_t zimAddress{}; // guest u32 loaded at [a0], not command builder a1
    int32_t x{},y{};       // a2,a3
    uint32_t depth{},alpha{},red{},green{},blue{}; // t0..t3, [sp]
    int32_t w{},h{},sx{},sy{},sw{},sh{}; // [sp+8..48], 8-byte slots
    int32_t bindingHint{}; // [sp+56], not used for texture identity
    uint32_t updateBinding{}; // [sp+64], not used for texture identity
};
// Call at the original function entry, before guest register/stack mutation.
// The readWord callback must resolve guest memory bounds/aliases and provide u32s.
template<class ReadWord>
inline bool captureNativeHudRectArgs(std::span<const uint32_t,32> gpr,ReadWord&& readWord,NativeHudRectArgs& out) {
    NativeHudRectArgs a{};
    if (!gpr[4] || gpr[29] > UINT32_MAX-64 || !readWord(gpr[4],a.zimAddress) || !a.zimAddress) return false;
    std::array<uint32_t,9> stack{};
    for (uint32_t i=0;i<stack.size();i++) if (!readWord(gpr[29]+i*8,stack[i])) return false;
    a.x=int32_t(gpr[6]);a.y=int32_t(gpr[7]);a.depth=gpr[8];a.alpha=gpr[9];a.red=gpr[10];a.green=gpr[11];
    a.blue=stack[0];a.w=int32_t(stack[1]);a.h=int32_t(stack[2]);a.sx=int32_t(stack[3]);a.sy=int32_t(stack[4]);
    a.sw=int32_t(stack[5]);a.sh=int32_t(stack[6]);a.bindingHint=int32_t(stack[7]);a.updateBinding=stack[8];out=a;return true;
}
// A rendering-independent semantic rectangle with normalized dimensions.
// Calling code supplies the independently parsed original archive texture.
struct NativeHudRect {
    std::array<float,4> destination{}, source{};
    std::array<float,4> rgbaScale{};
    std::array<float,4> transform{}; // mode, angle radians, uniform scale, reserved
    std::array<uint32_t,4> texture{};
    uint32_t textureHeight{}, depth{};
};
inline bool decodeNativeHudRect(const NativeHudRectArgs& a,const NativeHudTexture& t,NativeHudRect& out) {
    if (!a.zimAddress || !t.width || !t.height || (t.bitsPerTexel!=4 && t.bitsPerTexel!=8)) return false;
    const int32_t w=a.w<0?t.width:a.w,h=a.h<0?t.height:a.h;
    const int32_t sw=a.sw<0?t.width:a.sw,sh=a.sh<0?t.height:a.sh;
    if (w<=0 || h<=0 || sw<=0 || sh<=0) return false;
    out.destination={float(a.x),float(a.y),float(w),float(h)};
    out.source={float(a.sx),float(a.sy),float(sw),float(sh)};
    out.rgbaScale={float(a.red&255u)/128,float(a.green&255u)/128,float(a.blue&255u)/128,float(a.alpha&255u)/128};
    out.texture={t.texelOffset,t.paletteOffset,t.bitsPerTexel,t.width};
    out.textureHeight=t.height;out.depth=a.depth;out.transform={};
    return true;
}
// fn_2a9754 differs from the plain rectangle: a2/a3 are the CENTER, not
// top-left. f12 is radians, f13 is uniform scale. The game first truncates
// half dimensions to integers, scales around center and truncates each
// corner, then rotates around center (fn_2a77a0) and truncates again.
// Host GPU sin/cos are native approximations; exact edge-case parity needs
// an actual game-frame comparison. Do not equate this with GS packet replay.
inline bool decodeNativeHudTransformedRect(const NativeHudRectArgs& a,const NativeHudTexture& t,
                                           float angle,float scale,NativeHudRect& out) {
    if (!std::isfinite(angle)||!std::isfinite(scale)||!decodeNativeHudRect(a,t,out))return false;
    out.transform={1.0f,angle,scale,0.0f};return true;
}
// Native raster rectangle, top-left logical pixel convention. Draw 4 vertices
// with a triangle strip. The original sprite uses half-texel inset UVs;
// preserve those endpoints without ever producing or parsing a GIF packet.
inline constexpr std::string_view nativeHudRectVertex=R"GLSL(#version 430 core
uniform vec4 uDestination;
uniform vec4 uSource;
uniform vec2 uCanvas;
uniform vec4 uTransform;
out vec2 nativeHudUv;
void main() {
    vec2 corner=vec2(gl_VertexID&1,gl_VertexID>>1);
    vec2 pos=uDestination.xy+corner*uDestination.zw;
    if (uTransform.x != 0.0) {
        vec2 center=uDestination.xy;
        vec2 halfDimensions=trunc(uDestination.zw*0.5);
        precise vec2 scaledStart=center-halfDimensions*uTransform.z;
        precise vec2 scaledEnd=scaledStart+uDestination.zw*uTransform.z;
        precise vec2 d=trunc(mix(scaledStart,scaledEnd,corner))-center;
        float c=cos(uTransform.y),s=sin(uTransform.y);
        precise vec2 rotated=vec2(c*d.x+s*d.y,-s*d.x+c*d.y)+center;
        pos=trunc(rotated);
    }
    gl_Position=vec4(pos.x/uCanvas.x*2.0-1.0,1.0-pos.y/uCanvas.y*2.0,0.0,1.0);
    nativeHudUv=mix(uSource.xy+vec2(0.5),uSource.xy+uSource.zw-vec2(0.5),corner);
}
)GLSL";
inline std::string nativeHudRectFragment() {
    return "#version 430 core\n"+std::string(nativeHudSampleGlsl)+R"GLSL(
uniform uvec4 uTexture;
uniform uint uTextureHeight;
uniform vec4 uColor;
in vec2 nativeHudUv;
out vec4 nativeHudColor;
void main() {
    vec2 upper=vec2(uTexture.w,uTextureHeight)-1.0;
    uvec2 xy=uvec2(clamp(floor(nativeHudUv),vec2(0),upper));
    uvec4 raw=sampleNativeHudRaw(uTexture.x,uTexture.y,uTexture.z,uTexture.w,xy);
    // This probe supports the common MODULATE + source-alpha case. Raw alpha
    // is in the game asset's 0..128 nominal range. Other modes need explicit
    // semantic capture; this is not a complete GS-equivalence claim.
    vec4 c=vec4(vec3(raw.rgb)/255.0,float(raw.a)/128.0)*uColor;
    nativeHudColor=clamp(c,0.0,1.0);
}
)GLSL";
}
} // namespace drakengard

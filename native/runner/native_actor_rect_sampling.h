#pragma once
#include <string_view>

namespace drakengard {
// Original PSMT8 upload can be a rectangle narrower than the logical TEX0
// dimensions. H1 uploads 384x256 (TBW=6), but TW=9, TH=8 yields 512x256 repeat.
// Wrap in logical dimensions, index with actual packed upload pitch. Unknown
// texels outside the uploaded rectangle must not be reconstructed or read.
inline constexpr std::string_view nativeActorRectSamplingGlsl = R"GLSL(
bool nativeActorRectTexelRgba8(uvec4 t, uvec2 logicalSize, ivec2 xy, out vec4 c) {
    uvec2 wrapped = uvec2(xy) & (logicalSize - uvec2(1u));
    if (any(greaterThanEqual(wrapped,t.zw))) {
        c=vec4(0.0);
        return false;
    }
    c=round(sampleNativeMaterial(t.x,t.y,wrapped.y*t.z+wrapped.x)*255.0);
    return true;
}
bool sampleNativeActorLinearRepeatRect(uvec4 t, uvec2 logicalSize, vec2 uvTexels, out vec4 c) {
    c=vec4(0.0);
    if(any(equal(logicalSize,uvec2(0u))) ||
       any(notEqual(logicalSize&(logicalSize-uvec2(1u)),uvec2(0u))) ||
       any(greaterThan(t.zw,logicalSize))) return false;
    vec2 p=uvTexels-0.5;
    ivec2 i=ivec2(floor(p));
    vec2 d=fract(p);
    vec4 c00,c10,c01,c11;
    if(!nativeActorRectTexelRgba8(t,logicalSize,i,c00)) return false;
    // Do not fetch an unused tap: H1 uses exactly u=383.5 at its last texel.
    if(d.x==0.0 && d.y==0.0) { c=c00/255.0; return true; }
    if(d.x==0.0) {
        if(!nativeActorRectTexelRgba8(t,logicalSize,i+ivec2(0,1),c01)) return false;
        c=mix(c00,c01,d.y);
    } else if(d.y==0.0) {
        if(!nativeActorRectTexelRgba8(t,logicalSize,i+ivec2(1,0),c10)) return false;
        c=mix(c00,c10,d.x);
    } else {
        if(!nativeActorRectTexelRgba8(t,logicalSize,i+ivec2(1,0),c10) ||
           !nativeActorRectTexelRgba8(t,logicalSize,i+ivec2(0,1),c01) ||
           !nativeActorRectTexelRgba8(t,logicalSize,i+ivec2(1,1),c11)) return false;
        c=mix(mix(c00,c10,d.x),mix(c01,c11,d.x),d.y);
    }
    c=floor(c+0.5)/255.0;
    return true;
}
)GLSL";
}

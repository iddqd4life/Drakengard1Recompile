#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string_view>

namespace drakengard {

// PAL CSFg model flags 0x8, group flag 0x8. The original VU program
// normalizes against the original normal's length, not the posed normal's
// length. weightedRawNormal includes RAW BYTE weights (0..255).
inline constexpr float NativeActorOverlayNormalScale=0.0019607841968536377f;

inline bool nativeActorOverlaySt(const std::array<float,3>& rawNormal,
        const std::array<float,3>& weightedRawNormal,std::array<float,2>& st) noexcept {
    const float length=std::sqrt(rawNormal[0]*rawNormal[0]+rawNormal[1]*rawNormal[1]+rawNormal[2]*rawNormal[2]);
    if(!(length>0) || !std::isfinite(length))return false;
    const float q=NativeActorOverlayNormalScale/length;
    const std::array<float,2> out{weightedRawNormal[0]*q+0.5f,weightedRawNormal[1]*q+0.5f};
    if(!std::isfinite(out[0]) || !std::isfinite(out[1]))return false;
    st=out;return true;
}

// The flag8 VU path omits the light matrix translation column. Color matrix
// translation remains active. Alpha byte comes from resource+0x78 (VI5).
// Use this alongside the ordinary lighting path, not in place of it.
inline bool nativeActorOverlayBaseRgba8(const std::array<float,16>& light,
        const std::array<float,16>& color,const std::array<float,3>& weightedRawNormal,
        uint8_t alpha,std::array<uint8_t,4>& output) noexcept {
    std::array<float,3> contribution{};
    for(size_t row=0;row<3;++row) {
        const float value=light[row]*weightedRawNormal[0]+light[4+row]*weightedRawNormal[1]+light[8+row]*weightedRawNormal[2];
        if(!std::isfinite(value))return false;
        contribution[row]=std::max(value,0.0f);
    }
    std::array<uint8_t,4> rgba{0,0,0,alpha};
    for(size_t row=0;row<3;++row) {
        const float value=color[row]*contribution[0]+color[4+row]*contribution[1]+color[8+row]*contribution[2]+color[12+row];
        if(!std::isfinite(value))return false;
        rgba[row]=uint8_t(std::clamp(value,0.0f,255.0f));
    }
    output=rgba;return true;
}

// EE PADDsw adds signed words in the secondary vertex RGBA packet.
// Keep the signed words separately: actual GS packed RGBA consumes the
// low bytes. The paired battlefield capture validates zero add only.
inline std::array<int32_t,4> nativeActorOverlayAddRgbaWords(const std::array<uint8_t,4>& base,
        const std::array<int32_t,4>& add) noexcept {
    std::array<int32_t,4> result{};
    for(size_t i=0;i<4;++i)
        result[i]=int32_t(std::clamp<int64_t>(int64_t(base[i])+add[i],
            std::numeric_limits<int32_t>::min(),std::numeric_limits<int32_t>::max()));
    return result;
}

// GPU counterpart of the verified branch. ST is normalized coordinates,
// Q=1; the secondary texture is separately identified by the material path.
inline constexpr std::string_view nativeActorOverlayGlsl=R"GLSL(
vec2 nativeActorOverlaySt(vec3 rawNormal, vec3 weightedRawNormal) {
    // All validated flag8 normals were nonzero. Reject invalid resource
    // normals at the scene boundary instead of inventing a fallback mapping.
    return weightedRawNormal.xy * (0.0019607841968536377 / length(rawNormal)) + vec2(0.5);
}
vec4 nativeActorOverlayBaseRgba8(mat4 lightMatrix, mat4 colorMatrix,
                                vec3 weightedRawNormal, float alphaByte) {
    vec3 contribution = max(mat3(lightMatrix) * weightedRawNormal, vec3(0.0));
    vec3 rgb = mat3(colorMatrix) * contribution + colorMatrix[3].rgb;
    return vec4(trunc(clamp(rgb, vec3(0.0), vec3(255.0))), alphaByte);
}
)GLSL";

} // namespace drakengard


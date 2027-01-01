#pragma once
// Original efwater.zim dynamic material import and native animation.
// The immutable input is two 64x64 index images and their original 256-color
// palettes. No guest graphics packets, VRAM addresses or graphics replay.
#include "native_terrain_mesh.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <span>
#include <string_view>

namespace native_terrain {
struct WaterImage {uint32_t imageOffset{},paletteOffset{};};
struct WaterSource {std::array<WaterImage,2> images{};};
inline bool parseWaterSource(std::span<const uint8_t> b,WaterSource& result) {
    // Verified PAL original efwater.wZIM revision, archive788 entry25.
    if(b.size()!=11328 || read32(b,0)!=0x4d495a77 || read32(b,4)!=100 ||
       read32(b,8)!=2 || read32(b,12)!=2 || read32(b,16)!=32 ||
       read32(b,20)!=112 || read32(b,24)!=192)return false;
    WaterSource out;
    for(uint32_t i=0;i<2;++i){
        size_t t=32+40*i,p=112+16*i;
        uint32_t image=read32(b,t),pal=read32(b,p);
        if(read32(b,t+4)!=i || read32(b,t+12)!=0x00400040 ||
           read32(b,t+20)!=4096 || read32(b,t+32)!=0x260 ||
           read32(b,p+4)!=1024 || !fits(image,160+4096,b.size()) ||
           !fits(pal,160+1024,b.size()))return false;
        // Exact data ranges and transfer dimensions validated at import only.
        if(read32(b,image+144)!=0x8100 || read32(b,image+148)!=0x08000000 ||
           read32(b,pal+144)!=0x8040 || read32(b,pal+148)!=0x08000000)return false;
        out.images[i]={image+160,pal+160};
    }
    if(out.images[0].imageOffset!=480 || out.images[1].imageOffset!=4768 ||
       out.images[0].paletteOffset!=9056 || out.images[1].paletteOffset!=10272)return false;
    result=out;return true;
}
struct WaterAnimation {std::array<std::array<uint16_t,2>,3> uv{};};
inline float waterCos(float x) noexcept {
    // Original CPU fn283FC4 range reduction and degree-eight polynomial.
    // Avoid replacing with std::cos: the original approximation changes Q4 UV.
    const auto f=[](uint32_t b){return std::bit_cast<float>(b);};
    int32_t n=int32_t(x*f(0x3ea2f983));
    n=(n+(n>0))/2; // for negative odd n, arithmetic shift floors instead.
    // Reconstruct arithmetic shift for negative, odd pre-shift values.
    int32_t raw=int32_t(x*f(0x3ea2f983));
    if(raw<0 && (raw&1))--n;
    float t=x-float(n)*f(0x40c90fdb),s=t*t,s2=s*s,s3=s*s2,s4=s*s3;
    float r=1.f+(-.5f*s);r=r+f(0x3d2aaaab)*s2;
    r=r+f(0xbab60b6a)*s3;return r+f(0x37d00de4)*s4;
}
inline bool waterAnimation(float t,uint32_t mode,WaterAnimation& result) noexcept {
    // Restrict conversion to finite safe original operating values.
    if(!std::isfinite(t) || std::abs(t)>1000000.f)return false;
    float a=t*std::bit_cast<float>(0x3f490fdau),b=t*std::bit_cast<float>(0x3fc90fdau);
    auto q=[](float v){return uint16_t(uint32_t(int32_t(v))&1023u);};
    WaterAnimation out{}; out.uv={{
        {{q(t*(-64.f)+64.f*waterCos(a)),q(t*16.f+64.f*waterCos(b))}},
        {{q(t*128.f+32.f*waterCos(b+1.f)),q(t*32.f+64.f*waterCos(a+1.f))}},
        {{q(t*160.f+48.f*waterCos(b+2.f)),q(t*16.f+128.f*waterCos(a+2.f))}}
    }};
    if(mode){
        out.uv[0][1]=(out.uv[0][1]+q((t*20.f)*16.f))&1023u;
        out.uv[1][1]=(out.uv[1][1]+q((t*18.f)*16.f))&1023u;
        out.uv[2][1]=(out.uv[2][1]+q((t*19.f)*16.f))&1023u;
    }
    result=out;return true;
}
inline bool waterAnimationFromRam(std::span<const uint8_t> ram,WaterAnimation& result) noexcept {
    // fn22B6F0/22B73C global initialization; fn22B778 writes time;
    // fn22B7C0 mode; fn22B7CC callback table = 0x549f80, +0xC fn22B5A4.
    constexpr size_t object=0x466cb0;
    if(!fits(object,20,ram.size()) || read32(ram,object+8)!=0x549f80 ||
       !fits(0x549f8c,4,ram.size()) || read32(ram,0x549f8c)!=0x22b5a4)return false;
    return waterAnimation(std::bit_cast<float>(read32(ram,object+12)),read32(ram,object+16),result);
}
inline uint8_t waterFirst(uint8_t src,uint8_t alpha) noexcept {
    return uint8_t(std::min(255u,uint32_t(src)*alpha/128u));
}
inline uint8_t waterNext(uint8_t src,uint8_t dst,uint8_t alpha) noexcept {
    int delta=(int(dst)-int(src))*int(alpha);
    int scaled=delta>=0?delta/128:-((-delta+127)/128);
    return uint8_t(std::clamp(int(dst)+scaled,0,255));
}
// GPU composition. Pass supplied original indices as R8UI array (2 layers)
// and original CSM1 CLUT as RGBA8UI rows (2). pixelCenter is in explicit
// top-left 256x256 coordinates. Filter is caller-selected until validated;
// bilinear follows the original source wZIM record TEX1=0x260 metadata,
// but producer does not set TEX1 in captured packets.
inline constexpr std::string_view nativeWaterGlsl=R"GLSL(
ivec4 nativeWaterFetch(usampler2DArray indices,usampler2D palettes,int layer,ivec2 xy) {
    ivec2 wrapped=xy&ivec2(63);
    uint index=texelFetch(indices,ivec3(wrapped,layer),0).r;
    uint clut=(index&~24u)|((index&8u)<<1u)|((index&16u)>>1u);
    return ivec4(texelFetch(palettes,ivec2(int(clut),layer),0));
}
ivec4 nativeWaterSample(usampler2DArray indices,usampler2D palettes,int layer,vec2 uv,bool linearFilter) {
    if(!linearFilter)return nativeWaterFetch(indices,palettes,layer,ivec2(floor(uv)));
    vec2 p=uv-vec2(0.5),f=fract(p);ivec2 a=ivec2(floor(p));
    vec4 lo=mix(vec4(nativeWaterFetch(indices,palettes,layer,a)),vec4(nativeWaterFetch(indices,palettes,layer,a+ivec2(1,0))),f.x);
    vec4 hi=mix(vec4(nativeWaterFetch(indices,palettes,layer,a+ivec2(0,1))),vec4(nativeWaterFetch(indices,palettes,layer,a+ivec2(1,1))),f.x);
    return ivec4(floor(mix(lo,hi,f.y)+vec4(0.5)));
}
ivec3 nativeWaterNext(ivec3 dst,ivec4 src) {
    return clamp(dst+(((dst-src.rgb)*src.a)>>7),ivec3(0),ivec3(255));
}
ivec4 nativeWaterCompose(usampler2DArray indices,usampler2D palettes,vec2 pixelCenter,ivec2 offsets[3],bool linearFilter) {
    // Neutral original vertex RGBA128. First sprite input1 wraps once,
    // input0 wraps twice then four times, on one 256x256 native target.
    ivec4 a=nativeWaterSample(indices,palettes,1,(vec2(offsets[0])+pixelCenter*4.0)/16.0,linearFilter);
    ivec3 rgb=clamp((a.rgb*a.a)>>7,ivec3(0),ivec3(255));
    rgb=nativeWaterNext(rgb,nativeWaterSample(indices,palettes,0,(vec2(offsets[1])+pixelCenter*8.0)/16.0,linearFilter));
    rgb=nativeWaterNext(rgb,nativeWaterSample(indices,palettes,0,(vec2(offsets[2])+pixelCenter*16.0)/16.0,linearFilter));
    return ivec4(rgb,48); // final original alpha-only fill, preserve RGB.
}
)GLSL";
} // namespace native_terrain




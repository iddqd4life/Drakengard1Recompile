#pragma once
#include "native_sky_trace.h"
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <vector>

namespace drakengard {
// Translation of original *semantic* sky camera + direction ring into desktop
// 2D triangle strips, from 22ce9c / 22cca4 / 22bfe4 / 22cd4c. Inputs are
// original pre-packet world direction vectors and the original camera columns,
// never GS packets/VRAM. Compare against same-frame geometry diagnostics before
// enabling this path. Float calculations deliberately use ordered operations.
struct NativeSkyViewport { float originX=1728.f,originY=1808.f; };
struct NativeSkyProjectedPoint {
    float x{},y{}; // guest fixed-point screen position, 1/16-pixel granularity
    uint8_t outcode{}; bool valid{};
};
struct NativeSkyVertex {
    float x{},y{}; // desktop framebuffer pixel coordinate; depth always zero
    float u{},v{}; // original texture coordinates in texels, not normalized
    uint8_t alpha{};
};
struct NativeSkyQuad { std::array<NativeSkyVertex,4> vertices{}; };
struct NativeSkyProjection {
    std::vector<NativeSkyQuad> quads;
    unsigned pointsValid{},pointsInvalid{},rejectedInvalid{},rejectedClip{};
};
// A successfully projected original source can have no visible sky. Every
// original ring point and candidate quad must be accounted for; absent or
// truncated source is not equivalent to a fully rejected sky.
inline bool nativeSkyProjectionEmptyComplete(const NativeSkyProjection& p)noexcept {
    return p.quads.empty()&&p.pointsValid<=672&&p.pointsInvalid<=672&&p.pointsValid+p.pointsInvalid==21u*32u&&p.rejectedInvalid<=640&&p.rejectedClip<=640&&p.rejectedInvalid+p.rejectedClip==20u*32u;
}
inline float nativeSkyCosPolynomial(float f) noexcept {
    // 22cf90..22cff4, original exact float constants. f = bandScale*angleStep.
    const float f2=f*f, f4=f2*f2, f6=f4*f2, f8=f6*f2;
    float v=1.f+(-0.5f*f2);
    v=v+std::bit_cast<float>(0x3d2aaaabu)*f4;
    v=v+std::bit_cast<float>(0xbab60b6au)*f6;
    v=v+std::bit_cast<float>(0x37d00de4u)*f8;
    return v;
}
inline NativeSkyProjectedPoint nativeSkyProjectPoint(const NativeSkyInput& s,unsigned band,unsigned index) noexcept {
    if(band>20||index>=32)return {};
    const float scale=1.f-float(band)*0.0625f;
    const float c=nativeSkyCosPolynomial(scale*s.angleStep);
    const auto* a=s.ring.data()+index*4;
    std::array<float,4> p{};
    // 22cf64..22cffc reloads the three camera columns each band; scales X,Z
    // by the original cosine polynomial, Y by linear bandScale. Last column
    // is explicitly replaced by (0,0,0,1) at 22cf80.
    for(size_t k=0;k<4;++k){
        const float cx=s.columns[k]*c,cy=s.columns[4+k]*scale,cz=s.columns[8+k]*c;
        p[k]=((cx*a[0]+cy*a[1])+cz*a[2])+(k==3?a[3]:0.f);
    }
    // 22c014 rejects W sign/zero MAC flag; 22c044..22c06c reject XY
    // outside the original [0,4096] guard area via cleared sticky sign/zero.
    if(!(p[3]>0.f)||!std::isfinite(p[3]))return {};
    const float q=1.f/p[3],x=p[0]*q,y=p[1]*q;
    if(!(x>0.f&&x<4096.f&&y>0.f&&y<4096.f))return {};
    // 22c074..22c094: two clip comparisons and mask 0xcc retain X outcode
    // from first comparison against clip.z, Y outcode against clip.w.
    const float dx=x-s.clip[0],dy=y-s.clip[1];
    const uint8_t mask=uint8_t((dx < -s.clip[2]?0x40:0)|(dx>s.clip[2]?0x80:0)|
                               (dy < -s.clip[3]?4:0)|(dy>s.clip[3]?8:0));
    // 22c038: vftoi4 truncation before packed screen XY; 22cd4c emits Z=0.
    return {std::trunc(x*16.f)/16.f,std::trunc(y*16.f)/16.f,mask,true};
}
inline bool projectNativeSky(const NativeSkyInput& s,NativeSkyViewport vp,NativeSkyProjection& out){
    if(!std::isfinite(s.angleStep)||!std::isfinite(vp.originX)||!std::isfinite(vp.originY)||
       !std::isfinite(s.clip[0])||!std::isfinite(s.clip[1])||!(s.clip[2]>0.f)||!(s.clip[3]>0.f)||s.alpha>255)return false;
    for(float a:s.columns)if(!std::isfinite(a))return false;
    for(float a:s.ring)if(!std::isfinite(a))return false;
    NativeSkyProjection result;result.quads.reserve(20*32);
    std::array<NativeSkyProjectedPoint,32> ring[2]{};
    for(unsigned b=0;b<=20;++b){
        auto& current=ring[b&1];
        for(unsigned j=0;j<32;++j){current[j]=nativeSkyProjectPoint(s,b,j);if(current[j].valid)++result.pointsValid;else ++result.pointsInvalid;}
        if(!b)continue; // first 22ce9c ring has no previous valid ring mask
        auto& previous=ring[(b-1)&1];
        for(unsigned j=0;j<32;++j){
            const unsigned next=(j+1)&31; // 22cca4 duplicates first ring vertex at end
            const std::array points{previous[j],previous[next],current[j],current[next]};
            if(!points[0].valid||!points[1].valid||!points[2].valid||!points[3].valid){++result.rejectedInvalid;continue;}
            // 22cd90..22cdb8: intersect both ring validity masks, then reject
            // only when all four vertices share a nonzero clip outcode.
            if(points[0].outcode&points[1].outcode&points[2].outcode&points[3].outcode){++result.rejectedClip;continue;}
            // 22cdc0..22cdec: U starts at 8/16, adds 31 each sector, wraps
            // after 992. V top row begins with +0.5 texel, bottom unshifted.
            // 22d0b8..22d0cc: final bottom row alpha is zero; RGB=128.
            const float u=0.5f+31.f*float(j),v=16.f*float(b-1)+0.5f;
            const std::array<float,4> us{u,u+31.f,u,u+31.f};
            const std::array<float,4> vs{v,v,16.f*float(b),16.f*float(b)};
            NativeSkyQuad quad;
            for(size_t k=0;k<4;++k){const auto& xy=points[k];quad.vertices[k]={xy.x-vp.originX,xy.y-vp.originY,us[k],vs[k],uint8_t(b==20&&k>=2?0:s.alpha)};}
            result.quads.push_back(quad);
        }
    }
    out=std::move(result);return true;
}
} // namespace drakengard

#pragma once
// CPU-only reference for validating a future native GPU polygon-clipping
// implementation. Never called by the game renderer or a CPU graphics fallback.
#include "native_terrain_fog.h"
#include "native_scene_depth.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace native_terrain::clip_reference {
// PAL map_a1 descriptor303, material pair53, actual frame4556/GS field6468:
// xMin=viewportX-1, xMax=viewportX+width+1, yMax=viewportY+height.
// The proposed yMin=viewportY-1 was not exercised by those generated tags.
// This reference therefore takes bounds explicitly and does not assert a
// universal guardband or a separate W/near-Z plane.
struct Bounds {double xmin{},xmax{},ymin{},ymax{};};
struct Vertex {
    std::array<double,4> h{}; // homogeneous X,Y,Z,W before divide
    std::array<double,2> uv{}; // original normalized UV, before STQ
    // Carry RGBA through intersections as candidate linear attributes;
    // constant color is verified in descriptor303, varying color is not.
    std::array<double,4> rgba{};
};
enum class Status { Inside, Outside, Clipped, InvalidOrSingular };
struct Polygon { Status status{Status::InvalidOrSingular}; std::vector<Vertex> vertices; };
struct Quantized {
    uint16_t x{},y{}; // 12.4 coordinates, successful guardband projections
    uint32_t z{};    // packed XYZF2 Z after FTOI4 and shift
    uint8_t fog{};
    double q{},s{},t{},w{};
};

inline bool valid(const Bounds& b) noexcept {
    return std::isfinite(b.xmin)&&std::isfinite(b.xmax)&&std::isfinite(b.ymin)&&std::isfinite(b.ymax)&&
        b.xmin<b.xmax&&b.ymin<b.ymax;
}
inline bool valid(const Vertex& v) noexcept {
    auto finite=[](const auto& a){return std::all_of(a.begin(),a.end(),[](double x){return std::isfinite(x);});};
    return finite(v.h)&&finite(v.uv)&&finite(v.rgba);
}
inline std::array<double,4> distances(const Bounds& b,const Vertex& v) noexcept {
    const auto& h=v.h;
    return {h[0]-b.xmin*h[3],b.xmax*h[3]-h[0],h[1]-b.ymin*h[3],b.ymax*h[3]-h[1]};
}
inline bool inside(const Bounds& b,const Vertex& v) noexcept {
    if(v.h[3]<=0)return false;
    auto d=distances(b,v);
    return std::all_of(d.begin(),d.end(),[](double q){return q>=0;});
}
inline Vertex intersection(const Vertex& a,const Vertex& b,double t) noexcept {
    Vertex out;
    auto mix=[t](auto& dst,const auto& x,const auto& y) {
        for(size_t i=0;i<dst.size();++i)dst[i]=x[i]+(y[i]-x[i])*t;
    };
    mix(out.h,a.h,b.h);mix(out.uv,a.uv,b.uv);mix(out.rgba,a.rgba,b.rgba);
    return out;
}
inline Polygon clipTriangle(const Bounds& bounds,const std::array<Vertex,3>& triangle) {
    if(!valid(bounds)||!std::all_of(triangle.begin(),triangle.end(),[](const auto& v){return valid(v);}))
        return {};
    if(std::all_of(triangle.begin(),triangle.end(),[&](const auto& v){return inside(bounds,v);}))
        return {Status::Inside,std::vector<Vertex>(triangle.begin(),triangle.end())};
    std::vector<Vertex> poly(triangle.begin(),triangle.end()), next;
    // Sutherland-Hodgman in homogeneous coordinates. Plane order is one
    // reproducible candidate; observed GIF output may rotate/reorder polygons
    // or retain degenerate duplicates. Do not equate this output to original
    // strip issue/winding before a separate verification.
    for(size_t p=0;p<4 && !poly.empty();++p){
        next.clear();next.reserve(poly.size()+1);
        Vertex a=poly.back();double da=distances(bounds,a)[p];
        for(const auto& b:poly){
            double db=distances(bounds,b)[p];
            if((da>=0)!=(db>=0)){
                double denominator=da-db;
                if(!std::isfinite(denominator)||denominator==0)return {};
                double t=da/denominator;
                auto v=intersection(a,b,t);
                if(!valid(v))return {};
                next.push_back(v);
            }
            if(db>=0)next.push_back(b);
            a=b;da=db;
        }
        poly.swap(next);
    }
    if(poly.size()<3)return {Status::Outside,{}};
    // Four intersecting viewport planes constrain W>=0. A degenerate W=0
    // intersection cannot be projected; actual near/guard fallback remains
    // unresolved, so reject instead of inventing an epsilon/extra plane.
    if(std::any_of(poly.begin(),poly.end(),[](const auto& v){return v.h[3]<=0||!valid(v);}))
        return {Status::InvalidOrSingular,{}};
    return {Status::Clipped,std::move(poly)};
}
inline bool quantize(const Vertex& v,const Fog& fog,Quantized& out) noexcept {
    if(!valid(v)||!validFog(fog)||v.h[3]<=0)return false;
    const double w=v.h[3],q=1.0/w;
    const double x=std::trunc(v.h[0]*q*16.0),y=std::trunc(v.h[1]*q*16.0);
    const double z=std::trunc(v.h[2]*q*16.0);
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||x<0||x>65535||y<0||y>65535)
        return false;
    const auto fixed=static_cast<int32_t>(std::clamp(z,double(std::numeric_limits<int32_t>::min()),
                                                    double(std::numeric_limits<int32_t>::max())));
    out={static_cast<uint16_t>(x),static_cast<uint16_t>(y),drakengard::nativeScenePackedXyzf2Z(fixed),
         fogFactor(fog,static_cast<float>(w)),q,v.uv[0]*q,v.uv[1]*q,w};
    return std::isfinite(out.s)&&std::isfinite(out.t)&&std::isfinite(out.q);
}
} // namespace native_terrain::clip_reference


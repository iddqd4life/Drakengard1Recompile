#pragma once
#include <string_view>

namespace native_terrain {
// Shader-side polygon reference for future native geometry/compute stages.
// Include nativeTerrainFogGlsl and drakengard::nativeSceneDepthGlsl before
// this source (fog factor and FTOI4 packed Z conversion). No packet replay.
//
// Caller supplies explicit homogeneous guardband bounds:
//   bounds = (xmin,xmax,ymin,ymax) in projected pixel coordinates.
// For the observed Chapter1 Verse2 terrain pair53, xmin=1727,xmax=2369,
// ymax=2288 were verified against original generated GS vertices. The
// suggested ymin=1807 was not exercised; no independent W/Z-near plane is
// assumed. A singular W=0 result is rejected rather than offset by epsilon.
// Polygon output is cyclic in this implementation, not an assertion of the
// original triangle-strip reorder/ADC issue sequence. Varying RGBA clipping
// is a linear candidate; constant RGBA and generated UV are verified.
inline constexpr std::string_view nativeTerrainClipGlsl=R"GLSL(
struct NativeTerrainClipVertex {
    vec4 h;
    vec2 uv;
    vec4 rgba;
};
struct NativeTerrainClipFinal {
    uvec4 xyzf; // fixed 12.4 x,y; shifted packed Z; fog byte
    vec4 stqw;  // S=u/W,T=v/W,Q=1/W,W
    vec4 rgba;
};
const uint NATIVE_TERRAIN_CLIP_INVALID=0u;
const uint NATIVE_TERRAIN_CLIP_INSIDE=1u;
const uint NATIVE_TERRAIN_CLIP_OUTSIDE=2u;
const uint NATIVE_TERRAIN_CLIP_GENERATED=3u;
bool nativeTerrainClipFinite4(vec4 v){return !any(isnan(v))&&!any(isinf(v));}
bool nativeTerrainClipFinite(NativeTerrainClipVertex v){
    return nativeTerrainClipFinite4(v.h)&&nativeTerrainClipFinite4(vec4(v.uv,0.0,0.0))&&
           nativeTerrainClipFinite4(v.rgba);
}
vec4 nativeTerrainClipDistances(vec4 bounds,vec4 h){
    return vec4(h.x-bounds.x*h.w,bounds.y*h.w-h.x,
                h.y-bounds.z*h.w,bounds.w*h.w-h.y);
}
bool nativeTerrainClipInside(vec4 bounds,NativeTerrainClipVertex v){
    return v.h.w>0.0 && all(greaterThanEqual(nativeTerrainClipDistances(bounds,v.h),vec4(0.0)));
}
NativeTerrainClipVertex nativeTerrainClipIntersection(
    NativeTerrainClipVertex a,NativeTerrainClipVertex b,float t){
    NativeTerrainClipVertex outV;
    outV.h=a.h+(b.h-a.h)*t;outV.uv=a.uv+(b.uv-a.uv)*t;
    outV.rgba=a.rgba+(b.rgba-a.rgba)*t;return outV;
}
// At most 7 vertices for a triangle clipped against 4 half-spaces. Capacity
// is checked before each write, including degenerate duplicates. Return
// status independently of count; never emit stale/partial invalid geometry.
uint nativeTerrainClipHomogeneousTriangle(vec4 bounds,
    NativeTerrainClipVertex triangle[3],out NativeTerrainClipVertex result[7],
    out uint resultCount){
    resultCount=0u;
    if(!nativeTerrainClipFinite4(bounds)||bounds.x>=bounds.y||bounds.z>=bounds.w)
        return NATIVE_TERRAIN_CLIP_INVALID;
    bool allInside=true;
    for(uint i=0u;i<3u;++i){
        if(!nativeTerrainClipFinite(triangle[i]))return NATIVE_TERRAIN_CLIP_INVALID;
        allInside=allInside&&nativeTerrainClipInside(bounds,triangle[i]);
    }
    if(allInside){
        for(uint i=0u;i<3u;++i)result[i]=triangle[i];
        resultCount=3u;return NATIVE_TERRAIN_CLIP_INSIDE;
    }
    NativeTerrainClipVertex poly[7],next[7];
    uint count=3u;
    for(uint i=0u;i<3u;++i)poly[i]=triangle[i];
    for(uint p=0u;p<4u && count!=0u;++p){
        uint n=0u;
        NativeTerrainClipVertex a=poly[count-1u];
        float da=nativeTerrainClipDistances(bounds,a.h)[p];
        for(uint i=0u;i<count;++i){
            NativeTerrainClipVertex b=poly[i];
            float db=nativeTerrainClipDistances(bounds,b.h)[p];
            if((da>=0.0)!=(db>=0.0)){
                float denominator=da-db;
                if(n>=7u||denominator==0.0||isnan(denominator)||isinf(denominator))
                    return NATIVE_TERRAIN_CLIP_INVALID;
                NativeTerrainClipVertex v=nativeTerrainClipIntersection(a,b,da/denominator);
                if(!nativeTerrainClipFinite(v))return NATIVE_TERRAIN_CLIP_INVALID;
                next[n++]=v;
            }
            if(db>=0.0){
                if(n>=7u)return NATIVE_TERRAIN_CLIP_INVALID;
                next[n++]=b;
            }
            a=b;da=db;
        }
        count=n;
        for(uint i=0u;i<count;++i)poly[i]=next[i];
    }
    if(count<3u)return NATIVE_TERRAIN_CLIP_OUTSIDE;
    for(uint i=0u;i<count;++i){
        if(poly[i].h.w<=0.0||!nativeTerrainClipFinite(poly[i]))return NATIVE_TERRAIN_CLIP_INVALID;
    }
    for(uint i=0u;i<count;++i)result[i]=poly[i];
    resultCount=count;return NATIVE_TERRAIN_CLIP_GENERATED;
}
bool nativeTerrainClipFinalize(NativeTerrainClipVertex v,vec2 fogNearFar,
                              out NativeTerrainClipFinal outV){
    if(!nativeTerrainClipFinite(v)||v.h.w<=0.0||
       any(isnan(fogNearFar))||any(isinf(fogNearFar)))return false;
    float q=1.0/v.h.w;
    vec2 xy=trunc((v.h.xy*q)*16.0);
    if(any(isnan(xy))||any(isinf(xy))||any(lessThan(xy,vec2(0.0)))||
       any(greaterThan(xy,vec2(65535.0))))return false;
    // Quantize only after the homogeneous clip generated this vertex.
    uint z=uint(nativeSceneVertexGsZ(v.h));
    uint f=uint(nativeTerrainFogFactor(fogNearFar.x,fogNearFar.y,v.h.w));
    outV.xyzf=uvec4(uvec2(xy),z,f);outV.stqw=vec4(v.uv*q,q,v.h.w);outV.rgba=v.rgba;
    return nativeTerrainClipFinite4(outV.stqw);
}
)GLSL";
} // namespace native_terrain


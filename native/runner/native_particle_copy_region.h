#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
namespace drakengard {
// Authored XY16 are exact fixed coordinates already sent to the billboard VS,
// not a CPU approximation of an unprojected shader input. VS clip.w is 1.
// With viewport 640x480 and lower-left origin, viewport XY are x/16-1728,
// 2288-y/16. Clipping and either triangle (even a folded strip) cannot leave
// the convex hull of these projected positions. Guard2 pixels conservatively
// covers bounded float operations and subpixel raster quantization. Every
// sampled destination texel is gl_FragCoord.xy in this rectangle.
struct NativeParticleCopyRegion {int32_t x,y,width,height;};
inline std::optional<NativeParticleCopyRegion> nativeParticleCopyRegion(const std::array<float,16>& corners,int32_t w,int32_t h) noexcept {
 if(w!=640||h!=480)return {};
 int32_t x0=65535,y0=65535,x1=0,y1=0;
 for(unsigned i=0;i<4;i++){const float x=corners[4*i],y=corners[4*i+1];
  if(!std::isfinite(x)||!std::isfinite(y)||x<0||x>65535||y<0||y>65535||std::trunc(x)!=x||std::trunc(y)!=y)return {};
  x0=std::min(x0,int32_t(x));x1=std::max(x1,int32_t(x));y0=std::min(y0,int32_t(y));y1=std::max(y1,int32_t(y));
 }
 constexpr int32_t guard=2;
 // Exact integer floor/ceil: arguments are nonnegative authored XY16.
 const int32_t left=std::clamp(x0/16-1728-guard,0,w),right=std::clamp((x1+15)/16-1728+guard,0,w);
 const int32_t bottom=std::clamp(2288-(y1+15)/16-guard,0,h),top=std::clamp(2288-y0/16+guard,0,h);
 // Empty bounds retain original full copy/draw (no new culling decision).
 if(left>=right||bottom>=top)return {};
 return NativeParticleCopyRegion{left,bottom,right-left,top-bottom};
}
}

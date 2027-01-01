#pragma once
#include "native_terrain_mesh.h"
#include <cmath>

namespace native_terrain {
struct InstancePlacement {
    uint32_t recordOffset{}, group{};
    std::array<char,32> resourceName{}, instanceName{};
    // Preserve original parameters: likely Euler XYZ, translation XYZ, bound.
    // Transform/placement convention is not yet a rendering contract.
    std::array<float,7> parameters{};
};
// Build only the ordinary instance transform from scene metadata, not visual vertices.
// This matches the column order R_y * R_x * R_z used by original fn_1221A8.
// Dynamic obj_ placements use an additional matrix/actor registration path.
inline bool ordinaryInstanceTransform(const InstancePlacement& p,std::array<float,16>& out) {
    for(size_t i=0;i+4<=p.resourceName.size() && p.resourceName[i];++i)
        if(p.resourceName[i]=='o' && p.resourceName[i+1]=='b' &&
           p.resourceName[i+2]=='j' && p.resourceName[i+3]=='_') return false;
    for(float a:p.parameters) if(!std::isfinite(a)) return false;
    float sx=std::sin(p.parameters[0]),cx=std::cos(p.parameters[0]);
    float sy=std::sin(p.parameters[1]),cy=std::cos(p.parameters[1]);
    float sz=std::sin(p.parameters[2]),cz=std::cos(p.parameters[2]);
    out={cy*cz+sx*sy*sz,cx*sz,-sy*cz+sx*cy*sz,0,
         -cy*sz+sx*sy*cz,cx*cz,sy*sz+sx*cy*cz,0,
         cx*sy,-sx,cx*cy,0,
         p.parameters[3],p.parameters[4],p.parameters[5],1};
    return true;
}
inline bool parseInstancePlacements(std::span<const uint8_t> b,const Mesh& geometry,
                                    std::vector<InstancePlacement>& result) {
    if(b.size()<4 || b.size()>UINT32_MAX) return false;
    uint32_t count=read32(b,0);
    if(count!=(b.size()-4)/96 || (b.size()-4)%96) return false;
    std::vector<InstancePlacement> out;
    out.reserve(count);
    for(uint32_t i=0;i<count;++i) {
        size_t o=4+size_t(i)*96;
        InstancePlacement p;p.recordOffset=uint32_t(o);
        for(size_t j=0;j<32;++j) {
            p.resourceName[j]=char(b[o+j]);p.instanceName[j]=char(b[o+32+j]);
        }
        p.group=read32(b,o+64);
        if(p.group>=geometry.groups.size()) return false;
        for(size_t j=0;j<7;++j) {
            p.parameters[j]=std::bit_cast<float>(read32(b,o+68+j*4));
            if(!std::isfinite(p.parameters[j])) return false;
        }
        out.push_back(p);
    }
    result=std::move(out);return true;
}
} // namespace native_terrain



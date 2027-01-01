#pragma once
#include "native_terrain_fog.h"
#include "native_terrain_variants.h"
#include "native_terrain_texture.h"

namespace native_terrain {
struct DualTextureBinding {
    uint16_t textureIndex{},paletteIndex{};
};
struct DualMaterialBinding {
    uint32_t primaryOrdinal{},secondaryOrdinal{};
    DualTextureBinding primary{},secondary{};
};
// For selected cluster/pass/LOD lists. The second material index is header.y,
// NOT primary+1. Verified against 335 actual matching GS strip pairs.
inline bool resolveDualMaterial(std::span<const uint8_t> bytes,const Mesh& mesh,
                                const VariantStrip& strip,uint32_t listA,uint32_t listB,
                                DualMaterialBinding& result) {
    if(strip.descriptor>=mesh.descriptors.size() ||
       (strip.type!=0x100 && strip.type!=0x20000))return false;
    const auto& d=mesh.descriptors[strip.descriptor];
    if(d.type!=strip.type || !fits(d.payloadOffset,d.payloadLength,bytes.size()))return false;
    size_t end=size_t(d.payloadOffset)+d.payloadLength;
    if(strip.materialHeaderOffset<d.payloadOffset || !fits(strip.materialHeaderOffset,16,end) ||
       strip.vertexCount<3 || strip.vertexCount>(strip.type==0x100?41u:9u))return false;
    uint32_t p=strip.materialHeaderOffset;
    if(read32(bytes,p)!=strip.materialOrdinal || read32(bytes,p+8) || read32(bytes,p+12))return false;
    uint32_t primary=strip.materialOrdinal,secondary=read32(bytes,p+4);
    if(listA<mesh.sections[4] || !fits(listA,2,mesh.sections[5]) ||
       listB<mesh.sections[6] || !fits(listB,2,mesh.sections[7]) ||
       !fits(listA,2,bytes.size()) || !fits(listB,2,bytes.size()))return false;
    uint32_t countA=uint32_t(bytes[listA])+bytes[listA+1],countB=uint32_t(bytes[listB])+bytes[listB+1];
    if(primary>=countA || primary>=countB || secondary>=countA || secondary>=countB ||
       !fits(listA+2,countA*2,mesh.sections[5]) || !fits(listB+2,countB*2,mesh.sections[7]) ||
       !fits(listA+2,countA*2,bytes.size()) || !fits(listB+2,countB*2,bytes.size()))return false;
    DualMaterialBinding out;out.primaryOrdinal=primary;out.secondaryOrdinal=secondary;
    out.primary={read16(bytes,listA+2+primary*2),read16(bytes,listB+2+primary*2)};
    out.secondary={read16(bytes,listA+2+secondary*2),read16(bytes,listB+2+secondary*2)};
    for(auto b:{out.primary,out.secondary})
        if(b.textureIndex>=mesh.headerCounts[3] || b.paletteIndex>=mesh.headerCounts[4])return false;
    result=out;return true;
}

// Actual fixed-function state decoded from the PAL dual-program paths
// fn253A80/fn2545D4 and shared PC0xA, corroborated in geometry-6188.
// Do not merge these passes: secondary uses separate UV and RGBA, retains
// destination alpha and depth even for zero vertex/texture alpha.
struct DualPassSemantics {
    uint32_t test{};
    uint64_t alpha{};
    bool writesRgb{},writesAlpha{},writesDepth{};
    uint8_t vertexAlpha{}; // primary 128; secondary varies by vertex
};
inline DualPassSemantics dualPrimaryPass(uint32_t pass,uint8_t alphaReference,
                                         uint8_t modulatedSourceAlpha) noexcept {
    const bool rgbOnly=pass==2;
    return {rgbOnly?0x53001u:(0x5100du|(uint32_t(alphaReference)<<4)),
            0x8000000044ull,true,!rgbOnly,
            !rgbOnly && modulatedSourceAlpha>alphaReference,128};
}
inline DualPassSemantics dualSecondaryPass(uint8_t vertexAlpha) noexcept {
    return {0x53001u,0x8000000044ull,true,false,false,vertexAlpha};
}
inline uint8_t dualModulate(uint8_t texel,uint8_t vertex) noexcept {
    return uint8_t(std::min(255u,(uint32_t(texel)*vertex)>>7));
}
// Native exact color blend for integer RGB channels (GS ALPHA=0x44):
// ((src-dst)*src.a >> 7)+dst. Explicit floor for negative deltas.
inline uint8_t dualBlend(uint8_t src,uint8_t dst,uint8_t alpha) noexcept {
    int delta=(int(src)-int(dst))*int(alpha);
    int scaled=delta>=0?delta/128:-((-delta+127)/128);
    return uint8_t(std::clamp(int(dst)+scaled,0,255));
}
} // namespace native_terrain



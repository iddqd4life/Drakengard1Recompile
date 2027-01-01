#pragma once
// Static KVM packed visual mesh variants. This is asset import, not a graphics command interpreter.
// Only exact observed record grammars are accepted; raw auxiliary fields remain opaque.
#include "native_terrain_mesh.h"
#include <algorithm>
#include <array>
#include <span>
#include <vector>

namespace native_terrain {
struct VariantStrip {
    uint32_t descriptor{}, type{}, vertexCount{}, tagOffset{}, tagFlags{};
    uint32_t materialOrdinal{noOffset}, materialHeaderOffset{noOffset};
    uint32_t positionOffset{}, normalOffset{noOffset}, uvOffset{}, secondaryUvOffset{noOffset};
    uint32_t rgbOffset{}, rgbaOffset{noOffset}, stateOffset{noOffset};
    uint32_t batchIndex{};
};
struct VariantBatch {
    uint32_t descriptor{}, type{}, firstStrip{}, stripCount{}, vertexCount{};
    // Raw 16-byte state records associated with this batch. Which strip consumes
    // which persistent slot is not yet verified; never invent a state binding.
    std::array<uint32_t, 13> stateSlotOffsets{};
};
struct VariantMesh {
    std::vector<VariantStrip> strips;
    std::vector<VariantBatch> batches;
};
inline bool parseVariants(std::span<const uint8_t> bytes, const Mesh& mesh, VariantMesh& output) {
    VariantMesh out;
    for (uint32_t id=0; id<mesh.descriptors.size(); ++id) {
        const auto& d=mesh.descriptors[id];
        const bool ordinary=d.type==2, dualBatch=d.type==0x100, dualStrip=d.type==0x20000;
        if(!ordinary && !dualBatch && !dualStrip) continue;
        size_t p=d.payloadOffset;
        if(!fits(p,d.payloadLength,bytes.size())) return false;
        size_t end=p+d.payloadLength;
        uint32_t material=noOffset, materialHeader=noOffset, materialCount=0;
        uint64_t vertices=0, triangles=0;
        std::array<uint32_t,13> stateSlots; stateSlots.fill(noOffset);
        const auto take=[&](uint32_t code, uint32_t stride, uint32_t count, uint32_t& off) {
            size_t len=(size_t(stride)*count+3)&~size_t(3);
            if(!fits(p,4+len,end) || read32(bytes,p)!=code) return false;
            off=uint32_t(p+4); p+=4+len; return true;
        };
        const auto tag=[&](uint32_t off,bool final,uint32_t& count,uint32_t& flags) {
            uint32_t n=read32(bytes,off);
            count=n&0x7fff; flags=read32(bytes,off+12);
            return (n&~0x7fffu)==(final?0x8000u:0u) && count>=3 &&
                count<=(final?9u:45u) && read32(bytes,off+4)==0x303e4000 &&
                read32(bytes,off+8)==0x412 && (flags==0 || flags==4096);
        };
        while(p<end) {
            if(!fits(p,4,end)) return false;
            uint32_t w=read32(bytes,p);
            if(w==0 || w==0x11000000 || w==0x14000000 || w==0x14000200 ||
                (!ordinary && w==0x1400000a)) {p+=4;continue;}
            if(w==0x6c014398) {
                if(!take(w,16,1,materialHeader)) return false;
                material=read32(bytes,materialHeader); ++materialCount;
                if(read32(bytes,materialHeader+4)!=(ordinary?0u:1u) ||
                   read32(bytes,materialHeader+8) || read32(bytes,materialHeader+12)) return false;
                if(d.materialListOffset!=noOffset &&
                   (!fits(d.materialListOffset,2,bytes.size()) ||
                    material>=uint32_t(bytes[d.materialListOffset])+bytes[d.materialListOffset+1])) return false;
                continue;
            }
            if(!dualStrip && (w&0xffff0000u)==0x6c010000u &&
                (w&0xffffu)>=(ordinary?0xc00du:0xc00cu) &&
                (w&0xffffu)<=(ordinary?0xc018u:0xc015u)) {
                if(!take(w,16,1,stateSlots[(w&0xffffu)-0xc00cu])) return false;
                continue;
            }
            if(material==noOffset) return false;
            uint32_t position=0,normal=noOffset,uv=0,uv2=noOffset,rgb=0,rgba=noOffset;
            uint32_t tags=0, tagCount=0, immediateState=noOffset, n=0;
            if(dualStrip) {
                if(!take(0x6c01c000,16,1,tags)) return false;
                uint32_t flags=0; if(!tag(tags,true,n,flags))return false;
                tagCount=1;
                if(fits(p,4,end) && read32(bytes,p)==0x6c018001 &&
                    !take(0x6c018001,16,1,immediateState)) return false;
            } else {
                n=(w>>16)&255;
                if(n<3 || n>(ordinary?45u:41u)) return false;
            }
            const auto field=[&](uint32_t op,uint32_t addr,uint32_t stride,uint32_t& off) {
                return take((op<<24)|(n<<16)|addr,stride,n,off);
            };
            if(ordinary) {
                if(!field(0x69,0x8019,6,position) || !field(0x69,0x8046,6,normal) ||
                   !field(0x65,0x8073,4,uv) || !field(0x6a,0xc0a0,3,rgb))return false;
            } else if(dualBatch) {
                if(!field(0x69,0x8017,6,position) || !field(0x65,0x8040,4,uv) ||
                   !field(0x65,0x8069,4,uv2) || !field(0x6a,0xc092,3,rgb) ||
                   !field(0x6e,0xc0bb,4,rgba)) return false;
            } else {
                if(!field(0x69,0x8002,6,position) || !field(0x65,0x800b,4,uv2) ||
                   !field(0x65,0x8014,4,uv) || !field(0x6a,0xc01d,3,rgb) ||
                   !field(0x6e,0xc026,4,rgba)) return false;
            }
            if(!dualStrip) {
                if(!fits(p,4,end)) return false;
                tagCount=(read32(bytes,p)>>16)&255;
                if(tagCount<2 || tagCount>13 ||
                   !take(0x6c00c000|(tagCount<<16),16,tagCount,tags)) return false;
                uint32_t sentinel=tags+(--tagCount)*16;
                if(read32(bytes,sentinel)!=0x8000 || read32(bytes,sentinel+4) ||
                   read32(bytes,sentinel+8) || read32(bytes,sentinel+12)) return false;
            }
            VariantBatch batch{id,d.type,uint32_t(out.strips.size()),tagCount,n,stateSlots};
            uint32_t cursor=0;
            for(uint32_t j=0;j<tagCount;++j) {
                VariantStrip strip;
                strip.descriptor=id;strip.type=d.type;strip.tagOffset=tags+j*16;
                if(!tag(strip.tagOffset,dualStrip,strip.vertexCount,strip.tagFlags) ||
                   strip.vertexCount>n-cursor) return false;
                strip.materialOrdinal=material;strip.materialHeaderOffset=materialHeader;
                strip.positionOffset=position+6*cursor;strip.rgbOffset=rgb+3*cursor;
                strip.uvOffset=uv+4*cursor;
                if(normal!=noOffset)strip.normalOffset=normal+6*cursor;
                if(uv2!=noOffset)strip.secondaryUvOffset=uv2+4*cursor;
                if(rgba!=noOffset)strip.rgbaOffset=rgba+4*cursor;
                strip.stateOffset=immediateState;strip.batchIndex=uint32_t(out.batches.size());
                cursor+=strip.vertexCount;
                triangles+=strip.vertexCount-2;
                out.strips.push_back(strip);
            }
            if(cursor!=n)return false;
            vertices+=n;out.batches.push_back(batch);
        }
        if(vertices!=d.vertexCount)return false;
        if(triangles!=d.triangleCount){
            // Two exact original PAL type2 LOD records declare more authored
            // triangles than the complete strip stream emits. The renderer
            // consumes decoded strip tags, not that informational count.
            // Do not generalize this discrepancy or permit altered payloads.
            uint64_t expectedHash=0;
            if(ordinary&&d.payloadLength==369072u&&d.vertexCount==13570u&&d.triangleCount==7770u&&triangles==7746u)expectedHash=0x5c9a47d18485299dull;
            if(ordinary&&d.payloadLength==461056u&&d.vertexCount==16829u&&d.triangleCount==8602u&&triangles==8593u)expectedHash=0xa5a00b60a38b100full;
            if(!expectedHash||d.clusterIndex>=mesh.clusters.size()||d.materialListOffset==noOffset||d.materialListBOffset==noOffset)return false;
            const auto& c=mesh.clusters[d.clusterIndex];const uint32_t desc=mesh.sections[3]+id*32u,sibling=c.referenceWords[0];
            if(!sibling||read32(bytes,sibling)!=0x400u||c.referenceWords[1]!=d.materialListOffset||c.referenceWords[2]!=d.materialListBOffset||c.referenceWords[3]!=desc||c.referenceWords[4]!=d.materialListOffset||c.referenceWords[5]!=d.materialListBOffset||c.referenceWords[6]!=desc||c.referenceWords[7]!=d.materialListOffset||c.referenceWords[8]!=d.materialListBOffset)return false;
            for(size_t k=0;k<c.referenceWords.size();k+=3)if(k!=3&&k!=6&&c.referenceWords[k]==desc)return false;
            uint64_t h=14695981039346656037ull;for(uint8_t v:bytes.subspan(d.payloadOffset,d.payloadLength)){h^=v;h*=1099511628211ull;}
            if(h!=expectedHash)return false;
        }
        if(ordinary && d.materialListOffset!=noOffset &&
           materialCount!=uint32_t(bytes[d.materialListOffset])+bytes[d.materialListOffset+1])return false;
    }
    output=std::move(out);return true;
}
// Compose only a diagnostic ordinary strip view, keeping descriptor source order.
// Dual-layer variants are imported above, but deliberately excluded here until
// their UV/alpha/material meanings are implemented. The caller must select LOD
// descriptors explicitly; never draw both near and far alternatives together.
inline std::vector<Strip> ordinaryStrips(const Mesh& mesh, const VariantMesh& variants) {
    std::vector<Strip> merged=mesh.strips;
    for(const auto& v:variants.strips) {
        if(v.type!=2)continue;
        Strip s;
        s.descriptor=v.descriptor;s.vertexCount=v.vertexCount;s.tagOffset=v.tagOffset;
        s.stateOffset=v.stateOffset;s.positionOffset=v.positionOffset;s.vectorOffset=v.normalOffset;
        s.uvOffset=v.uvOffset;s.rgbOffset=v.rgbOffset;s.tagFlags=v.tagFlags;
        s.materialOrdinal=v.materialOrdinal;s.materialHeaderOffset=v.materialHeaderOffset;
        merged.push_back(s);
    }
    std::stable_sort(merged.begin(),merged.end(),[](const Strip& a,const Strip& b){
        return a.descriptor<b.descriptor;
    });
    return merged;
}
} // namespace native_terrain


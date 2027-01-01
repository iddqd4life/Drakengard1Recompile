#pragma once
#include "native_terrain_scene_bridge.h"
#include "native_terrain_dual.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

namespace drakengard {
// Native packed-data aliases for dual terrain. No guest graphics execution:
// reconstruct only observed original asset submission order at import time.
struct NativeTerrainDualIssue {
    uint32_t batchIndex{};
    bool secondary{};
};
inline bool nativeTerrainDualIssueOrder(const NativeTerrainSceneResource& resource,
                                       uint32_t descriptorId,
                                       std::vector<NativeTerrainDualIssue>& result) {
    using namespace ::native_terrain;
    const auto& mesh=resource.mesh;const auto& variants=resource.variants;
    if(descriptorId>=mesh.descriptors.size())return false;
    const auto& d=mesh.descriptors[descriptorId];
    if(d.type!=0x100 && d.type!=0x20000)return false;
    auto bytes=std::span<const uint8_t>(resource.bytes);
    const size_t end=size_t(d.payloadOffset)+d.payloadLength;
    if(!fits(d.payloadOffset,d.payloadLength,bytes.size()))return false;
    struct BatchRange {uint32_t index;size_t begin,end;};
    std::vector<BatchRange> ranges;
    for(uint32_t i=0;i<variants.batches.size();++i) {
        const auto& b=variants.batches[i];
        if(b.descriptor!=descriptorId)continue;
        if(!b.stripCount || b.type!=d.type || b.firstStrip>variants.strips.size() ||
           b.stripCount>variants.strips.size()-b.firstStrip)return false;
        const auto& first=variants.strips[b.firstStrip];
        const auto& last=variants.strips[b.firstStrip+b.stripCount-1];
        if(first.batchIndex!=i || last.batchIndex!=i || first.descriptor!=descriptorId ||
           last.descriptor!=descriptorId)return false;
        size_t begin,finish;
        if(d.type==0x100) {
            if(first.positionOffset<4 || first.tagOffset>last.tagOffset)return false;
            begin=first.positionOffset-4;
            // Last validated strip tag followed by the batch's sentinel tag.
            finish=size_t(last.tagOffset)+32;
        } else {
            if(b.stripCount!=1 || first.tagOffset<4 || first.rgbaOffset==noOffset)return false;
            begin=first.tagOffset-4;
            finish=size_t(first.rgbaOffset)+size_t(first.vertexCount)*4;
        }
        if(begin<d.payloadOffset || finish<=begin || finish>end ||
           (!ranges.empty() && begin<ranges.back().end))return false;
        ranges.push_back({i,begin,finish});
    }
    if(ranges.empty())return false;
    size_t cursor=d.payloadOffset,next=0;
    std::deque<uint32_t> loaded,issued;
    std::vector<NativeTerrainDualIssue> order;
    while(cursor<end) {
        if(next<ranges.size() && cursor==ranges[next].begin) {
            loaded.push_back(ranges[next].index);
            cursor=ranges[next].end;++next;continue;
        }
        if(next<ranges.size() && cursor>ranges[next].begin)return false;
        if(!fits(cursor,4,end))return false;
        uint32_t w=read32(bytes,cursor);cursor+=4;
        if(w==0 || w==0x11000000 || w==0x14000000)continue;
        if(w==0x6c014398 ||
           (d.type==0x100 && (w&0xffff0000u)==0x6c010000u &&
            (w&0xffffu)>=0xc00cu && (w&0xffffu)<=0xc015u)) {
            if(!fits(cursor,16,end))return false;
            cursor+=16;continue;
        }
        if(w==0x14000200) {
            if(loaded.empty())return false;
            uint32_t i=loaded.front();loaded.pop_front();issued.push_back(i);
            order.push_back({i,false});continue;
        }
        if(w==0x1400000a) {
            if(issued.empty())return false;
            uint32_t i=issued.front();issued.pop_front();
            order.push_back({i,true});continue;
        }
        return false;
    }
    if(next!=ranges.size() || !loaded.empty() || !issued.empty() ||
       order.size()!=2*ranges.size())return false;
    result=std::move(order);return true;
}
struct NativeTerrainDualAliasTexture {
    ::native_terrain::TextureResource texture,palette;
};
struct NativeTerrainDualAliasStep {uint32_t id{};bool secondary{};std::vector<NativeTerrainFacingAlias> facing;};
using NativeTerrainDualAliasKey=std::tuple<uint32_t,uint32_t,uint32_t>; // descriptor/list A/list B
struct NativeTerrainDualAliasPlan {
    std::vector<::native_terrain::Strip> strips;
    std::vector<std::array<int32_t,3>> origins;
    std::vector<uint8_t> colorStrides;
    std::vector<NativeTerrainDualAliasTexture> materialBindings;
    std::vector<uint32_t> materialIds;
    std::map<NativeTerrainDualAliasKey,std::vector<NativeTerrainDualAliasStep>> sequences;
    uint32_t nextAliasId{};
};
// Import exact referenced dual aliases once per immutable original resource.
// Full input geometry/UV/color arrays remain packed in resource.bytes.
inline bool buildNativeTerrainDualAliasPlan(const NativeTerrainSceneResource& resource,
                                            NativeTerrainDualAliasPlan& result) {
    using namespace ::native_terrain;
    const auto& mesh=resource.mesh;
    const auto& v=resource.variants;
    const auto bytes=std::span<const uint8_t>(resource.bytes);
    NativeTerrainDualAliasPlan p;
    std::map<std::pair<uint16_t,uint16_t>,uint32_t> materials;
    const auto bindTexture=[&](DualTextureBinding pair)->uint32_t {
        auto key=std::pair{pair.textureIndex,pair.paletteIndex};
        if(auto it=materials.find(key);it!=materials.end())return it->second;
        NativeTerrainDualAliasTexture t;
        if(!parseTextureResource(bytes,mesh,pair.textureIndex,false,t.texture) ||
           !parseTextureResource(bytes,mesh,pair.paletteIndex,true,t.palette))return noOffset;
        bool small=t.texture.format==TextureFormat::Index4;
        if((!small && t.texture.format!=TextureFormat::Index8) ||
           t.palette.format!=TextureFormat::Rgba32Palette ||
           uint64_t(t.palette.width)*t.palette.height!=(small?16u:256u))return noOffset;
        uint32_t id=uint32_t(p.materialBindings.size());
        p.materialBindings.push_back(std::move(t));materials.emplace(key,id);return id;
    };
    for(const auto& cluster:mesh.clusters)for(size_t slot=0;slot<12;++slot) {
        uint32_t rel=cluster.referenceWords[slot*3];
        if(!rel)continue;
        uint32_t descriptorId=(rel-mesh.sections[3])/32;
        if(descriptorId>=mesh.descriptors.size())return false;
        auto type=mesh.descriptors[descriptorId].type;
        if(type!=0x100 && type!=0x20000)continue;
        uint32_t a=cluster.referenceWords[slot*3+1],b=cluster.referenceWords[slot*3+2];
        NativeTerrainDualAliasKey key{descriptorId,a,b};
        if(p.sequences.contains(key))continue;
        std::vector<NativeTerrainDualIssue> issues;
        if(!nativeTerrainDualIssueOrder(resource,descriptorId,issues))return false;
        std::vector<NativeTerrainDualAliasStep> sequence;
        for(const auto& issue:issues) {
            const auto& batch=v.batches[issue.batchIndex];
            uint32_t virtualId=p.nextAliasId++;NativeTerrainDualAliasStep step{virtualId,issue.secondary,{}};
            for(uint32_t j=0;j<batch.stripCount;++j) {
                const auto& strip=v.strips[batch.firstStrip+j];
                DualMaterialBinding pair;
                if(!resolveDualMaterial(bytes,mesh,strip,a,b,pair))return false;
                uint32_t material=bindTexture(issue.secondary?pair.secondary:pair.primary);
                if(material==noOffset)return false; // no guessed texture fallback
                Strip alias;
                alias.descriptor=virtualId;if(nativeTerrainFacingDynamicEnabled()){if(j)alias.descriptor=p.nextAliasId++;step.facing.push_back({alias.descriptor,nativeTerrainFacingVariant(v,bytes,batch.firstStrip+j)});}alias.vertexCount=strip.vertexCount;
                alias.positionOffset=strip.positionOffset;
                alias.vectorOffset=noOffset; // no normal source in dual formats
                alias.uvOffset=issue.secondary?strip.secondaryUvOffset:strip.uvOffset;
                alias.rgbOffset=issue.secondary?strip.rgbaOffset:strip.rgbOffset;
                alias.tagOffset=strip.tagOffset;alias.stateOffset=strip.stateOffset;
                alias.tagFlags=strip.tagFlags;alias.materialOrdinal=issue.secondary?pair.secondaryOrdinal:pair.primaryOrdinal;
                alias.materialHeaderOffset=strip.materialHeaderOffset;
                p.strips.push_back(alias);p.origins.push_back(cluster.packedOrigin);
                p.colorStrides.push_back(issue.secondary?4u:3u);p.materialIds.push_back(material);
            }
            sequence.push_back(std::move(step));
        }
        p.sequences.emplace(key,std::move(sequence));
    }
    result=std::move(p);return true;
}
} // namespace drakengard


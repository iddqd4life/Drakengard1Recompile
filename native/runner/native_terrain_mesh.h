#pragma once
// Original packed level-mesh import metadata. No runtime PS2 graphics execution.
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>
#include <utility>

namespace native_terrain {
constexpr uint32_t noOffset = UINT32_MAX;
struct Strip {
    uint32_t descriptor{}, vertexCount{}, tagOffset{}, stateOffset{noOffset};
    uint32_t positionOffset{}, vectorOffset{}, uvOffset{}, rgbOffset{}, tagFlags{};
    uint32_t materialOrdinal{noOffset}, materialHeaderOffset{noOffset};
};
struct Descriptor {
    uint32_t type{}, triangleCount{}, vertexCount{}, sourceId{}, payloadOffset{}, payloadLength{};
    uint32_t firstStrip{}, stripCount{}, decodedStripTriangles{}, clusterIndex{noOffset};
    uint32_t materialListOffset{noOffset}, materialListBOffset{noOffset};
};
struct Cluster {
    uint32_t recordOffset{}, firstDescriptor{noOffset}, descriptorCount{};
    std::array<int32_t, 3> packedOrigin{};
    // Preserve original descriptor/material-list references until each slot's semantics are verified.
    std::array<uint32_t, 48> referenceWords{};
};
struct Mesh {
    std::array<uint32_t, 9> headerCounts{};
    std::array<uint32_t, 8> sections{};
    std::vector<Cluster> clusters;
    std::vector<std::vector<uint16_t>> groups;
    std::vector<Descriptor> descriptors;
    std::vector<Strip> strips;
    uint32_t unsupportedDescriptors{};
};

inline uint32_t read32(std::span<const uint8_t> b, size_t i) {
    return uint32_t(b[i]) | (uint32_t(b[i+1])<<8) | (uint32_t(b[i+2])<<16) | (uint32_t(b[i+3])<<24);
}
inline uint16_t read16(std::span<const uint8_t> b, size_t i) {
    return uint16_t(uint16_t(b[i]) | (uint16_t(b[i+1])<<8));
}
inline bool fits(size_t start, size_t length, size_t end) {
    return start <= end && length <= end-start;
}

inline bool parse(std::span<const uint8_t> b, Mesh& result) {
    if (b.size()<0x50 || b.size()>UINT32_MAX) return false;
    Mesh m;
    for (size_t i=0;i<9;++i) m.headerCounts[i]=read32(b,i*4);
    for (size_t i=0;i<8;++i) {
        m.sections[i]=read32(b,0x24+i*4);
        if (m.sections[i]<0x50 || m.sections[i]>b.size() || (m.sections[i]%4) ||
            (i && m.sections[i]<m.sections[i-1])) return false;
    }
    const auto& s=m.sections; const auto& n=m.headerCounts;
    if (n[0]>(s[1]-s[0])/4 || n[1]>(s[3]-s[2])/240 ||
        n[2]>(s[4]-s[3])/32 || n[3]>(s[6]-s[5])/32 ||
        n[4]>(b.size()-s[7])/32) return false;
    for (uint32_t i=0;i<n[0];++i) {
        uint32_t o=read32(b,s[0]+i*4);
        if(o<s[1] || !fits(o,4,s[2])) return false;
        uint32_t count=read32(b,o);
        if(count>(s[2]-o-4)/2) return false;
        std::vector<uint16_t> group;
        for(uint32_t j=0;j<count;++j) {
            uint16_t index=read16(b,o+4+j*2);
            if(index>=n[1]) return false;
            group.push_back(index);
        }
        m.groups.push_back(std::move(group));
    }
    for (uint32_t i=0;i<n[1];++i) {
        Cluster c; c.recordOffset=s[2]+i*240;
        for(size_t j=0;j<3;++j) c.packedOrigin[j]=std::bit_cast<int32_t>(read32(b,c.recordOffset+j*4));
        for (size_t j=0;j<c.referenceWords.size();++j)
            c.referenceWords[j]=read32(b,c.recordOffset+0x30+j*4);
        for(size_t j=0;j<c.referenceWords.size();j+=3) {
            uint32_t descriptor=c.referenceWords[j], listA=c.referenceWords[j+1], listB=c.referenceWords[j+2];
            if(!descriptor && !listA && !listB) continue;
            if(descriptor<s[3] || descriptor>=s[4] || (descriptor-s[3])%32 ||
               listA<s[4] || listA>=s[5] || (listA-s[4])%2 ||
               listB<s[6] || listB>=s[7] || (listB-s[6])%2) return false;
            // Two category counts followed by original u16 texture-table indices.
            const auto validList=[&](uint32_t ptr,uint32_t end,uint32_t textureCount) {
                if(!fits(ptr,2,end)) return false;
                uint32_t count=uint32_t(b[ptr])+b[ptr+1];
                if(!fits(ptr+2,count*2,end)) return false;
                for(uint32_t k=0;k<count;++k) if(read16(b,ptr+2+2*k)>=textureCount) return false;
                return true;
            };
            if(!validList(listA,s[5],n[3]) || !validList(listB,s[7],n[4])) return false;
            uint32_t index=(descriptor-s[3])/32;
            if(index<c.firstDescriptor) c.firstDescriptor=index;
        }
        m.clusters.push_back(c);
    }
    // These known level archives keep descriptor records contiguous by cluster.
    // Refuse ambiguous ownership rather than guessing an origin.
    for(size_t i=0;i<m.clusters.size();++i) {
        auto& c=m.clusters[i];
        uint32_t end=i+1<m.clusters.size()?m.clusters[i+1].firstDescriptor:n[2];
        if(c.firstDescriptor==noOffset || end<=c.firstDescriptor || end>n[2] || (i==0 && c.firstDescriptor!=0)) return false;
        c.descriptorCount=end-c.firstDescriptor;
        for(size_t j=0;j<c.referenceWords.size();j+=3) {
            uint32_t ptr=c.referenceWords[j];
            if(ptr && (ptr-s[3])/32>=end) return false;
        }
    }
    uint32_t clusterIndex=0;
    for (uint32_t i=0;i<n[2];++i) {
        size_t o=s[3]+i*32;
        Descriptor d;
        if(!m.clusters.empty()) {
            while(clusterIndex+1<m.clusters.size() && i>=m.clusters[clusterIndex+1].firstDescriptor) ++clusterIndex;
            d.clusterIndex=clusterIndex;
            const auto& c=m.clusters[clusterIndex];
            bool conflict=false;
            for(size_t j=0;j<c.referenceWords.size();j+=3) {
                if(c.referenceWords[j]!=o) continue;
                uint32_t a=c.referenceWords[j+1], b=c.referenceWords[j+2];
                if(d.materialListOffset!=noOffset && (d.materialListOffset!=a || d.materialListBOffset!=b)) conflict=true;
                d.materialListOffset=a; d.materialListBOffset=b;
            }
            if(conflict) d.materialListOffset=d.materialListBOffset=noOffset;
        }
        d.type=read32(b,o); d.triangleCount=read32(b,o+4); d.vertexCount=read32(b,o+8);
        d.sourceId=read32(b,o+12);
        uint32_t encoded=read32(b,o+16);
        if ((encoded>>16)!=0x3000) return false;
        d.payloadLength=(encoded&0xffff)*16; d.payloadOffset=read32(b,o+20);
        if (d.payloadOffset<s[7] || !fits(d.payloadOffset,d.payloadLength,b.size())) return false;
        d.firstStrip=uint32_t(m.strips.size());
        if (d.type!=0x400) {
            ++m.unsupportedDescriptors; m.descriptors.push_back(d); continue;
        }
        size_t p=d.payloadOffset, end=p+d.payloadLength;
        uint64_t vertices=0, triangles=0;
        uint32_t materialOrdinal=noOffset, materialHeaderOffset=noOffset, materialHeaders=0;
        while(p<end) {
            if (!fits(p,4,end)) return false;
            uint32_t w=read32(b,p); p+=4;
            if(w==0 || w==0x11000000 || w==0x14000000 || w==0x14000200) continue;
            if(w==0x6c014398) {
                if(!fits(p,16,end) || read32(b,p+4) || read32(b,p+8) || read32(b,p+12)) return false;
                materialOrdinal=read32(b,p); materialHeaderOffset=uint32_t(p); ++materialHeaders;
                if(d.materialListOffset!=noOffset && materialOrdinal>=uint32_t(b[d.materialListOffset])+b[d.materialListOffset+1]) return false;
                p+=16;continue;
            }
            if(w!=0x6c01c000 || !fits(p,16,end)) return false;
            Strip strip; strip.descriptor=i; strip.tagOffset=uint32_t(p);
            strip.materialOrdinal=materialOrdinal; strip.materialHeaderOffset=materialHeaderOffset;
            uint32_t tag=read32(b,p), format=read32(b,p+4);
            strip.vertexCount=tag&0x7fff; strip.tagFlags=read32(b,p+12);
            if (!(tag&0x8000) || strip.vertexCount<3 || strip.vertexCount>9 ||
                format!=0x303e4000 || read32(b,p+8)!=0x412 ||
                (strip.tagFlags!=0 && strip.tagFlags!=4096)) return false;
            p+=16;
            if (fits(p,4,end) && read32(b,p)==0x6c018001) {
                if (!fits(p,20,end)) return false;
                strip.stateOffset=uint32_t(p+4); p+=20;
            }
            const auto take=[&](uint32_t opcode,uint32_t imm,uint32_t stride,uint32_t& off) {
                size_t len=(strip.vertexCount*stride+3)&~size_t(3);
                if (!fits(p,4+len,end) || read32(b,p)!=((opcode<<24)|(strip.vertexCount<<16)|imm))
                    return false;
                off=uint32_t(p+4); p+=4+len; return true;
            };
            if (!take(0x69,0x8002,6,strip.positionOffset) ||
                !take(0x69,0x800b,6,strip.vectorOffset) ||
                !take(0x65,0x8014,4,strip.uvOffset) ||
                !take(0x6a,0xc01d,3,strip.rgbOffset)) return false;
            vertices+=strip.vertexCount; triangles+=strip.vertexCount-2;
            m.strips.push_back(strip);
        }
        if(vertices!=d.vertexCount || triangles>UINT32_MAX) return false;
        if(d.materialListOffset!=noOffset && materialHeaders!=uint32_t(b[d.materialListOffset])+b[d.materialListOffset+1]) {
            // Actual PAL map resource variant: pass2 LOD0 type400 can use
            // only one of two first-category material rows; the list is
            // shared verbatim with the cluster's type2 pass2 LOD1 sibling.
            // fn251454 uploads the available lists (24FF58), whereas the
            // payload header selects the actual ordinal. This is a bounded
            // LOD subset, not permission to accept missing material metadata.
            const auto& c=m.clusters[d.clusterIndex];const auto descOffset=uint32_t(o);
            const uint32_t sibling=c.referenceWords[27];
            bool exact=materialHeaders==1&&c.referenceWords[24]==descOffset&&c.referenceWords[25]==d.materialListOffset&&c.referenceWords[26]==d.materialListBOffset&&sibling&&sibling!=descOffset&&read32(b,sibling)==2&&c.referenceWords[28]==d.materialListOffset&&c.referenceWords[29]==d.materialListBOffset&&d.materialListBOffset!=noOffset&&fits(d.materialListBOffset,2,b.size())&&b[d.materialListOffset]==2&&b[d.materialListOffset+1]==0&&b[d.materialListBOffset]==2&&b[d.materialListBOffset+1]==0;
            for(size_t k=0;k<c.referenceWords.size();k+=3)if(k!=24&&c.referenceWords[k]==descOffset)exact=false;
            if(!exact||d.firstStrip>=m.strips.size())return false;
            const auto& first=m.strips[d.firstStrip];
            if(first.materialOrdinal>=2||first.materialHeaderOffset==noOffset||first.materialHeaderOffset>=first.tagOffset)return false;
            for(size_t k=d.firstStrip;k<m.strips.size();++k)if(m.strips[k].materialOrdinal!=first.materialOrdinal||m.strips[k].materialHeaderOffset!=first.materialHeaderOffset)return false;
        }
        d.decodedStripTriangles=uint32_t(triangles);
        d.stripCount=uint32_t(m.strips.size())-d.firstStrip;
        m.descriptors.push_back(d);
    }
    result=std::move(m);
    return true;
}
} // namespace native_terrain






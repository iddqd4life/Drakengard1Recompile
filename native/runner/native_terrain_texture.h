#pragma once
#include "native_terrain_mesh.h"

namespace native_terrain {
// Immutable ranges in the original archive. Import the bytes once, not PS2 graphics work at runtime.
struct TextureChunk { uint32_t offset{}, size{}; };
enum class TextureFormat : uint8_t { Reserved, Index4, Index8, Rgba32Palette };
struct TextureResource {
    uint32_t tableIndex{}, recordOffset{}, packetOffset{}, packetBytes{};
    uint32_t width{}, height{};
    TextureFormat format{TextureFormat::Reserved};
    std::vector<TextureChunk> chunks;
};
inline uint64_t read64(std::span<const uint8_t> b,size_t p) {
    return uint64_t(read32(b,p)) | (uint64_t(read32(b,p+4))<<32);
}
inline bool parseTextureResource(std::span<const uint8_t> b,const Mesh& m,uint32_t index,
                                 bool palette,TextureResource& result) {
    uint32_t section=palette?7:5, count=m.headerCounts[palette?4:3];
    size_t r=size_t(m.sections[section])+size_t(index)*32;
    if(index>=count || !fits(r,32,b.size()) || (palette && m.sections[section]>b.size()) ||
       (!palette && !fits(r,32,m.sections[6]))) return false;
    TextureResource t; t.tableIndex=index;t.recordOffset=uint32_t(r);
    uint64_t metadata=read64(b,r);
    uint32_t control=read32(b,r+16);
    t.packetBytes=(control&0xffff)*16;t.packetOffset=read32(b,r+20);
    if(!t.packetBytes) {result=std::move(t);return true;}
    if((control>>16)!=0x3000 || t.packetOffset<m.sections[7] ||
       !fits(t.packetOffset,t.packetBytes,b.size()) || t.packetBytes<112) return false;
    size_t p=t.packetOffset,end=p+t.packetBytes;
    // Fixed import layout: three register metadata records, then contiguous image chunks.
    if(read64(b,p)!=0 || read64(b,p+8)!=0x5000000400000000ull ||
       read64(b,p+16)!=0x1000000000000003ull || read64(b,p+24)!=0xe ||
       read64(b,p+40)!=0x51 || read64(b,p+56)!=0x52 || read64(b,p+72)!=0x53 ||
       read64(b,p+80)!=0 || read64(b,p+88)!=(uint64_t(0x50000000u+(t.packetBytes/16-6))<<32)) return false;
    uint64_t dims=read64(b,p+48);
    t.width=uint32_t(dims)&0xfff; t.height=uint32_t(dims>>32)&0xfff;
    if(!t.width || !t.height) return false;
    uint32_t psm=uint32_t(metadata>>20)&63;
    uint64_t expected=uint64_t(t.width)*t.height;
    if(palette) {
        if(psm!=0 || !((t.width==8 && t.height==2)||(t.width==16 && t.height==16))) return false;
        t.format=TextureFormat::Rgba32Palette; expected*=4;
    } else {
        uint32_t tw=uint32_t(metadata>>26)&15,th=uint32_t(metadata>>30)&15;
        if(t.width!=(1u<<tw) || t.height!=(1u<<th)) return false;
        if(psm==0x14) {t.format=TextureFormat::Index4;expected=(expected+1)/2;}
        else if(psm==0x13) t.format=TextureFormat::Index8;
        else return false;
    }
    p+=96;uint64_t total=0;bool last=false;
    while(p<end) {
        if(!fits(p,16,end)) return false;
        uint64_t tag=read64(b,p), high=read64(b,p+8);
        uint32_t len=(uint32_t(tag)&0x7fff)*16;
        if(high || ((tag>>58)&3)!=2 || !len || !fits(p+16,len,end)) return false;
        t.chunks.push_back({uint32_t(p+16),len});
        total+=len; p+=16+len;
        if(tag&0x8000) {last=true;break;}
    }
    if(!last || p!=end || total!=expected) return false;
    result=std::move(t);return true;
}
} // namespace native_terrain



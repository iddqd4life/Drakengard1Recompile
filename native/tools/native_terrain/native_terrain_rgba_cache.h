#pragma once
#include "native_terrain_texture.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>
namespace drakengard::native_terrain {
// Immutable native indexed texture + palette decode. The complete original
// packed/chunk bytes remain intact. Only append exact RGBA byte words.
inline constexpr uint32_t nativeTerrainNoRgbaCache=UINT32_MAX;
inline constexpr size_t nativeTerrainRgbaMaxWords=128u*1024u*1024u/sizeof(uint32_t);
inline uint32_t appendNativeTerrainRgbaCache(std::vector<uint32_t>& words,std::span<const uint8_t> bytes,
    const ::native_terrain::TextureResource& image,const ::native_terrain::TextureResource& palette,
    size_t maxWords=nativeTerrainRgbaMaxWords) {
 using Format=::native_terrain::TextureFormat;
 const bool small=image.format==Format::Index4;
 if((!small&&image.format!=Format::Index8)||palette.format!=Format::Rgba32Palette||
    !image.width||!image.height||(image.width&(image.width-1))||(image.height&(image.height-1))||
    uint64_t(palette.width)*palette.height!=(small?16u:256u))return nativeTerrainNoRgbaCache;
 const uint64_t pixels=uint64_t(image.width)*image.height,expected=small?(pixels+1)/2:pixels,palBytes=small?64u:1024u;
 const size_t base=words.size();
 // Material flag word reserves 4 low bits; 28-bit address ceiling.
 if(base==0||base>=0x10000000u||base>maxWords||pixels>maxWords-base||pixels>0x10000000u-base)return nativeTerrainNoRgbaCache;
 auto exact=[&](const ::native_terrain::TextureResource& t,uint64_t total){
  uint64_t n=0;if(t.chunks.empty())return false;
  for(const auto& c:t.chunks){if(!c.size||!::native_terrain::fits(c.offset,c.size,bytes.size())||c.size>total-n)return false;n+=c.size;}
  return n==total;
 };
 if(!exact(image,expected)||!exact(palette,palBytes))return nativeTerrainNoRgbaCache;
 std::array<uint8_t,1024> rgba{};size_t pos=0;
 for(const auto& c:palette.chunks)for(uint32_t i=0;i<c.size;++i)rgba[pos++]=bytes[c.offset+i];
 std::array<uint32_t,256> rgbaWords{};
 for(size_t i=0;i<palBytes/4;++i){const size_t o=i*4;rgbaWords[i]=uint32_t(rgba[o])|(uint32_t(rgba[o+1])<<8)|(uint32_t(rgba[o+2])<<16)|(uint32_t(rgba[o+3])<<24);}
 try{words.resize(base+size_t(pixels));}catch(...){return nativeTerrainNoRgbaCache;}
 size_t written=0;
 for(const auto& c:image.chunks)for(uint32_t i=0;i<c.size;++i){
  const uint8_t value=bytes[c.offset+i];
  if(small){words[base+written++]=rgbaWords[value&15u];if(written<pixels)words[base+written++]=rgbaWords[value>>4u];}
  else {const uint8_t index=(value&0xe7u)|((value&8u)<<1u)|((value&16u)>>1u);words[base+written++]=rgbaWords[index];}
 }
 if(written!=pixels){words.resize(base);return nativeTerrainNoRgbaCache;}
 return uint32_t(base);
}
}

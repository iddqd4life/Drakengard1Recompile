#pragma once
#include "native_terrain_ordinary_alpha.h"
#include <array>
#include <bit>
namespace native_terrain {
// Conservative tile min/max of actual indexed texel alpha, from the exact
// same Index4 nibble / Index8 CSM1 CLUT rule as native terrain shader.
// This is an import-time bound, not baked raster or PS2 command execution.
struct OrdinaryAlphaGrid {
 static constexpr uint32_t Tile=8;
 uint32_t width{},height{},tilesX{},tilesY{};OrdinaryPaletteAlpha all{};
 std::vector<OrdinaryPaletteAlpha> cells;
 // Optional exact source texel alpha, only for bounded partial-tile queries.
 std::vector<uint8_t> texelAlpha;
};
inline std::optional<OrdinaryAlphaGrid> ordinaryAlphaGrid(std::span<const uint8_t> b,const TextureResource& image,const TextureResource& palette) {
 try{auto pRange=ordinaryPaletteAlpha(b,palette);const bool small=image.format==TextureFormat::Index4;
  if(!pRange||(!small&&image.format!=TextureFormat::Index8)||!image.width||!image.height||image.width>4096||image.height>4096||(image.width&(image.width-1))||(image.height&(image.height-1))||size_t(palette.width)*palette.height!=(small?16u:256u))return {};
  std::array<uint8_t,256> alpha{};size_t n=0;for(auto c:palette.chunks)for(size_t i=3;i<c.size;i+=4)alpha[n++]=b[c.offset+i];
  OrdinaryAlphaGrid g;g.width=image.width;g.height=image.height;g.tilesX=(g.width+g.Tile-1)/g.Tile;g.tilesY=(g.height+g.Tile-1)/g.Tile;g.all={255,0};g.cells.assign(size_t(g.tilesX)*g.tilesY,{255,0});
  const uint64_t pixelCount=uint64_t(g.width)*g.height,expected=small?(pixelCount+1)/2:pixelCount;uint64_t seen=0,pixel=0;
  // Bound additional import storage; larger textures retain original tile
  // extrema. Allocation failure also retains the exact original path.
  if(pRange->lo!=pRange->hi&&pixelCount<=1024u*1024u)try{g.texelAlpha.resize(size_t(pixelCount));}catch(...){g.texelAlpha.clear();}
  auto add=[&](uint8_t index){if(pixel>=pixelCount)return;const uint8_t a=alpha[index];if(!g.texelAlpha.empty())g.texelAlpha[size_t(pixel)]=a;const uint32_t x=uint32_t(pixel%g.width),y=uint32_t(pixel/g.width);auto& c=g.cells[size_t(y/g.Tile)*g.tilesX+x/g.Tile];c.lo=std::min(c.lo,a);c.hi=std::max(c.hi,a);g.all.lo=std::min(g.all.lo,a);g.all.hi=std::max(g.all.hi,a);++pixel;};
  for(const auto& c:image.chunks){if(!c.size||!fits(c.offset,c.size,b.size())||seen+c.size>expected)return {};for(size_t j=0;j<c.size;++j){const uint8_t v=b[c.offset+j];if(small){add(v&15u);add(v>>4u);}else add((v&0xe7u)|((v&8u)<<1u)|((v&16u)>>1u));}seen+=c.size;}
  if(seen!=expected||pixel!=pixelCount||g.all.lo>g.all.hi)return {};return g;
 }catch(...){return {};}
}
inline OrdinaryPaletteAlpha ordinaryStripAlpha(std::span<const uint8_t> b,const Strip& s,const OrdinaryAlphaGrid& g) noexcept {
 if(g.all.lo==g.all.hi||!s.vertexCount||!fits(s.uvOffset,size_t(s.vertexCount)*4,b.size())||!g.width||!g.height||!g.tilesX||!g.tilesY||g.cells.size()!=size_t(g.tilesX)*g.tilesY)return g.all;
 int32_t lo[2]={INT32_MAX,INT32_MAX},hi[2]={INT32_MIN,INT32_MIN};for(uint32_t i=0;i<s.vertexCount;++i)for(unsigned j=0;j<2;++j){const auto v=std::bit_cast<int16_t>(read16(b,s.uvOffset+i*4+j*2));lo[j]=std::min(lo[j],int32_t(v));hi[j]=std::max(hi[j],int32_t(v));}
 // Perspective-correct interpolated source UV is within the source vertex
 // extrema after clipping; expand both ends by an extra texel beyond the
 // nearest/linear footprint, conservative for interpolation rounding.
 auto floor4096=[](int64_t n){return n>=0?n/4096:-((-n+4095)/4096);};
 struct Range{uint32_t first{},last{};};std::array<std::array<Range,2>,2> ranges{};unsigned counts[2]{};const uint32_t size[2]{g.width,g.height};
 for(unsigned j=0;j<2;++j){const auto dim=size[j];const int64_t first=floor4096(int64_t(lo[j])*dim-2048)-1,last=floor4096(int64_t(hi[j])*dim-2048)+2;if(last-first+1>=dim){ranges[j][0]={0,dim-1};counts[j]=1;}else{const uint32_t start=uint32_t(first)&(dim-1),len=uint32_t(last-first+1);if(start+len<=dim){ranges[j][0]={start,start+len-1};counts[j]=1;}else{ranges[j][0]={start,dim-1};ranges[j][1]={0,start+len-dim-1};counts[j]=2;}}}
 OrdinaryPaletteAlpha a{255,0};const bool refine=g.texelAlpha.size()==size_t(g.width)*g.height;
 for(unsigned yi=0;yi<counts[1];++yi)for(unsigned xi=0;xi<counts[0];++xi){
  const auto x=ranges[0][xi],y=ranges[1][yi];
  for(uint32_t ty=y.first/g.Tile;ty<=y.last/g.Tile;++ty)for(uint32_t tx=x.first/g.Tile;tx<=x.last/g.Tile;++tx){
   const uint32_t left=tx*g.Tile,right=std::min(left+g.Tile-1,g.width-1),top=ty*g.Tile,bottom=std::min(top+g.Tile-1,g.height-1);
   const uint32_t l=std::max(left,x.first),r=std::min(right,x.last),t=std::max(top,y.first),b=std::min(bottom,y.last);
   // Exact same conservative texel rectangle as before. Refine only tiles
   // intersected in part; fully covered tiles still use precomputed min/max.
   if(refine&&(l!=left||r!=right||t!=top||b!=bottom)){
    for(uint32_t yy=t;yy<=b;++yy)for(uint32_t xx=l;xx<=r;++xx){const uint8_t v=g.texelAlpha[size_t(yy)*g.width+xx];a.lo=std::min(a.lo,v);a.hi=std::max(a.hi,v);}
   }else{const auto c=g.cells[size_t(ty)*g.tilesX+tx];a.lo=std::min(a.lo,c.lo);a.hi=std::max(a.hi,c.hi);}
  }
 }
 return a.lo<=a.hi?a:g.all;
}
}

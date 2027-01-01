#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>
namespace drakengard::native_terrain {
// Immutable exact flattened source vertex -> strip lookup. Append to the
// existing packed SSBO, never change any authored byte offset, data or draw.
// Limit total storage to the GL4.3 guaranteed 128MiB SSBO block minimum.
inline constexpr uint32_t nativeTerrainNoVertexMap=UINT32_MAX;
inline uint32_t appendNativeTerrainVertexMap(std::vector<uint32_t>& words,
    std::span<const int32_t> firsts,std::span<const int32_t> counts,
    size_t maxWords=128u*1024u*1024u/sizeof(uint32_t)) {
 if(words.empty()||words.size()>maxWords||words.size()>=nativeTerrainNoVertexMap||
    firsts.empty()||firsts.size()!=counts.size()||firsts.size()>UINT32_MAX)return nativeTerrainNoVertexMap;
 size_t end=0;
 for(size_t i=0;i<firsts.size();++i){
  if(firsts[i]<0||counts[i]<=0||size_t(firsts[i])!=end||size_t(counts[i])>maxWords-end)return nativeTerrainNoVertexMap;
  end+=size_t(counts[i]);
 }
 const size_t base=words.size();
 if(end>maxWords-base||end>UINT32_MAX-base)return nativeTerrainNoVertexMap;
 try{words.resize(base+end);}catch(...){return nativeTerrainNoVertexMap;}
 for(size_t i=0;i<firsts.size();++i)std::fill_n(words.begin()+base+size_t(firsts[i]),size_t(counts[i]),uint32_t(i));
 return uint32_t(base);
}
}

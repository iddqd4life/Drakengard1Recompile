#pragma once
// Evidence-only exact result cache + conservative O(1) disjoint prefilter.
#include "native_water_backend_receipt.h"
#include "native_blur_scratch_release.h"
#include <array>
namespace drakengard {
struct WaterSourceFootprintKey {uint32_t base{},bw{},psm{},x{},y{},w{},h{};bool operator==(const WaterSourceFootprintKey&)const=default;};
struct WaterSourceOverlap {uint8_t mask{};bool unknown{};bool operator==(const WaterSourceOverlap&)const=default;};
inline uint8_t waterSourceMaskForBlocks(const NativeScratchBlocks& touched)noexcept {
 uint8_t mask=0;for(unsigned i=0;i<WaterUploadShapes.size();++i){const auto& a=WaterUploadShapes[i];for(unsigned j=0;j<a.blocks;++j)if(touched.test(a.dbp+j)){mask|=uint8_t(1u<<i);break;}}return mask;
}
inline WaterSourceOverlap waterSourceOverlapUncached(WaterSourceFootprintKey k)noexcept {
 if(k.base>=16384||!k.bw||k.bw>63||!k.w||!k.h||k.x>2047||k.y>2047||k.w>2048-k.x||k.h>2048-k.y)return {15,true};
 uint32_t pw=0,ph=0;
 switch(k.psm){
  case GS_PSM_CT32:case GS_PSM_CT24:case GS_PSM_T8H:case GS_PSM_T4HL:case GS_PSM_T4HH:case GS_PSM_Z32:case GS_PSM_Z24:pw=64;ph=32;break;
  case GS_PSM_CT16:case GS_PSM_CT16S:case GS_PSM_Z16:case GS_PSM_Z16S:pw=64;ph=64;break;
  case GS_PSM_T8:pw=128;ph=64;break;
  case GS_PSM_T4:pw=128;ph=128;break;
  default:return {15,true};
 }
 // nativeScratchBlocks address = base + 32*(pageRow*stride+pageCol)
 // + swizzled local block[0..31], masked to physical 14-bit block ID.
 // Monotone bounding interval covers all addressed blocks, possibly gaps.
 const uint64_t stride=k.bw*64u/pw;
 const uint64_t lo=k.base+32ull*((k.y/ph)*stride+k.x/pw);
 const uint64_t hi=k.base+32ull*(((k.y+k.h-1)/ph)*stride+(k.x+k.w-1)/pw)+31;
 if(hi-lo+1<16384){
  const uint32_t begin=uint32_t(lo&16383),end=uint32_t(hi&16383);const bool wrap=begin>end;
  bool possible=false;for(const auto& a:WaterUploadShapes){const uint32_t min=a.dbp,max=a.dbp+a.blocks-1;
   if(wrap?(max>=begin||min<=end):(max>=begin&&min<=end)){possible=true;break;}}
  if(!possible)return {}; // disjoint even from conservative superset
 }
 const auto exact=nativeScratchBlocks(k.base,k.bw,k.psm,k.x,k.y,k.w,k.h);
 return exact.exact?WaterSourceOverlap{waterSourceMaskForBlocks(exact.blocks),false}:WaterSourceOverlap{15,true};
}
class WaterSourceOverlapCache {
 struct Entry{WaterSourceFootprintKey key{};WaterSourceOverlap result{};bool valid{};};std::array<Entry,64> entries_{};
 static size_t slot(WaterSourceFootprintKey k)noexcept {
  uint32_t h=2166136261u;for(auto v:{k.base,k.bw,k.psm,k.x,k.y,k.w,k.h})h=(h^v)*16777619u;
  h^=h>>16;return h&63u;
 }
public:
 WaterSourceOverlap get(WaterSourceFootprintKey k)noexcept {
  auto& e=entries_[slot(k)];if(e.valid&&e.key==k)return e.result;
  e={k,waterSourceOverlapUncached(k),true};return e.result;
 }
};
inline WaterSourceOverlap waterSourceOverlap(WaterSourceFootprintKey k)noexcept {
 // Constant-initialized POD cache, per caller. No generation/content state;
 // only immutable mapping geometry is cached. Every exact mask hit still
 // bumps current source revisions for all touched regions.
 static thread_local constinit WaterSourceOverlapCache cache{};return cache.get(k);
}
}

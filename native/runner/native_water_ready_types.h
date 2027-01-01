#pragma once
#include "native_water_material.h"
#include "gs_capture_trace_mode.h"
#include <array>
#include <cstdint>
namespace drakengard {
inline bool gsWaterReadyTraceEnabled()noexcept{static bool enabled=gsWaterPhysicalTraceEnabled()&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_WATER_READY_TRACE");return enabled;}
struct NativeWaterReadyDrawKey {
 uint64_t resource{};uint32_t cluster{},descriptor{},pass{},lod{},ordinal{};
 bool operator==(const NativeWaterReadyDrawKey&)const=default;
};
struct NativeWaterReadyTexture {
 uint64_t digest{},sourceSerial{},contentSerial{};uint32_t texture{};::native_terrain::WaterAnimation animation{};bool linear{};
 bool valid()const noexcept{return digest==0xb377cb2f6b034dc4ull&&sourceSerial&&contentSerial&&texture&&linear;}
 bool operator==(const NativeWaterReadyTexture& b)const noexcept{return digest==b.digest&&sourceSerial==b.sourceSerial&&contentSerial==b.contentSerial&&texture==b.texture&&animation.uv==b.animation.uv&&linear==b.linear;}
};
struct NativeWaterSubmitTrace {
 const void* terrain{};NativeWaterReadyTexture texture{};std::array<NativeWaterReadyDrawKey,16> keys{};size_t count{};bool rejected{};
 void append(const void* f,NativeWaterReadyTexture t,NativeWaterReadyDrawKey k)noexcept {
  if(rejected||!f||!t.valid()||!k.resource||k.pass!=1||count>=keys.size()||(count&&(terrain!=f||texture!=t))){rejected=true;return;}
  for(size_t n=0;n<count;++n)if(keys[n]==k){rejected=true;return;}
  terrain=f;texture=t;keys[count++]=k;
 }
 void merge(const NativeWaterSubmitTrace& other)noexcept {
  if(other.rejected){rejected=true;return;}for(size_t n=0;n<other.count;++n)append(other.terrain,other.texture,other.keys[n]);
 }
 bool matches(const void* f,const NativeWaterReadyDrawKey* expected,size_t n,const ::native_terrain::WaterAnimation& a)const noexcept {
  return !rejected&&f&&terrain==f&&n&&n<=keys.size()&&count==n&&texture.valid()&&texture.animation.uv==a.uv&&std::equal(keys.begin(),keys.begin()+count,expected);
 }
};
}

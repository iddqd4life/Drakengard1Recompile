#pragma once
#include <algorithm>
#include <cstdint>
#include <span>
namespace drakengard::native_terrain {
// Immutable descriptor range aggregate: every selected source strip still
// has its original first/count/material; this only folds validation facts.
struct NativeTerrainMaterialSummary {
 bool allMaterials{true},anyWater{};
 void include(bool valid,bool water) noexcept {allMaterials&=valid;anyWater|=valid&&water;}
 void include(NativeTerrainMaterialSummary x) noexcept {allMaterials&=x.allMaterials;anyWater|=x.anyWater;}
};
struct NativeTerrainDrawRange {
 uint32_t descriptor{},firstStrip{},stripCount{};
 NativeTerrainMaterialSummary materials{};
};
// Native scene aliases allocate dense monotonically increasing IDs. Only
// use direct indexing when the exact stored ID proves the match; sparse
// standalone/probe resources preserve the original sorted lookup.
inline const NativeTerrainDrawRange* findNativeTerrainDrawRange(std::span<const NativeTerrainDrawRange> ranges,uint32_t id) noexcept {
 if(id<ranges.size()&&ranges[id].descriptor==id)return &ranges[id];
 auto it=std::lower_bound(ranges.begin(),ranges.end(),id,[](const NativeTerrainDrawRange& range,uint32_t key){return range.descriptor<key;});
 return it!=ranges.end()&&it->descriptor==id?&*it:nullptr;
}
}

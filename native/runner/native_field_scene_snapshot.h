#pragma once
#include "native_actor_scene_snapshot.h"
#include "native_terrain_scene_snapshot.h"

namespace drakengard {
struct NativeFieldSnapshot {
    std::shared_ptr<const NativeActorSceneFrame> actors;
    std::shared_ptr<const NativeTerrainSceneFrame> terrain;
    std::shared_ptr<const NativeHudSceneFrame> hud;
    std::array<uint8_t,4> clearRgba{};
    bool coherent()const noexcept{return actors&&terrain&&hud&&actors->frameId&&actors->frameId==terrain->frameId&&terrain->frameId==hud->frameId;}
};
// Private diagnostic replay of one exact frame; original KVM and HUD input
// remain independently imported from the user's local resources.
inline bool encodeNativeFieldSnapshot(const NativeFieldSnapshot& f,std::vector<uint8_t>& output) noexcept {
    using namespace native_hud_snapshot_detail;
    if(!f.coherent())return false;
    try{
        std::array<std::vector<uint8_t>,3> sections;
        if(!encodeNativeActorSceneSnapshot(*f.actors,sections[0])||!encodeNativeTerrainSceneSnapshot(*f.terrain,sections[1])||!encodeNativeHudSceneSnapshot(*f.hud,sections[2]))return false;
        std::vector<uint8_t> b{'D','1','F','I','E','L','D','2'};
        for(auto v:f.clearRgba)put(b,v,1);
        for(const auto& section:sections){if(section.size()>64*1024*1024)return false;put(b,section.size(),4);b.insert(b.end(),section.begin(),section.end());}
        if(b.size()>80*1024*1024)return false;put(b,digest(b),8);output=std::move(b);return true;
    }catch(...){return false;}
}
inline bool decodeNativeFieldSnapshot(std::span<const uint8_t> b,const NativeTerrainSceneBridge& terrainResources,
                                      std::span<const NativeHudArchiveRef> hudResources,NativeFieldSnapshot& output) noexcept {
    using namespace native_hud_snapshot_detail;
    constexpr std::array<uint8_t,7> magic{'D','1','F','I','E','L','D'};
    if(b.size()<28||b.size()>80*1024*1024+8||!std::equal(magic.begin(),magic.end(),b.begin())||(b[7]!='1'&&b[7]!='2'))return false;
    try{
        size_t pos=8,footer=b.size()-8;uint64_t h{};if(!get(b,footer,h,8)||h!=digest(b.first(b.size()-8)))return false;
        NativeFieldSnapshot f;if(b[7]=='2')for(auto& v:f.clearRgba){uint64_t q{};if(!get(b,pos,q,1))return false;v=uint8_t(q);}
        std::array<std::span<const uint8_t>,3> sections;
        for(auto& s:sections){uint64_t n{};if(!get(b,pos,n,4)||!n||n>64*1024*1024||pos>b.size()-8||n>b.size()-8-pos)return false;s=b.subspan(pos,size_t(n));pos+=size_t(n);}
        if(pos!=b.size()-8||!decodeNativeActorSceneSnapshot(sections[0],f.actors)||!decodeNativeTerrainSceneSnapshot(sections[1],terrainResources,f.terrain)||!decodeNativeHudSceneSnapshot(sections[2],hudResources,f.hud)||!f.coherent())return false;
        output=std::move(f);return true;
    }catch(...){return false;}
}
}

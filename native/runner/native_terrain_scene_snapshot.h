#pragma once
#include "native_terrain_scene_bridge.h"
#include "native_hud_scene_snapshot.h" // shared private LE byte helpers
#include <map>

namespace drakengard {
namespace native_terrain_snapshot_detail {
inline constexpr std::array<uint8_t,8> magic{'D','1','T','E','R','S','N','2'};
inline bool validViewport(const NativeTerrainSceneViewport& v) noexcept {
    return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.width)&&std::isfinite(v.height)&&v.width>0&&v.height>0;
}
inline bool validDraw(const NativeTerrainSceneDraw& d,size_t ordinal) noexcept {
    if(d.ordinal!=ordinal||!d.resource||d.pass>=3||d.lod>=4||!native_terrain::validFog(d.fog))return false;
    const auto& m=d.resource->mesh;
    if(d.cluster>=m.clusters.size()||d.descriptor>=m.descriptors.size())return false;
    const auto& c=m.clusters[d.cluster];const auto& a=m.descriptors[d.descriptor];size_t slot=3*(d.pass*4+d.lod);
    if(a.clusterIndex!=d.cluster||d.packedOrigin!=c.packedOrigin||c.referenceWords[slot]!=m.sections[3]+d.descriptor*32||
       c.referenceWords[slot+1]!=d.materialListOffset||c.referenceWords[slot+2]!=d.materialListBOffset)return false;
    bool w=false;for(size_t i=0;i<16;++i){const float v=std::bit_cast<float>(d.projection[i]);if(!std::isfinite(v))return false;if(i%4==3&&v!=0)w=true;}
    return w;
}
inline bool validWater(const NativeTerrainSceneFrame& f) noexcept {
    size_t count=0;bool allOriginal=true;
    for(const auto& d:f.draws){if(!d.resource||d.descriptor>=d.resource->mesh.descriptors.size())return false;
        auto pair=native_terrain_scene_detail::selectedWaterPair(*d.resource,d.materialListOffset,d.materialListBOffset,d.resource->mesh.descriptors[d.descriptor].type,d.pass);
        if(pair!=native_terrain_scene_detail::WaterPair::None){++count;if(pair!=native_terrain_scene_detail::WaterPair::Original)allOriginal=false;}}
    return count==f.waterDraws&&(!f.waterAnimation||(count&&allOriginal));
}
}
inline bool encodeNativeTerrainSceneSnapshot(const NativeTerrainSceneFrame& frame,std::vector<uint8_t>& output) noexcept {
    using namespace native_terrain_snapshot_detail;using native_hud_snapshot_detail::put;using native_hud_snapshot_detail::digest;
    if(!frame.frameId||!validViewport(frame.viewport)||frame.draws.empty()||frame.draws.size()>8192||!validWater(frame))return false;
    try{
        std::vector<uint8_t> b(magic.begin(),magic.end());put(b,frame.frameId,8);put(b,frame.draws.size(),4);
        for(float f:{frame.viewport.x,frame.viewport.y,frame.viewport.width,frame.viewport.height})put(b,std::bit_cast<uint32_t>(f),4);
        if(frame.waterDraws>frame.draws.size()||(frame.waterAnimation&&!frame.waterDraws))return false;
        put(b,frame.waterDraws,4);put(b,frame.waterAnimation?1u:0u,4);
        for(size_t i=0;i<3;++i)for(size_t j=0;j<2;++j){const uint16_t u=frame.waterAnimation?frame.waterAnimation->uv[i][j]:0;if(u>1023)return false;put(b,u,2);}
        std::map<uint64_t,std::pair<const NativeTerrainSceneResource*,uint64_t>> checked;
        for(size_t i=0;i<frame.draws.size();++i){const auto& d=frame.draws[i];if(!validDraw(d,i))return false;
            const auto id=d.resource->id;auto it=checked.find(id);
            if(it==checked.end())it=checked.emplace(id,std::pair{d.resource.get(),digest(d.resource->bytes)}).first;
            else if(it->second.first!=d.resource.get())return false;
            for(uint32_t x:{d.ordinal,d.cluster,d.descriptor,d.pass,d.lod,d.materialListOffset,d.materialListBOffset})put(b,x,4);
            for(int32_t x:d.packedOrigin)put(b,std::bit_cast<uint32_t>(x),4);for(uint32_t x:d.projection)put(b,x,4);
            put(b,std::bit_cast<uint32_t>(d.fog.nearDistance),4);put(b,std::bit_cast<uint32_t>(d.fog.farDistance),4);
            put(b,uint32_t(d.fog.color[0])|(uint32_t(d.fog.color[1])<<8)|(uint32_t(d.fog.color[2])<<16)|(uint32_t(d.alphaReference)<<24),4);
            put(b,id,8);put(b,it->second.second,8);
        }
        put(b,digest(b),8);output=std::move(b);return true;
    }catch(...){return false;}
}
inline bool decodeNativeTerrainSceneSnapshot(std::span<const uint8_t> b,const NativeTerrainSceneBridge& resources,
                                              std::shared_ptr<const NativeTerrainSceneFrame>& output) noexcept {
    using namespace native_terrain_snapshot_detail;using native_hud_snapshot_detail::get;using native_hud_snapshot_detail::digest;
    constexpr size_t recordSize=132;
    if(b.size()<44||b.size()>64+8192*recordSize||!std::equal(magic.begin(),magic.begin()+7,b.begin())||(b[7]!='1'&&b[7]!='2'))return false;
    const bool waterVersion=b[7]=='2';const size_t headerAndFooter=waterVersion?64:44;
    try{
        size_t pos=8;uint64_t id{},count{},x{};if(!get(b,pos,id,8)||!get(b,pos,count,4)||!id||!count||count>8192||b.size()!=headerAndFooter+count*recordSize)return false;
        size_t footer=b.size()-8;uint64_t hash{};if(!get(b,footer,hash,8)||hash!=digest(b.first(b.size()-8)))return false;
        NativeTerrainSceneFrame f;f.frameId=id;
        for(float* v:{&f.viewport.x,&f.viewport.y,&f.viewport.width,&f.viewport.height}){if(!get(b,pos,x,4))return false;*v=std::bit_cast<float>(uint32_t(x));}
        if(!validViewport(f.viewport))return false;f.draws.reserve(size_t(count));
        if(waterVersion){uint64_t wcount{},valid{};if(!get(b,pos,wcount,4)||wcount>count||!get(b,pos,valid,4)||valid>1||(valid&&!wcount))return false;
            f.waterDraws=size_t(wcount);native_terrain::WaterAnimation a;
            for(auto& uv:a.uv)for(uint16_t& u:uv){if(!get(b,pos,x,2)||x>1023||(!valid&&x))return false;u=uint16_t(x);}if(valid)f.waterAnimation=a;
        }
        std::map<uint64_t,std::pair<std::shared_ptr<const NativeTerrainSceneResource>,uint64_t>> checked;
        for(size_t i=0;i<count;++i){NativeTerrainSceneDraw d;
            for(uint32_t* v:{&d.ordinal,&d.cluster,&d.descriptor,&d.pass,&d.lod,&d.materialListOffset,&d.materialListBOffset}){if(!get(b,pos,x,4))return false;*v=uint32_t(x);}
            for(auto& v:d.packedOrigin){if(!get(b,pos,x,4))return false;v=std::bit_cast<int32_t>(uint32_t(x));}
            for(auto& v:d.projection){if(!get(b,pos,x,4))return false;v=uint32_t(x);}
            for(float* v:{&d.fog.nearDistance,&d.fog.farDistance}){if(!get(b,pos,x,4))return false;*v=std::bit_cast<float>(uint32_t(x));}
            if(!get(b,pos,x,4))return false;for(size_t n=0;n<3;++n)d.fog.color[n]=uint8_t(x>>(n*8));d.alphaReference=uint8_t(x>>24);
            uint64_t rid{},rh{};if(!get(b,pos,rid,8)||!get(b,pos,rh,8)||!rid)return false;
            auto it=checked.find(rid);if(it==checked.end()){auto r=resources.resource(rid);if(!r)return false;it=checked.emplace(rid,std::pair{r,digest(r->bytes)}).first;}
            if(it->second.second!=rh)return false;d.resource=it->second.first;
            if(!validDraw(d,i))return false;f.draws.push_back(std::move(d));
        }
        if(pos!=b.size()-8||(waterVersion&&!validWater(f)))return false;output=std::make_shared<const NativeTerrainSceneFrame>(std::move(f));return true;
    }catch(...){return false;}
}
}

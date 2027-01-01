#pragma once
#include "native_game_render_trace.h"
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <set>

namespace drakengard {
// Diagnostic only; read original CPU matrices and cluster selection, never game assets.
inline bool nativeTerrainTraceEnabled() {
    static const bool enabled=[] {
        const auto* value=std::getenv("DRAKENGARD_NATIVE_TERRAIN_TRACE");
        return value && value[0]=='1' && value[1]=='\0';
    }();
    return enabled;
}
inline bool nativeTerrainTraceFits(uint32_t address,uint32_t bytes) {
    return address<0x2000000u && bytes<=0x2000000u-address;
}
inline uint32_t nativeTerrainTraceWord(const uint8_t* ram,uint32_t address) {
    uint32_t v; std::memcpy(&v,ram+address,sizeof(v)); return v;
}

namespace native_terrain_trace_detail {
constexpr uint32_t cameraBase=0x484cc0, cameraBytes=0x2c0, cameraWords=cameraBytes/4;
using CameraData=std::array<uint32_t,cameraWords>;
inline CameraData cameraData(const uint8_t* ram) {
    CameraData data{};
    std::memcpy(data.data(),ram+cameraBase,cameraBytes);
    return data;
}
struct Capture {
    std::mutex mutex;
    uint64_t id{}, sequence{}, lastCamera{};
    uint32_t cameras{}, draws{}, rejected{};
    bool cameraOverflow{}, drawOverflow{}, rejectOverflow{}, haveCamera{};
    CameraData lastData{};
    void resetFor(uint64_t newId) {
        if(id==newId)return;
        id=newId;sequence=lastCamera=0;cameras=draws=rejected=0;
        cameraOverflow=drawOverflow=rejectOverflow=haveCamera=false;
    }
    void camera(uint32_t pc,const CameraData& data,bool implicit) {
        if(cameras>=1024) {
            if(!cameraOverflow)std::fprintf(stderr,"[native-terrain-capture-limit] frame=%llu kind=camera\n",static_cast<unsigned long long>(id));
            cameraOverflow=true;
            // Do not attribute a draw to a stale matrix after the limit.
            haveCamera=false;lastCamera=0;return;
        }
        ++cameras;
        lastCamera=++sequence;lastData=data;haveCamera=true;
        std::fprintf(stderr,"[native-terrain-capture-camera] frame=%llu seq=%llu camera=%u pc=%x implicit=%u base=%x words=",
                     static_cast<unsigned long long>(id),static_cast<unsigned long long>(lastCamera),
                     cameras,pc,unsigned(implicit),cameraBase);
        for(auto v:data)std::fprintf(stderr,"%08x,",v);
        std::fprintf(stderr,"\n");
    }
    void reject(uint32_t owner,uint32_t cluster,uint32_t pass,uint32_t lod,const char* stage) {
        if(rejected>=128) {
            if(!rejectOverflow)std::fprintf(stderr,"[native-terrain-capture-limit] frame=%llu kind=rejected\n",static_cast<unsigned long long>(id));
            rejectOverflow=true;return;
        }
        ++rejected;
        std::fprintf(stderr,"[native-terrain-capture-rejected] frame=%llu seq=%llu owner=%x cluster_ptr=%x pass=%u lod=%u reason=%s\n",
                     static_cast<unsigned long long>(id),static_cast<unsigned long long>(++sequence),owner,cluster,pass,lod,stage);
    }
};
inline Capture& capture() {static Capture c; return c;}
} // namespace native_terrain_trace_detail

// fn_25279C / fn_252DC4 entry. Matrix structure consumed by map setup.
inline void traceNativeTerrainCamera(const uint8_t* ram,uint32_t pc) {
    if(!nativeTerrainTraceEnabled() || !ram || (nativeSceneContinuousEnabled()&&!nativeSceneVerboseCapture())) return;
    try {
        using namespace native_terrain_trace_detail;
        auto data=cameraData(ram);
        if(const auto id=nativeGameRenderFrameCaptureId()) {
            auto& c=capture();std::lock_guard lock(c.mutex);c.resetFor(id);
            c.camera(pc,data,false);return;
        }
        static std::mutex mutex;
        static std::set<CameraData> seen;
        std::lock_guard lock(mutex);
        if(seen.size()>=64 || !seen.insert(data).second) return;
        std::fprintf(stderr,"[native-terrain-camera] frame=%llu pc=%x sample=%zu base=%x words=",static_cast<unsigned long long>(nativeGameRenderFrameId()),pc,seen.size(),cameraBase);
        for(auto v:data) std::fprintf(stderr,"%08x,",v);
        std::fprintf(stderr,"\n");
    } catch(...) {}
}
// fn_251454 entry: a1=map owner, a2=cluster, a3=pass, t0=LOD.
// Loader has relocated the KVM header and refs by this point.
inline void traceNativeTerrainDraw(const uint8_t* ram,uint32_t owner,uint32_t cluster,
                                   uint32_t pass,uint32_t lod) {
    const auto captureId=nativeGameRenderFrameCaptureId();
    if(captureId)nativeFieldSceneCapture.terrain(ram,owner,cluster,pass,lod);
    if(!nativeTerrainTraceEnabled() || (nativeSceneContinuousEnabled()&&!nativeSceneVerboseCapture())) return;
    try {
        using namespace native_terrain_trace_detail;
        auto reject=[&](const char* reason) {
            if(!captureId)return;
            auto& c=capture();std::lock_guard lock(c.mutex);c.resetFor(captureId);
            c.reject(owner,cluster,pass,lod,reason);
        };
        if(!ram || pass>=3 || lod>=4 || !nativeTerrainTraceFits(owner,4) ||
           !nativeTerrainTraceFits(cluster,240)) {reject("arguments");return;}
        uint32_t kvm=nativeTerrainTraceWord(ram,owner);
        if(!nativeTerrainTraceFits(kvm,0x44)) {reject("kvm");return;}
        uint32_t count=nativeTerrainTraceWord(ram,kvm+4);
        uint32_t clusters=nativeTerrainTraceWord(ram,kvm+0x2c);
        uint32_t descriptors=nativeTerrainTraceWord(ram,kvm+0x30);
        uint32_t descriptorCount=nativeTerrainTraceWord(ram,kvm+8);
        if(cluster<clusters || (cluster-clusters)%240 || (cluster-clusters)/240>=count) {reject("cluster");return;}
        uint32_t index=(cluster-clusters)/240;
        uint32_t offset=cluster+0x30+48*pass+12*lod;
        uint32_t descriptor=nativeTerrainTraceWord(ram,offset);
        uint32_t listA=nativeTerrainTraceWord(ram,offset+4),listB=nativeTerrainTraceWord(ram,offset+8);
        if(!nativeTerrainTraceFits(descriptor,32) || descriptor<descriptors ||
            (descriptor-descriptors)%32 || (descriptor-descriptors)/32>=descriptorCount ||
            !nativeTerrainTraceFits(listA,2) || !nativeTerrainTraceFits(listB,2) ||
            listA<kvm || listB<kvm) {reject("descriptor");return;}
        auto printDraw=[&](const char* prefix) {
            std::fprintf(stderr,
                "%s owner=%x kvm=%x cluster=%u/%u pass=%u lod=%u descriptor=%u/%u type=%x listA=%x listB=%x counts=%u,%u origin=%08x,%08x,%08x\n",
                prefix,owner,kvm,index,count,pass,lod,(descriptor-descriptors)/32,descriptorCount,
                nativeTerrainTraceWord(ram,descriptor),listA-kvm,listB-kvm,ram[listA],ram[listA+1],
                nativeTerrainTraceWord(ram,cluster),nativeTerrainTraceWord(ram,cluster+4),nativeTerrainTraceWord(ram,cluster+8));
        };
        if(captureId) {
            auto& c=capture();std::lock_guard lock(c.mutex);c.resetFor(captureId);
            if(c.draws>=8192) {
                if(!c.drawOverflow)std::fprintf(stderr,"[native-terrain-capture-limit] frame=%llu kind=draw\n",static_cast<unsigned long long>(captureId));
                c.drawOverflow=true;return;
            }
            // If no setup hook fired, or CPU camera changed since the last hook,
            // capture the current matrix at the draw itself. Never guess a matrix.
            auto data=cameraData(ram);
            if(!c.haveCamera || c.lastData!=data)c.camera(0x251454,data,true);
            char prefix[160];
            std::snprintf(prefix,sizeof(prefix),
                "[native-terrain-capture-draw] frame=%llu seq=%llu draw=%u camera_seq=%llu",
                static_cast<unsigned long long>(captureId),static_cast<unsigned long long>(++c.sequence),
                ++c.draws,static_cast<unsigned long long>(c.lastCamera));
            printDraw(prefix);return;
        }
        static std::mutex mutex;
        static std::set<std::array<uint32_t,5>> seen;
        std::lock_guard lock(mutex);
        if(seen.size()>=2048 || !seen.insert({kvm,index,pass,lod,descriptor}).second) return;
        char prefix[80];
        std::snprintf(prefix,sizeof(prefix),"[native-terrain-draw] frame=%llu",static_cast<unsigned long long>(nativeGameRenderFrameId()));
        printDraw(prefix);
    } catch(...) {}
}
} // namespace drakengard


#pragma once
#include "native_terrain_mesh.h"
#include "native_scene_mode.h"
#include <cstdlib>
#include <cstdio>
#include "native_terrain_fog.h"
#include "native_terrain_variants.h"
#include "native_terrain_facing_source.h"
#include "native_water_material.h"
#include "native_water_closure_trace.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <vector>

namespace drakengard {

// Import actual game-selected immutable KVM resources before relocation.
inline bool nativeTerrainRuntimeSourceEnabled() noexcept {
    static const bool enabled=[](){const char* q=std::getenv("DRAKENGARD_NATIVE_FIELD_LIVE_ASSETS");return q&&q[0]=='1'&&q[1]=='\0';}();return enabled&&nativeRenderMode()==NativeRenderMode::Exclusive;
}
class NativeTerrainSceneBridge;
struct NativeTerrainSceneResource {
    const uint64_t id;
    const std::vector<uint8_t> bytes; // original, unrelocated, caller-supplied KVM
    const native_terrain::Mesh mesh;
    const native_terrain::VariantMesh variants;
private:
    friend class NativeTerrainSceneBridge;
    NativeTerrainSceneResource(uint64_t i,std::vector<uint8_t> b,native_terrain::Mesh m,
                               native_terrain::VariantMesh v)
        :id(i),bytes(std::move(b)),mesh(std::move(m)),variants(std::move(v)) {}
};
struct NativeTerrainSceneViewport {
    float x{},y{},width{},height{};
};
struct NativeTerrainSceneDraw {
    uint32_t ordinal{}, cluster{}, descriptor{}, pass{}, lod{};
    uint32_t materialListOffset{}, materialListBOffset{};
    std::array<int32_t,3> packedOrigin{};
    // Exact CPU projection words from 0x484dc0 at this draw. In the instance
    // path fn_25CB98 has already folded its instance matrix into projection.
    std::array<uint32_t,16> projection{};
    native_terrain::Fog fog{};
    uint8_t alphaReference{}; // original terrain TEST AREF, fn263E44
    std::optional<NativeTerrainFacingWords> facingCamera;
    std::shared_ptr<const NativeTerrainSceneResource> resource;
};
struct NativeTerrainSceneFrame {
    uint64_t frameId{};
    NativeTerrainSceneViewport viewport{};
    std::vector<NativeTerrainSceneDraw> draws;
    size_t waterDraws{};
    // Absent with waterDraws>0 means the dynamic material was not verified.
    std::optional<native_terrain::WaterAnimation> waterAnimation;
    bool sourceEmptyConfirmed{}; // actual 1a15a0 selected-list zero, not missing capture
};
enum class NativeTerrainSceneReject : uint32_t {
    Arguments, Resource, AmbiguousResource, Structure, Descriptor, Material, Camera,
    Collector, Exception, Count
};
struct NativeTerrainSceneStats {
    uint64_t frameId{};
    size_t attempted{},captured{},dualVariant{};
    size_t waterDraws{},waterCaptureFailures{};
    std::array<size_t,static_cast<size_t>(NativeTerrainSceneReject::Count)> rejected{};
    size_t rejectedCount() const noexcept {size_t n=0;for(auto v:rejected)n+=v;return n;}
};

namespace native_terrain_scene_detail {
inline bool range(std::span<const uint8_t> b,uint64_t p,uint64_t n) {
    return p<=b.size() && n<=b.size()-p;
}
inline uint32_t word(std::span<const uint8_t> b,size_t p) {
    return native_terrain::read32(b,p);
}
// Raw KVM has counts/section offsets, no file length. Bound the exact
// referenced extent by the original descriptor and texture/palette ranges.
// This is immutable asset metadata, not runtime graphics packet execution.
inline std::optional<size_t> rawKvmExtent(std::span<const uint8_t> b) noexcept {
    if(b.size()<0x50)return {};
    std::array<uint32_t,9> n{};std::array<uint32_t,8> s{};
    for(size_t i=0;i<n.size();++i)n[i]=word(b,i*4);
    for(size_t i=0;i<s.size();++i){s[i]=word(b,0x24+i*4);if(s[i]<0x50||s[i]>b.size()||(s[i]&3)||(i&&s[i]<s[i-1]))return {};}
    if(!n[0]||!n[1]||!n[2]||n[0]>(s[1]-s[0])/4||n[1]>(s[3]-s[2])/240||n[2]>(s[4]-s[3])/32||n[3]>(s[6]-s[5])/32||n[4]>(b.size()-s[7])/32)return {};
    const size_t recordsEnd=size_t(s[7])+size_t(n[4])*32;size_t extent=recordsEnd;
    const auto include=[&](uint32_t t,uint32_t count,bool reserved)->bool{
        for(uint32_t i=0;i<count;++i){const size_t row=size_t(t)+size_t(i)*32;const uint32_t control=word(b,row+16),off=word(b,row+20),len=(control&0xffffu)*16;
            if(!len&&reserved)continue;if(!len||(control>>16)!=0x3000u||off<recordsEnd||!range(b,off,len))return false;
            extent=std::max(extent,size_t(off)+len);
        }return true;
    };
    if(!include(s[3],n[2],false)||!include(s[5],n[3],true)||!include(s[7],n[4],true))return {};
    return extent;
}
inline bool relocated(uint32_t value,uint32_t base,uint32_t offset) {
    return uint64_t(base)+offset==value;
}
inline bool descriptorMatches(std::span<const uint8_t> ram,uint32_t base,
                              const NativeTerrainSceneResource& r,uint32_t i) {
    const auto& m=r.mesh;const auto& d=m.descriptors[i];
    uint64_t src=uint64_t(base)+m.sections[3]+uint64_t(i)*32;
    size_t orig=size_t(m.sections[3])+size_t(i)*32;
    if(!range(ram,src,32))return false;
    for(size_t j=0;j<20;j+=4)
        if(word(ram,size_t(src)+j)!=word(r.bytes,orig+j))return false;
    // The original loader preserves the high pointer bit while relocating
    // the lower 31 bits; no guest payload is copied by this bridge.
    const uint32_t raw=word(ram,size_t(src)+20);
    const uint32_t expected=word(r.bytes,orig+20);
    return (raw&0x80000000u)==(expected&0x80000000u) &&
           relocated(raw&0x7fffffffu,base,d.payloadOffset&0x7fffffffu) &&
           word(ram,size_t(src)+24)==word(r.bytes,orig+24) &&
           word(ram,size_t(src)+28)==word(r.bytes,orig+28);
}
inline bool clusterMatches(std::span<const uint8_t> ram,uint32_t base,
                           const NativeTerrainSceneResource& r,uint32_t i) {
    const auto& c=r.mesh.clusters[i];uint64_t p=uint64_t(base)+c.recordOffset;
    if(!range(ram,p,240))return false;
    // The stable cluster header (packed origin and bounds) is original data.
    for(size_t j=0;j<0x30;j+=4)
        if(word(ram,size_t(p)+j)!=word(r.bytes,c.recordOffset+j))return false;
    for(size_t j=0;j<c.referenceWords.size();++j) {
        uint32_t a=word(ram,size_t(p)+0x30+j*4),rel=c.referenceWords[j];
        if(rel ? !relocated(a,base,rel) : a!=0)return false;
    }
    return true;
}
inline bool resourceMatches(std::span<const uint8_t> ram,uint32_t base,const NativeTerrainSceneResource& r) {
    const auto& m=r.mesh;
    if(!range(ram,base,0x44) || !range(ram,base,r.bytes.size()))return false;
    for(size_t i=0;i<m.headerCounts.size();++i)
        if(word(ram,base+i*4)!=m.headerCounts[i])return false;
    for(size_t i=0;i<m.sections.size();++i)
        if(!relocated(word(ram,base+0x24+i*4),base,m.sections[i]))return false;
    for(size_t i=0;i<m.groups.size();++i) {
        size_t o=size_t(m.sections[0])+i*4;
        uint32_t rel=word(r.bytes,o);
        if(!relocated(word(ram,size_t(base)+o),base,rel))return false;
        size_t count=m.groups[i].size();
        if(!range(ram,uint64_t(base)+rel,4+count*2) ||
           word(ram,size_t(base)+rel)!=count)return false;
        for(size_t j=0;j<count;++j)
            if(native_terrain::read16(ram,size_t(base)+rel+4+j*2)!=m.groups[i][j])return false;
    }
    for(uint32_t i=0;i<m.clusters.size();++i)if(!clusterMatches(ram,base,r,i))return false;
    for(uint32_t i=0;i<m.descriptors.size();++i)if(!descriptorMatches(ram,base,r,i))return false;
    return true;
}
inline bool selectedListMatches(std::span<const uint8_t> ram,uint32_t base,const NativeTerrainSceneResource& r,
                                uint32_t relative) {
    if(!native_terrain::fits(relative,2,r.bytes.size()) ||
       !range(ram,uint64_t(base)+relative,2))return false;
    const auto count=uint32_t(r.bytes[relative])+r.bytes[relative+1];
    size_t n=2+size_t(count)*2;
    if(!native_terrain::fits(relative,n,r.bytes.size()) || !range(ram,uint64_t(base)+relative,n))return false;
    return std::equal(r.bytes.begin()+relative,r.bytes.begin()+relative+n,ram.begin()+size_t(base)+relative);
}

// Pair (0,0) is normally an index, not universally a dynamic material.
// Only a reserved texture+palette in pass1 is a candidate; require the
// exact observed PAL terrain water record and singleton lists before binding.
enum class WaterPair : uint8_t {None,Unsupported,Original};
inline WaterPair selectedWaterPair(const NativeTerrainSceneResource& r,uint32_t a,uint32_t b,
                                  uint32_t type,uint32_t pass) noexcept {
    const auto& m=r.mesh;const auto& bytes=r.bytes;
    if(pass!=1 || !m.headerCounts[3] || !m.headerCounts[4] ||
       !native_terrain::fits(a,2,bytes.size()) || !native_terrain::fits(b,2,bytes.size()))return WaterPair::None;
    const uint32_t ac=uint32_t(bytes[a])+bytes[a+1],bc=uint32_t(bytes[b])+bytes[b+1];
    if(!native_terrain::fits(a+2,2*ac,bytes.size()) || !native_terrain::fits(b+2,2*bc,bytes.size()))return WaterPair::None;
    bool pair=false;
    for(uint32_t i=0;i<std::min(ac,bc);++i)
        if(native_terrain::read16(bytes,a+2+i*2)==0 && native_terrain::read16(bytes,b+2+i*2)==0)pair=true;
    if(!pair)return WaterPair::None;
    const auto t=m.sections[5],p=m.sections[7];
    if(!native_terrain::fits(t,32,bytes.size()) || !native_terrain::fits(p,32,bytes.size()) ||
       (word(bytes,t+16)&0xffff) || (word(bytes,p+16)&0xffff))return WaterPair::None;
    constexpr std::array<uint32_t,5> texture{0x20010000,6,0x40000,16,0x30000000};
    constexpr std::array<uint32_t,5> palette{0,0,0,0,0x30000000};
    if(ac!=1 || bc!=1 || bytes[a]!=1 || bytes[b]!=1 || (type!=2 && type!=0x400))return WaterPair::Unsupported;
    for(size_t i=0;i<5;++i)
        if(word(bytes,t+i*4)!=texture[i] || word(bytes,p+i*4)!=palette[i])return WaterPair::Unsupported;
    return WaterPair::Original;
}

} // namespace native_terrain_scene_detail

// Game-thread-only producer. Resources must be imported from authorized
// original KVM files before begin(); no original archive data is read from
// guest RAM. Consumer can retain latest() across producer frames.
class NativeTerrainSceneBridge {
    static constexpr size_t MaxDraws=8192,MaxResources=8,MaxResourceBytes=32*1024*1024;
    using Resource=std::shared_ptr<const NativeTerrainSceneResource>;
    struct Binding {uint32_t owner{},base{};Resource resource;};
    std::vector<Resource> resources_;
    // Exact base obtained from actual loader; retain bounded recent entries.
    std::mutex runtimeResourcesMutex_;
    std::vector<std::pair<uint32_t,Resource>> runtimeResources_;
    Resource runtimeResource(uint32_t base) {std::lock_guard lock(runtimeResourcesMutex_);for(const auto& r:runtimeResources_)if(r.first==base)return r.second;return {};}

    std::vector<Binding> bindings_;
    uint64_t active_{},lastStarted_{};
    NativeTerrainSceneViewport viewport_{};
    NativeTerrainSceneStats stats_{};
    std::vector<NativeTerrainSceneDraw> pending_;
    std::optional<native_terrain::WaterAnimation> pendingWater_;
    mutable std::mutex latestMutex_;
    std::shared_ptr<const NativeTerrainSceneFrame> latest_;
    bool reject(NativeTerrainSceneReject reason) noexcept {
        ++stats_.rejected[static_cast<size_t>(reason)];return false;
    }
public:
    bool registerRuntimeSource(std::span<const uint8_t> ram,uint32_t base) noexcept {
        try{std::lock_guard lock(runtimeResourcesMutex_);auto previous=std::find_if(runtimeResources_.begin(),runtimeResources_.end(),[&](const auto& a){return a.first==base;});
            // Invalidate prior address on reload, including malformed inputs.
            Resource old;if(previous!=runtimeResources_.end()){old=previous->second;runtimeResources_.erase(previous);}
            if(base<0x10000u||base>=ram.size())return false;
            const auto bounded=ram.subspan(base,std::min(MaxResourceBytes,ram.size()-base));const auto extent=native_terrain_scene_detail::rawKvmExtent(bounded);if(!extent)return false;const auto src=bounded.first(*extent);
            uint64_t id=14695981039346656037ull;for(uint8_t v:src)id=(id^v)*1099511628211ull;if(!id)return false;
            const auto identical=[&](const Resource& q){return q&&q->id==id&&q->bytes.size()==src.size()&&std::equal(src.begin(),src.end(),q->bytes.begin());};
            Resource resource;if(identical(old))resource=old;else for(const auto& e:runtimeResources_){if(e.second->id!=id)continue;if(!identical(e.second))return false;resource=e.second;break;}
            if(!resource){native_terrain::Mesh m;native_terrain::VariantMesh v;if(!native_terrain::parse(src,m)||!native_terrain::parseVariants(src,m,v))return false;resource=Resource(new NativeTerrainSceneResource(id,std::vector<uint8_t>(src.begin(),src.end()),std::move(m),std::move(v)));}
            if(runtimeResources_.size()>=MaxResources)runtimeResources_.erase(runtimeResources_.begin());runtimeResources_.push_back({base,std::move(resource)});
            std::fprintf(stderr,"[native-terrain-resource-load] pc=1a10a8 base=%x id=%016llx extent=%zu\n",base,(unsigned long long)id,*extent);return true;
        }catch(...){return false;}
    }
    bool registerResource(uint64_t id,std::vector<uint8_t> originalKvm) {
        if(active_ || !id || originalKvm.empty() || originalKvm.size()>MaxResourceBytes ||
           resources_.size()>=MaxResources)return false;
        for(const auto& r:resources_)if(r->id==id)return false;
        native_terrain::Mesh mesh;native_terrain::VariantMesh variants;
        if(!native_terrain::parse(originalKvm,mesh) || !native_terrain::parseVariants(originalKvm,mesh,variants))
            return false;
        resources_.push_back(Resource(new NativeTerrainSceneResource(id,std::move(originalKvm),std::move(mesh),std::move(variants))));
        return true;
    }
    // Lookup registered immutable original-resource storage on the producer.
    // The returned shared pointer is safe to retain across later frames.
    std::shared_ptr<const NativeTerrainSceneResource> resource(uint64_t id) const noexcept {
        for(const auto& r:resources_)if(r->id==id)return r;
        return {};
    }
    bool clearResources() noexcept {
        if(active_)return false;
        resources_.clear();bindings_.clear();return true;
    }
    bool begin(uint64_t frameId,NativeTerrainSceneViewport viewport) noexcept {
        if(active_ || !frameId || frameId<=lastStarted_ ||
           !std::isfinite(viewport.x) || !std::isfinite(viewport.y) ||
           !std::isfinite(viewport.width) || !std::isfinite(viewport.height) ||
           viewport.width<=0 || viewport.height<=0)return false;
        pending_.clear();pendingWater_.reset();bindings_.clear();viewport_=viewport;
        active_=lastStarted_=frameId;stats_={};stats_.frameId=frameId;
        traceNativeWaterClosureBegin(frameId);return true;
    }
    bool capture(std::span<const uint8_t> ram,uint32_t owner,uint32_t cluster,
                 uint32_t pass,uint32_t lod) noexcept {
        using namespace native_terrain_scene_detail;
        if(!active_)return false;
        ++stats_.attempted;
        try {
            if(pass>=3 || lod>=4 || !range(ram,owner,4) || !range(ram,cluster,240))
                return reject(NativeTerrainSceneReject::Arguments);
            if(pending_.size()>=MaxDraws)return reject(NativeTerrainSceneReject::Collector);
            uint32_t base=word(ram,owner);
            if(!range(ram,base,0x44))return reject(NativeTerrainSceneReject::Resource);
            Resource resource;
            for(const auto& b:bindings_)if(b.owner==owner && b.base==base){resource=b.resource;break;}
            if(nativeTerrainRuntimeSourceEnabled()){
                auto source=runtimeResource(base);
                if(!source||(resource&&resource!=source))return reject(NativeTerrainSceneReject::Resource);
                if(!resource){if(!resourceMatches(ram,base,*source))return reject(NativeTerrainSceneReject::Structure);resource=std::move(source);
                    if(bindings_.size()>=MaxResources*4)return reject(NativeTerrainSceneReject::Collector);bindings_.push_back({owner,base,resource});}
            } else if(!resource) {
                for(const auto& r:resources_)if(resourceMatches(ram,base,*r)) {
                    if(resource)return reject(NativeTerrainSceneReject::AmbiguousResource);
                    resource=r;
                }
                if(!resource)return reject(NativeTerrainSceneReject::Resource);
                if(bindings_.size()>=MaxResources*4)return reject(NativeTerrainSceneReject::Collector);
                bindings_.push_back({owner,base,resource});
            }
            const auto& m=resource->mesh;
            uint64_t clusterBase=uint64_t(base)+m.sections[2];
            if(cluster<clusterBase || (cluster-clusterBase)%240 || (cluster-clusterBase)/240>=m.clusters.size())
                return reject(NativeTerrainSceneReject::Structure);
            uint32_t ci=uint32_t((cluster-clusterBase)/240);
            if(!clusterMatches(ram,base,*resource,ci))return reject(NativeTerrainSceneReject::Structure);
            const auto& c=m.clusters[ci];
            size_t slot=size_t(pass*4+lod)*3;
            uint32_t descRel=c.referenceWords[slot],a=c.referenceWords[slot+1],b=c.referenceWords[slot+2];
            if(!descRel || descRel<m.sections[3] || (descRel-m.sections[3])%32)
                return reject(NativeTerrainSceneReject::Descriptor);
            uint32_t di=(descRel-m.sections[3])/32;
            if(di>=m.descriptors.size() || m.descriptors[di].clusterIndex!=ci ||
               !descriptorMatches(ram,base,*resource,di))return reject(NativeTerrainSceneReject::Descriptor);
            auto type=m.descriptors[di].type;
            if(type!=2 && type!=0x400 && type!=0x100 && type!=0x20000)
                return reject(NativeTerrainSceneReject::Descriptor);
            if(!selectedListMatches(ram,base,*resource,a) || !selectedListMatches(ram,base,*resource,b))
                return reject(NativeTerrainSceneReject::Material);
            constexpr uint32_t camera=0x484dc0;
            if(!range(ram,camera,64))return reject(NativeTerrainSceneReject::Camera);
            NativeTerrainSceneDraw draw;
            draw.ordinal=uint32_t(pending_.size());draw.resource=std::move(resource);
            draw.cluster=ci;draw.descriptor=di;draw.pass=pass;draw.lod=lod;
            draw.materialListOffset=a;draw.materialListBOffset=b;draw.packedOrigin=c.packedOrigin;
            bool nonzeroW=false;
            for(size_t i=0;i<16;++i) {
                draw.projection[i]=word(ram,camera+i*4);
                float v=std::bit_cast<float>(draw.projection[i]);
                if(!std::isfinite(v))return reject(NativeTerrainSceneReject::Camera);
                if(i%4==3 && v!=0)nonzeroW=true;
            }
            if(!nonzeroW)return reject(NativeTerrainSceneReject::Camera);
            // Same verified camera structure for fn_25279C and fn_252DC4.
            constexpr uint32_t cameraBase=0x484cc0;
            if(!range(ram,cameraBase+0x29c,0x20))return reject(NativeTerrainSceneReject::Camera);
            draw.fog.nearDistance=std::bit_cast<float>(word(ram,cameraBase+0x29c));
            draw.fog.farDistance=std::bit_cast<float>(word(ram,cameraBase+0x2a0));
            if(!native_terrain::validFog(draw.fog))return reject(NativeTerrainSceneReject::Camera);
            for(size_t i=0;i<3;++i) {
                auto value=word(ram,cameraBase+0x2b0+i*4);
                if(value>255)return reject(NativeTerrainSceneReject::Camera);
                draw.fog.color[i]=uint8_t(value);
            }
            constexpr uint32_t alphaReference=0x484b74;
            if(!range(ram,alphaReference,4))return reject(NativeTerrainSceneReject::Camera);
            auto reference=word(ram,alphaReference);
            if(reference>255)return reject(NativeTerrainSceneReject::Camera);
            draw.alphaReference=uint8_t(reference);
            if(nativeTerrainFacingDynamicEnabled()){draw.facingCamera=nativeTerrainFacingCamera(ram,pass);if(!draw.facingCamera)return reject(NativeTerrainSceneReject::Camera);}
            const auto water=selectedWaterPair(*draw.resource,a,b,type,pass);
            pending_.push_back(std::move(draw));++stats_.captured;
            if(water!=WaterPair::None) {
                ++stats_.waterDraws;
                native_terrain::WaterAnimation candidate;
                const bool valid=water==WaterPair::Original && native_terrain::waterAnimationFromRam(ram,candidate);
                traceNativeWaterClosureConsume(ram,active_,pass,valid,candidate,
                    pending_.back().resource->id,ci,di,lod);
                if(stats_.waterDraws==1 && valid)pendingWater_=candidate;
                else if(!valid || !pendingWater_ || pendingWater_->uv!=candidate.uv) {
                    pendingWater_.reset();++stats_.waterCaptureFailures;
                }
            }
            if(type==0x100 || type==0x20000)++stats_.dualVariant;
            return true;
        } catch(...) {return reject(NativeTerrainSceneReject::Exception);}
    }
    bool capture(const uint8_t* ram,uint32_t owner,uint32_t cluster,uint32_t pass,uint32_t lod) noexcept {
        return capture(ram?std::span<const uint8_t>(ram,0x2000000):std::span<const uint8_t>{},owner,cluster,pass,lod);
    }
    bool end(uint64_t frameId,size_t expectedAttempts,bool sourceEmptyConfirmed=false) noexcept {
        if(!active_ || active_!=frameId)return false;
        active_=0;bindings_.clear();
        try {
            if(stats_.rejectedCount() || stats_.attempted!=expectedAttempts ||
               stats_.captured!=stats_.attempted || (pending_.empty()&&!sourceEmptyConfirmed) ||
               (sourceEmptyConfirmed&&(!pending_.empty()||expectedAttempts||stats_.waterDraws||pendingWater_))) {traceNativeWaterClosureEnd(frameId,stats_.waterDraws,false);pending_.clear();return false;}
            traceNativeWaterClosureEnd(frameId,stats_.waterDraws,true);
            auto frame=std::make_shared<const NativeTerrainSceneFrame>(NativeTerrainSceneFrame{frameId,viewport_,std::move(pending_),stats_.waterDraws,pendingWater_,sourceEmptyConfirmed});
            std::lock_guard lock(latestMutex_);latest_=std::move(frame);return true;
        } catch(...) {pending_.clear();return false;}
    }
    bool abort(uint64_t frameId) noexcept {
        if(!active_ || active_!=frameId)return false;
        traceNativeWaterClosureEnd(frameId,stats_.waterDraws,false);
        active_=0;bindings_.clear();pending_.clear();return true;
    }
    uint64_t activeFrame() const noexcept {return active_;}
    NativeTerrainSceneStats stats() const noexcept {return stats_;}
    std::shared_ptr<const NativeTerrainSceneFrame> latest() const {
        std::lock_guard lock(latestMutex_);return latest_;
    }
};
inline NativeTerrainSceneBridge nativeTerrainSceneBridge;
} // namespace drakengard





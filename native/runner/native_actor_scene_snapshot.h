#pragma once

#include "native_actor_scene.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace drakengard {

// Private local replay only: no automatic file writes, game save, GS state,
// or guest addresses. Format v3 (reads v1/v2) is little-endian and uses file-local IDs.
// The checksums detect accidental corruption, not authenticate untrusted data.
namespace native_actor_scene_snapshot_detail {
inline constexpr size_t MaxBytes=64u*1024u*1024u, MaxResourceBytes=8u*1024u*1024u,
                        MaxResources=2048, MaxDraws=8192, MaxBones=128;
inline constexpr std::array<uint8_t,8> Magic{'D','R','A','C','T','0','1',0};
inline constexpr uint32_t Version=3;
inline constexpr size_t HeaderBytes=8+4+4+8;
inline uint64_t hash(std::span<const uint8_t> bytes) noexcept {
    uint64_t h=14695981039346656037ull;
    for(uint8_t b:bytes) {h^=b;h*=1099511628211ull;}
    return h;
}
struct Writer {
    std::vector<uint8_t> data;
    bool ok{true};
    void raw(std::span<const uint8_t> bytes) {
        if(!ok || bytes.size()>MaxBytes-data.size()) {ok=false;return;}
        data.insert(data.end(),bytes.begin(),bytes.end());
    }
    void u32(uint32_t value) {
        std::array<uint8_t,4> b{};
        for(size_t i=0;i<4;++i)b[i]=uint8_t(value>>(i*8));
        raw(b);
    }
    void u64(uint64_t value) {
        u32(uint32_t(value));u32(uint32_t(value>>32));
    }
    void matrix(const NativeActorSceneMatrix& m) {for(auto word:m.words)u32(word);}
};
struct Reader {
    std::span<const uint8_t> data;
    size_t cursor{};
    bool ok{true};
    std::span<const uint8_t> take(size_t n) noexcept {
        if(!ok || n>data.size()-cursor) {ok=false;return {};}
        auto result=data.subspan(cursor,n);cursor+=n;return result;
    }
    uint32_t u32() noexcept {
        auto b=take(4);
        return ok?native_actor_mesh_detail::word(b,0):0;
    }
    uint64_t u64() noexcept {
        const auto lo=u32(),hi=u32();return uint64_t(lo)|(uint64_t(hi)<<32);
    }
    void matrix(NativeActorSceneMatrix& m) noexcept {for(auto& word:m.words)word=u32();}
};
inline void patch32(std::vector<uint8_t>& bytes,size_t at,uint32_t value) noexcept {
    for(size_t i=0;i<4;++i)bytes[at+i]=uint8_t(value>>(i*8));
}
inline void patch64(std::vector<uint8_t>& bytes,size_t at,uint64_t value) noexcept {
    patch32(bytes,at,uint32_t(value));patch32(bytes,at+4,uint32_t(value>>32));
}
inline bool validBank(uint32_t bank,uint32_t selector) noexcept {
    return (bank==0x88u || bank==0x90u || bank==0x98u) && (bank==0x98u || selector<0x80u);
}
template<class T,class Equal>
inline uint32_t findOrAdd(std::vector<std::shared_ptr<const T>>& cache,
                          const std::shared_ptr<const T>& value,Equal equal) {
    for(size_t i=0;i<cache.size();++i)
        if(cache[i]==value || equal(*cache[i],*value)) return uint32_t(i);
    if(cache.size()>=MaxResources)return UINT32_MAX;
    cache.push_back(value);return uint32_t(cache.size()-1);
}
} // namespace native_actor_scene_snapshot_detail

// Header: magic, version, total bytes, checksum of the entire body.
// Body: frame ID, mesh/material/draw counts; meshes (hash,group,size,data),
// materials (hash,size,data); ordered draws (ordinal,meshID,materialID,
// bankOffset,selector,ordinaryLighting,poseCount,4 matrices,pose matrices,
// v2 pass presence flags/alpha/4 signed overlay words/2 queue slots,
// v3 static source caller return PC for target role; legacy absent=0).
inline bool encodeNativeActorSceneSnapshot(const NativeActorSceneFrame& frame,
        std::vector<uint8_t>& output,std::string* error=nullptr) {
    using namespace native_actor_scene_snapshot_detail;
    if(error)error->clear();
    const auto fail=[&](const char* why){if(error)*error=why;return false;};
    if(!frame.frameId || frame.draws.size()>MaxDraws) return fail("invalid frame or draw count");
    try {
        std::vector<NativeActorSceneCollector::Mesh> meshes;
        std::vector<NativeActorSceneCollector::Material> materials;
        std::vector<std::array<uint32_t,2>> ids;
        ids.reserve(frame.draws.size());
        for(size_t i=0;i<frame.draws.size();++i) {
            const auto& d=frame.draws[i];
            if(d.ordinal!=i || !d.mesh || !d.material || d.pose.size()>MaxBones ||
               !validBank(d.bankOffset,d.selectedIndex) || !validNativeActorPassInputs(d.passInputs))
                return fail("invalid draw record");
            auto m=findOrAdd(meshes,d.mesh,[](const auto& a,const auto& b){
                return a.parsed.key==b.parsed.key && a.bytes==b.bytes;});
            auto t=findOrAdd(materials,d.material,[](const auto& a,const auto& b){
                return a.hash==b.hash && a.bytes==b.bytes;});
            if(m==UINT32_MAX || t==UINT32_MAX)return fail("resource count exceeded");
            ids.push_back({m,t});
        }
        Writer w;
        w.raw(Magic);w.u32(Version);w.u32(0);w.u64(0);
        w.u64(frame.frameId);w.u32(uint32_t(meshes.size()));w.u32(uint32_t(materials.size()));
        w.u32(uint32_t(frame.draws.size()));
        for(const auto& m:meshes) {
            if(m->bytes.empty() || m->bytes.size()>MaxResourceBytes ||
               m->parsed.key.byteCount!=m->bytes.size())return fail("invalid mesh extent");
            w.u64(m->parsed.key.hash);w.u32(m->parsed.key.groupIndex);w.u32(uint32_t(m->bytes.size()));
            w.raw(m->bytes);
        }
        for(const auto& m:materials) {
            if(m->bytes.empty() || m->bytes.size()>MaxResourceBytes ||
               m->parsed.extent!=m->bytes.size())return fail("invalid material extent");
            w.u64(m->hash);w.u32(uint32_t(m->bytes.size()));w.raw(m->bytes);
        }
        for(size_t i=0;i<frame.draws.size();++i) {
            const auto& d=frame.draws[i];
            w.u32(d.ordinal);w.u32(ids[i][0]);w.u32(ids[i][1]);
            w.u32(d.bankOffset);w.u32(d.selectedIndex);w.u32(d.ordinaryLighting?1u:0u);
            w.u32(uint32_t(d.pose.size()));
            w.matrix(d.camera);w.matrix(d.scale);w.matrix(d.light);w.matrix(d.color);
            for(const auto& m:d.pose)w.matrix(m);
            const auto& extra=d.passInputs;
            w.u32((extra.hasFlag8?1u:0u)|(extra.hasSlots?2u:0u));w.u32(extra.alphaByte);
            for(auto word:extra.overlayColorAdd)w.u32(std::bit_cast<uint32_t>(word));
            w.u32(extra.primarySlot);w.u32(extra.secondarySlot);w.u32(d.sourceCaller);
        }
        if(!w.ok)return fail("snapshot byte limit exceeded");
        patch32(w.data,12,uint32_t(w.data.size()));
        patch64(w.data,16,hash(std::span<const uint8_t>(w.data).subspan(HeaderBytes)));
        output=std::move(w.data);return true;
    } catch(...) {return fail("snapshot encoding failed");}
}

inline bool decodeNativeActorSceneSnapshot(std::span<const uint8_t> bytes,
        std::shared_ptr<const NativeActorSceneFrame>& output,std::string* error=nullptr) {
    using namespace native_actor_scene_snapshot_detail;
    if(error)error->clear();
    const auto fail=[&](const char* why){if(error)*error=why;return false;};
    if(bytes.size()<HeaderBytes || bytes.size()>MaxBytes ||
       !std::equal(Magic.begin(),Magic.end(),bytes.begin()))return fail("invalid snapshot header");
    Reader r{bytes};
    r.take(8);
    const uint32_t version=r.u32();
    if((version!=1u && version!=2u && version!=Version) || r.u32()!=bytes.size())return fail("invalid snapshot version/length");
    if(r.u64()!=hash(bytes.subspan(HeaderBytes)))return fail("snapshot checksum mismatch");
    try {
        const auto frameId=r.u64();
        const uint32_t meshCount=r.u32(),materialCount=r.u32(),drawCount=r.u32();
        if(!r.ok || !frameId || meshCount>MaxResources || materialCount>MaxResources ||
           drawCount>MaxDraws || meshCount>drawCount || materialCount>drawCount)
            return fail("invalid snapshot counts");
        NativeActorSceneCollector collector;
        std::vector<NativeActorSceneCollector::Mesh> meshes;
        std::vector<NativeActorSceneCollector::Material> materials;
        meshes.reserve(meshCount);materials.reserve(materialCount);
        for(uint32_t i=0;i<meshCount;++i) {
            const auto expectedHash=r.u64();const auto group=r.u32(),n=r.u32();
            if(!r.ok || !n || n>MaxResourceBytes)return fail("invalid mesh count/extent");
            auto payload=r.take(n);
            if(!r.ok || expectedHash!=hash(payload))return fail("mesh content checksum mismatch");
            auto m=collector.internMesh(payload,group);
            if(!m || m->parsed.key.hash!=expectedHash ||
               std::find(meshes.begin(),meshes.end(),m)!=meshes.end())
                return fail("invalid or duplicate mesh resource");
            meshes.push_back(std::move(m));
        }
        for(uint32_t i=0;i<materialCount;++i) {
            const auto expectedHash=r.u64();const auto n=r.u32();
            if(!r.ok || !n || n>MaxResourceBytes)return fail("invalid material extent");
            auto payload=r.take(n);
            if(!r.ok || expectedHash!=hash(payload))return fail("material content checksum mismatch");
            auto m=collector.internMaterials(payload,0);
            if(!m || m->hash!=expectedHash || m->bytes.size()!=n ||
               !std::equal(payload.begin(),payload.end(),m->bytes.begin(),m->bytes.end()) ||
               std::find(materials.begin(),materials.end(),m)!=materials.end())
                return fail("invalid or duplicate material resource");
            materials.push_back(std::move(m));
        }
        if(!collector.begin(frameId))return fail("invalid frame ID");
        std::vector<bool> meshUsed(meshCount),materialUsed(materialCount);
        uint32_t nextMesh=0,nextMaterial=0;
        for(uint32_t i=0;i<drawCount;++i) {
            NativeActorSceneSubmission d;
            d.ordinal=r.u32();const uint32_t meshId=r.u32(),materialId=r.u32();
            d.bankOffset=r.u32();d.selectedIndex=r.u32();const uint32_t lighting=r.u32(),bones=r.u32();
            if(!r.ok || d.ordinal!=i || meshId>=meshCount || materialId>=materialCount ||
               lighting>1 || bones>MaxBones || !validBank(d.bankOffset,d.selectedIndex))
                return fail("invalid draw record");
            // First occurrence defines file-local resource ID; reject unused
            // resources and noncanonical reordered or duplicate resource records.
            if(!meshUsed[meshId]) {if(meshId!=nextMesh++)return fail("mesh ID order");meshUsed[meshId]=true;}
            if(!materialUsed[materialId]) {if(materialId!=nextMaterial++)return fail("material ID order");materialUsed[materialId]=true;}
            d.mesh=meshes[meshId];d.material=materials[materialId];d.ordinaryLighting=lighting!=0;
            r.matrix(d.camera);r.matrix(d.scale);r.matrix(d.light);r.matrix(d.color);
            d.pose.resize(bones);
            for(auto& m:d.pose)r.matrix(m);
            if(version>=2u) {
                auto& extra=d.passInputs;
                const uint32_t flags=r.u32(),alpha=r.u32();
                if(flags>3u || alpha>255u)return fail("invalid actor pass metadata");
                extra.hasFlag8=(flags&1u)!=0;extra.hasSlots=(flags&2u)!=0;extra.alphaByte=uint8_t(alpha);
                for(auto& word:extra.overlayColorAdd)word=std::bit_cast<int32_t>(r.u32());
                extra.primarySlot=r.u32();extra.secondarySlot=r.u32();
                if(!r.ok || !validNativeActorPassInputs(extra))return fail("invalid actor pass metadata");
            }
            if(version>=3u)d.sourceCaller=r.u32();
            if(!r.ok || !collector.add(frameId,std::move(d)))return fail("invalid pose or draw");
        }
        if(!r.ok || r.cursor!=bytes.size() || nextMesh!=meshCount || nextMaterial!=materialCount ||
           !collector.end(frameId,drawCount))return fail("snapshot incomplete or trailing data");
        output=collector.latest();
        return bool(output);
    } catch(...) {return fail("snapshot decoding failed");}
}

} // namespace drakengard


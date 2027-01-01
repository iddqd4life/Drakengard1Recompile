#pragma once

#include "native_actor_material.h"
#include "native_actor_mesh_group.h"
#include <array>
#include <bit>
#include <cstring>
#include <memory>
#include <mutex>

namespace drakengard {

class NativeActorSceneCollector;

// Packed IEEE float words, no host matrix algebra or guest pointers.
struct NativeActorSceneMatrix {
    std::array<uint32_t,16> words{};
};
struct NativeActorSceneMesh {
    const std::vector<uint8_t> bytes;
    const NativeActorMeshGroup parsed;
private:
    friend class NativeActorSceneCollector;
    NativeActorSceneMesh(std::vector<uint8_t> b,NativeActorMeshGroup p)
        :bytes(std::move(b)),parsed(std::move(p)) {}
};
struct NativeActorSceneMaterial {
    const std::vector<uint8_t> bytes; // full FPK; relocated pointers normalized to zero
    const NativeActorMaterialArchive parsed;
    const uint64_t hash;
private:
    friend class NativeActorSceneCollector;
    NativeActorSceneMaterial(std::vector<uint8_t> b,NativeActorMaterialArchive p,uint64_t h)
        :bytes(std::move(b)),parsed(std::move(p)),hash(h) {}
};
// Exact per-submission semantic inputs, optional for legacy snapshots. No
// guest address or presumed constant is stored. Presence flags govern use.
struct NativeActorPassInputs {
    uint8_t alphaByte{};
    std::array<int32_t,4> overlayColorAdd{};
    uint32_t primarySlot{}, secondarySlot{};
    bool hasFlag8{}, hasSlots{};
    bool operator==(const NativeActorPassInputs&) const = default;
};
inline bool validNativeActorPassInputs(const NativeActorPassInputs& data) noexcept {
    if(!data.hasFlag8 && (data.alphaByte || data.overlayColorAdd!=std::array<int32_t,4>{}))return false;
    return data.hasSlots ? data.primarySlot<=0xa3u && data.secondarySlot<=0xa3u :
                           data.primarySlot==0 && data.secondarySlot==0;
}
// Exact proven PAL callers of the verified fn29dc28 actor draw boundary.
// 28f948 is inside fn28ef18, which renders to FBP320/XYOFFSET1984,1984
// and returns a texture; it must never be treated as main-world geometry.
// Other callers remain unclassified (legacy diagnostic), not dropped.
enum class NativeActorRenderTargetRole : uint8_t { Unclassified, MainWorld, OffscreenTexture };
inline NativeActorRenderTargetRole nativeActorRenderTargetRole(uint32_t sourceCaller,uint32_t bankOffset)noexcept {
    if(bankOffset==0x88u&&sourceCaller==0x28f948u)return NativeActorRenderTargetRole::OffscreenTexture;
    if(bankOffset==0x88u&&sourceCaller==0x19de5cu)return NativeActorRenderTargetRole::MainWorld;
    return NativeActorRenderTargetRole::Unclassified;
}
struct NativeActorSceneSubmission {
    uint32_t ordinal{}, bankOffset{}, selectedIndex{};
    std::shared_ptr<const NativeActorSceneMesh> mesh;
    std::shared_ptr<const NativeActorSceneMaterial> material;
    NativeActorSceneMatrix camera{}, scale{}, light{}, color{};
    std::vector<NativeActorSceneMatrix> pose;
    bool ordinaryLighting{};
    NativeActorPassInputs passInputs{};
    uint32_t sourceCaller{}; // guest code return PC, not an ephemeral pointer
    NativeActorRenderTargetRole targetRole()const noexcept{return nativeActorRenderTargetRole(sourceCaller,bankOffset); }
};
struct NativeActorSceneFrame {
    uint64_t frameId{};
    std::vector<NativeActorSceneSubmission> draws;
};
inline bool nativeActorIsOffscreen(const NativeActorSceneSubmission& draw)noexcept{return draw.targetRole()==NativeActorRenderTargetRole::OffscreenTexture;}
inline size_t nativeActorWorldDrawCount(const NativeActorSceneFrame& frame)noexcept {
    return size_t(std::count_if(frame.draws.begin(),frame.draws.end(),[](const auto& d){return !nativeActorIsOffscreen(d);}));
}

// Producer calls begin/add/end at a separately verified frame boundary.
// Consumer may retain latest() across producer frames and resource reloads.
class NativeActorSceneCollector {
    static constexpr size_t MaxDraws=8192, MaxBones=128, MaxResources=2048;
    static constexpr size_t MaxResourceBytes=8*1024*1024;
    mutable std::mutex mutex_;
    std::vector<std::weak_ptr<const NativeActorSceneMesh>> meshes_;
    std::vector<std::weak_ptr<const NativeActorSceneMaterial>> materials_;
    uint64_t lastStarted_{}, pendingId_{};
    bool poisoned_{};
    std::vector<NativeActorSceneSubmission> pending_;
    std::shared_ptr<const NativeActorSceneFrame> latest_;

    template<class T>
    static void purgeExpired(std::vector<std::weak_ptr<const T>>& cache) {
        std::erase_if(cache,[](const auto& ptr){return ptr.expired();});
    }
    void discardPending() noexcept {
        pending_.clear(); pendingId_=0; poisoned_=false;
    }

public:
    using Mesh=std::shared_ptr<const NativeActorSceneMesh>;
    using Material=std::shared_ptr<const NativeActorSceneMaterial>;

    // Intern only immutable resource content. The bridge may reuse returned
    // resources, but must revalidate any source guest address before reuse.
    Mesh internMesh(std::span<const uint8_t> bytes,uint32_t groupIndex) {
        if(bytes.empty() || bytes.size()>MaxResourceBytes) return {};
        const auto key=nativeActorMeshKey(bytes,groupIndex);
        std::lock_guard lock(mutex_);
        purgeExpired(meshes_);
        for(const auto& weak:meshes_) if(auto old=weak.lock()) {
            if(old->parsed.key==key && std::equal(bytes.begin(),bytes.end(),old->bytes.begin(),old->bytes.end()))
                return old;
        }
        if(meshes_.size()>=MaxResources) return {};
        NativeActorMeshGroup parsed;
        if(!parseNativeActorMeshGroup(bytes,groupIndex,parsed)) return {};
        Mesh value(new NativeActorSceneMesh(std::vector<uint8_t>(bytes.begin(),bytes.end()),std::move(parsed)));
        meshes_.push_back(value); return value;
    }

    Material internMaterials(std::span<const uint8_t> fpk,uint32_t guestBase=0) {
        NativeActorMaterialArchive parsed;
        if(!parseNativeActorMaterials(fpk,guestBase,parsed) || parsed.extent>MaxResourceBytes) return {};
        std::vector<uint8_t> copy(fpk.begin(),fpk.begin()+parsed.extent);
        for(size_t i=0;i<parsed.textures.size();++i)
            std::fill_n(copy.begin()+parsed.tableOffset+i*16,4,uint8_t{0});
        const auto key=nativeActorMeshKey(copy,0);
        std::lock_guard lock(mutex_);
        purgeExpired(materials_);
        for(const auto& weak:materials_) if(auto old=weak.lock()) {
            if(old->hash==key.hash && old->bytes==copy) return old;
        }
        if(materials_.size()>=MaxResources) return {};
        Material value(new NativeActorSceneMaterial(std::move(copy),std::move(parsed),key.hash));
        materials_.push_back(value); return value;
    }

    bool begin(uint64_t frameId) {
        std::lock_guard lock(mutex_);
        if(!frameId || frameId<=lastStarted_) return false;
        // A newer begin discards an unfinished frame; never publishes a partial.
        discardPending();
        lastStarted_=pendingId_=frameId;
        return true;
    }

    bool add(uint64_t frameId,NativeActorSceneSubmission draw) {
        std::lock_guard lock(mutex_);
        if(!pendingId_ || frameId!=pendingId_ || poisoned_) return false;
        if(draw.ordinal!=pending_.size() || pending_.size()>=MaxDraws ||
           !draw.mesh || !draw.material || draw.pose.size()>MaxBones ||
           !validNativeActorPassInputs(draw.passInputs) ||
           (draw.bankOffset!=0x88u && draw.bankOffset!=0x90u && draw.bankOffset!=0x98u) ||
           (draw.bankOffset!=0x98u && draw.selectedIndex>=0x80u)) {
            poisoned_=true;
            return false;
        }
        pending_.push_back(std::move(draw));
        return true;
    }

    // expectedDrawCount must be the number of attempted submissions, not only
    // successful adds. Empty completed frames explicitly clear old actors.
    bool end(uint64_t frameId,size_t expectedDrawCount) {
        std::lock_guard lock(mutex_);
        if(!pendingId_ || frameId!=pendingId_) return false;
        if(poisoned_ || pending_.size()!=expectedDrawCount) {
            discardPending(); return false;
        }
        auto completed=std::make_shared<const NativeActorSceneFrame>(
            NativeActorSceneFrame{frameId,std::move(pending_)});
        latest_=std::move(completed); discardPending();
        return true;
    }

    bool abort(uint64_t frameId) {
        std::lock_guard lock(mutex_);
        if(!pendingId_ || frameId!=pendingId_) return false;
        discardPending(); return true;
    }

    std::shared_ptr<const NativeActorSceneFrame> latest() const {
        std::lock_guard lock(mutex_);
        return latest_;
    }
};

// A non-owning, bounded content candidate cache for the game-thread scene
// bridge. Addresses select candidates only; every hit revalidates the full
// original bytes. Weak refs add no retained geometry/material allocation.
class NativeActorSceneCaptureCache {
    static constexpr size_t Capacity=32;
    struct MeshEntry {uint32_t address{},group{};size_t extent{};std::weak_ptr<const NativeActorSceneMesh> value;};
    struct MaterialEntry {uint32_t address{};std::weak_ptr<const NativeActorSceneMaterial> value;};
    std::array<MeshEntry,Capacity> meshes_{};
    std::array<MaterialEntry,Capacity> materials_{};
    size_t nextMesh_{},nextMaterial_{};
public:
    static bool materialMatches(std::span<const uint8_t> live,uint32_t base,
                                const NativeActorSceneMaterial& expected) noexcept {
        using namespace native_actor_mesh_detail;
        const auto& p=expected.parsed;
        if(p.extent!=expected.bytes.size()||live.size()<p.extent||p.tableOffset>p.extent||
           uint64_t(p.textures.size())*16>p.extent-p.tableOffset)return false;
        size_t cursor=0;
        for(size_t i=0;i<p.textures.size();++i) {
            const size_t rec=p.tableOffset+i*16;
            if(std::memcmp(live.data()+cursor,expected.bytes.data()+cursor,rec-cursor)!=0)return false;
            const uint32_t relocated=word(live,rec);
            const uint64_t address=uint64_t(base)+p.dataOffset+p.textures[i].entryOffset;
            // Exactly the same accepted pointer values as the original parser.
            if(relocated&&(!base||address!=relocated))return false;
            cursor=rec+4;
        }
        return std::memcmp(live.data()+cursor,expected.bytes.data()+cursor,p.extent-cursor)==0;
    }
    NativeActorSceneCollector::Mesh mesh(NativeActorSceneCollector& collector,uint32_t address,
                                         std::span<const uint8_t> live,uint32_t group) {
        if(!address||live.empty())return {};
        MeshEntry* target=nullptr;
        for(auto& entry:meshes_) {
            if(entry.address==address&&entry.group==group&&entry.extent==live.size()) {
                target=&entry;
                if(auto old=entry.value.lock();old&&old->bytes.size()==live.size()&&
                   std::memcmp(old->bytes.data(),live.data(),live.size())==0)return old;
                break;
            }
            if(!target&&entry.value.expired())target=&entry;
        }
        auto value=collector.internMesh(live,group);
        if(!value)return {};
        if(!target)target=&meshes_[(nextMesh_++)%Capacity];
        *target={address,group,live.size(),value};return value;
    }
    NativeActorSceneCollector::Material material(NativeActorSceneCollector& collector,uint32_t address,
                                                  std::span<const uint8_t> live) {
        if(!address||live.empty())return {};
        MaterialEntry* target=nullptr;
        for(auto& entry:materials_) {
            if(entry.address==address) {
                target=&entry;
                if(auto old=entry.value.lock();old&&materialMatches(live,address,*old))return old;
                break;
            }
            if(!target&&entry.value.expired())target=&entry;
        }
        auto value=collector.internMaterials(live,address);
        if(!value)return {};
        if(!target)target=&materials_[(nextMaterial_++)%Capacity];
        *target={address,value};return value;
    }
};

} // namespace drakengard


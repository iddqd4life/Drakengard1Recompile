#pragma once
#include "native_scene_mode.h"

#include "native_mesh.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <span>
#include <string_view>
#include <vector>

namespace drakengard {
struct NativeModelFeedState {
    uint32_t pc{}, sp{}, resource{}, partOffset{}, groupOrdinal{};
};

struct NativeModelSnapshot {
    uint64_t generation{};
    uint32_t boneCount{};
    std::array<std::shared_ptr<const std::vector<uint8_t>>, 3> parts;
    std::vector<uint8_t> boneMatrices;
    std::shared_ptr<const std::vector<uint8_t>> materials;
    std::array<uint8_t, 64> camera{}, scale{}, light{}, color{};
    bool ordinaryLighting{};
};

class NativeModelFeed {
    using PackedPart = std::shared_ptr<const std::vector<uint8_t>>;
    struct Pending {
        bool active{};
        uint8_t partsSeen{};
        uint32_t boneCount{}, resource{};
        std::array<uint32_t, 3> lastGroup{};
        std::array<PackedPart, 3> parts;
        std::vector<uint8_t> boneMatrices;
        PackedPart materials;
        std::array<uint8_t, 64> camera{}, scale{}, light{}, color{};
        bool ordinaryLighting{};
    };

    std::array<PackedPart, 3> geometryCache_{};
    uint32_t cachedMaterialsResource_{}, cachedMaterialsFpk_{};
    bool materialsCacheValid_{};
    PackedPart materialsCache_;
    Pending pending_{};
    uint64_t generation_{};
    mutable std::mutex mutex_;
    std::shared_ptr<const NativeModelSnapshot> latest_;

    static bool range(std::span<const uint8_t> ram, uint32_t address, size_t size) noexcept {
        return address <= ram.size() && size <= ram.size() - address;
    }

    static bool word(std::span<const uint8_t> ram, uint32_t address,
                     uint32_t& value) noexcept {
        if (!range(ram, address, 4)) return false;
        value = uint32_t(ram[address]) | uint32_t(ram[address + 1]) << 8 |
                uint32_t(ram[address + 2]) << 16 | uint32_t(ram[address + 3]) << 24;
        return true;
    }

    static bool sameInputs(const Pending& pending, uint32_t resource, uint32_t count,
                           const std::vector<uint8_t>& pose,
                           const std::array<uint8_t, 64>& camera,
                           const std::array<uint8_t, 64>& scale,
                           const std::array<uint8_t, 64>& light,
                           const std::array<uint8_t, 64>& color,
                           bool ordinaryLighting) noexcept {
        return pending.resource == resource && pending.boneCount == count &&
               pending.boneMatrices == pose && pending.camera == camera && pending.scale == scale &&
               pending.light == light && pending.color == color &&
               pending.ordinaryLighting == ordinaryLighting;
    }

    PackedPart materialsFor(std::span<const uint8_t> ram, uint32_t resource) {
        uint32_t fpk{};
        if (!word(ram, resource + 0xa8, fpk) || fpk < 0x10000) return {};
        constexpr uint32_t FpkMagic=0x006b7066, MaxCount=256, MaxPayload=16u*1024u*1024u;
        uint32_t magic{}, count{}, tableOffset{}, dataOffset{}, fileSize{};
        if (!range(ram,fpk,0x49) || !word(ram,fpk,magic) || magic!=FpkMagic ||
            !word(ram,fpk+8,count) || !count || count>MaxCount ||
            !word(ram,fpk+0x14,tableOffset) || tableOffset<0x49 ||
            !word(ram,fpk+0x28,dataOffset) || tableOffset>dataOffset ||
            uint64_t(count)*16>dataOffset-tableOffset ||
            !word(ram,fpk+0x2c,fileSize) || !fileSize ||
            uint64_t(dataOffset)+fileSize>MaxPayload ||
            !range(ram,fpk,size_t(dataOffset)+fileSize) ||
            std::string_view(reinterpret_cast<const char*>(ram.data()+fpk+0x40),9)!="alltx.bin") return {};
        const size_t extent=size_t(dataOffset)+fileSize, table=size_t(fpk)+tableOffset;
        for(size_t i=0;i<count;++i) {
            const size_t record=table+i*16;
            uint32_t pointer{}, relative{}, size{};
            if(!word(ram,record,pointer) || !word(ram,record+4,relative) ||
               !word(ram,record+8,size) || !size || uint64_t(relative)+size>fileSize) return {};
            const uint64_t expected=uint64_t(fpk)+dataOffset+relative;
            if(expected>uint32_t(-1) || (pointer && pointer!=expected)) return {};
        }
        // Keep full FPK archive; normalize validated relocation words so pointer
        // changes do not force static-resource reuploads.
        if(materialsCacheValid_ && cachedMaterialsResource_==resource &&
           cachedMaterialsFpk_==fpk && materialsCache_ && materialsCache_->size()==extent) {
            size_t cursor=0;
            bool same=true;
            for(size_t i=0;i<count;++i) {
                const size_t at=tableOffset+i*16;
                same=same && std::equal(ram.begin()+fpk+cursor,ram.begin()+fpk+at,
                                        materialsCache_->begin()+cursor);
                cursor=at+4;
            }
            if(same && std::equal(ram.begin()+fpk+cursor,ram.begin()+fpk+extent,
                                  materialsCache_->begin()+cursor)) return materialsCache_;
        }
        std::vector<uint8_t> copy(ram.begin()+fpk,ram.begin()+fpk+extent);
        for(size_t i=0;i<count;++i) std::fill_n(copy.begin()+tableOffset+i*16,4,uint8_t{});
        materialsCache_ = std::make_shared<const std::vector<uint8_t>>(std::move(copy));
        cachedMaterialsResource_ = resource;
        cachedMaterialsFpk_ = fpk;
        materialsCacheValid_ = true;
        return materialsCache_;
    }

    bool captureChecked(std::span<const uint8_t> ram, const NativeModelFeedState& state) {
        if (state.pc != 0x29e214 || (state.partOffset & 15) ||
            state.partOffset / 16 >= 3 || !state.groupOrdinal ||
            !range(ram, state.sp, 0x200)) return false;

        uint32_t caller{}, liveResource{}, descriptor{};
        if (!word(ram, state.sp + 0x1f8, caller) || caller != 0x19de5c ||
            !word(ram, 0x40e234, liveResource) || state.resource != liveResource ||
            !word(ram, state.sp + 0x1b8, descriptor) ||
            !range(ram, descriptor, 16)) return false;
        uint32_t descriptorType{}, descriptorFlags{}, descriptorEnd{};
        if (!word(ram, descriptor, descriptorType) || descriptorType != 0x3b0620 ||
            !word(ram, descriptor + 4, descriptorFlags) ||
            (descriptorFlags & 0xffff) != 1 ||
            !word(ram, descriptor + 12, descriptorEnd) || descriptorEnd != 0x3b0700)
            return false;

        uint32_t mesh{}, skeleton{}, boneCount{}, poses{}, partSize{}, meshFlags{}, fader{};
        if (!range(ram, 0x4f6ec0, 64) ||
            !word(ram, state.sp + 0x14, mesh) || mesh < 0x10000 ||
            !range(ram, mesh, 0x4c) ||
            !word(ram, mesh + 0x48, partSize) || partSize < 0x50 ||
            !range(ram, mesh, partSize) ||
            !range(ram, state.resource, 0x194) ||
            !word(ram, mesh + 8, meshFlags) ||
            !word(ram, state.resource + 0x190, fader) ||
            !word(ram, state.resource + 0xc8, skeleton) ||
            !range(ram, skeleton, 0x28) ||
            !word(ram, skeleton + 0x24, boneCount) || boneCount > 128 ||
            !word(ram, state.sp + 0x190, poses) ||
            (boneCount && (!poses || !range(ram, poses, size_t(boneCount) * 64))))
            return false;

        const auto packed = ram.subspan(mesh, partSize);
        std::array<uint8_t, 64> camera{}, scale{}, light{}, color{};
        std::copy_n(ram.begin() + 0x4f6ec0, camera.size(), camera.begin());
        std::copy_n(ram.begin() + state.resource, scale.size(), scale.begin());
        std::copy_n(ram.begin() + state.resource + 0x100, light.size(), light.begin());
        std::copy_n(ram.begin() + state.resource + 0x140, color.size(), color.begin());
        // The original fader path substitutes the effective color matrix for these meshes.
        // Do not claim ordinary lighting equivalence for that path.
        const bool ordinaryLighting = !fader || !(meshFlags & 0x200);
        std::vector<uint8_t> pose;
        if (boneCount)
            pose.assign(ram.begin() + poses, ram.begin() + poses + size_t(boneCount) * 64);

        std::lock_guard lock(mutex_);
        const size_t part = state.partOffset / 16;
        const auto startSnapshot = [&] {
            pending_ = {};
            pending_.active = true;
            pending_.resource = state.resource;
            pending_.boneCount = boneCount;
            pending_.boneMatrices = pose;
            pending_.camera = camera;
            pending_.scale = scale;
            pending_.light = light;
            pending_.color = color;
            pending_.ordinaryLighting = ordinaryLighting;
            pending_.materials = materialsFor(ram, state.resource);
        };
        PackedPart geometry = geometryCache_[part];
        if (!geometry || geometry->size() != packed.size() ||
            !std::equal(packed.begin(), packed.end(), geometry->begin())) {
            constexpr uint32_t firstPart = 0;
            NativeMesh validated;
            if (!NativeMesh::parse(packed, std::span(&firstPart, 1), validated) ||
                validated.parts.size() != 1) return false;
            geometry = std::make_shared<const std::vector<uint8_t>>(packed.begin(), packed.end());
            geometryCache_[part] = geometry;
        }

        if (part == 0) {
            if (!pending_.active || pending_.partsSeen == 7 ||
                ((pending_.partsSeen & 1) && state.groupOrdinal <= pending_.lastGroup[0]) ||
                !sameInputs(pending_, state.resource, boneCount, pose, camera, scale,
                               light, color, ordinaryLighting)) {
                startSnapshot();
            }
        } else if (!pending_.active ||
                   !sameInputs(pending_, state.resource, boneCount, pose, camera, scale,
                               light, color, ordinaryLighting) ||
                   (pending_.lastGroup[part] &&
                    state.groupOrdinal < pending_.lastGroup[part])) {
            pending_ = {};
            return false;
        }

        const uint8_t bit = uint8_t(1u << part);
        if ((pending_.partsSeen & bit) && pending_.parts[part] != geometry) {
            if (part != 0) {
                pending_ = {};
                return false;
            }
            startSnapshot();
        }
        pending_.parts[part] = std::move(geometry);
        pending_.partsSeen |= bit;
        pending_.lastGroup[part] = state.groupOrdinal;
        if (pending_.partsSeen == 7) {
            auto snapshot = std::make_shared<NativeModelSnapshot>();
            snapshot->generation = ++generation_;
            snapshot->boneCount = pending_.boneCount;
            snapshot->parts = pending_.parts;
            snapshot->boneMatrices = pending_.boneMatrices;
            snapshot->materials = pending_.materials;
            snapshot->camera = pending_.camera;
            snapshot->scale = pending_.scale;
            snapshot->light = pending_.light;
            snapshot->color = pending_.color;
            snapshot->ordinaryLighting = pending_.ordinaryLighting;
            latest_ = std::move(snapshot);
        }
        return true;
    }

public:
    bool capture(std::span<const uint8_t> ram, const NativeModelFeedState& state) noexcept {
        try {
            return captureChecked(ram, state);
        } catch (...) {
            return false;
        }
    }

    std::shared_ptr<const NativeModelSnapshot> latest() const noexcept {
        std::lock_guard lock(mutex_);
        return latest_;
    }
};

inline NativeModelFeed nativeModelFeed;

inline bool nativeModelFeedEnabled() noexcept {
    static const bool enabled = [] {
        const char* value = std::getenv("DRAKENGARD_NATIVE_MODEL");
        return value && value[0] == '1' && value[1] == '\0';
    }();
    return enabled;
}

inline void captureNativeModelFeed(std::span<const uint8_t> ram,
                                   const NativeModelFeedState& state) {
    if (nativeModelFeedEnabled() && !nativeSceneContinuousEnabled())
        nativeModelFeed.capture(ram, state);
}

inline void captureNativeModelFeed(const uint8_t* rdram, const NativeModelFeedState& state) {
    if (nativeModelFeedEnabled() && rdram && !nativeSceneContinuousEnabled())
        nativeModelFeed.capture(std::span<const uint8_t>(rdram, 0x2000000), state);
}
} // namespace drakengard

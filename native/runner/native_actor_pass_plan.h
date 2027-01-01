#pragma once

#include "native_actor_scene.h"
#include "native_actor_special_source.h"
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

namespace drakengard {

enum class NativeActorPassKind : uint8_t {
    Opaque, Flag8Base, Flag8Overlay, DeferredType1, Diagnostic, SpecialOpaque
};
enum NativeActorPassDiagnostic : uint32_t {
    NativeActorPassNone=0,
    NativeActorPassUnknownModel=1u<<0,
    NativeActorPassUnknownGroup=1u<<1,
    NativeActorPassMissingMaterial=1u<<2,
    NativeActorPassMissingOverlay=1u<<3,
    NativeActorPassMissingFlag8Inputs=1u<<4,
    NativeActorPassUnverifiedLighting=1u<<5
};

struct NativeActorPassOperation {
    NativeActorPassKind kind{};
    uint32_t drawOrdinal{}, partIndex{}, groupIndex{}, stripIndex{}, materialIndex{};
    uint32_t vertexCount{}, test{}, alpha{}, diagnostic{};
    uint32_t queueSlot{UINT32_MAX};
    bool abe{}, stateKnown{};
};
struct NativeActorPassPlan {
    uint64_t frameId{};
    // Initial battlefield order: base/overlay pairs in source strip order,
    // type1 in the separate later phase. Do not mix the later type1 strips
    // into the initial actors before terrain has been drawn.
    std::vector<NativeActorPassOperation> base, deferred;
    std::vector<NativeActorPassInputs> inputs;
    bool hasCompleteQueueSlots{};
    size_t offscreenDraws{};
};

// Original fn295784 consumes the authored per-draw-group secondary
// alltx row: CSFg header+16 is loaded at 295964, saved SP+94 at
// 29596C, then used as index at 295FEC/29600C. The palette cache
// key at +18 does not select a different source ZIM: upload uses
// the same descriptor established at 296008. Do not select by content
// signature, name, or an adjacent texture row. The validated native
// reflection shader uses a 64x64 indexed8 CSM1 texture; other source
// layouts remain fail-closed until their sampling contract is proven.
inline uint32_t nativeActorOverlaySourceMaterial(const NativeActorSceneMaterial& material,const NativeMesh::DrawGroup& group) noexcept {
    if(group.flags!=8u||group.overlayMaterial>=material.parsed.textures.size())return UINT32_MAX;
    const auto& t=material.parsed.textures[group.overlayMaterial];
    if(t.width!=64||t.height!=64||!t.csm1||t.bitsPerTexel!=8||t.texelSize!=4096||t.paletteSize!=1024||
       !nativeMaterialRangeFits(t.texelOffset,t.texelSize,material.bytes.size())||!nativeMaterialRangeFits(t.paletteOffset,t.paletteSize,material.bytes.size()))return UINT32_MAX;
    return group.overlayMaterial;
}

inline bool buildNativeActorPassPlan(const NativeActorSceneFrame& frame,NativeActorPassPlan& output,
                                     std::span<const NativeActorPassInputs> inputs={}) {
    constexpr size_t MaxOperations=65536;
    if(!frame.frameId || frame.draws.size()>8192 ||
       (!inputs.empty() && inputs.size()!=frame.draws.size()))return false;
    try {
        NativeActorPassPlan p;
        p.frameId=frame.frameId;
        if(inputs.empty()) {
            p.inputs.reserve(frame.draws.size());
            for(const auto& d:frame.draws)p.inputs.push_back(d.passInputs);
        }
        else p.inputs.assign(inputs.begin(),inputs.end());
        p.hasCompleteQueueSlots=nativeActorWorldDrawCount(frame)!=0;
        for(size_t i=0;i<frame.draws.size();++i) {
            const auto& d=frame.draws[i];
            const auto& extra=p.inputs[i];
            if(d.ordinal!=i || !d.mesh || !d.material || !validNativeActorPassInputs(extra))return false;
            if(nativeActorIsOffscreen(d)){++p.offscreenDraws;continue;}
            const bool slots=extra.hasSlots && extra.primarySlot<=0xa3u && extra.secondarySlot<=0xa3u;
            p.hasCompleteQueueSlots=p.hasCompleteQueueSlots&&slots;
            const auto& parts=d.mesh->parsed.mesh.parts;
            if(parts.empty())return false;
            const bool special=nativeActorSpecialDirectRequested()&&extra==d.passInputs&&nativeActorSpecialSourceEligible(d);
            for(size_t pi=0;pi<parts.size();++pi) {
                const auto& part=parts[pi];
                for(size_t gi=0;gi<part.drawGroups.size();++gi) {
                    const auto& group=part.drawGroups[gi];
                    const uint32_t materialIndex=group.material;
                    const uint32_t missingMaterial=materialIndex>=d.material->parsed.textures.size()?
                        NativeActorPassMissingMaterial:NativeActorPassNone;
                    for(size_t si=0;si<group.strips.size();++si) {
                        const auto& strip=group.strips[si];
                        const auto emit=[&](NativeActorPassKind kind,uint32_t mat,uint32_t test,
                                            uint32_t alpha,bool abe,bool stateKnown,uint32_t diagnostic,
                                            bool late=false) {
                            if(p.base.size()+p.deferred.size()>=MaxOperations)return false;
                            const uint32_t q=slots?(late?extra.secondarySlot:extra.primarySlot):UINT32_MAX;
                            NativeActorPassOperation op{kind,uint32_t(i),uint32_t(pi),uint32_t(gi),uint32_t(si),
                                mat,strip.count,test,alpha,diagnostic,q,abe,stateKnown};
                            (late?p.deferred:p.base).push_back(op);return true;
                        };
                        if(part.modelFlags==0u || part.modelFlags==1u) {
                            uint32_t diagnostic=missingMaterial;
                            if(!d.ordinaryLighting)diagnostic|=NativeActorPassUnverifiedLighting;
                            if(group.flags==0u) {
                                if(!emit(NativeActorPassKind::Opaque,materialIndex,0x5006bu,0x44u,false,true,diagnostic))return false;
                            } else if(group.flags==1u) {
                                // Logical strip; the renderer implements the
                                // GS RGB_ONLY alpha-fail semantics as needed.
                                if(!emit(NativeActorPassKind::DeferredType1,materialIndex,0x5340du,0x44u,true,true,diagnostic,true))return false;
                            } else if(!emit(NativeActorPassKind::Diagnostic,materialIndex,0,0,false,false,
                                            diagnostic|NativeActorPassUnknownGroup))return false;
                        } else if(part.modelFlags==8u) {
                            uint32_t diagnostic=missingMaterial;
                            if(!extra.hasFlag8)diagnostic|=NativeActorPassMissingFlag8Inputs;
                            if(group.flags==0u) {
                                if(!emit(NativeActorPassKind::Flag8Base,materialIndex,0x5006du,0x44u,false,true,diagnostic))return false;
                            } else if(group.flags==8u) {
                                const uint32_t overlayIndex=nativeActorOverlaySourceMaterial(*d.material,group);
                                if(!emit(NativeActorPassKind::Flag8Base,materialIndex,0x50000u,0x44u,false,true,diagnostic))return false;
                                if(!emit(NativeActorPassKind::Flag8Overlay,overlayIndex,0x50000u,0x58u,true,true,
                                         (diagnostic&NativeActorPassMissingFlag8Inputs)|
                                         (overlayIndex==UINT32_MAX?NativeActorPassMissingOverlay:NativeActorPassNone)))return false;
                            } else if(!emit(NativeActorPassKind::Diagnostic,materialIndex,0,0,false,false,
                                            diagnostic|NativeActorPassUnknownGroup))return false;
                        } else if(special&&part.modelFlags==0x1800u) {
                            if(!emit(NativeActorPassKind::SpecialOpaque,materialIndex,0x5006bu,0x44u,false,true,NativeActorPassNone))return false;
                        } else {
                            // Unverified hair/special branch: GS strip
                            // counts are known, native pixel semantics are not.
                            if(!emit(NativeActorPassKind::Diagnostic,materialIndex,0,0,false,false,
                                     missingMaterial|NativeActorPassUnknownModel))return false;
                        }
                    }
                }
            }
        }
        // Do not infer queue order from capture order if slot IDs differ.
        // For a generalized scene, caller merges all categories by verified
        // queueSlot and preserves insertion order within each actual slot.
        output=std::move(p);return true;
    } catch(...) {return false;}
}

} // namespace drakengard


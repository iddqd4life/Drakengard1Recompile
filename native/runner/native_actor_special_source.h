#pragma once
#include "native_actor_scene.h"
#include <cstdlib>
#include <cmath>
namespace drakengard {
// Source validation shared by direct producer and renderer plan. Exact PAL
// model 0x1800 -> fn2a0ac0(3), fn29322c (MPG344600) and fn298664.
inline bool nativeActorSpecialLightingEnabled()noexcept{static const bool on=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_ACTOR_SPECIAL_LIGHT");return v&&v[0]=='1'&&v[1]=='\0';}();return on;}
inline bool nativeActorSpecialPartEligible(const NativeActorSceneSubmission& d,size_t partIndex)noexcept {
    if(!d.mesh||!d.material||d.pose.empty()||partIndex>=d.mesh->parsed.mesh.parts.size())return false;
    const auto& p=d.mesh->parsed.mesh.parts[partIndex];if(p.modelFlags!=0x1800u||p.positionBlocks.empty())return false;
    const auto data=std::span<const uint8_t>(d.mesh->bytes);
    for(const auto& block:p.positionBlocks){
        if(!block.vertexCount||block.boneIdsOffset>data.size()||data.size()-block.boneIdsOffset<4||block.weightsOffset>data.size()||block.vertexCount>(data.size()-block.weightsOffset)/4)return false;
        for(size_t j=0;j<block.vertexCount;++j){unsigned total=0;for(size_t k=0;k<4;++k){const auto w=data[block.weightsOffset+j*4+k];total+=w;if(w&&data[block.boneIdsOffset+k]>=d.pose.size())return false;}if(total!=255)return false;}
    }
    return true;
}
inline bool nativeActorSpecialDirectRequested()noexcept{static const bool on=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_ACTOR_DIRECT_SPECIAL");return v&&v[0]=='1'&&v[1]=='\0';}();return on&&nativeActorSpecialLightingEnabled();}
inline bool nativeActorSpecialSourceTexture(const NativeActorSceneMaterial& m,uint32_t index) noexcept {
    if(index>=m.parsed.textures.size())return false;const auto& t=m.parsed.textures[index];
    if(t.width!=128||t.height!=128||!t.csm1||t.bitsPerTexel!=8||t.texelSize!=16384||t.paletteSize!=1024||t.texelOffset<NativeMaterialTexelOffset||
       !nativeMaterialRangeFits(t.texelOffset,t.texelSize,m.bytes.size())||!nativeMaterialRangeFits(t.paletteOffset,t.paletteSize,m.bytes.size()))return false;
    const size_t tex0At=size_t(t.texelOffset)-NativeMaterialTexelOffset+0x38u;
    if(!nativeMaterialRangeFits(tex0At,8,m.bytes.size()))return false;const auto tex0=nativeMaterialU64(m.bytes,tex0At);
    return ((tex0>>14)&63u)==2u&&((tex0>>20)&63u)==NativeMaterialPsmT8&&((tex0>>26)&15u)==7u&&((tex0>>30)&15u)==7u&&((tex0>>34)&7u)==1u&&!((tex0>>55)&1u);
}
inline bool nativeActorSpecialSourceEligible(const NativeActorSceneSubmission& d) noexcept {
    if(d.sourceCaller!=0x19de5cu||d.bankOffset!=0x88u||d.targetRole()!=NativeActorRenderTargetRole::MainWorld||d.ordinaryLighting||
       !d.passInputs.hasFlag8||d.passInputs.alphaByte!=128u||!d.passInputs.hasSlots||d.passInputs.primarySlot!=8u||d.passInputs.secondarySlot!=14u||!d.mesh||!d.material||d.pose.empty())return false;
    const auto finite=[](const NativeActorSceneMatrix& m){for(uint32_t w:m.words)if(!std::isfinite(std::bit_cast<float>(w)))return false;return true;};
    if(!finite(d.camera)||!finite(d.scale)||!finite(d.light)||!finite(d.color))return false;
    for(const auto& m:d.pose)if(!finite(m))return false;
    const auto& parts=d.mesh->parsed.mesh.parts;if(parts.empty())return false;
    for(size_t i=0;i<parts.size();++i){if(!nativeActorSpecialPartEligible(d,i)||parts[i].drawGroups.empty())return false;
        for(const auto& g:parts[i].drawGroups){
            // fn298664:2987dc uses group flags &7; both authored types are
            // opaque in the primary ordered slot, TEST 0x5006b, ALPHA 0x44 unused.
            if((g.flags!=0x800u&&g.flags!=0x1000u)||g.strips.empty()||!nativeActorSpecialSourceTexture(*d.material,g.material))return false;
            for(const auto& s:g.strips)if(s.count<3)return false;
        }
    }
    return true;
}
inline constexpr uint32_t NativeActorSpecialProjectionBiasAddress=0x4f8fd8u,NativeActorSpecialProjectionBiasBits=0x40400000u;
} // namespace drakengard

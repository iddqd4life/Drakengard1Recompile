#pragma once
#include "native_actor_pass_plan.h"
#include <array>
#include <algorithm>
#include <cstdint>
#include <string_view>

namespace drakengard {
// Private proposal: execution must retain original strip/triangle order,
// shared-depth tests, and RGB_ONLY alpha-fail masks. Unknown state never
// opts into a fast blend. No canonical renderer is changed by this header.
enum class NativeActorFastBlendRoute { Existing, SourceOver128, AddKnownAd255, TextureBarrier };
enum class NativeActorTextureBarrier { None, CoreOrArb, Nv };
inline NativeActorTextureBarrier nativeActorBarrierCapability(unsigned major,unsigned minor,bool hasArb,bool hasNv,
                                                              bool coreProc,bool nvProc)noexcept {
    if((major>4||(major==4&&minor>=5)||hasArb)&&coreProc)return NativeActorTextureBarrier::CoreOrArb;
    if(hasNv&&nvProc)return NativeActorTextureBarrier::Nv;
    return NativeActorTextureBarrier::None;
}
inline bool nativeActorPaletteAlphaBound(const NativeActorSceneMaterial& material,uint32_t index,uint8_t lo,uint8_t hi)noexcept {
    if(index>=material.parsed.textures.size()||lo>hi)return false;
    const auto& t=material.parsed.textures[index];
    // Exact known PSMT8 CSM1 color palette / supported POT repeat sample.
    if(!t.csm1||!t.width||!t.height||(t.width&(t.width-1u))||(t.height&(t.height-1u))||
       t.paletteSize!=1024||!nativeMaterialRangeFits(t.paletteOffset,t.paletteSize,material.bytes.size()))return false;
    for(size_t p=t.paletteOffset+3;p<t.paletteOffset+t.paletteSize;p+=4)if(material.bytes[p]<lo||material.bytes[p]>hi)return false;
    return true;
}
inline bool nativeActorSameReflectionPair(const NativeActorPassOperation& base,const NativeActorPassOperation& overlay)noexcept {
    return base.kind==NativeActorPassKind::Flag8Base&&overlay.kind==NativeActorPassKind::Flag8Overlay&&
        base.stateKnown&&overlay.stateKnown&&!base.diagnostic&&!overlay.diagnostic&&
        base.test==0x50000u&&overlay.test==0x50000u&&!base.abe&&overlay.abe&&overlay.alpha==0x58u&&
        base.drawOrdinal==overlay.drawOrdinal&&base.partIndex==overlay.partIndex&&base.groupIndex==overlay.groupIndex&&
        base.stripIndex==overlay.stripIndex&&base.vertexCount==overlay.vertexCount;
}
inline NativeActorFastBlendRoute classifyNativeActorFastBlend(const NativeActorSceneFrame& frame,const NativeActorPassPlan& plan,
        const NativeActorPassOperation& op,const NativeActorPassOperation* immediatelyPrior,
        NativeActorTextureBarrier barrier=NativeActorTextureBarrier::None)noexcept {
    using Route=NativeActorFastBlendRoute;
    if(!frame.frameId||frame.frameId!=plan.frameId||op.drawOrdinal>=frame.draws.size()||
       op.drawOrdinal>=plan.inputs.size()||!op.stateKnown||op.diagnostic)return Route::Existing;
    const auto& d=frame.draws[op.drawOrdinal];const auto& input=plan.inputs[op.drawOrdinal];
    if(d.ordinal!=op.drawOrdinal||!d.mesh||!d.material||op.partIndex>=d.mesh->parsed.mesh.parts.size())return Route::Existing;
    const auto& part=d.mesh->parsed.mesh.parts[op.partIndex];
    if(op.groupIndex>=part.drawGroups.size())return Route::Existing;
    const auto& group=part.drawGroups[op.groupIndex];
    if(op.stripIndex>=group.strips.size()||group.strips[op.stripIndex].count!=op.vertexCount)return Route::Existing;
    if(op.kind==NativeActorPassKind::DeferredType1) {
        // Vertex alpha is constant128 in nativeActorLightRgba8. With every
        // palette alpha <=128 and linear interpolation, final As <=128.
        if(d.ordinaryLighting&&(part.modelFlags==0u||part.modelFlags==1u)&&group.flags==1u&&
           group.material==op.materialIndex&&op.test==0x5340du&&op.alpha==0x44u&&op.abe&&
           nativeActorPaletteAlphaBound(*d.material,op.materialIndex,0,128))return Route::SourceOver128;
        return Route::Existing;
    }
    if(op.kind!=NativeActorPassKind::Flag8Overlay||part.modelFlags!=8u||group.flags!=8u||
       !immediatelyPrior||!nativeActorSameReflectionPair(*immediatelyPrior,op)||
       group.material!=immediatelyPrior->materialIndex||!input.hasFlag8||
       nativeActorOverlaySourceMaterial(*d.material,group)!=op.materialIndex)return Route::Existing;
    // Same geometry/depth base immediately precedes its reflection strip;
    // all accepted base/earlier reflection fragments write alpha255. The
    // original exact paired overlay resource also has constant alpha255.
    if(input.alphaByte==128&&input.overlayColorAdd[3]==0&&
       nativeActorPaletteAlphaBound(*d.material,immediatelyPrior->materialIndex,255,255)&&
       nativeActorPaletteAlphaBound(*d.material,op.materialIndex,255,255))return Route::AddKnownAd255;
    // Only usable with one triangle/draw and a barrier before every draw.
    // The existing shader fetches the identical fragment's destination texel.
    if(barrier!=NativeActorTextureBarrier::None)return Route::TextureBarrier;
    return Route::Existing;
}
// Integrate into selected-pass FS only (declare primary/secondary outputs at
// location=0,index=0/1). These helpers operate on already modulated byte
// RGBA; reflection must apply its existing RGB fog factor first.
inline constexpr std::string_view nativeActorFastBlendGlsl=R"GLSL(
void nativeActorFastSourceOver128(ivec4 raw,out vec4 primary,out vec4 secondary) {
    primary=vec4(raw)/255.0;
    secondary=vec4(0.0,0.0,0.0,float(raw.a)/128.0);
}
vec4 nativeActorFastAddKnownAd255(ivec4 raw) {
    return vec4(min(ivec3(255),(raw.rgb*255)>>7),raw.a)/255.0;
}
)GLSL";
// Blend states: SourceOver128 -> GL_SRC1_ALPHA, GL_ONE_MINUS_SRC1_ALPHA,
// GL_ONE, GL_ZERO; preserve current per-triangle pass/fail depth+alpha masks.
// Ad255 -> GL_ONE, GL_ONE, GL_ONE, GL_ZERO. ADD both equations.
inline constexpr std::array<uint32_t,4> nativeActorSourceOver128Blend{0x8589,0x88fb,1,0};
inline constexpr std::array<uint32_t,4> nativeActorAddKnownAd255Blend{1,1,1,0};
inline int nativeActorSourceOver8Ref(int src,int dst,int alpha)noexcept{return std::clamp(dst+(((src-dst)*alpha)>>7),0,255);}
inline int nativeActorSourceOver8Rounded(int src,int dst,int alpha)noexcept{return std::clamp((dst*128+(src-dst)*alpha+64)/128,0,255);}
inline int nativeActorAddKnownAd2558Ref(int src,int dst)noexcept{return std::min(255,dst+((src*255)>>7));}
inline int nativeActorAddKnownAd2558Fast(int src,int dst)noexcept{return std::min(255,dst+std::min(255,(src*255)>>7));}
} // namespace drakengard

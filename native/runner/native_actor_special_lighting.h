#pragma once
#include "native_actor_pass_plan.h"
#include "native_actor_special_source.h"
#include <cstdlib>
#include <string_view>
namespace drakengard {
// This diagnostic route is restricted to the exact PAL VU0 0x344600 model
// flags0x1800 and groups0x800/0x1000. Other flags, square-light branch bit6,
// unknown materials or non-255 skin weight sums remain previous diagnostics.
inline bool nativeActorSpecialGroupEligible(const NativeActorSceneSubmission& d,const NativeActorPassOperation& op)noexcept{
    if(!d.mesh||!d.material||(op.kind!=NativeActorPassKind::Diagnostic&&op.kind!=NativeActorPassKind::SpecialOpaque)||op.partIndex>=d.mesh->parsed.mesh.parts.size())return false;
    const auto& p=d.mesh->parsed.mesh.parts[op.partIndex];if(p.modelFlags!=0x1800u||op.groupIndex>=p.drawGroups.size())return false;
    const auto& g=p.drawGroups[op.groupIndex];if((g.flags!=0x800u&&g.flags!=0x1000u)||g.material!=op.materialIndex||op.stripIndex>=g.strips.size()||g.strips[op.stripIndex].count!=op.vertexCount||g.material>=d.material->parsed.textures.size())return false;
    const auto& t=d.material->parsed.textures[g.material];
    if(op.kind==NativeActorPassKind::SpecialOpaque)return !op.diagnostic&&op.stateKnown&&op.test==0x5006bu&&op.alpha==0x44u&&!op.abe&&nativeActorSpecialSourceTexture(*d.material,g.material);
    return t.width==128&&t.height==128&&t.csm1&&t.texelSize==16384&&t.paletteSize==1024;
}
// VU0 instructions42..57 &65..68: weighted normal through first3 light
// columns (w=0), clamp nonnegative then color matrix + ambient. Flag0x1800
// branches past optional square-light at61. fn2A0AC0 sets q13.z=3; instr75
// subtracts this from projected Z. Output remains explicitly diagnostic until
// raster/fog and native GPU pixel equivalence are verified.
inline constexpr std::string_view nativeActorSpecialLightingGlsl=R"GLSL(
vec4 nativeActorSpecialLightRgba8(mat4 lightMatrix,mat4 colorMatrix,vec3 weightedRawNormal) {
    vec3 contribution=max((lightMatrix*vec4(weightedRawNormal,0.0)).xyz,vec3(0.0));
    vec3 rgb=(colorMatrix*vec4(contribution,1.0)).rgb;
    return vec4(trunc(clamp(rgb,vec3(0.0),vec3(255.0))),128.0);
}
)GLSL";
}

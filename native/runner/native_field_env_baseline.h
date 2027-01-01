#pragma once
#include "native_field_env_plan.h"
#include <stdexcept>
namespace drakengard {
// This scope consumes the exact authored neutral environment on the real host
// GL target. Every modified host state is restored, even on an early reject.
// Primitive-specific blend/sampler/TEST/depth behavior is still supplied by
// each actual native source pass, never inherited from a legacy GS object.
template<class Api> class NativeFieldEnvBaselineScope final {
 const Api& a_;std::array<int32_t,4> viewport_{};std::array<uint8_t,4> colorMask_{};std::array<double,2> depthRange_{};std::array<uint8_t,6> enables_{};uint8_t depthMask_{};int32_t depthFunc_{};
 static constexpr std::array<uint32_t,6> caps{0x0be2,0x0b71,0x0b44,0x0c11,0x0bd0,0x8db9}; // blend,depth,cull,scissor,dither,sRGB
public:
 NativeFieldEnvBaselineScope(const Api& a,const NativeFieldEnvPlan& plan):a_(a){
  if(!plan)throw std::runtime_error("unsupported authored native field baseline");
  a_.getIntegerv(0x0ba2,viewport_.data());a_.getIntegerv(0x0b74,&depthFunc_);a_.getBooleanv(0x0c23,colorMask_.data());a_.getBooleanv(0x0b72,&depthMask_);a_.getDoublev(0x0b70,depthRange_.data());for(size_t i=0;i<caps.size();++i)enables_[i]=a_.isEnabled(caps[i]);
  // Source full clip covers host viewport, and source XY origin is consumed
  // by the already validated native geometry viewport. GS GEQUAL with the
  // shared reversed PSMZ16S depth model maps to GL_LEQUAL (depth clear=1).
  a_.viewport(0,0,int32_t(plan.width),int32_t(plan.height));a_.depthRange(0.0,1.0);a_.colorMask(1,1,1,1);a_.depthMask(1);a_.depthFunc(0x0203);
  for(size_t i=0;i<caps.size();++i){if(i==1)a_.enable(caps[i]);else a_.disable(caps[i]);}
  // Blend enable depends on original primitive ABE, not a global enable. All
  // admitted native passes explicitly set it and their source blend factors.
 }
 NativeFieldEnvBaselineScope(const NativeFieldEnvBaselineScope&)=delete;NativeFieldEnvBaselineScope& operator=(const NativeFieldEnvBaselineScope&)=delete;
 ~NativeFieldEnvBaselineScope(){a_.viewport(viewport_[0],viewport_[1],viewport_[2],viewport_[3]);a_.depthRange(depthRange_[0],depthRange_[1]);a_.colorMask(colorMask_[0],colorMask_[1],colorMask_[2],colorMask_[3]);a_.depthMask(depthMask_);a_.depthFunc(uint32_t(depthFunc_));for(size_t i=0;i<caps.size();++i){if(enables_[i])a_.enable(caps[i]);else a_.disable(caps[i]);}}
};
}

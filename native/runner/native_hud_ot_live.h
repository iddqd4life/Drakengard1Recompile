#pragma once
#include "native_hud_ot_plan.h"
#include "native_remaining_range_audit.h"
#include <cstdlib>
#include <memory>
#include <thread>
namespace drakengard {
inline bool nativeHudOtEnabled() noexcept {static const bool on=[](){const char* v=std::getenv("DRAKENGARD_NATIVE_HUD_OT");return v&&v[0]=='1'&&v[1]=='\0';}();return on;}
class NativeHudOtLive {
 NativeHudOtCollector c_; uint64_t active_{};std::thread::id owner_;bool failed_{},audit_{};
 bool own()const noexcept{return active_&&owner_==std::this_thread::get_id();}
public:
 NativeHudOtDiagnostic diagnostic()const noexcept{return c_.diagnostic();}
 uint32_t activeProducer()const noexcept{return own()&&!failed_?c_.activeProducer():0u;}
 bool nativeMinimapActive()const noexcept{return own()&&!failed_&&c_.nativeMinimapActive();}
 bool beginNativeMinimap(uint32_t sp)noexcept{if(!own())return false;try{const bool ok=c_.beginNativeMinimap(active_,sp);if(!ok)failed_=true;return ok;}catch(...){failed_=true;return false;}}
 bool sealNativeMinimap(uint32_t sp)noexcept{if(!own())return false;try{const bool ok=c_.sealNativeMinimap(active_,sp);if(!ok)failed_=true;return ok;}catch(...){failed_=true;return false;}}
 bool begin(uint64_t id) noexcept{if(!nativeHudOtEnabled())return true;try{if(active_||!c_.begin(id))return false;active_=id;owner_=std::this_thread::get_id();failed_=false;audit_=nativeRemainingRangeAuditEnabled();if(audit_)nativeRemainingRangeAudit.hudBegin(id);return true;}catch(...){return false;}}
 void enterGuest(uint32_t producer,uint32_t sp,uint32_t ra)noexcept{if(!own())return;try{if(!c_.enterGuest(active_,producer,sp,ra))failed_=true;}catch(...){failed_=true;}}
 void leaveGuest(uint32_t producer,uint32_t pc,uint32_t sp,uint32_t ra)noexcept{if(!own())return;try{if(!c_.leaveGuest(active_,producer,pc,sp,ra))failed_=true;}catch(...){failed_=true;}}
 bool appendNativeGradient(uint32_t pc,uint32_t caller)noexcept{if(!own())return false;try{const bool ok=c_.appendNativeGradient(active_,pc,caller);if(!ok)failed_=true;return ok;}catch(...){failed_=true;return false;}}
 bool appendParticle(uint32_t ordinal,uint32_t pc)noexcept{if(!own())return false;try{const bool ok=c_.appendParticle(active_,ordinal,pc);if(!ok)failed_=true;return ok;}catch(...){failed_=true;return false;}}
 void gradientSeal(const std::array<uint32_t,32>& regs)noexcept{if(!own())return;try{if(!c_.gradientSeal(active_,regs))failed_=true;else if(audit_)nativeRemainingRangeAudit.hudSeal(active_,0x269898u,0x269cccu,regs);}catch(...){failed_=true;}}
 bool record(NativeHudOtKind kind,size_t ordinal,uint32_t pc=0,uint32_t caller=0)noexcept{if(!own())return false;try{if(ordinal>UINT32_MAX||!c_.record(active_,{kind,uint32_t(ordinal)},pc,caller))failed_=true;return !failed_;}catch(...){failed_=true;return false;}}
 bool sealNativeAerial(uint32_t pc)noexcept{if(!own())return false;try{const bool ok=c_.sealNativeAerial(active_,pc);if(!ok)failed_=true;return ok;}catch(...){failed_=true;return false;}}
 void seal(uint32_t producer,uint32_t pc,const std::array<uint32_t,32>& regs)noexcept{if(!own())return;try{if(!c_.seal(active_,producer,pc,regs))failed_=true;else if(audit_)nativeRemainingRangeAudit.hudSeal(active_,producer,pc,regs);}catch(...){failed_=true;}}
 std::shared_ptr<const NativeHudOtPlan> end(uint64_t id,bool matched,std::array<uint32_t,6> expected,uint32_t particleCount=0)noexcept{
  if(!own()||id!=active_)return {};try{if(expected[5]&&!c_.appendUniqueBlur(id))failed_=true;auto p=c_.end(id,matched&&!failed_,expected,particleCount);if(audit_)nativeRemainingRangeAudit.hudEnd(id,p?&*p:nullptr);audit_=false;active_=0;owner_={};return p?std::make_shared<const NativeHudOtPlan>(std::move(*p)):nullptr;}catch(...){active_=0;owner_={};return {};}}
};
inline NativeHudOtLive nativeHudOtLive;
}

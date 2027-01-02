#pragma once
#include <cstdint>
#include <cstdlib>
namespace drakengard {
// Joint source mode is expressly opt-in. The original raw two-flag conflict
// remains fatal without the third flag; individual flag semantics stay intact.
inline bool nativeBootTextJointRequested()noexcept{static const bool on=[](){
 const auto one=[](const char* key){const auto* v=std::getenv(key);return v&&v[0]=='1'&&!v[1];};
 return one("DRAKENGARD_NATIVE_BOOT_TEXT_DISJOINT")&&one("DRAKENGARD_NATIVE_BOOT_ENV_CUT")&&one("DRAKENGARD_NATIVE_CARD_TEXT_CUT");
}();return on;}
enum class NativeBootTextScope:uint8_t {Default,InitialNoDrawable,LoadingOnly,Rejected};
inline constexpr NativeBootTextScope nativeBootTextScopeForDisplay(uint64_t frame,bool loadingOwner,bool loadingPending,bool storyPending,bool titlePending,bool titleSourceOwner)noexcept{
 if(!frame||storyPending||titlePending||titleSourceOwner)return NativeBootTextScope::Rejected;
 if(loadingOwner||loadingPending)return NativeBootTextScope::LoadingOnly;
 return frame==1?NativeBootTextScope::InitialNoDrawable:NativeBootTextScope::Rejected;
}
inline constexpr bool nativeBootTextScopeValid(NativeBootTextScope s,uint64_t frame)noexcept{
 return s==NativeBootTextScope::Default||s==NativeBootTextScope::LoadingOnly||(s==NativeBootTextScope::InitialNoDrawable&&frame==1);
}
inline constexpr bool nativeBootTextScopeAllowsMark(NativeBootTextScope s,uint8_t bit,uint8_t stagedMask)noexcept{
 return s==NativeBootTextScope::Default||(s==NativeBootTextScope::LoadingOnly&&bit==4&&!stagedMask);
}
inline constexpr bool nativeBootTextScopeAllowsClose(NativeBootTextScope s,uint8_t mask)noexcept{
 return s==NativeBootTextScope::Default||(s==NativeBootTextScope::InitialNoDrawable&&!mask)||(s==NativeBootTextScope::LoadingOnly&&(mask==0||mask==4));
}
}

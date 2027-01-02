#pragma once
// Exact witnessed native source boundary: memory-card mode5/mode6 direct card
// 2EEFD4 -> 2C1624, after original mode0/mode1 update at 2C1670. No copied packet,
// graphics coordinates, fabricated source result, or legacy state reader.
#include "native_title_card_dim_zero.h"
#include "native_title_modal_solid_plan.h"
namespace drakengard {
inline constexpr uint32_t NativeSolidSourceOwner=0x50c740u,NativeSolidSourceObject=0x4f9630u;
inline bool nativeTitleSolidOwnerMode(std::span<const uint8_t> r,uint32_t mode,uint32_t completed=0)noexcept{return nativeCardDimZeroSolidOwnerMode(r,NativeSolidSourceOwner,mode,completed)&&nativeCardDimWord(r,NativeSolidSourceObject+0x137cu)!=0u;}
inline uint64_t nativeTitleSolidU64(std::span<const uint8_t> r,uint32_t a)noexcept{uint64_t w{};if(r.size()==0x2000000u&&uint64_t(a)+8u<=r.size())std::memcpy(&w,r.data()+a,8);return w;}
inline bool nativeTitleSolidSamePlan(const NativeTitleModalSolidGpuPlan& a,const NativeTitleModalSolidGpuPlan& b)noexcept{
 return nativeTitleModalSolidGpuPlanValid(a)&&nativeTitleModalSolidGpuPlanValid(b)&&a.frame==b.frame&&a.caller==b.caller&&a.updateLink==b.updateLink&&a.updateMode==b.updateMode&&a.object==b.object&&a.slot==b.slot&&a.width==b.width&&a.height==b.height&&a.yBits==b.yBits&&a.innerYBits==b.innerYBits&&a.mode1==b.mode1&&a.mode2==b.mode2&&a.color==b.color&&a.edge==b.edge&&a.terminalReturn==b.terminalReturn;
}
struct NativeTitleSolidSource {
 NativeTitleModalSolidGpuPlan plan{};uint32_t root{},cursor{},allocationGlobal{},allocationA{},allocationB{},leafSp{},parentSp{},cardEntrySp{};uint64_t parentS0{},parentS1{};
};
inline bool nativeTitleSolidArena(std::span<const uint8_t> r,const NativeTitleSolidSource& p)noexcept{
 return nativeCardDimPristine(r,p.root,p.cursor)&&nativeCardDimZeroAllocated(r,p.allocationGlobal,p.allocationA,p.allocationB,p.root,p.cursor);
}
inline bool nativeTitleSolidCurrentPlan(std::span<const uint8_t> r,const NativeTitleSolidSource& p)noexcept{
 const auto current=readNativeTitleModalSolidGpuPlan(r,p.plan.frame,p.plan.caller,p.plan.updateLink,p.plan.updateMode,p.plan.object,p.plan.slot,p.plan.terminalReturn);return current&&nativeTitleSolidSamePlan(*current,p.plan);
}
inline std::optional<NativeTitleSolidSource> nativeTitleSolidSourcePreflight(std::span<const uint8_t> r,std::span<const uint32_t,32> g,uint64_t v0,uint64_t t7,uint64_t frame,uint32_t cardSp,uint32_t cardRa)noexcept{
 const uint32_t sp=g[29],link=g[31],mode=link==0x2c166cu?1u:0u;if(!frame||r.size()!=0x2000000u||cardRa!=0x27f7c8u||sp<0x10000u||(sp&15u)||uint64_t(sp)+0x150u!=cardSp||cardSp>=r.size()||(link!=0x2c1650u&&link!=0x2c166cu)||g[16]!=NativeSolidSourceObject||g[17]!=4u||v0!=t7||v0>mode||!nativeTitleSolidOwnerMode(r,mode))return {};
 const uint32_t parentSp=sp+0x20u,cardBodySp=parentSp+0xb0u;
 if(nativeTitleSolidU64(r,sp+0x10u)!=0x2eefdcull||nativeTitleSolidU64(r,parentSp+0xa8u)!=0x2eeb30ull||nativeTitleSolidU64(r,cardBodySp+0x78u)!=cardRa||nativeTitleSolidU64(r,sp)!=1u)return {};
 if(g[28]<0x13d28u||g[28]-0x3d28u>r.size()-8u)return {};
 NativeTitleSolidSource p{};p.root=nativeCardDimWord(r,0x4f9250u);p.cursor=nativeCardDimWord(r,0x4f9254u);p.allocationGlobal=g[28]-0x3d28u;p.allocationA=nativeCardDimWord(r,p.allocationGlobal);p.allocationB=nativeCardDimWord(r,p.allocationGlobal+4u);p.leafSp=sp;p.parentSp=parentSp;p.cardEntrySp=cardSp;p.parentS0=nativeTitleSolidU64(r,sp);p.parentS1=nativeTitleSolidU64(r,sp+8u);
 if(!nativeTitleSolidArena(r,p))return {};
 const auto plan=readNativeTitleModalSolidGpuPlan(r,frame,0x2eefdcu,link,mode,NativeSolidSourceObject,158u,uint32_t(v0));if(!plan)return {};p.plan=*plan;return p;
}
// Immediate actual caller resume and original zero/nonzero branch continuations only.
// This receipt contains no old FPU coordinates, store data or fake arena writes.
class NativeTitleSolidSourceReceipt final {
 enum class Phase:uint8_t{Idle,Claimed,Resumed,ClosingBranch,Settled};Phase phase_{Phase::Idle};NativeTitleSolidSource p_{};
public:
 bool active()const noexcept{return phase_!=Phase::Idle;}bool settled()const noexcept{return phase_==Phase::Settled;}const NativeTitleSolidSource& source()const noexcept{return p_;}
 std::optional<NativeTitleModalSolidGpuPlan> settledPlan()const noexcept{if(!settled())return {};return p_.plan;}
 bool claim(const NativeTitleSolidSource& p)noexcept{if(active()||!nativeTitleModalSolidGpuPlanValid(p.plan))return false;p_=p;phase_=Phase::Claimed;return true;}
 bool resume(std::span<const uint8_t> r,uint64_t frame,uint32_t pc,uint32_t sp,uint32_t ra,uint32_t owner,uint64_t v0,uint64_t s0,uint64_t s1)noexcept{
  if(phase_!=Phase::Claimed||frame!=p_.plan.frame||pc!=0x2eefdcu||ra!=pc||sp!=p_.parentSp||owner!=NativeSolidSourceOwner||v0!=p_.plan.terminalReturn||s0!=p_.parentS0||s1!=p_.parentS1||!nativeTitleSolidOwnerMode(r,p_.plan.updateMode)||!nativeTitleSolidArena(r,p_)||!nativeTitleSolidCurrentPlan(r,p_))return false;phase_=Phase::Resumed;return true;
 }
 bool continuation(std::span<const uint8_t> r,uint64_t frame,uint32_t pc,uint32_t sp,uint32_t owner,uint64_t v0,uint64_t a1=0,uint64_t s0=0)noexcept{
  // Actual nonzero terminal leaf return does not take 2EEFE0/2EEFEC.
  // Original delay store 2EEFE8 writes owner+138=S0=1, branches to 2EF048.
  // Only here after the actual original store may we advance terminal ownership.
  if(frame!=p_.plan.frame||sp!=p_.parentSp||owner!=NativeSolidSourceOwner||!nativeTitleSolidOwnerMode(r,p_.plan.updateMode,p_.plan.terminalReturn)||!nativeTitleSolidArena(r,p_)||!nativeTitleSolidCurrentPlan(r,p_))return false;
  if(phase_==Phase::Resumed&&!p_.plan.terminalReturn&&pc==0x2eefecu&&v0==p_.plan.updateMode){phase_=p_.plan.updateMode?Phase::ClosingBranch:Phase::Settled;return true;}
  if(phase_==Phase::Resumed&&p_.plan.terminalReturn==1u&&pc==0x2ef048u&&v0==1u&&s0==p_.parentS0&&s0==1u){phase_=Phase::ClosingBranch;return true;}
  if(phase_==Phase::ClosingBranch&&p_.plan.updateMode==1u&&pc==0x2ef0acu&&v0==5u&&a1==6u){phase_=Phase::Settled;return true;}
  return false;
 }
};
}

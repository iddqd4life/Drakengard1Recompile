#pragma once
#include "native_display_transaction_completion.h"
#include "native_hud_ot_plan.h"
#include <cstdio>
#include <cstdlib>
namespace drakengard {
// Source-only remaining OT census. Tail changes indicate linked original
// producers, NOT byte sizes or decoded commands. Exact builder calls and
// returned roots authenticate each interval; no capture/retirement behavior.
inline bool nativeRemainingRangeAuditEnabled()noexcept{static bool enabled=[](){auto*v=std::getenv("DRAKENGARD_NATIVE_REMAINING_RANGE_AUDIT");return v&&v[0]=='1'&&!v[1];}();return enabled;}
class NativeRemainingRangeAudit {
 struct Seal{uint32_t producer{},slot{},count{};};std::array<Seal,64> seals_{};size_t sealCount_{};bool overflow_{},hudMatched_{};uint64_t hudFrame_{};std::array<uint32_t,164> events_{};
 struct Range{uint32_t first{},last{},build{},linked{};std::array<uint32_t,164> tails{};bool begun{},closed{};};std::array<Range,4> range_{};NativeDisplayKey key_{};uint64_t opportunities_{};bool sampled_{};
 static constexpr std::array<uint32_t,4> starts{0,7,12,13},ends{2,9,12,163},pcs{0x1271f8,0x127220,0x1273f4,0x127408};
 static uint32_t word(std::span<const uint8_t>b,uint32_t a)noexcept{uint32_t v{};if(uint64_t(a)+4<=b.size())std::memcpy(&v,b.data()+a,4);return v;}
 static int index(uint32_t pc)noexcept{for(int i=0;i<4;i++)if(pc==pcs[i])return i;return -1;}
 void reject(const char* reason,uint32_t pc)noexcept{if(sampled_)std::fprintf(stderr,"[native-remaining-range-audit-reject] frame=%llu root_gen=%llu root=%x pc=%x why=%s\n",(unsigned long long)key_.frame,(unsigned long long)key_.generation,key_.root,pc,reason);key_={};sampled_=false;range_={};}
 void report()noexcept{if(!sampled_)return;const bool hudMatch=hudMatched_&&hudFrame_==key_.frame&&!overflow_;for(const auto& x:range_){char linked[4096]{};size_t n=0;for(uint32_t slot=x.first;slot<=x.last;++slot){const auto tail=x.tails[slot];if(tail==key_.root+slot*16u)continue;const auto w=std::snprintf(linked+n,sizeof(linked)-n,"%s%u:%x",n?",":"",slot,tail);if(w<0||size_t(w)>=sizeof(linked)-n)break;n+=size_t(w);}std::fprintf(stderr,"[native-remaining-range-source] frame=%llu root_gen=%llu root=%x object=%x slots=%u-%u builder=%x linked=%u tails=%s hud_join=%u\n",(unsigned long long)key_.frame,(unsigned long long)key_.generation,key_.root,key_.object,x.first,x.last,x.build,x.linked,n?linked:"-",unsigned(hudMatch));}
 if(hudMatch){char se[2048]{},ev[2048]{};size_t n=0,m=0;for(size_t i=0;i<sealCount_;++i){const auto& x=seals_[i];const auto w=std::snprintf(se+n,sizeof(se)-n,"%s%x:%u:%u",n?",":"",x.producer,x.slot,x.count);if(w<0||size_t(w)>=sizeof(se)-n)break;n+=size_t(w);}for(unsigned i=0;i<events_.size();++i)if(events_[i]){const auto w=std::snprintf(ev+m,sizeof(ev)-m,"%s%u:%u",m?",":"",i,events_[i]);if(w<0||size_t(w)>=sizeof(ev)-m)break;m+=size_t(w);}std::fprintf(stderr,"[native-remaining-range-hud-seals] frame=%llu root_gen=%llu physical_producer_slot_count=%s native_semantic_slot_count=%s scope=known_original_seal_hooks_only\n",(unsigned long long)key_.frame,(unsigned long long)key_.generation,n?se:"-",m?ev:"-");}}
public:
 void hudBegin(uint64_t frame)noexcept{hudFrame_=frame;seals_={};sealCount_=0;overflow_=hudMatched_=false;events_={};}
 void hudSeal(uint64_t frame,uint32_t producer,uint32_t pc,const std::array<uint32_t,32>& regs)noexcept{if(frame!=hudFrame_||!frame)return;auto slot=nativeHudOtValidateSeal(producer,pc,regs);if(!slot||*slot>=164){overflow_=true;return;}for(size_t i=0;i<sealCount_;++i)if(seals_[i].producer==producer&&seals_[i].slot==*slot){++seals_[i].count;return;}if(sealCount_>=seals_.size()){overflow_=true;return;}seals_[sealCount_++]={producer,*slot,1};}
 void hudEnd(uint64_t frame,const NativeHudOtPlan* plan)noexcept{if(frame!=hudFrame_||!plan||plan->frameId!=frame)return;hudMatched_=true;for(const auto& item:plan->items){if(item.slot>=164){overflow_=true;return;}++events_[item.slot];}}
 void before(std::span<const uint8_t>b,NativeDisplayKey k,uint32_t object,uint32_t table,uint32_t first,uint32_t last,uint32_t pc)noexcept{
 const int i=index(pc);if(i<0)return;if(i==0){range_={};key_=k;const auto n=++opportunities_;sampled_=n<=8||n%120==0;}
 if(!sampled_)return;if(!k||k!=key_||object!=k.object||table!=0x4f9250u||b.size()!=0x2000000u||word(b,table)!=k.root||word(b,object+0x120u)!=0x53e148u||first!=starts[i]||last!=ends[i]||range_[i].begun||(i&&!range_[i-1].closed)){reject("before-owner",pc);return;}
 auto& x=range_[i];x.first=first;x.last=last;x.build=pc;x.begun=true;for(uint32_t slot=first;slot<=last;++slot){const auto tail=word(b,table+8+4*slot);if(tail<0x10000u||(tail&15u)||uint64_t(tail)+16>b.size()){reject("tail-range",pc);return;}x.tails[slot]=tail;if(tail!=k.root+slot*16u)++x.linked;}
 }
 void after(std::span<const uint8_t>b,NativeDisplayKey k,uint32_t object,uint32_t returned,uint32_t pc)noexcept{if(!sampled_)return;const int i=index(pc);if(i<0||k!=key_||object!=k.object||word(b,0x4f9250u)!=k.root||returned!=k.root+starts[i]*16u||!range_[i].begun||range_[i].closed){reject("after-owner",pc);return;}auto& x=range_[i];for(uint32_t slot=x.first;slot<=x.last;++slot)if(word(b,0x4f9258u+4*slot)!=x.tails[slot]){reject("builder-tail-mutation",pc);return;}x.closed=true;if(i==3){report();sampled_=false;key_={};}}
};
inline thread_local NativeRemainingRangeAudit nativeRemainingRangeAudit;
}

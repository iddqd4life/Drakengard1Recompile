#pragma once
#include "native_display_transaction_completion.h"
#include "native_actor_slot8_source.h"
#include <cstdio>
#include <cstdlib>
namespace drakengard {
// Source-only original tail ownership. No GIF reads, packet traversal, graphics
// substitutions or claim that a linked source is already natively rendered.
inline bool nativeSlot8WriterAuditEnabled()noexcept{static bool on=[](){auto*v=std::getenv("DRAKENGARD_NATIVE_SLOT8_SOURCE_AUDIT");return v&&v[0]=='1'&&!v[1];}();return on;}
class NativeSlot8WriterAudit {
 struct Entry{uint32_t pc{},object{},sp{},caller{};uint64_t generation{};};
 struct Link{uint32_t pc{},caller{},object{},vtable{},mode{},oldTail{},newTail{},cursor{};};
 NativeDisplayKey key_{};std::array<Entry,3> entries_{};std::array<Link,16> links_{};size_t count_{};bool gap_{};uint64_t reports_{};
 static constexpr std::array<uint32_t,3> entryPc{0x2477c8u,0x2ccb80u,0x2cf52cu},writePc{0x247be0u,0x2cd5dcu,0x2cf800u},stackSize{0x70u,0x90u,0x60u},raOffset{0x68u,0x80u,0x50u};
 static int index(const std::array<uint32_t,3>& v,uint32_t pc)noexcept{for(int i=0;i<3;i++)if(v[i]==pc)return i;return -1;}
 static uint32_t word(std::span<const uint8_t>b,uint64_t p)noexcept{uint32_t v{};if(p+4<=b.size())std::memcpy(&v,b.data()+p,4);return v;}
 static bool tail(uint32_t p)noexcept{return p>=0x10000u&&!(p&15u)&&p<=0x2000000u-16;}
public:
 void root(NativeDisplayKey k)noexcept{key_=k;entries_={};links_={};count_=0;gap_=false;}
 void enter(std::span<const uint8_t>b,uint32_t pc,uint32_t object,uint32_t sp,uint32_t ra)noexcept{const int i=index(entryPc,pc);if(i<0||!key_.generation||!tail(key_.root)||word(b,0x4f9250u)!=key_.root)return;entries_[i]={pc,object,sp,ra,key_.generation};}
 void link(std::span<const uint8_t>b,uint32_t pc,uint32_t builder,uint32_t newTail,uint32_t sp,uint32_t liveRa)noexcept{
  const int i=index(writePc,pc);if(i<0||!key_.generation||!tail(key_.root)||word(b,0x4f9250u)!=key_.root)return;const auto e=entries_[i];entries_[i]={};const auto caller=i==2?liveRa:word(b,uint64_t(sp)+raOffset[i]),oldTail=word(b,0x4f9278u),cursor=word(b,0x4f9254u);
  if(e.generation!=key_.generation||uint64_t(sp)+stackSize[i]!=e.sp||caller!=e.caller||builder!=0x4f94f0u||!tail(oldTail)||!tail(newTail)||newTail==oldTail||count_>=links_.size()){gap_=true;return;}
  if(oldTail!=(count_?links_[count_-1].newTail:key_.root+0x80u))gap_=true;
  const auto vtable=word(b,e.object),mode=i==0?word(b,uint64_t(e.object)+0x23f20u):UINT32_MAX;
  if(i==0&&(vtable!=0x54ad68u||mode!=10000u))gap_=true;
  links_[count_++]={pc,caller,e.object,vtable,mode,oldTail,newTail,cursor};
 }
 void report(std::span<const uint8_t>b,NativeDisplayKey k,uint32_t object,uint32_t table,uint32_t first,uint32_t last)noexcept{
  if(!k||k.generation!=key_.generation||k.root!=key_.root||k.object!=key_.object||object!=k.object||table!=0x4f9250u||first!=7||last!=9||word(b,table)!=k.root)return;
  const auto actual=word(b,0x4f9278u);const bool complete=!gap_&&actual==(count_?links_[count_-1].newTail:k.root+0x80u);const auto n=++reports_;if(n>8&&n%120)return;
  std::fprintf(stderr,"[native-slot8-source-ownership] frame=%llu root_gen=%llu root=%x object=%x linked=%u writers=%zu chain_complete=%u tail=%x scope=original_known_writer_sites_only\n",(unsigned long long)k.frame,(unsigned long long)k.generation,k.root,object,unsigned(actual!=k.root+0x80u),count_,unsigned(complete),actual);
  for(size_t i=0;i<count_;i++){const auto& l=links_[i];std::fprintf(stderr,"[native-slot8-source-writer] frame=%llu root_gen=%llu ordinal=%zu pc=%x caller=%x source_object=%x vtable=%x mode=%u old=%x new=%x cursor=%x\n",(unsigned long long)k.frame,(unsigned long long)k.generation,i,l.pc,l.caller,l.object,l.vtable,l.mode,l.oldTail,l.newTail,l.cursor);}
 }
};
inline thread_local NativeSlot8WriterAudit nativeSlot8WriterAudit;
}

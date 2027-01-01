#pragma once
#include "native_display_transaction_completion.h"
#include "native_actor_slot79_retirement.h"
#include "native_actor_scene.h"
#include <cstdio>
#include <cstdlib>
namespace drakengard {
// Source-only actor state closure receipt. No GIF reads or omission.
inline bool nativeActorSlot8ClosureAuditEnabled() noexcept {static const bool e=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_SLOT8_ACTOR_CLOSURE_AUDIT");return v&&v[0]=='1'&&!v[1];}();return e;}
class NativeActorSlot8ClosureAudit {
 struct Row{uint32_t selector{},groups{},next{};};
 struct Entry{uint64_t frame{};uint32_t sp{},resource{},caller{},secondary{},arg3{},oldTail{},newTail{},start{},cursor{},expected{},seen{},direct{},materialSeen{},materialExact{},row{},ordinal{},rowCount{};bool eligible{},closed{},retired{};std::array<Row,128> rows{};};
 NativeDisplayKey key_{};std::array<Entry,16> entries_{};size_t count_{};bool gap_{};uint64_t reports_{};
 static bool fits(std::span<const uint8_t>b,uint64_t p,size_t n)noexcept{return p<=b.size()&&n<=b.size()-size_t(p);}
 static uint32_t word(std::span<const uint8_t>b,uint64_t p)noexcept{uint32_t v{};if(fits(b,p,4))std::memcpy(&v,b.data()+p,4);return v;}
 static bool address(uint32_t p)noexcept{return p>=0x10000u&&!(p&15u)&&p<=0x2000000u-16;}
 bool context(std::span<const uint8_t>b)const noexcept{return key_.generation&&address(key_.root)&&word(b,0x4f9250u)==key_.root;}
 Entry* active(uint32_t sp)noexcept{for(size_t i=count_;i;i--)if(entries_[i-1].sp==sp&&!entries_[i-1].closed)return &entries_[i-1];return nullptr;}
 static bool sourceRows(std::span<const uint8_t>b,Entry& e)noexcept{
  // 29e068/6c, 3424b8 original list traversal, 29e090 below128 bank88,
  // and 2926f0 mesh header+4 u16 group count. No graphics packet inspection.
  if(e.resource<0x10000u||!fits(b,e.resource,0x318u)||!word(b,e.resource+0x68u))return false;
  const uint32_t bank=word(b,e.resource+0x88u);if(bank<0x10000u||!fits(b,bank,0x18u))return false;
  const uint32_t table=word(b,bank+0x14u);uint32_t node=word(b,e.resource+0x314u);if(!node)return false;
  while(node){if(e.rowCount>=e.rows.size()||node<0x10000u||(node&3u)||!fits(b,node,8u))return false;
   const uint32_t selector=word(b,node),next=word(b,node+4u);if(selector>=128u||next==node)return false;
   const uint32_t mesh=word(b,uint64_t(bank)+table+selector*16u);if(mesh<0x10000u||!fits(b,mesh,8u)||word(b,mesh)!=0x67465343u)return false;
   const uint32_t groups=word(b,mesh+4u)&0xffffu;if(!groups||groups>8192u-e.expected)return false;
   e.rows[e.rowCount++]={selector,groups,next};e.expected+=groups;node=next;
  }return e.expected!=0;
 }
public:
 void root(NativeDisplayKey k)noexcept{key_=k;count_=0;gap_=false;}
 void link(std::span<const uint8_t>b,uint64_t frame,uint32_t pc,uint32_t sp,uint32_t resource,uint32_t gp,uint32_t dst,uint32_t tail)noexcept{
  if(!context(b)||dst!=0x4f9278u)return;
  if(pc!=0x29e054u||count_>=entries_.size()||active(sp)){gap_=true;return;}
  Entry& e=entries_[count_];e={};e.frame=frame;e.sp=sp;e.resource=resource;e.caller=word(b,uint64_t(sp)+0x1f8u);e.secondary=word(b,0x57146cu);e.arg3=word(b,uint64_t(sp)+0x194u);e.oldTail=word(b,dst);e.newTail=tail;e.start=nativeActorSlot79BuilderStart(b,sp,tail);
  if(e.oldTail!=(count_?entries_[count_-1].newTail:key_.root+0x80u)||!address(e.oldTail)||!address(tail)||tail==e.oldTail)gap_=true;
  ++count_;
  // Original 19de54 delay sets a3=0. Other callers remain unclassified.
  e.eligible=frame&&gp==0x572c70u&&word(b,0x571468u)==8u&&e.secondary==14u&&e.caller==0x19de5cu&&!e.arg3&&fits(b,sp,0x200u)&&sourceRows(b,e);
 }
 // Called only on the successful original 29DD4C early source claim.
 // No legacy packet/tail is generated. The same source group proof must
 // still close at the genuine original parent return, after its fatal check.
 void retire(std::span<const uint8_t>b,uint64_t frame,uint32_t sp,uint32_t resource,uint32_t gp)noexcept{
  if(!context(b))return;
  if(count_>=entries_.size()||active(sp)){gap_=true;return;}
  Entry& e=entries_[count_];e={};e.frame=frame;e.sp=sp;e.resource=resource;e.caller=word(b,uint64_t(sp)+0x1f8u);e.secondary=word(b,0x57146cu);e.arg3=word(b,uint64_t(sp)+0x194u);e.oldTail=e.newTail=word(b,0x4f9278u);e.cursor=word(b,0x4f9254u);e.retired=true;
  if(e.oldTail!=(count_?entries_[count_-1].newTail:key_.root+0x80u)||!address(e.oldTail)||!address(e.cursor)||e.cursor<key_.root+164*16u||e.oldTail>=e.cursor)gap_=true;
  ++count_;e.eligible=frame&&gp==0x572c70u&&word(b,0x571468u)==8u&&e.secondary==14u&&e.caller==0x19de5cu&&!e.arg3&&fits(b,sp,0x200u)&&sourceRows(b,e);
 }
 bool wantsMaterial(uint32_t sp)noexcept{return active(sp)!=nullptr;}
 void material(uint64_t frame,uint32_t sp,uint32_t resource,bool exact)noexcept{Entry* e=active(sp);if(!e)return;++e->materialSeen;if(exact&&frame==e->frame&&resource==e->resource)++e->materialExact;else e->eligible=false;}
 void group(std::span<const uint8_t>b,uint64_t frame,uint32_t sp,uint32_t resource,uint32_t bankField,uint32_t selectorOffset,uint32_t ordinal,bool direct)noexcept{
  Entry* e=active(sp);if(!e)return;++e->seen;e->direct+=unsigned(direct);
  if(!context(b)||frame!=e->frame||resource!=e->resource||bankField!=resource+0x88u||e->row>=e->rowCount){e->eligible=false;return;}
  const auto& row=e->rows[e->row];if(selectorOffset!=row.selector*16u||ordinal!=e->ordinal+1u||word(b,sp)!=row.next||!direct){e->eligible=false;return;}
  if(++e->ordinal==row.groups){++e->row;e->ordinal=0;}
 }
 void leave(std::span<const uint8_t>b,uint64_t frame,uint32_t sp,uint32_t caller)noexcept{
  Entry* e=active(sp);if(!e)return;e->closed=true;
  if(!context(b)||frame!=e->frame||caller!=e->caller||word(b,0x4f9278u)!=e->newTail||(e->retired&&word(b,0x4f9254u)!=e->cursor)||e->seen!=e->expected||e->direct!=e->expected||e->materialSeen!=e->expected||e->materialExact!=e->expected||e->row!=e->rowCount||e->ordinal)e->eligible=false;
 }
 // The immutable actor publication is the very object later submitted to
 // the full native field GPU task. Match every primary-slot8 group in original
 // list order; no skipped draw may survive solely as an aggregate count.
 bool prepare(NativeActorSlot79Proof& p,std::span<const uint8_t>b,NativeDisplayKey k,uint32_t object,uint32_t table,uint32_t first,uint32_t last,const NativeActorSceneFrame& actors)const noexcept{
  const auto reject=[&](const char* reason,uint32_t parent=UINT32_MAX,uint32_t row=UINT32_MAX,uint32_t group=UINT32_MAX,size_t draw=SIZE_MAX){struct Counter{const char* reason{};uint64_t n{};};static thread_local std::array<Counter,8> counts{};uint64_t n=0;for(auto& c:counts){if(c.reason&&std::strcmp(c.reason,reason))continue;if(!c.reason)c.reason=reason;n=++c.n;break;}if(n&&(n<=8||n%120==0))std::fprintf(stderr,"[native-actor-slot79-prepare-reject] frame=%llu root_gen=%llu reason=%s parent=%u row=%u group=%u draw=%zu total_draws=%zu owners=%zu groups=%u cursor=%x\n",(unsigned long long)k.frame,(unsigned long long)k.generation,reason,parent,row,group,draw,actors.draws.size(),count_,p.groups,p.cursor);return false;};
  p={};if(!context(b)||!k||k.generation!=key_.generation||k.root!=key_.root||k.object!=key_.object||object!=k.object||table!=0x4f9250u||first!=7||last!=9||gap_||!count_||actors.frameId!=k.frame||word(b,0x4f9274u)!=k.root+0x70u||word(b,0x4f927cu)!=k.root+0x90u||word(b,0x4f9278u)!=entries_[count_-1].newTail)return reject("owner-root-or-closure");
  p.key=k;p.cursor=word(b,table+4u);if(!address(p.cursor)||p.cursor<k.root+164*16u)return reject("allocator-cursor");p.parents=uint32_t(count_);
  size_t draw=0;for(size_t i=0;i<count_;i++){const auto& e=entries_[i];if(!e.eligible||!e.closed||e.frame!=k.frame)return reject("parent-incomplete",uint32_t(i));if(e.retired){if(e.oldTail!=e.newTail||e.start||!e.cursor)return reject("retired-parent-extent",uint32_t(i));}else p.links[p.retained++]={e.oldTail,e.start,e.newTail};p.groups+=e.expected;
   for(uint32_t row=0;row<e.rowCount;row++)for(uint32_t group=0;group<e.rows[row].groups;group++){
    while(draw<actors.draws.size()&&actors.draws[draw].passInputs.hasSlots&&actors.draws[draw].passInputs.primarySlot!=8u)++draw;
    if(draw>=actors.draws.size())return reject("missing-immutable-group",uint32_t(i),row,group,draw);const auto& d=actors.draws[draw++];if(!d.passInputs.hasSlots||d.passInputs.primarySlot!=8u||d.passInputs.secondarySlot!=14u||d.sourceCaller!=e.caller||d.bankOffset!=0x88u||d.selectedIndex!=e.rows[row].selector||!d.mesh||d.mesh->parsed.key.groupIndex!=group||!d.material){static uint64_t n{};if(++n<=8||n%120==0)std::fprintf(stderr,"[native-actor-slot79-publication-reject] frame=%llu parent=%zu row=%u group=%u draw=%zu expected_selector=%u actual_selector=%u expected_caller=%x actual_caller=%x bank=%x actual_group=%u slots=%u,%u has_slots=%u mesh=%u material=%u\n",(unsigned long long)k.frame,i,row,group,draw-1,e.rows[row].selector,d.selectedIndex,e.caller,d.sourceCaller,d.bankOffset,d.mesh?d.mesh->parsed.key.groupIndex:UINT32_MAX,d.passInputs.primarySlot,d.passInputs.secondarySlot,unsigned(d.passInputs.hasSlots),unsigned(bool(d.mesh)),unsigned(bool(d.material)));return reject("immutable-group-mismatch",uint32_t(i),row,group,draw-1);}
   }
  }
  while(draw<actors.draws.size()&&actors.draws[draw].passInputs.hasSlots&&actors.draws[draw].passInputs.primarySlot!=8u)++draw;
  if(draw!=actors.draws.size())return reject("extra-immutable-group",UINT32_MAX,UINT32_MAX,UINT32_MAX,draw);
  if(!nativeActorSlot79Chain(p,b)){nativeActorSlot79WireReject(p,b);return reject("state-chain");}p.prepared=true;return true;
 }
 void report(std::span<const uint8_t>b,NativeDisplayKey k,uint32_t object,uint32_t table,uint32_t first,uint32_t last)noexcept{
  if(!context(b)||!k||k.generation!=key_.generation||k.root!=key_.root||k.object!=key_.object||object!=k.object||table!=0x4f9250u||first!=7||last!=9)return;
  const auto tail=word(b,0x4f9278u);bool chain=!gap_&&count_&&tail==entries_[count_-1].newTail&&word(b,0x4f9274u)==k.root+0x70u&&word(b,0x4f927cu)==k.root+0x90u;
  bool complete=chain;for(size_t i=0;i<count_;i++)complete=complete&&entries_[i].closed&&entries_[i].eligible&&entries_[i].frame==k.frame;
  const auto n=++reports_;if(n>8&&n%120)return;
  std::fprintf(stderr,"[native-slot8-actor-closure] frame=%llu root_gen=%llu count=%zu chain=%u complete=%u scope=29dc28_parent_native_groups_only\n",(unsigned long long)k.frame,(unsigned long long)k.generation,count_,unsigned(chain),unsigned(complete));
  for(size_t i=0;i<count_;i++){const auto& e=entries_[i];std::fprintf(stderr,"[native-slot8-actor-parent] frame=%llu ordinal=%zu owner_frame=%llu caller=%x resource=%x sp=%x secondary=%u arg3=%x old=%x new=%x expected=%u seen=%u direct=%u material=%u/%u row=%u/%u closed=%u eligible=%u\n",(unsigned long long)k.frame,i,(unsigned long long)e.frame,e.caller,e.resource,e.sp,e.secondary,e.arg3,e.oldTail,e.newTail,e.expected,e.seen,e.direct,e.materialExact,e.materialSeen,e.row,e.rowCount,unsigned(e.closed),unsigned(e.eligible));if(e.retired)std::fprintf(stderr,"[native-slot8-prelude-retired-parent] frame=%llu root_gen=%llu ordinal=%zu owner_frame=%llu resource=%x sp=%x cursor=%x tail=%x expected=%u seen=%u direct=%u material=%u/%u closed=%u eligible=%u legacy_packet=0\n",(unsigned long long)k.frame,(unsigned long long)k.generation,i,(unsigned long long)e.frame,e.resource,e.sp,e.cursor,e.newTail,e.expected,e.seen,e.direct,e.materialExact,e.materialSeen,unsigned(e.closed),unsigned(e.eligible));}
 }
};
inline thread_local NativeActorSlot8ClosureAudit nativeActorSlot8ClosureAudit;
inline std::span<const uint8_t> nativeActorSlot8Ram(const uint8_t* mem)noexcept{return mem?std::span<const uint8_t>(mem,0x2000000u):std::span<const uint8_t>{};}
}

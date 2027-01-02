#pragma once
// Read-only evidence. This ledger never supplies an omission/completion credit,
// writes guest/MMIO, consumes a DMA event or modifies any wait.
#include "native_boot_env_runtime.h"
namespace drakengard {
inline bool nativeBootTransportAuditEnabled()noexcept{static const bool e=gsCaptureTraceEnv("DRAKENGARD_NATIVE_BOOT_TRANSPORT_AUDIT");return e&&nativeBootEnvEnabled();}
struct NativeBootTransportAudit {
 NativeBootEnvKey key{};uint64_t displaySequence{},ticketSequence{},displayFrame{},count{};uint32_t displayObject{};
 uint8_t callbacks{},submits{},paired1{},paired2{};uint32_t lastStage{};bool active{},bad{},final{};
 struct Pending {uint32_t channel{},root{},parent{},sp{},stage{};size_t range{};};std::optional<Pending> pending;
 struct Wait {NativeBootEnvKey key{};uint32_t object{},sp{};bool active{},timedOut{};};Wait wait;
 static constexpr std::array<uint32_t,6> parents={0x1270c0u,0x1270dcu,0x1270e8u,0x127114u,0x127148u,0x127148u};
 static constexpr std::array<uint32_t,6> channels={0x1000a000u,0x10009000u,0x1000a000u,0x10009000u,0x1000a000u,0x1000a000u};
 static constexpr std::array<uint32_t,6> stages={0u,1u,1u,3u,3u,6u};
 bool roots(const NativeDisplayObjectSnapshot& s)const noexcept{if(!key||s.object!=key.object)return false;for(size_t i=0;i<nativeDisplayRanges.size();++i)if(s.activeRoots[i]!=key.root+nativeDisplayRanges[i].first*16u)return false;return true;}
 bool tracked()const noexcept{return key&&ticketSequence==displaySequence&&count<=256;}
 void displayBegin(uint64_t frame,uint32_t object,uint32_t ra)noexcept{
  if(ra!=0x27f288u||!object)return;if(active&&tracked())std::fprintf(stderr,"[boot-transport-audit-unclosed] serial=%llu next_display=%llu callbacks=%x submits=%x read_only=1\n",(unsigned long long)key.serial,(unsigned long long)frame,callbacks,submits);
  ++displaySequence;displayFrame=frame;displayObject=object;key={};active=bad=final=false;callbacks=submits=paired1=paired2=0;lastStage=0;pending.reset();wait={};
 }
 bool begin(const NativeBootEnvCommand& c,const NativeDisplayObjectSnapshot& s,uint32_t kind,uint32_t cause,uint32_t ra)noexcept{
  if(++count>256)return false;key=c.key;ticketSequence=displaySequence;active=true;bad=false;final=false;callbacks=submits=paired1=paired2=0;lastStage=0;pending.reset();wait={};
  if(!c||!tracked()||displayFrame!=key.outerFrame||displayObject!=key.object||!roots(s)||s.stage||s.done||kind||cause!=1||ra){bad=true;return false;}callbacks=1;return true;
 }
 bool callback(const NativeDisplayObjectSnapshot& s,uint32_t kind,uint32_t cause,uint32_t ra)noexcept{
  if(!active||!tracked())return false;const uint32_t stage=s.stage;
  if(!roots(s)||s.done||stage!=lastStage+1||stage>7){bad=true;return false;}
  const bool dmac=!kind&&(cause==1||cause==2)&&ra==0x27f57cu;const bool gs=kind==1&&cause==0&&ra==0x27f5d4u;const uint8_t bit=uint8_t(1u<<(cause<=2?cause:3u));bool ok=false;
  if(stage==1||stage==7)ok=dmac&&cause==2;
  else if(stage==2||stage==3){ok=dmac&&!(paired1&bit);if(ok)paired1|=bit;if(stage==3)ok=ok&&paired1==6;}
  else if(stage>=4&&stage<=6){ok=(dmac||gs)&&!(paired2&bit);if(ok)paired2|=bit;if(stage==6)ok=ok&&paired2==7;}
  bad|=!ok;lastStage=stage;callbacks|=uint8_t(1u<<stage);return ok;
 }
 bool before(const NativeDisplayObjectSnapshot& s,uint32_t channel,uint32_t root,uint32_t parent,uint32_t sp)noexcept{
  if(!active||!tracked())return false;size_t i=0;for(;i<nativeDisplayRanges.size();++i)if(root==key.root+nativeDisplayRanges[i].first*16u)break;
  if(!roots(s)||s.done||s.stage!=lastStage||i>=nativeDisplayRanges.size()||pending||parent!=parents[i]||channel!=channels[i]||s.stage!=stages[i]||(submits&(1u<<i))){bad=true;return false;}
  pending=Pending{channel,root,parent,sp,s.stage,i};return true;
 }
 bool written(uint32_t channel,uint32_t parent,uint32_t sp,uint32_t chcr)noexcept{
  if(!active||!tracked())return false;if(!pending||channel!=pending->channel||parent!=pending->parent||sp!=pending->sp||(chcr&0x10du)!=0x105u){bad=true;pending.reset();return false;}
  submits|=uint8_t(1u<<pending->range);return true;
 }
 bool finish(const NativeDisplayObjectSnapshot& s)noexcept{
  if(!active||!tracked())return false;const bool ok=!bad&&roots(s)&&s.stage==8&&s.done==1&&lastStage==7&&callbacks==0xff&&submits==0x3f&&!pending&&paired1==6&&paired2==7;active=false;final=true;bad|=!ok;return ok;
 }
};
inline NativeBootTransportAudit& nativeBootTransportAudit(){static thread_local NativeBootTransportAudit state;return state;}
inline void nativeBootTransportDisplayBegin(uint64_t frame,uint32_t object,uint32_t ra)noexcept{if(nativeBootTransportAuditEnabled())nativeBootTransportAudit().displayBegin(frame,object,ra);}
inline void nativeBootTransportCallback(const uint8_t* mem,R5900Context* ctx)noexcept{
 if(!nativeBootTransportAuditEnabled()||!mem||!ctx)return;auto& a=nativeBootTransportAudit();const auto object=GPR_U32(ctx,4);const auto s=readNativeDisplayObjectSnapshot(nativeEnvCutRam(mem),object);if(!s)return;const auto& t=nativeBootEnvEe();const auto kind=GPR_U32(ctx,5),cause=GPR_U32(ctx,6),ra=GPR_U32(ctx,31);bool ok=false;
 if(t.active()&&t.step==NativeBootEnvEeSource::Step::Entered&&s->stage==0&&ra==0)ok=a.begin(t.command,*s,kind,cause,ra);else if(a.active)ok=a.callback(*s,kind,cause,ra);else return;
 if(a.tracked())std::fprintf(stderr,"[boot-transport-audit-callback] serial=%llu root_gen=%llu old_root=%x builder_root=%x stage=%u done=%u kind=%u cause=%u ra=%x exact=%u callback_mask=%x no_credit=1\n",(unsigned long long)a.key.serial,(unsigned long long)a.key.generation,a.key.root,s->root,s->stage,s->done,kind,cause,ra,unsigned(ok),a.callbacks);
}
inline void nativeBootTransportBefore(const uint8_t* mem,uint32_t channel,uint32_t root,uint32_t parent,uint32_t sp)noexcept{
 if(!nativeBootTransportAuditEnabled())return;auto& a=nativeBootTransportAudit();if(!a.active||!a.tracked())return;const auto s=readNativeDisplayObjectSnapshot(nativeEnvCutRam(mem),a.key.object);if(!s){a.bad=true;return;}if(!a.before(*s,channel,root,parent,sp))std::fprintf(stderr,"[boot-transport-audit-submit-unknown] serial=%llu stage=%u root=%x channel=%x parent=%x no_credit=1\n",(unsigned long long)a.key.serial,s->stage,root,channel,parent);
}
inline void nativeBootTransportWritten(uint32_t channel,uint32_t parent,uint32_t sp,uint32_t chcr)noexcept{
 if(!nativeBootTransportAuditEnabled())return;auto& a=nativeBootTransportAudit();if(!a.active||!a.tracked())return;const auto p=a.pending;const bool ok=a.written(channel,parent,sp,chcr);a.pending.reset();if(p)std::fprintf(stderr,"[boot-transport-audit-chcr] serial=%llu stage=%u range=%u-%u root=%x channel=%x caller_return=%x chcr=%x exact=%u actual_store=2fdd08 submit_mask=%x no_credit=1\n",(unsigned long long)a.key.serial,p->stage,nativeDisplayRanges[p->range].first,nativeDisplayRanges[p->range].last,p->root,channel,parent,chcr,unsigned(ok),a.submits);
}
inline void nativeBootTransportFinal(const uint8_t* mem,uint32_t object)noexcept{
 if(!nativeBootTransportAuditEnabled())return;auto& a=nativeBootTransportAudit();if(!a.active||!a.tracked())return;const auto s=readNativeDisplayObjectSnapshot(nativeEnvCutRam(mem),object);if(!s){a.bad=true;return;}const bool ok=a.finish(*s);std::fprintf(stderr,"[boot-transport-audit-final] serial=%llu old_root=%x stage=%u done=%u callbacks=%x submits=%x pair1=%x pair2=%x exact_legacy_completion=%u real_final_stores=127168,12716c no_credit=1\n",(unsigned long long)a.key.serial,a.key.root,s->stage,s->done,a.callbacks,a.submits,a.paired1,a.paired2,unsigned(ok));
}
inline void nativeBootTransportWaitEnter(const uint8_t* mem,uint32_t object,uint32_t sp,uint32_t ra)noexcept{
 if(!nativeBootTransportAuditEnabled())return;auto& a=nativeBootTransportAudit();if(!a.tracked()||(!a.active&&!a.final)||ra!=0x27f16cu||object!=a.key.object)return;const auto s=readNativeDisplayObjectSnapshot(nativeEnvCutRam(mem),object);if(!s||!a.roots(*s))return;a.wait={a.key,object,sp,true,false};std::fprintf(stderr,"[boot-transport-audit-wait] serial=%llu phase=enter source=127184 stage=%u done=%u old_root=%x builder_root=%x read_only=1\n",(unsigned long long)a.key.serial,s->stage,s->done,a.key.root,s->root);
}
inline void nativeBootTransportWaitStep(const uint8_t* mem,uint32_t pc,uint32_t sp,uint32_t mode)noexcept{
 if(!nativeBootTransportAuditEnabled())return;auto& a=nativeBootTransportAudit();if(!a.wait.active||!a.tracked()||a.wait.key!=a.key||uint64_t(sp)+16u!=a.wait.sp)return;const auto s=readNativeDisplayObjectSnapshot(nativeEnvCutRam(mem),a.wait.object);if(!s||!a.roots(*s))return;if(pc==0x1271b4u)a.wait.timedOut=true;std::fprintf(stderr,"[boot-transport-audit-wait] serial=%llu phase=%s source=%x mode=%u stage=%u done=%u timeout=%u read_only=1\n",(unsigned long long)a.key.serial,pc==0x1271b4u?"timeout":"old-idle-check",pc,mode,s->stage,s->done,unsigned(a.wait.timedOut));
}
inline void nativeBootTransportWaitReturn(const uint8_t* mem,uint32_t object,uint32_t sp,uint32_t result)noexcept{
 if(!nativeBootTransportAuditEnabled())return;auto& a=nativeBootTransportAudit();if(!a.wait.active||!a.tracked()||a.wait.key!=a.key||sp!=a.wait.sp||object!=a.wait.object)return;const auto s=readNativeDisplayObjectSnapshot(nativeEnvCutRam(mem),object);if(s&&a.roots(*s))std::fprintf(stderr,"[boot-transport-audit-wait] serial=%llu phase=returned source=27f16c stage=%u done=%u old_idle_mask=%x timeout=%u read_only=1\n",(unsigned long long)a.key.serial,s->stage,s->done,result,unsigned(a.wait.timedOut));a.wait={};
}
}

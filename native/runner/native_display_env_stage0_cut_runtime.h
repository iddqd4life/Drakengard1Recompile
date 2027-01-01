#pragma once
#include "native_display_env_stage0_cut_ticket.h"
#include "native_display_env_stage0_audit.h"
#include "native_terrain_range10.h"
#include "vif1_worker.h"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/ee_scheduler.h"
#include <stdexcept>
namespace drakengard {
inline bool nativeDisplayEnvCutCallbackOwner(std::span<const uint8_t> ram,uint32_t gp,uint32_t object)noexcept{
 if(ram.size()!=0x2000000u||gp<0x1378u||gp-0x1378u>ram.size()-4||object<0x10000u||object>ram.size()-0x1a0u)return false;
 const auto rd=[&](uint32_t a){uint32_t v{};std::memcpy(&v,ram.data()+a,4);return v;};
 // The original 27F538 wrapper loads the registered global object at gp-1378,
 // vtable at +120 and callback (this adjustment/target) at vtable+48/+4c.
 const uint32_t vtable=rd(object+0x120u);return rd(gp-0x1378u)==object&&vtable==0x53e148u&&(rd(vtable+0x48u)&0xffffu)==0&&rd(vtable+0x4cu)==0x127070u;
}
inline std::array<uint32_t,2> nativeDisplayEnvCutHandlerIds(std::span<const uint8_t> ram,uint32_t object)noexcept{
 if(ram.size()!=0x2000000u||object<0x10000u||object>ram.size()-0x1a0u)return {};
 // Original fn127550: cause2 AddDmacHandler return stored at127568 +160;
 // cause1 return stored at12757c +164. Preserve this exact source ownership.
 std::array<uint32_t,2> ids{};std::memcpy(&ids[0],ram.data()+object+0x164u,4);std::memcpy(&ids[1],ram.data()+object+0x160u,4);return ids;
}
inline auto nativeEnvCutRam(const uint8_t* mem)noexcept{return std::span<const uint8_t>(mem,0x2000000u);}
[[noreturn]] inline void nativeDisplayEnvCutFault(const char* reason){nativeDisplayEnvCutMarkFault(reason);throw std::runtime_error(reason);}
// D_STAT low completion status is latched independently of scheduler delivery.
// Reject an asserted hardware line OR a real pending/mid-handler source event.
inline bool nativeDisplayEnvTransportIdle(uint32_t chcr,uint32_t gifChcr,uint32_t vifStat,uint32_t vpuStat,uint32_t dstat,uint32_t memoryPending,const EeScheduler::NativeGraphicsDmacCallbacks& irq)noexcept{
 return !(chcr&0x100u)&&!(gifChcr&0x100u)&&!(vifStat&0x1f000003u)&&!(vpuStat&0x100u)&&!(dstat&(dstat>>16)&6u)&&!(memoryPending&6u)&&irq.executor&&irq.enabled==6u&&irq.registered==6u&&!irq.foreign&&!irq.pending&&!irq.active;
}
 inline bool nativeDisplayEnvTryStage0Cut(uint8_t* mem,R5900Context* ctx,PS2Runtime* runtime,uint32_t channel,uint32_t root,uint32_t parent,uint32_t chcr,uint32_t gifChcr,uint32_t vifStat,uint32_t vpuStat,uint32_t dstat){
 if(!nativeDisplayEnvStage0CutEnabled()||!nativeDisplayEnvStage0AuditEnabled()||!nativeTerrainPairedDirectEnabled()||!mem||!ctx||!runtime||ctx->pc!=0x2fdcd8u||channel!=0x10009000u||root!=0x4f57d0u||parent!=0x28c0a8u)return false;
 if(nativeDisplayEnvStage0CutTicket.active())nativeDisplayEnvCutFault("manager-reentry");
 const auto candidate=nativeDisplayEnvReadyAudit.cutCandidate();if(!candidate)return false;const auto& c=*candidate;const auto ram=nativeEnvCutRam(mem);const auto s=readNativeDisplayObjectSnapshot(ram,c.key.object);const uint32_t gp=GPR_U32(ctx,28);
 const auto expectedIds=nativeDisplayEnvCutHandlerIds(ram,c.key.object);const auto irq=runtime->eeScheduler().nativeGraphicsDmacCallbacks(gp,expectedIds);const auto memoryPending=irq.executor?runtime->memory().nativeGraphicsDmacPendingMask():6u;
 const bool transportIdle=nativeDisplayEnvTransportIdle(chcr,gifChcr,vifStat,vpuStat,dstat,memoryPending,irq);
 const char* reason=!s?"snapshot":!transportIdle?"prior-transport-busy":!nativeFieldEnvMatchesActualDisplay(*c.pub->nativeEnv,ram)?"source-plan-changed":!nativeDisplayEnvStage0Audit.canHostClaim(mem,c.key)?"source-audit-key":(!nativeDisplayEnvCutCallbackOwner(ram,gp,c.key.object)||!runtime->hasFunction(0x27f538u)||!runtime->hasFunction(0x127070u))?"registered-callback-owner":!nativeTerrainPairedTicket.environmentReady(c.key,c.pub)?"paired-source-not-ready":nullptr;
 if(reason){static uint64_t n{};if(++n<=16||n%128==0)std::fprintf(stderr,"[native-display-env-stage0-cut-defer] source_frame=%llu root_gen=%llu root=%x object=%x reason=%s chcr=%x gif_chcr=%x vifstat=%x vpu=%x dstat=%x gp=%x memory_pending=%x irq_enabled=%x irq_registered=%x irq_foreign=%x irq_pending=%x irq_active=%x irq_executor=%u expected_id1=%u expected_id2=%u actual_id1=%u actual_id2=%u actual_handler1=%x actual_handler2=%x actual_arg1=%x actual_arg2=%x actual_gp1=%x actual_gp2=%x irq_count1=%u irq_count2=%u original_queue_retained=1\n",(unsigned long long)c.key.frame,(unsigned long long)c.key.generation,c.key.root,c.key.object,reason,chcr,gifChcr,vifStat,vpuStat,dstat,gp,memoryPending,irq.enabled,irq.registered,irq.foreign,irq.pending,irq.active,unsigned(irq.executor),expectedIds[0],expectedIds[1],irq.id[0],irq.id[1],irq.handler[0],irq.handler[1],irq.argument[0],irq.argument[1],irq.gp[0],irq.gp[1],irq.count[0],irq.count[1]);return false;}
 auto& t=nativeDisplayEnvStage0CutTicket;if(!t.claim(c,*s,gp,expectedIds,true,true,true))return false;
 nativeDisplayEnvStage0Audit.hostClaim(c.key);nativeDisplayEnvReadyAudit.markOmitted();
 std::fprintf(stderr,"[native-display-env-stage0-cut-source] frame=%llu source_frame=%llu root_gen=%llu root=%x object=%x source_identity=%016llx fence_serial=%llu prior_idle=1 dstat=%x memory_pending=0 irq_enabled=6 irq_registered=6 irq_foreign=0 irq_pending=0 irq_active=0 expected_id1=%u expected_id2=%u actual_id1=%u actual_id2=%u actual_handler1=%x actual_handler2=%x actual_arg1=%x actual_arg2=%x actual_gp1=%x actual_gp2=%x irq_count1=%u irq_count2=%u manager=4f57d0 source=2fdcd8 legacy_env_submit=0 legacy_irq=0\n",(unsigned long long)(c.key.frame+1),(unsigned long long)c.key.frame,(unsigned long long)c.key.generation,c.key.root,c.key.object,(unsigned long long)t.identity(),(unsigned long long)t.fence(),dstat,expectedIds[0],expectedIds[1],irq.id[0],irq.id[1],irq.handler[0],irq.handler[1],irq.argument[0],irq.argument[1],irq.gp[0],irq.gp[1],irq.count[0],irq.count[1]);return true;
}
inline void nativeDisplayEnvCutBegin(){if(nativeDisplayEnvStage0CutTicket.active())nativeDisplayEnvCutFault("source-reentry");}
inline void nativeDisplayEnvCutPrepared(const uint8_t* mem,uint32_t owner){auto& t=nativeDisplayEnvStage0CutTicket;if(!t.active())return;const auto s=readNativeDisplayObjectSnapshot(nativeEnvCutRam(mem),owner);if(!s||!t.prepare(*s))nativeDisplayEnvCutFault("source-prepared");}
inline void nativeDisplayEnvCutEnd(const uint8_t* mem,uint32_t sp,uint32_t ra){auto& t=nativeDisplayEnvStage0CutTicket;if(!t.active())return;const auto s=readNativeDisplayObjectSnapshot(nativeEnvCutRam(mem),t.key().object);if(!s||!t.end(*s,sp,ra))nativeDisplayEnvCutFault("source-return");}
inline void nativeDisplayEnvCutQueue(uint8_t* mem,R5900Context* ctx,PS2Runtime* runtime,uint32_t owner){auto& t=nativeDisplayEnvStage0CutTicket;if(!t.active())return;const auto ram=nativeEnvCutRam(mem);const auto s=readNativeDisplayObjectSnapshot(ram,owner);if(!s||!ctx||!runtime||!t.queue(*s,owner,GPR_U32(ctx,29),ctx->pc,GPR_U32(ctx,28),nativeDisplayEnvCutCallbackOwner(ram,GPR_U32(ctx,28),owner)))nativeDisplayEnvCutFault("source-resume");
 const auto key=t.key();auto& scheduler=runtime->eeScheduler();const auto currentIds=nativeDisplayEnvCutHandlerIds(ram,owner);if(currentIds!=t.handlerIds())nativeDisplayEnvCutFault("callback-registration-owner-changed");const auto irq=scheduler.nativeGraphicsDmacCallbacks(t.gp(),currentIds);
 if(!irq.executor||irq.enabled!=6u||irq.registered!=6u||irq.foreign||irq.pending||irq.active||runtime->memory().nativeGraphicsDmacPendingMask())nativeDisplayEnvCutFault("callback-queue-graphics-pending");
 GuestInvocation invocation{};invocation.kind=GuestInvocationKind::HleCall;invocation.tag=0x4e454e5600000000ull|key.generation;invocation.context=*ctx;invocation.context.pc=0x127070u;
 if(scheduler.hasInvocation(invocation.kind,invocation.tag))nativeDisplayEnvCutFault("duplicate-normal-callback");
 SET_GPR_U32(&invocation.context,4,key.object);SET_GPR_U32(&invocation.context,5,0u);SET_GPR_U32(&invocation.context,6,1u);SET_GPR_U32(&invocation.context,28,t.gp());SET_GPR_U32(&invocation.context,29,0u);SET_GPR_U32(&invocation.context,31,0u);
 invocation.context.in_delay_slot=false;invocation.context.branch_pc=0;
 try{invocation.onComplete=[mem,key](const R5900Context&,R5900Context&){auto& t=nativeDisplayEnvStage0CutTicket;const auto s=readNativeDisplayObjectSnapshot(nativeEnvCutRam(mem),key.object);if(!s||!t.complete(key,*s))nativeDisplayEnvCutFault("callback-incomplete");std::fprintf(stderr,"[native-display-env-stage0-cut-return] source_frame=%llu root_gen=%llu root=%x object=%x stage=%u done=%u source_callback=127070 legacy_irq=0\n",(unsigned long long)key.frame,(unsigned long long)key.generation,key.root,key.object,s->stage,s->done);};
 scheduler.queueInvocation(std::move(invocation));}catch(...){nativeDisplayEnvCutFault("callback-queue");}std::fprintf(stderr,"[native-display-env-stage0-cut-queue] source_frame=%llu root_gen=%llu root=%x object=%x source_return=27f288 callback=127070 normal_invocation=1 legacy_irq=0\n",(unsigned long long)key.frame,(unsigned long long)key.generation,key.root,key.object);
}
inline bool nativeDisplayEnvCutEnter(const uint8_t* mem,R5900Context* ctx){auto& t=nativeDisplayEnvStage0CutTicket;if(!t.active())return false;const auto ram=nativeEnvCutRam(mem);const auto s=readNativeDisplayObjectSnapshot(ram,t.key().object);const auto owner=GPR_U32(ctx,4),gp=GPR_U32(ctx,28);if(!s||nativeDisplayEnvCutHandlerIds(ram,owner)!=t.handlerIds()||ctx->pc!=0x127070u||!t.enter(*s,owner,GPR_U32(ctx,5),GPR_U32(ctx,6),GPR_U32(ctx,31),gp,nativeDisplayEnvCutCallbackOwner(ram,gp,owner)))nativeDisplayEnvCutFault("callback-entry");return true;}
}

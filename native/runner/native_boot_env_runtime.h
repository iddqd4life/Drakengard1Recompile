#pragma once
#include "native_boot_env_mailbox.h"
#include "native_display_env_stage0_cut_runtime.h"
#include "native_boot_env_target_disposition.h"
#include "native_boot_full_runtime_witness.h"
#include "native_boot_startup_full_cut.h"
#include "hard_native_failure.h"
namespace drakengard {
[[noreturn]] inline void nativeBootEnvFault(const char* reason){hardNativeFail("native-boot-env",reason);}
// 127648 allocates these two actual 0x230000-byte arenas at 1278F4/
// 127900 and stores their returned addresses at GP-3D28/-3D24. Never infer
// arena disjointness merely from the small OT header or the root value.
inline constexpr uint32_t nativeBootEnvArenaBytes=0x230000u;
struct NativeBootEnvBank {
 uint32_t index{},activeGroup{},nextGroup{};std::array<uint32_t,4> table{};std::array<uint32_t,2> arenas{};
 bool operator==(const NativeBootEnvBank&)const=default;
 static bool validArena(uint32_t p)noexcept{return p>=0x10000u&&!(p&15u)&&p<=0x2000000u-nativeBootEnvArenaBytes;}
 bool valid()const noexcept{return index<=1&&activeGroup<=1&&nextGroup<=1&&validArena(arenas[0])&&validArena(arenas[1])&&(uint64_t(arenas[0])+nativeBootEnvArenaBytes<=arenas[1]||uint64_t(arenas[1])+nativeBootEnvArenaBytes<=arenas[0]);}
 uint32_t oldRoot()const noexcept{return valid()?table[2*activeGroup+index]:0;}
 uint32_t nextRoot()const noexcept{return valid()?table[2*nextGroup+(1-index)]:0;}
 bool ownsPair(uint32_t old)const noexcept{const auto next=nextRoot();return valid()&&oldRoot()==old&&((old==arenas[0]&&next==arenas[1])||(old==arenas[1]&&next==arenas[0]));}
};
inline std::optional<NativeBootEnvBank> readNativeBootEnvBank(std::span<const uint8_t> ram,uint32_t object,uint32_t gp)noexcept{
 if(ram.size()!=0x2000000u||object<0x10000u||object>ram.size()-0x1a0u||(object&3u)||gp<0x3d28u||gp-0x3d28u>ram.size()-8)return {};
 NativeBootEnvBank b{};auto rd=[&](uint32_t a){return nativeEnvWord(ram,a);};b.index=rd(object+0x130u);b.activeGroup=rd(object+0x134u);b.nextGroup=rd(object+0x138u);
 for(size_t i=0;i<b.table.size();++i)b.table[i]=rd(object+0x13cu+4u*uint32_t(i));b.arenas={rd(gp-0x3d28u),rd(gp-0x3d24u)};return b.valid()?std::optional<NativeBootEnvBank>(b):std::nullopt;
}
struct NativeBootEnvEeSource {
 enum class Step:uint8_t {Idle,Begun,Manager,PriorIdle,Claimed,Prepared,Ended,Returned,Queued,Entered,FirstRange,Advanced};
 Step step{};uint64_t rootGeneration{},serial{},frame{},resolveBase{},clearBase{};uint32_t recordedRoot{},recordedObject{},sp{},gp{};
 uint32_t registrationObject{};std::array<uint32_t,2> registrationIds{},claimIds{};
 NativeBootEnvCommand command{};NativeBootTextScope drawableScope{};NativeBootEnvBank bank{};bool rotated{},initialNoDrawable{},startupFull{};uint32_t buildRoot{},startupDstat{};PS2Runtime* runtime{};uint8_t* mem{};int ownerThreadId{};R5900Context* ownerContext{};R5900Context returnCtx{};
 std::chrono::steady_clock::time_point deadline{};
 bool active()const noexcept{return step>=Step::Claimed;}
 // The source 127428 copies six roots to active transport fields. The
 // builder's global 4f9250 normally rotates at 27f4f8 immediately after
 // source return, while the callback still owns these exact ACTIVE roots.
 bool activeRoots(const NativeDisplayObjectSnapshot& s)const noexcept{const auto& k=command.key;const uint32_t o=k?k.object:recordedObject,r=k?k.root:recordedRoot;if(!r||s.object!=o)return false;for(size_t i=0;i<nativeDisplayRanges.size();++i)if(s.activeRoots[i]!=r+nativeDisplayRanges[i].first*16u)return false;return true;}
 bool roots(const NativeDisplayObjectSnapshot& s)const noexcept{const auto& k=command.key;const uint32_t r=k?k.root:recordedRoot;return activeRoots(s)&&s.root==(rotated?buildRoot:r);}
 // Only the exact original direct call (27f288 -> 27f4c4, RA27f290) may
 // rotate once after return. Keep command/old active generation immutable.
 bool rotate(const NativeDisplayObjectSnapshot& s,const NativeBootEnvBank& now,uint32_t pc,uint32_t ra,uint32_t writtenRoot,bool ownerMatches)noexcept{
  const auto& k=command.key;const auto expected=bank.nextRoot();
  if(!active()||step<Step::Returned||rotated||!k||rootGeneration!=k.generation||pc!=0x27f4f8u||ra!=0x27f290u||!ownerMatches||!bank.ownsPair(k.root)||!now.valid()||now.table!=bank.table||now.arenas!=bank.arenas||now.index!=1-bank.index||now.activeGroup!=bank.nextGroup||now.nextGroup!=bank.nextGroup||now.oldRoot()!=expected||writtenRoot!=expected||s.root!=expected||!activeRoots(s))return false;
  if(step<Step::Advanced){if(s.stage||s.done)return false;}else if(!s.stage||s.stage>8||s.done!=unsigned(s.stage==8))return false;
  rotated=true;buildRoot=expected;++rootGeneration;recordedRoot=expected;recordedObject=k.object;return true;
 }
 bool stage0(const NativeDisplayObjectSnapshot& s)const noexcept{return roots(s)&&!s.stage&&!s.done;}
 void reset()noexcept{step=Step::Idle;frame=resolveBase=clearBase=0;sp=gp=0;claimIds={};command={};drawableScope={};bank={};rotated=initialNoDrawable=startupFull=false;buildRoot=startupDstat=0;runtime=nullptr;mem=nullptr;ownerThreadId=0;ownerContext=nullptr;deadline={};nativeBootEnvBoundary()={};}
};
inline NativeBootEnvEeSource& nativeBootEnvEe(){static thread_local NativeBootEnvEeSource state;return state;}
inline bool nativeBootEnvSourceActive()noexcept{return nativeBootEnvEe().active();}
// Only the EE executor calls this; no pointer is dereferenced after a thread
// disappears, is dormant, or changes to a different invocation/context.
inline R5900Context* nativeBootEnvLiveOwnerContext(GuestThread* owner,int id,const R5900Context* expected)noexcept{
 if(!owner||id<=0||owner->id!=id||owner->status==EeThreadStatus::Dormant||!owner->invocations.empty()||!expected)return nullptr;
 auto* actual=&owner->activeContext();return actual==expected?actual:nullptr;
}
inline void nativeBootEnvDefer(const char* reason,uint64_t frame=0)noexcept{
 const auto& t=nativeBootEnvEe();static thread_local uint64_t count{};const auto n=++count;if(n>24&&n%128)return;
 std::fprintf(stderr,"[native-boot-env-defer] occurrence=%llu serial=%llu outer=%llu generation=%llu root=%x object=%x step=%u reason=%s resolve_submit=%llu/%llu clear_attach=%llu/%llu original_queue_retained=1\n",(unsigned long long)n,(unsigned long long)t.serial,(unsigned long long)(frame?frame:t.frame),(unsigned long long)t.rootGeneration,t.recordedRoot,t.recordedObject,unsigned(t.step),reason,(unsigned long long)nativeFieldResolveCutState.submit,(unsigned long long)t.resolveBase,(unsigned long long)nativeMainClearState.attach,(unsigned long long)t.clearBase);
}
inline void nativeBootEnvPoll(PS2Runtime& runtime,uint64_t expectedSerial);
inline void nativeBootEnvRoot(const uint8_t* mem,uint32_t pc,uint32_t object,R5900Context* ctx=nullptr,PS2Runtime* runtime=nullptr){
 if(!nativeBootEnvEnabled())return;auto& t=nativeBootEnvEe();
 if(t.active()){
  if(!mem||!ctx||!runtime||t.mem!=mem||t.runtime!=runtime||ctx->pc!=pc||pc!=0x27f4f8u||object!=t.command.key.object)nativeBootEnvFault("foreign-root-write-during-claimed-environment");
  auto& scheduler=runtime->eeScheduler();const bool ownerMatches=scheduler.currentThreadId()==t.ownerThreadId&&nativeBootEnvLiveOwnerContext(scheduler.thread(t.ownerThreadId),t.ownerThreadId,ctx)==t.ownerContext;
  const auto ram=nativeEnvCutRam(mem);const auto s=readNativeDisplayObjectSnapshot(ram,object);const auto bank=readNativeBootEnvBank(ram,object,t.gp);
  if(!s||!bank||!t.rotate(*s,*bank,pc,GPR_U32(ctx,31),GPR_U32(ctx,2),ownerMatches))nativeBootEnvFault("unproven-builder-root-rotation");
  std::fprintf(stderr,"[native-boot-env-builder-rotate] serial=%llu active_gen=%llu active_root=%x builder_gen=%llu builder_root=%x object=%x source=27f288/27f4f8 caller=27f290 disjoint_arena_bytes=%x old_active_roots=6 immutable_command=1\n",(unsigned long long)t.command.key.serial,(unsigned long long)t.command.key.generation,t.command.key.root,(unsigned long long)t.rootGeneration,t.buildRoot,object,nativeBootEnvArenaBytes);if(t.startupFull)nativeBootEnvPoll(*runtime,0);return;
 }
 t.reset();++t.rootGeneration;t.recordedRoot=t.recordedObject=0;
 if(pc!=0x27f4f8u||!mem)return;const auto s=readNativeDisplayObjectSnapshot(nativeEnvCutRam(mem),object);if(!s||s->root<0x10000u||(s->root&15u)||s->root>0x2000000u-164u*16u)return;t.recordedRoot=s->root;t.recordedObject=object;
}
inline void nativeBootEnvRegister(uint32_t pc,uint32_t object,uint32_t id){
 nativeBootFullRegister(pc,object,id);if(!nativeBootEnvEnabled())return;auto& t=nativeBootEnvEe();if(t.active())nativeBootEnvFault("registration-changed-during-claimed-environment");
 if(pc==0x127568u){t.registrationIds={};t.registrationObject=object;t.registrationIds[1]=id;}else if(pc==0x12757cu&&t.registrationObject==object)t.registrationIds[0]=id;
}
inline void nativeBootEnvBegin(const uint8_t* mem,uint64_t frame,uint32_t object,uint32_t sp,uint32_t ra,bool bootDomain,bool blockedOwner=false,NativeBootTextScope drawableScope=NativeBootTextScope::Default){
 if(!nativeBootEnvEnabled())return;auto& t=nativeBootEnvEe();if(t.active())nativeBootEnvFault("display-reentry-during-claimed-environment");t.reset();++t.serial;
 // Startup has no drawable yet. Later transactions need an exact pending UI
 // source or observed loading owner; once any field publication exists, do not
 // use this title/loading/story-only target contract.
 if(blockedOwner||(frame!=1&&!bootDomain)||nativeFieldScenePublication.latest()||nativeTerrainRange10Source.publication||
    !nativeBootTextScopeValid(drawableScope,frame)||
    (nativeBootTextJointRequested()?(drawableScope==NativeBootTextScope::Default||(drawableScope==NativeBootTextScope::LoadingOnly&&!bootDomain)):drawableScope!=NativeBootTextScope::Default)){nativeBootEnvDefer("outside-boot-ui-domain",frame);return;}
 if(!mem||!frame||ra!=0x27f288u||object!=t.recordedObject||!t.recordedRoot||!t.rootGeneration||sp<0x10020u||sp>=0x2000000u||(sp&15u)){nativeBootEnvDefer("display-begin-owner",frame);return;}
 const auto s=readNativeDisplayObjectSnapshot(nativeEnvCutRam(mem),object);if(!s||s->root!=t.recordedRoot){nativeBootEnvDefer("display-root-mismatch",frame);return;}t.step=NativeBootEnvEeSource::Step::Begun;t.frame=frame;t.drawableScope=drawableScope;t.initialNoDrawable=frame==1u&&!bootDomain&&!blockedOwner;t.sp=sp;t.resolveBase=nativeFieldResolveCutState.submit;t.clearBase=nativeMainClearState.attach;
}
inline void nativeBootEnvManager(const uint8_t* mem,uint32_t manager,uint32_t phase,uint32_t aux,uint32_t channel,uint32_t root,uint64_t frame){
 auto& t=nativeBootEnvEe();if(t.step!=NativeBootEnvEeSource::Step::Begun)return;
 if(!mem||manager!=0x4f57d0u||root!=manager||channel!=0x10009000u||phase>1||aux||frame!=t.frame){t.reset();return;}
 const auto r=nativeEnvCutRam(mem);const auto s=readNativeDisplayObjectSnapshot(r,t.recordedObject);const auto n=readNativeEnvAuthoredState(r,manager);const char* planReason{};const auto p=readNativeFieldEnvPlan(r,frame,&planReason);const auto& resolve=nativeFieldResolveCutState;const auto& clear=nativeMainClearState;
 // Both obsolete source resolve producers and actual per-display current
 // resolve-submit/main-clear attach must be retired and exact. No aux branch.
 if(!s||!t.stage0(*s)||!n||!p||!nativeFieldEnvMatchesActualDisplay(*p,r)||!nativeFieldResolveCutEnabled()||!nativeFieldResolveDescriptor(mem,manager)||!resolve.retired[0]||!resolve.retired[1]||!resolve.build||resolve.submit!=t.resolveBase+1||!nativeMainClearCutEnabled()||!clear.retired||!clear.build||clear.attach!=t.clearBase+1||clear.cached!=nativeMainClearDescriptor(mem)){nativeBootEnvDefer(planReason?planReason:!s||!t.stage0(*s)?"stage0-owner":!n||!p||!nativeFieldEnvMatchesActualDisplay(*p,r)?"typed-manager-state":"source-resolve-clear-closure");t.reset();return;}
 t.command={{t.serial,t.rootGeneration,t.frame,t.recordedObject,t.recordedRoot},*p,phase,n->clearQ,t.drawableScope};if(!t.command){t.reset();return;}t.step=NativeBootEnvEeSource::Step::Manager;
}
inline void nativeBootEnvPriorIdle(const uint8_t* mem,uint32_t channel,uint32_t busy,uint32_t ra,uint32_t parent){
 auto& t=nativeBootEnvEe();if(t.step!=NativeBootEnvEeSource::Step::Manager||channel!=0x10009000u||ra!=0x2fdcd8u||parent!=0x28c0a8u)return;
 const auto s=readNativeDisplayObjectSnapshot(nativeEnvCutRam(mem),t.command.key.object);if(busy||!s||!t.stage0(*s)){t.reset();return;}t.step=NativeBootEnvEeSource::Step::PriorIdle;
}
inline void nativeBootEnvPoll(PS2Runtime& runtime,uint64_t expectedSerial);
inline void nativeBootEnvEePollBridge(void* ptr,uint64_t serial){if(serial)nativeBootEnvPoll(*static_cast<PS2Runtime*>(ptr),serial);else if(nativeBootEnvEe().active()&&std::chrono::steady_clock::now()>=nativeBootEnvEe().deadline)nativeBootEnvFault("environment-timeout");}
inline bool nativeBootEnvWake(void* ptr,uint64_t serial)noexcept{
 try{static_cast<EeScheduler*>(ptr)->postEvent({EeEventType::NativeDisplayEnvReady,0,serial});return true;}catch(...){hardNativeMarkFatal("native-boot-env-ee-wake");return false;}
}
inline bool nativeBootEnvTypedSource(const uint8_t* mem,const NativeBootEnvCommand& c)noexcept{
 if(!mem||!c)return false;const auto ram=nativeEnvCutRam(mem);const auto n=readNativeEnvAuthoredState(ram,0x4f57d0u);return n&&n->clearQ==c.clearQ&&nativeFieldEnvMatchesActualDisplay(c.plan,ram);
}
inline bool nativeBootEnvTryCut(uint8_t* mem,R5900Context* ctx,PS2Runtime* runtime,uint32_t channel,uint32_t root,uint32_t parent,uint32_t chcr,uint32_t gifChcr,uint32_t vifStat,uint32_t vpuStat,uint32_t dstat){
 if(!nativeBootEnvEnabled()||!mem||!ctx||!runtime||ctx->pc!=0x2fdcd8u||channel!=0x10009000u||root!=0x4f57d0u||parent!=0x28c0a8u)return false;
 auto& t=nativeBootEnvEe();if(t.active())nativeBootEnvFault("manager-reentry");if(t.step!=NativeBootEnvEeSource::Step::PriorIdle)return false;
 const auto ram=nativeEnvCutRam(mem);const auto object=t.command.key.object;const auto s=readNativeDisplayObjectSnapshot(ram,object);const uint32_t gp=GPR_U32(ctx,28);const auto ids=nativeDisplayEnvCutHandlerIds(ram,object);auto& scheduler=runtime->eeScheduler();const auto irq=scheduler.nativeBootGraphicsDmacCallbacks(gp,ids);const int ownerId=scheduler.currentThreadId();const auto live=irq.executor?nativeBootEnvLiveOwnerContext(scheduler.thread(ownerId),ownerId,ctx):nullptr;
 if(!live||nativeFieldScenePublication.latest()||nativeTerrainRange10Source.publication||!s||!t.stage0(*s)||!nativeBootEnvTypedSource(mem,t.command)||object!=t.registrationObject||ids!=t.registrationIds||!nativeDisplayEnvCutCallbackOwner(ram,gp,object)||!runtime->hasFunction(0x27f538u)||!runtime->hasFunction(0x127070u)||!nativeDisplayEnvTransportIdle(chcr,gifChcr,vifStat,vpuStat,dstat,irq.executor?runtime->memory().nativeGraphicsDmacPendingMask():6u,irq)){nativeBootEnvDefer("boot-registration-or-prior-transport");return false;}
 const auto bank=readNativeBootEnvBank(ram,object,gp);if(!bank||!bank->ownsPair(t.command.key.root)){nativeBootEnvDefer("builder-bank-pair");return false;}
 if(!nativeBootEnvMailbox.claim(t.command,&scheduler,nativeBootEnvWake)){nativeBootEnvDefer("raster-lease-unavailable");return false;}
 nativeBootFullClaimWitness(mem,t.command);const bool gsIdle=nativeBootFullGsStateWitness(mem,t.command,*runtime,gp,"claim");
 if(nativeBootStartupFullFlag()&&t.command.key.outerFrame==1u){const auto& w=nativeBootFullSourceWitness();auto probe=*live;const uint32_t gifStat=runtime->Load32(mem,&probe,0x10003020u);const bool prerequisites=nativeBootFullWitnessEnabled()&&nativeBootRangeLedgerEnabled()&&!nativeBootTextJointRequested();const NativeBootStartupClaimProof proof{prerequisites,t.initialNoDrawable,w.key==t.command.key&&w.source,w.key==t.command.key&&bool(w.physical),w.key==t.command.key&&w.startup,gsIdle,nativeBootStartupExtraIdle(dstat,gifStat)};t.startupFull=nativeBootStartupAdmit(t.command,proof);if(t.startupFull)t.startupDstat=dstat;
  std::fprintf(stderr,"[native-boot-startup-full-admission] serial=%llu outer=%llu generation=%llu root=%x object=%x claimed=%u exact_initial_domain=%u source=%u physical=%u startup_no_loading=%u gs_idle=%u extra_transport_idle=%u dstat=%x gif_stat=%x prerequisites=%u original_ranges_retained=%u\n",(unsigned long long)t.command.key.serial,(unsigned long long)t.command.key.outerFrame,(unsigned long long)t.command.key.generation,t.command.key.root,object,unsigned(t.startupFull),unsigned(proof.initialNoDrawable),unsigned(proof.sourceExact),unsigned(proof.physicalExact),unsigned(proof.startupNoLoading),unsigned(proof.gsIdle),unsigned(proof.extraTransportIdle),dstat,gifStat,unsigned(prerequisites),unsigned(!t.startupFull));}
 nativeDisplayEnvStage0Audit.abandonForBoot();t.step=NativeBootEnvEeSource::Step::Claimed;t.mem=mem;t.runtime=runtime;t.ownerThreadId=ownerId;t.ownerContext=live;t.gp=gp;t.bank=*bank;t.claimIds=ids;t.deadline=std::chrono::steady_clock::now()+std::chrono::seconds(3);nativeBootEnvBoundary()={t.command,t.sp,false};scheduler.setNativeDisplayEnvPoll(runtime,nativeBootEnvEePollBridge);
 const auto& k=t.command.key;if(t.command.drawableScope!=NativeBootTextScope::Default)std::fprintf(stderr,"[native-boot-text-joint-claim-scope] serial=%llu root_gen=%llu frame=%llu root=%x object=%x scope=%u\n",(unsigned long long)k.serial,(unsigned long long)k.generation,(unsigned long long)k.outerFrame,k.root,k.object,unsigned(t.command.drawableScope));std::fprintf(stderr,"[native-boot-env-claim] serial=%llu outer=%llu generation=%llu root=%x object=%x source=28c0a0/2fdcd8 phase=%u identity=%016llx original_queue_retained=0 no_guest_wait=1\n",(unsigned long long)k.serial,(unsigned long long)k.outerFrame,(unsigned long long)k.generation,k.root,k.object,t.command.phase,(unsigned long long)t.command.plan.sourceIdentity);return true;
}
inline void nativeBootEnvPrepared(const uint8_t* mem,uint32_t object){auto& t=nativeBootEnvEe();if(!t.active())return;const auto s=readNativeDisplayObjectSnapshot(nativeEnvCutRam(mem),object);if(t.step!=NativeBootEnvEeSource::Step::Claimed||!s||!t.stage0(*s))nativeBootEnvFault("source-prepared");t.step=NativeBootEnvEeSource::Step::Prepared;nativeBootEnvBoundary().prepared=true;}
inline void nativeBootEnvEnd(const uint8_t* mem,uint32_t sp,uint32_t ra){auto& t=nativeBootEnvEe();if(!t.active())return;const auto s=readNativeDisplayObjectSnapshot(nativeEnvCutRam(mem),t.command.key.object);if(t.step!=NativeBootEnvEeSource::Step::Prepared||!s||!t.stage0(*s)||uint64_t(sp)+16u!=t.sp||ra!=0x27f288u)nativeBootEnvFault("source-display-end");if(t.command.drawableScope!=NativeBootTextScope::Default&&hardNativeFailureFatal())nativeBootEnvFault("joint-display-publication-conflict");t.step=NativeBootEnvEeSource::Step::Ended;nativeBootEnvBoundary().prepared=false;if(!nativeBootEnvDisplayClosed(t.command))nativeBootEnvFault("source-display-disposition");nativeBootFullEndWitness(mem,t.command);if(t.startupFull){const auto& w=nativeBootFullSourceWitness();if(w.key!=t.command.key||!w.startup||!w.source||!w.closed||!w.displayDisposition||w.publication.frame||!nativeBootFullSamePublication(t.command)||!nativeBootFullSamePhysical(mem,t.command))nativeBootEnvFault("startup-full-source-end-proof-changed");}}
inline void nativeBootEnvPoll(PS2Runtime& runtime,uint64_t expectedSerial=0){
 auto& t=nativeBootEnvEe();if(!t.active()){return;}if(t.runtime!=&runtime||!t.mem)nativeBootEnvFault("ee-owner");if(expectedSerial&&expectedSerial!=t.command.key.serial)return; // late previously retired event cannot grant credit
 if(std::chrono::steady_clock::now()>=t.deadline)nativeBootEnvFault("environment-timeout");
 const auto terminal=nativeBootEnvMailbox.terminal(t.command);if(!terminal||terminal->status==NativeBootEnvRasterStatus::Failed)nativeBootEnvFault("native-target-failed");
 if(t.step!=NativeBootEnvEeSource::Step::Returned||terminal->status!=NativeBootEnvRasterStatus::Ready||(t.startupFull&&!t.rotated))return;
 const auto k=t.command.key;const auto ram=nativeEnvCutRam(t.mem);const auto s=readNativeDisplayObjectSnapshot(ram,k.object);auto& scheduler=runtime.eeScheduler();const auto ids=nativeDisplayEnvCutHandlerIds(ram,k.object);const auto irq=scheduler.nativeBootGraphicsDmacCallbacks(t.gp,ids);
 auto* live=irq.executor?nativeBootEnvLiveOwnerContext(scheduler.thread(t.ownerThreadId),t.ownerThreadId,t.ownerContext):nullptr;if(!live)nativeBootEnvFault("source-ee-thread-context-changed");auto probe=*live;auto rd=[&](uint32_t a){return runtime.Load32(t.mem,&probe,a);};
 if(!s||!t.stage0(*s)||!nativeBootEnvTypedSource(t.mem,t.command)||ids!=t.claimIds||ids!=t.registrationIds||t.registrationObject!=k.object||!nativeDisplayEnvCutCallbackOwner(ram,t.gp,k.object)||!nativeDisplayEnvTransportIdle(rd(0x10009000u),rd(0x1000a000u),rd(0x10003c00u),vif1ReadVpuStat(live->vu0_vpu_stat),rd(0x1000e010u),irq.executor?runtime.memory().nativeGraphicsDmacPendingMask():6u,irq))nativeBootEnvFault("normal-continuation-owner-changed");
 const bool gsIdle=nativeBootFullGsStateWitness(t.mem,t.command,runtime,t.gp,"terminal");
 if(t.startupFull){const auto& w=nativeBootFullSourceWitness();const uint32_t bankRoot=t.bank.nextRoot();const uint32_t dstat=rd(0x1000e010u),gifStat=rd(0x10003020u);const bool dstatSame=nativeBootStartupSameDstat(t.startupDstat,dstat,gifStat);std::fprintf(stderr,"[native-boot-startup-full-dstat] serial=%llu claim=%x terminal=%x gif_stat=%x exact_unchanged=%u old_unmasked_idle=1 ack=0\n",(unsigned long long)k.serial,t.startupDstat,dstat,gifStat,unsigned(dstatSame));const NativeBootStartupTerminalProof proof{true,t.step==NativeBootEnvEeSource::Step::Returned,t.rotated&&t.buildRoot==bankRoot&&t.rootGeneration==k.generation+1u,w.key==k&&w.source&&w.startup&&w.closed,nativeBootFullSamePhysical(t.mem,t.command),w.key==k&&w.displayDisposition&&!w.publication.frame&&nativeBootFullSamePublication(t.command),gsIdle,dstatSame};
  const auto stores=nativeBootStartupTerminalStores(t.command,*s,bankRoot,*terminal,proof);if(!stores)nativeBootEnvFault("startup-full-terminal-proof-changed");
  if(!nativeBootEnvMailbox.retire(t.command))nativeBootEnvFault("startup-full-target-retire");
  if(!nativeBootStartupApplyTerminal({t.mem,0x2000000u},t.command,bankRoot,*stores)||!nativeBootRangeLedger().markNativeStartupTerminal(t.mem,k.generation,k.outerFrame,k.root,k.object))nativeBootEnvFault("startup-full-original-terminal-stores");
  std::fprintf(stderr,"[native-boot-startup-full-complete] serial=%llu generation=%llu outer=%llu root=%x builder_root=%x object=%x target_epoch=%llu actual_stage=8 actual_done=1 native_terminal_replaces=127168,12716c source_return=27f288 rotation=27f4f8 real_clear_fence=signaled no_draw=1 original_range_submits=0 legacy_irq=0 guest_wait_preserved=1\n",(unsigned long long)k.serial,(unsigned long long)k.generation,(unsigned long long)k.outerFrame,k.root,bankRoot,k.object,(unsigned long long)terminal->targetEpoch);
  scheduler.setNativeDisplayEnvPoll(nullptr,nullptr);t.reset();return;
 }
 try{GuestInvocation inv{};inv.kind=GuestInvocationKind::HleCall;inv.tag=0x42454e5600000000ull|(k.serial&0xffffffffull);inv.context=t.returnCtx;inv.context.pc=0x127070u;
 if(scheduler.hasInvocation(inv.kind,inv.tag))nativeBootEnvFault("duplicate-normal-callback");
 SET_GPR_U32(&inv.context,4,k.object);SET_GPR_U32(&inv.context,5,0u);SET_GPR_U32(&inv.context,6,1u);SET_GPR_U32(&inv.context,28,t.gp);SET_GPR_U32(&inv.context,29,0u);SET_GPR_U32(&inv.context,31,0u);inv.context.in_delay_slot=false;inv.context.branch_pc=0;
 inv.onComplete=[k](const R5900Context&,R5900Context&){auto& a=nativeBootEnvEe();const auto after=readNativeDisplayObjectSnapshot(nativeEnvCutRam(a.mem),k.object);if(a.step!=NativeBootEnvEeSource::Step::Advanced||a.command.key!=k||!after||!a.roots(*after)||!after->stage||after->stage>8||after->done!=unsigned(after->stage==8)||!nativeBootEnvMailbox.retire(a.command))nativeBootEnvFault("native-stage0-callback-incomplete");std::fprintf(stderr,"[native-boot-env-complete] serial=%llu root=%x object=%x actual_stage=%u actual_done=%u range0=1270b8 normal_source_callback=127070 legacy_irq=0\n",(unsigned long long)k.serial,k.root,k.object,after->stage,after->done);a.runtime->eeScheduler().setNativeDisplayEnvPoll(nullptr,nullptr);a.reset();};
 t.step=NativeBootEnvEeSource::Step::Queued;scheduler.queueInvocation(std::move(inv));}catch(...){nativeBootEnvFault("normal-queue-failed");}
 std::fprintf(stderr,"[native-boot-env-normal-queue] serial=%llu target_epoch=%llu source_return=27f288 normal_source_callback=127070 legacy_irq=0\n",(unsigned long long)k.serial,(unsigned long long)terminal->targetEpoch);
}
inline void nativeBootEnvReturned(uint8_t* mem,R5900Context* ctx,PS2Runtime* runtime,uint32_t object){auto& t=nativeBootEnvEe();if(!t.active())return;const auto s=readNativeDisplayObjectSnapshot(nativeEnvCutRam(mem),object);if(!runtime||!ctx||t.step!=NativeBootEnvEeSource::Step::Ended||t.mem!=mem||t.runtime!=runtime||runtime->eeScheduler().currentThreadId()!=t.ownerThreadId||nativeBootEnvLiveOwnerContext(runtime->eeScheduler().thread(t.ownerThreadId),t.ownerThreadId,ctx)!=t.ownerContext||!s||!t.stage0(*s)||ctx->pc!=0x27f288u||GPR_U32(ctx,29)!=t.sp||GPR_U32(ctx,28)!=t.gp||nativeDisplayEnvCutHandlerIds(nativeEnvCutRam(mem),object)!=t.claimIds)nativeBootEnvFault("source-return-27f288");const auto bank=readNativeBootEnvBank(nativeEnvCutRam(mem),object,t.gp);if(!bank||*bank!=t.bank||!bank->ownsPair(t.command.key.root))nativeBootEnvFault("source-builder-bank-changed-before-return");t.returnCtx=*ctx;t.step=NativeBootEnvEeSource::Step::Returned;nativeBootEnvBoundary()={};nativeBootEnvPoll(*runtime);}
inline void nativeBootStartupWaitTimeout(const uint8_t* mem,R5900Context* ctx,PS2Runtime* runtime){const auto& t=nativeBootEnvEe();if(!t.active()||!t.startupFull)return;if(!mem||!ctx||!runtime||t.mem!=mem||t.runtime!=runtime||ctx->pc!=0x1271b4u||GPR_U32(ctx,4)!=t.command.key.object||runtime->eeScheduler().currentThreadId()!=t.ownerThreadId||nativeBootEnvLiveOwnerContext(runtime->eeScheduler().thread(t.ownerThreadId),t.ownerThreadId,ctx)!=t.ownerContext)nativeBootEnvFault("startup-full-foreign-wait-timeout");nativeBootEnvFault("startup-full-guest-wait-timeout");}
inline bool nativeBootEnvEnter(const uint8_t* mem,R5900Context* ctx){auto& t=nativeBootEnvEe();if(!t.active())return false;const uint32_t object=GPR_U32(ctx,4);const auto ram=nativeEnvCutRam(mem);const auto s=readNativeDisplayObjectSnapshot(ram,object);if(t.step!=NativeBootEnvEeSource::Step::Queued||!s||!t.stage0(*s)||ctx->pc!=0x127070u||GPR_U32(ctx,5)||GPR_U32(ctx,6)!=1||GPR_U32(ctx,31)||GPR_U32(ctx,28)!=t.gp||!nativeDisplayEnvCutCallbackOwner(ram,t.gp,object)||nativeDisplayEnvCutHandlerIds(ram,object)!=t.claimIds)nativeBootEnvFault("normal-callback-entry");t.step=NativeBootEnvEeSource::Step::Entered;return true;}
inline void nativeBootEnvFirstRange(const uint8_t* mem,uint32_t object,uint32_t channel,uint32_t root){auto& t=nativeBootEnvEe();if(!t.active())return;const auto s=readNativeDisplayObjectSnapshot(nativeEnvCutRam(mem),object);if(t.step!=NativeBootEnvEeSource::Step::Entered||!s||!t.stage0(*s)||channel!=0x1000a000u||root!=t.command.key.root)nativeBootEnvFault("first-range-source");t.step=NativeBootEnvEeSource::Step::FirstRange;}
inline void nativeBootEnvStageAdvance(const uint8_t* mem,uint32_t object,uint32_t value){auto& t=nativeBootEnvEe();if(!t.active())return;const auto s=readNativeDisplayObjectSnapshot(nativeEnvCutRam(mem),object);if(t.step!=NativeBootEnvEeSource::Step::FirstRange||!s||!t.stage0(*s)||value!=1)nativeBootEnvFault("actual-stage1-store");t.step=NativeBootEnvEeSource::Step::Advanced;}
}

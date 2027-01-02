#pragma once
// Source-order receipts only. No IRQ injection, DMA skip, guest writes, waits,
// packet traversal or GL completion claims. This isolates the original stage0
// continuation contract before retiring the fixed 4f57d0 environment root.
#include "native_display_transaction_completion.h"
#include "native_empty_range02.h"
#include "native_display_field_resolve_cut.h"
#include "native_display_main_clear_cut.h"
#include "native_display_env_stage0_cut_ticket.h"
#include <cstdio>
#include <cstdlib>
namespace drakengard {
inline bool nativeDisplayEnvStage0AuditEnabled()noexcept{static const bool on=[](){const char* q=std::getenv("DRAKENGARD_NATIVE_DISPLAY_ENV_STAGE0_AUDIT");return q&&q[0]=='1'&&!q[1];}();return (on||nativeEmptyRange02Enabled())&&nativeRenderExclusive();}
class NativeDisplayEnvStage0Audit {
 struct Ticket {uint64_t gen{},frame{},begin{},env{},idle{},callback{},range{},advance{},prepared{},end{};uint32_t object{},root{},sp{},phase{},aux{},endStage{},resolveCut{},clearCut{};bool host{};};
 Ticket t_{};uint64_t gen_{},seq_{},completed_{},rejected_{};uint32_t root_{},object_{};
 static std::span<const uint8_t> ram(const uint8_t* mem)noexcept{return mem?std::span<const uint8_t>(mem,0x2000000):std::span<const uint8_t>{};}
 bool active(const uint8_t* mem,uint32_t object,bool stage0)const noexcept{
  const auto s=readNativeDisplayObjectSnapshot(ram(mem),object);if(!s||object!=t_.object||s->done||(stage0&&s->stage!=0))return false;
  for(size_t i=0;i<nativeDisplayRanges.size();++i)if(s->activeRoots[i]!=t_.root+nativeDisplayRanges[i].first*16u)return false;
  return true;
 }
 void reject(const char* reason)noexcept{if(t_.host)nativeDisplayEnvCutMarkFault(reason);const auto n=++rejected_;if(n<=16||!(n%128))std::fprintf(stderr,"[native-display-env-stage0-reject] occurrence=%llu reason=%s generation=%llu root=%x object=%x frame=%llu states=%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu\n",(unsigned long long)n,reason,(unsigned long long)t_.gen,t_.root,t_.object,(unsigned long long)t_.frame,(unsigned long long)t_.begin,(unsigned long long)t_.env,(unsigned long long)t_.idle,(unsigned long long)t_.callback,(unsigned long long)t_.range,(unsigned long long)t_.advance,(unsigned long long)t_.prepared,(unsigned long long)t_.end);t_={};}
 void finish()noexcept{
  if(!t_.begin||!t_.env||!t_.idle||!t_.callback||!t_.range||!t_.advance||!t_.prepared||!t_.end)return;
  if(!(t_.begin<t_.env&&t_.env<t_.idle&&t_.idle<t_.callback&&t_.callback<t_.range&&t_.range<t_.advance&&t_.env<t_.prepared&&t_.prepared<t_.end)){reject("order");return;}
  const auto n=++completed_;
  if(t_.host){const NativeDisplayKey k{t_.gen,t_.frame-1,t_.root,t_.object};if(!nativeDisplayEnvStage0CutTicket.stageAdvanced(k)){reject("host-stage0-proof");return;}std::fprintf(stderr,"[native-display-env-stage0-native-order] occurrence=%llu frame=%llu source_frame=%llu root_gen=%llu root=%x object=%x prior_idle=1 source_return=1 normal_callback=127070 range0=1270b8 stage1_source=1 original_queue_retained=0\n",(unsigned long long)n,(unsigned long long)t_.frame,(unsigned long long)k.frame,(unsigned long long)k.generation,k.root,k.object);}
  else if(n<=32||!(n%128))std::fprintf(stderr,"[native-display-env-stage0-order] occurrence=%llu generation=%llu frame=%llu root=%x object=%x phase=%u resolve_cut=%u clear_cut=%u aux_clear=%u env=28c0a0 idle=2fd880 callback=27f538 cause=1 stage0=127070 range0=1270b8 stage1=127150 env_prepared=1274b8 display_end=1274c0 seq=%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu callback_before_env_prepared=%u callback_before_display_end=%u stage1_before_display_end=%u display_end_stage=%u original_queue_retained=1\n",(unsigned long long)n,(unsigned long long)t_.gen,(unsigned long long)t_.frame,t_.root,t_.object,t_.phase,t_.resolveCut,t_.clearCut,t_.aux,(unsigned long long)t_.begin,(unsigned long long)t_.env,(unsigned long long)t_.idle,(unsigned long long)t_.callback,(unsigned long long)t_.range,(unsigned long long)t_.advance,(unsigned long long)t_.prepared,(unsigned long long)t_.end,unsigned(t_.callback<t_.prepared),unsigned(t_.callback<t_.end),unsigned(t_.advance<t_.end),t_.endStage);
  t_={};
 }
public:
 void abandonForBoot()noexcept{t_={};} // separate boot audit has no prior field credit
 uint64_t completed()const noexcept{return completed_;}uint64_t rejected()const noexcept{return rejected_;}
 void root(const uint8_t* mem,uint32_t pc,uint32_t object)noexcept{++gen_;root_=object_=0;if(pc!=0x27f4f8u)return;auto s=readNativeDisplayObjectSnapshot(ram(mem),object);if(!s||s->root<0x10000u||(s->root&15u)||s->root>0x2000000u-164u*16u)return;root_=s->root;object_=object;}
 void begin(const uint8_t* mem,uint64_t frame,uint32_t object,uint32_t sp,uint32_t ra)noexcept{
  if(t_.begin)reject("previous-unclosed");if(!frame||ra!=0x27f288u||object!=object_||!root_||sp<0x10020u||sp>=0x2000000u||(sp&15u))return;
  auto s=readNativeDisplayObjectSnapshot(ram(mem),object);if(!s||s->root!=root_)return;t_.gen=gen_;t_.frame=frame;t_.object=object;t_.root=root_;t_.sp=sp;t_.begin=++seq_;
 }
 void env(const uint8_t* mem,uint32_t manager,uint32_t channel,uint32_t dmaRoot,uint32_t phase,uint32_t aux)noexcept{
  if(!t_.begin)return;if(t_.env||manager!=0x4f57d0u||channel!=0x10009000u||dmaRoot!=manager||aux>1||!active(mem,t_.object,true)){reject("env-submit");return;}
  t_.phase=phase&1u;t_.aux=aux;t_.env=++seq_;
  const auto& resolve=nativeFieldResolveCutState;t_.resolveCut=nativeFieldResolveCutEnabled()&&nativeFieldResolveDescriptor(mem,manager)&&resolve.retired[t_.phase];
  const auto& clear=nativeMainClearState;t_.clearCut=nativeMainClearCutEnabled()&&clear.retired&&clear.cached==nativeMainClearDescriptor(mem);
 }
 void idle(const uint8_t* mem,uint32_t channel,uint32_t maskedBusy,uint32_t ra,uint32_t parentRa)noexcept{
  if(!t_.env||t_.idle||channel!=0x10009000u||ra!=0x2fdcd8u||parentRa!=0x28c0a8u)return;
  if(maskedBusy||!active(mem,t_.object,true)){reject("prior-vif-idle");return;}t_.idle=++seq_;
 }
 bool canHostClaim(const uint8_t* mem,const NativeDisplayKey& k)const noexcept{return k&&t_.gen==k.generation&&t_.frame==k.frame+1&&t_.root==k.root&&t_.object==k.object&&t_.begin&&t_.env&&t_.idle&&!t_.callback&&!t_.prepared&&!t_.end&&!t_.host&&t_.resolveCut&&t_.clearCut&&!t_.aux&&active(mem,k.object,true);}
 void hostClaim(const NativeDisplayKey& k)noexcept{if(k&&t_.gen==k.generation&&t_.frame==k.frame+1&&t_.root==k.root&&t_.object==k.object)t_.host=true;}
 void callback(const uint8_t* mem,uint32_t object,uint32_t kind,uint32_t cause,uint32_t ra,bool authorizedHost=false)noexcept{
  if(!t_.env||object!=t_.object||t_.advance)return;auto s=readNativeDisplayObjectSnapshot(ram(mem),object);if(!s||s->stage!=0)return;
  if(!t_.idle||t_.callback||kind||cause!=1||t_.host!=authorizedHost||(authorizedHost?(ra||!t_.end):(ra!=0x27f57cu))||!active(mem,object,true)){reject("stage0-callback");return;}t_.callback=++seq_;
 }
 void firstRange(const uint8_t* mem,uint32_t object,uint32_t channel,uint32_t tadr)noexcept{
  if(!t_.env)return;if(!t_.callback||t_.range||channel!=0x1000a000u||tadr!=t_.root||!active(mem,object,true)){reject("stage0-range");return;}t_.range=++seq_;
 }
 // 1270B8 reached only from the real VIF environment completion or the exact
 // authorized native source callback, never a fabricated DMA event.
 bool ownsEmptyRange02(const uint8_t* mem,const NativeDisplayKey& key)const noexcept{return key&&nativeEmptyRange02Enabled()&&t_.gen==key.generation&&t_.frame==key.frame+1&&t_.root==key.root&&t_.object==key.object&&t_.begin&&t_.env&&t_.idle&&t_.callback&&t_.range&&!t_.advance&&t_.env<t_.idle&&t_.idle<t_.callback&&t_.callback<t_.range&&active(mem,key.object,true);}
 void stageAdvance(const uint8_t* mem,uint32_t object,uint32_t next)noexcept{
  if(!t_.callback||t_.advance||object!=t_.object)return;if(!t_.range||next!=1||!active(mem,object,true)){reject("stage0-store");return;}t_.advance=++seq_;finish();
 }
 void prepared(const uint8_t* mem,uint32_t object)noexcept{
  if(!t_.begin)return;if(!t_.env||t_.prepared||object!=t_.object||!readNativeDisplayObjectSnapshot(ram(mem),object)){reject("env-prepared");return;}t_.prepared=++seq_;
 }
 void end(const uint8_t* mem,uint32_t sp,uint32_t ra)noexcept{
  if(!t_.begin)return;if(!t_.env||!t_.prepared||t_.end||ra!=0x27f288u||uint64_t(sp)+16u!=t_.sp){reject("display-return");return;}auto s=readNativeDisplayObjectSnapshot(ram(mem),t_.object);if(!s){reject("display-object");return;}t_.endStage=s->stage;t_.end=++seq_;finish();
 }
};
inline thread_local NativeDisplayEnvStage0Audit nativeDisplayEnvStage0Audit;
}

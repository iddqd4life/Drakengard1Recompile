#pragma once
// Original dirty-bit auxiliary field clear. Read-only source/queue audit;
// no source retirement or guest state changes. Independent from stage0 audit.
#include "native_display_field_resolve_cut.h"
#include "native_display_main_clear_cut.h"
namespace drakengard {
inline bool nativeAuxClearAuditEnabled() noexcept {
#if defined(DRAKENGARD_HARD_NATIVE_GRAPHICS) && DRAKENGARD_HARD_NATIVE_GRAPHICS
 static const bool on=[](){const char* q=std::getenv("DRAKENGARD_NATIVE_DISPLAY_AUX_CLEAR_AUDIT");return q&&q[0]=='1'&&!q[1];}();return on&&nativeRenderExclusive();
#else
 return false;
#endif
}
struct NativeAuxClearAudit {
 static constexpr uint32_t m=0x4f57d0u;
 uint64_t count{},frame{},rgbaq{};uint32_t dirty{},w{},h{},target{},phase{};bool open{},bothResolves{},mainClear{},opaqueBlack{};
 void begin(const uint8_t* mem,uint32_t manager,uint32_t aux,uint32_t oldDirty,uint32_t newDirty,uint32_t ret,uint64_t f) noexcept {
  open=false;target=0;if(!mem||manager!=m||aux!=1||ret!=0x28bf78u||!(oldDirty&16)||newDirty!=(oldDirty&~16u)||nativeMainClearRead<uint32_t>(mem,m+0xfe0)!=newDirty)return;
  frame=f;dirty=oldDirty;rgbaq=nativeMainClearRead<uint64_t>(mem,m+0x1000);w=nativeMainClearRead<uint32_t>(mem,m+0x1020);h=nativeMainClearRead<uint32_t>(mem,m+0x1024);open=true;
  const auto& rs=nativeFieldResolveCutState;bothResolves=nativeFieldResolveCutEnabled()&&nativeFieldResolveDescriptor(mem,m)&&rs.retired[0]&&rs.retired[1];
  const auto& cs=nativeMainClearState;mainClear=nativeMainClearCutEnabled()&&cs.retired&&cs.cached==nativeMainClearDescriptor(mem);
  opaqueBlack=rgbaq==0x3f80000080000000ull&&w==640&&h==256&&nativeMainClearRead<uint32_t>(mem,m+0x101c)==0;
 }
 void branch(const uint8_t* mem,uint32_t pc,uint32_t output,uint32_t mode,uint64_t q,uint32_t sp,uint32_t ra) noexcept {
  if(!open)return;
  if(!mem||output!=m+0xf90||mode!=0||q!=rgbaq||sp<0x10000u||sp>0x2000000u-0x20||ra!=0x28bd50u||nativeMainClearRead<uint64_t>(mem,sp)!=0||nativeMainClearRead<uint64_t>(mem,sp+8)!=((uint64_t(h*16)<<16)|w*16)||pc!=(((q>>24)&255)>=128?0x28bb50u:0x28bb40u)){open=false;return;}
  target=pc==0x28bb50u?0x1245dcu:0x124650u;
 }
 void submit(const uint8_t* mem,uint32_t manager,uint32_t p,uint32_t aux,uint64_t f) noexcept {
  if(!open)return;open=false;if(!mem||manager!=m||aux!=1||f!=frame||!target)return;phase=p&1u;
  const uint64_t ref=nativeMainClearRead<uint64_t>(mem,m+0x10),tag=nativeMainClearRead<uint64_t>(mem,m+0xf80);const auto vif=nativeMainClearRead<uint32_t>(mem,m+0xf8c);
  const uint32_t qwc=uint32_t(tag)&0xffffu;const bool linked=ref==(uint64_t(m+0xf80)<<32|0x50000000ull)&&tag==(0x60000000ull|qwc)&&vif==(0x50000000u|qwc)&&qwc!=0;
  const bool exactOpaque=target==0x1245dcu&&qwc==4;const bool eligible=linked&&exactOpaque&&opaqueBlack&&bothResolves&&mainClear;
  std::fprintf(stderr,"[native-display-aux-clear-audit] occurrence=%llu frame=%llu source=28bf70 target=%x manager=4f57d0 phase=%u dirty=%x extent=%ux%u rgbaq=%016llx original_aux_link=%u qwc=%u both_resolves=%u main_clear=%u opaque_black=%u exact_opaque=%u candidate=%u original_queue_retained=1\n",(unsigned long long)++count,(unsigned long long)frame,target,phase,dirty,w,h,(unsigned long long)rgbaq,unsigned(linked),qwc,unsigned(bothResolves),unsigned(mainClear),unsigned(opaqueBlack),unsigned(exactOpaque),unsigned(eligible));
 }
};
inline thread_local NativeAuxClearAudit nativeAuxClearAudit;
}

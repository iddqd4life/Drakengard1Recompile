#pragma once
#include "native_title_card_dim_direct.h"
#include "native_title_modal_solid_plan.h"
#include "gs_capture_trace_mode.h"
#include "native_scene_mode.h"
#include <array>
namespace drakengard {
// 2E8874: ALPHA_2 reg43=8000000044 at 2E8950/2E8978, TEST_2
// reg48=53001 at 2E89D4/2E8A0C, PRIM=246 at 2E8A70/2E8AA0.
// As=0 -> (Cs-Cd)*0/128+Cd == Cd. Alpha NEVER/RGB_ONLY preserves
// destination A and Z; GEQUAL can only discard identical RGB writes.
// Author's current neutral global disables PABE and dither; PRMODECONT
// enables the leaf's blend/primitive context. No GS packet read needed.
struct NativeTitleCardDimZero {
 uint32_t root{},cursor{},sp{},ra{},call{},owner{},cardEntrySp{},cardEntryRa{};
 std::array<uint32_t,164> tails{};
 uint32_t allocationGlobal{},allocationA{},allocationB{};bool retained{};
 size_t glyphAttempts{},sentinels{},seals{},nativeDirectGroups{},nativeDirectDraws{};
 std::optional<NativeTitleModalSolidGpuPlan> solidGpu;
 bool visiblePrior()const noexcept{return bool(solidGpu)||glyphAttempts>sentinels;} // orthogonal to retained legacy arena
};
// Original allocation 1278F0/1278F4 and 1278FC/127900: two
// 0x230000-byte arenas returned by 1200E0, stored at gp-3D28/+4.
// Accept only those original real allocations for a mixed source.
inline bool nativeCardDimZeroAllocated(std::span<const uint8_t> r,uint32_t global,uint32_t a,uint32_t b,uint32_t root,uint32_t cursor)noexcept{
 constexpr uint32_t capacity=0x230000u;
 if(r.size()!=0x2000000u||global<0x10000u||global>r.size()-8||a<0x10000u||b<0x10000u||(a&15u)||(b&15u)||a>r.size()-capacity||b>r.size()-capacity||!(uint64_t(a)+capacity<=b||uint64_t(b)+capacity<=a)||(root!=a&&root!=b)||(cursor&15u)||uint64_t(cursor)<uint64_t(root)+164u*16u||uint64_t(cursor)+0x40u>uint64_t(root)+capacity)return false;
 return nativeCardDimWord(r,global)==a&&nativeCardDimWord(r,global+4u)==b;
}
inline bool nativeCardDimZeroArenaUnchanged(const NativeTitleCardDimZero& t,std::span<const uint8_t> r)noexcept{
 if(r.size()!=0x2000000u||nativeCardDimWord(r,0x4f9250u)!=t.root||nativeCardDimWord(r,0x4f9254u)!=t.cursor)return false;
 if(t.retained&&!nativeCardDimZeroAllocated(r,t.allocationGlobal,t.allocationA,t.allocationB,t.root,t.cursor))return false;
 if(!t.retained&&!nativeCardDimPristine(r,t.root,t.cursor))return false;
 for(uint32_t i=0;i<164u;++i)if(nativeCardDimWord(r,0x4f9258u+i*4u)!=t.tails[i])return false;
 return true;
}
inline bool nativeCardDimZeroContext(std::span<const uint8_t> r)noexcept{
 const auto env=readNativeEnvAuthoredState(r,0x4f57d0u);if(!env)return false;
 const auto& g=env->drawGlobal;const auto& c=env->draw1;const auto& t=c.target;const auto& z=c.test;const auto& v=c.clip;
 return env->drawWidth==640u&&env->drawHeight==480u&&env->clearEnabled&&env->clearRgba[3]==128u&&env->clearQ==0x3f800000u&&
  !g.perPixelBlend&&!g.dither&&g.clampColor&&g.usePrimitiveAttrs&&!g.scanMask&&
  c.context==1u&&!c.forceAlphaHigh&&t.colorBase==80u&&t.depthBase==230u&&t.rowBlocks==10u&&t.colorFormat==0u&&t.depthFormat==10u&&!t.colorWriteMask&&!t.depthWriteDisabled&&
  !z.alphaTest&&!z.alphaCompare&&!z.alphaReference&&!z.alphaFail&&!z.destAlphaTest&&!z.destAlphaHigh&&z.depthTest&&z.depthCompare==2u&&
  v.x0==0u&&v.x1==639u&&v.y0==0u&&v.y1==479u&&v.originXq4==27648u&&v.originYq4==28928u;
}
inline void nativeCardDimZeroContextDiagnostic(std::span<const uint8_t> r)noexcept{
 const auto env=readNativeEnvAuthoredState(r,0x4f57d0u);if(!env){std::fprintf(stderr,"[native-title-card-dim-zero-context-reject] authored=0\n");return;}
 const auto& g=env->drawGlobal;const auto& c=env->draw1;const auto& t=c.target;const auto& z=c.test;const auto& v=c.clip;
 std::fprintf(stderr,"[native-title-card-dim-zero-context-reject] dimensions=%ux%u clear=%u,%u,%llx global=%u,%u,%u,%u,%u ctx=%u fba=%u target=%u,%u,%u,%u,%u,%x,%u test=%u,%u,%u,%u,%u,%u,%u,%u clip=%u,%u,%u,%u,%u,%u\n",env->drawWidth,env->drawHeight,unsigned(env->clearEnabled),unsigned(env->clearRgba[3]),(unsigned long long)env->clearQ,unsigned(g.perPixelBlend),unsigned(g.dither),unsigned(g.clampColor),unsigned(g.usePrimitiveAttrs),unsigned(g.scanMask),c.context,unsigned(c.forceAlphaHigh),t.colorBase,t.depthBase,t.rowBlocks,t.colorFormat,t.depthFormat,t.colorWriteMask,unsigned(t.depthWriteDisabled),unsigned(z.alphaTest),z.alphaCompare,z.alphaReference,z.alphaFail,unsigned(z.destAlphaTest),unsigned(z.destAlphaHigh),unsigned(z.depthTest),z.depthCompare,v.x0,v.x1,v.y0,v.y1,v.originXq4,v.originYq4);
}
inline bool nativeCardDimZeroNoLegacyReaders()noexcept{
#if defined(DRAKENGARD_HARD_NATIVE_GRAPHICS) && DRAKENGARD_HARD_NATIVE_GRAPHICS
 // Unlike the field fence cut, strict ingress provenance observes identity
 // only; it is deliberately not treated as an old raster/state consumer.
 static const bool safe=[](){if(gsOrderedGeometryEnabled()||gsBlurBackendReceiptEnabled()||gsBlurSourceTraceEnabled()||gsWaterPhysicalTraceEnabled()||gsTitleReceiptTraceEnabled()||gsTitleCutoverEnabled())return false;
 for(const char* key:{"DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SKIP","DRAKENGARD_NATIVE_GS_SUPPRESSION_DRYRUN","DRAKENGARD_GS_METRICS_OUTPUT","DRAKENGARD_GS_FRAGMENT_OUTPUT","DRAKENGARD_GIF_SOURCE_OUTPUT","DRAKENGARD_CAIM_VIF_TRACE","DRAKENGARD_FRAME_OUTPUT","DRAKENGARD_GS_REPLAY_TICK","DRAKENGARD_GS_DISPATCH_SELF_CHECK","DRAKENGARD_GS_GPU_TEST_MODE","DRAKENGARD_GS_GPU_TEST_CYCLE"}){const auto* p=std::getenv(key);if(p&&*p&&std::string_view(p)!="0")return false;}return true;}();
 return safe&&nativeRenderExclusive();
#else
 return false;
#endif
}
// Exact direct-card owner families: opening mode5/13C=0 or closing mode6/13C=1.
inline bool nativeCardDimZeroSolidOwnerMode(std::span<const uint8_t> r,uint32_t owner,uint32_t updateMode,uint32_t completed=0)noexcept{
 if(r.size()!=0x2000000u||owner!=0x50c740u||updateMode>1u||completed>updateMode)return false;
 return !nativeCardDimWord(r,owner+0x130u)&&!nativeCardDimWord(r,owner+0x134u)&&nativeCardDimWord(r,owner+0x138u)==completed&&nativeCardDimWord(r,owner+0x13cu)==updateMode&&nativeCardDimWord(r,owner+0x14cu)==5u+updateMode&&!nativeCardDimWord(r,owner+0x154u)&&!nativeCardDimWord(r,owner+0x15cu);
}
inline std::optional<NativeTitleCardDimZero> nativeCardDimZeroPreflight(std::span<const uint8_t> r,std::span<const uint32_t,32> g,uint32_t call,uint32_t owner,uint32_t cardEntrySp,uint32_t cardEntryRa,std::span<const uint32_t> laterGroups={},const NativeTitleModalSolidGpuPlan* solid=nullptr)noexcept{
 if(r.size()!=0x2000000u||owner!=0x50c740u||g[23]!=owner||cardEntryRa!=0x27f7c8u||g[29]<0x10000u||(g[29]&15u)||g[29]>r.size()-0x80u||uint64_t(g[29])+0x80u!=cardEntrySp||nativeCardDimWord(r,g[29]+0x78u)!=cardEntryRa)return {};
 // Only the actual verified boot card branch; other modes remain unretired.
 if(call!=0x2eeba0u||g[31]!=call+8u||g[4]!=155u||g[5]||g[6]||g[7]!=640u||g[8]!=480u||g[9]!=8u||g[10]!=8u||g[11]!=8u||g[12]||nativeCardDimWord(r,g[29])||nativeCardDimWord(r,owner+0x134u)||nativeCardDimWord(r,owner+0x130u)||nativeCardDimWord(r,owner+0x154u))return {};
 const auto root=nativeCardDimWord(r,0x4f9250u),cursor=nativeCardDimWord(r,0x4f9254u);if(!nativeCardDimZeroContext(r))return {};
 NativeTitleCardDimZero t{root,cursor,g[29],g[31],call,owner,cardEntrySp,cardEntryRa};
 if(solid){if(!nativeTitleModalSolidGpuPlanValid(*solid)||!nativeCardDimZeroSolidOwnerMode(r,owner,solid->updateMode,solid->terminalReturn))return {};t.solidGpu=*solid;if(solid->updateMode? !laterGroups.empty():(!laterGroups.empty()&&laterGroups.size()!=2u))return {};}
 t.retained=!laterGroups.empty();
 if(!t.retained){if(!nativeCardDimPristine(r,root,cursor))return {};}
 else {
  if(g[28]<0x13d28u||g[28]-0x3d28u>r.size()-8u)return {};
  t.allocationGlobal=g[28]-0x3d28u;t.allocationA=nativeCardDimWord(r,t.allocationGlobal);t.allocationB=nativeCardDimWord(r,t.allocationGlobal+4u);
  if(!nativeCardDimZeroAllocated(r,t.allocationGlobal,t.allocationA,t.allocationB,root,cursor))return {};
  // In the known card source all earlier-recorded glyph groups belong to
  // slot163 (2EE980 s1=A3); they execute AFTER the omitted slot155 dim.
  // Hence they cannot change its incoming frame/global state.
  for(const auto slot:laterGroups)if(slot!=(solid?159u:163u))return {};
 }
 for(uint32_t i=0;i<164u;++i){
  const auto tail=nativeCardDimWord(r,0x4f9258u+i*4u);t.tails[i]=tail;
  if(tail==root+i*16u)continue;
  if(!t.retained||i!=(solid?159u:163u)||(tail&15u)||uint64_t(tail)<uint64_t(root)+164u*16u||uint64_t(tail)+16u>cursor)return {};
 }
 return t;
}
inline bool nativeCardDimZeroResumed(const NativeTitleCardDimZero& t,std::span<const uint8_t> r,uint32_t pc,uint32_t sp,uint32_t ra,uint32_t owner)noexcept{
 return pc==t.ra&&ra==t.ra&&sp==t.sp&&owner==t.owner&&nativeCardDimZeroArenaUnchanged(t,r)&&!nativeCardDimWord(r,sp)&&!nativeCardDimWord(r,owner+0x134u)&&nativeCardDimZeroContext(r)&&(!t.solidGpu||nativeCardDimZeroSolidOwnerMode(r,owner,t.solidGpu->updateMode,t.solidGpu->terminalReturn));
}
// 1271D4 retained original finalizer: slot11 FINISH source uses C+0x30
// tail, cursor becomes C+0x40. No old draw slot is permitted to change.
inline bool nativeCardDimZeroDisplayArena(const NativeTitleCardDimZero& t,std::span<const uint8_t> r)noexcept{
 if(r.size()!=0x2000000u||t.root<0x10000u||(t.root&15u)||t.cursor>r.size()-0x40u||nativeCardDimWord(r,0x4f9250u)!=t.root||nativeCardDimWord(r,0x4f9254u)!=t.cursor+0x40u)return false;
 if(t.retained){if(!nativeCardDimZeroAllocated(r,t.allocationGlobal,t.allocationA,t.allocationB,t.root,t.cursor))return false;}else if(t.cursor!=t.root+164u*16u)return false;
 for(uint32_t i=0;i<164u;++i)if(nativeCardDimWord(r,0x4f9258u+i*4u)!=(i==11u?t.cursor+0x30u:t.tails[i]))return false;
 return true;
}
inline bool nativeCardDimZeroDisplayOwner(const NativeTitleCardDimZero& t,std::span<const uint8_t> r,uint32_t obj,bool active)noexcept{
 if(r.size()!=0x2000000u||obj<0x10000u||(obj&3u)||obj>r.size()-0x1a0u||nativeCardDimWord(r,obj+0x120u)!=0x53e148u)return false;
 constexpr uint32_t first[]{0u,3u,7u,10u,12u,13u},source[]{0x184u,0x18cu,0x188u,0x194u,0x190u,0x198u},assigned[]{0x16cu,0x174u,0x170u,0x17cu,0x178u,0x180u};
 for(unsigned i=0;i<6;++i)if(nativeCardDimWord(r,obj+source[i])!=t.root+first[i]*16u||(active&&nativeCardDimWord(r,obj+assigned[i])!=t.root+first[i]*16u))return false;
 return true;
}
class NativeTitleCardDimZeroReceipt {
 enum class Phase:uint8_t{Idle,Claimed,Resumed,CardReturned,OuterReturned,DisplayBegun};Phase phase_{Phase::Idle};
 NativeTitleCardDimZero t_{};uint64_t outer_{};uint32_t outerEntrySp_{},outerEntryRa_{},displaySp_{},displayObject_{};
public:
 bool active()const noexcept{return phase_!=Phase::Idle;}const auto& source()const noexcept{return t_;}uint64_t outer()const noexcept{return outer_;}
 bool claim(const NativeTitleCardDimZero& t,uint64_t outer,uint32_t outerSp,uint32_t outerRa)noexcept{
  const bool empty=!t.solidGpu&&!t.retained&&!t.glyphAttempts&&!t.sentinels&&!t.seals&&!t.nativeDirectGroups&&!t.nativeDirectDraws;
  const bool legacy=t.retained&&t.visiblePrior()&&t.seals&&!t.nativeDirectGroups&&!t.nativeDirectDraws;
  const bool native=!t.retained&&t.visiblePrior()&&t.seals&&t.nativeDirectGroups==t.seals&&t.nativeDirectDraws==t.glyphAttempts-t.sentinels;
  const bool closingSolid=t.solidGpu&&t.solidGpu->updateMode==1u&&!t.retained&&!t.glyphAttempts&&!t.sentinels&&!t.seals&&!t.nativeDirectGroups&&!t.nativeDirectDraws;
  if(t.solidGpu&&(!nativeTitleModalSolidGpuPlanValid(*t.solidGpu)||t.solidGpu->frame!=outer||(t.solidGpu->updateMode? !closingSolid:(t.glyphAttempts!=34u||t.sentinels!=4u||t.seals!=2u||(!legacy&&!native)))))return false;
  if(active()||!outer||outerSp<0x10020u||(outerSp&15u)||outerRa!=0x2793b0u||!(empty||legacy||native||closingSolid))return false;t_=t;outer_=outer;outerEntrySp_=outerSp;outerEntryRa_=outerRa;phase_=Phase::Claimed;return true;
 }
 bool resume(std::span<const uint8_t> r,uint64_t outer,uint32_t pc,uint32_t sp,uint32_t ra,uint32_t obj)noexcept{
  if(phase_!=Phase::Claimed||outer!=outer_||!nativeCardDimZeroResumed(t_,r,pc,sp,ra,obj))return false;phase_=Phase::Resumed;return true;
 }
 bool cardReturn(uint64_t outer,uint32_t sp,uint32_t ra)noexcept{
  if(phase_!=Phase::Resumed||outer!=outer_||uint64_t(sp)+0x80u!=t_.cardEntrySp||ra!=t_.cardEntryRa)return false;phase_=Phase::CardReturned;return true;
 }
 bool outerReturn(std::span<const uint8_t> r,uint64_t outer,uint32_t sp,uint32_t ra)noexcept{
  if(phase_!=Phase::CardReturned||outer!=outer_||uint64_t(sp)+0x20u!=outerEntrySp_||ra!=outerEntryRa_||!nativeCardDimZeroArenaUnchanged(t_,r)||!nativeCardDimZeroContext(r))return false;phase_=Phase::OuterReturned;return true;
 }
 bool displayBegin(std::span<const uint8_t> r,uint32_t sp,uint32_t ra,uint32_t obj)noexcept{
  if(phase_!=Phase::OuterReturned||sp<0x10020u||sp>=r.size()||(sp&15u)||ra!=0x27f288u||!nativeCardDimZeroDisplayArena(t_,r)||!nativeCardDimZeroDisplayOwner(t_,r,obj,false))return false;displaySp_=sp;displayObject_=obj;phase_=Phase::DisplayBegun;return true;
 }
 bool displayEnd(std::span<const uint8_t> r,uint32_t sp,uint32_t ra)noexcept{
  if(phase_!=Phase::DisplayBegun||uint64_t(sp)+16u!=displaySp_||ra!=0x27f288u||!nativeCardDimZeroDisplayArena(t_,r)||!nativeCardDimZeroDisplayOwner(t_,r,displayObject_,true))return false;
  phase_=Phase::Idle;return true;
 }
};
}

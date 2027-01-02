#pragma once
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <cstdio>
#include <cstdlib>
#include "native_display_authored_environment.h"
namespace drakengard {
// Original card callback 2EE190, dim leaf 2E8874. This narrow first-source
// transaction owns NO guest packet, allocation or builder writes.
struct NativeTitleCardDimDirect {
 uint32_t root{},cursor{},sp{},ra{},call{},owner{},alpha{};
 bool operator==(const NativeTitleCardDimDirect&)const=default;
};
inline uint32_t nativeCardDimWord(std::span<const uint8_t> r,uint32_t a)noexcept{uint32_t x{};std::memcpy(&x,r.data()+a,4);return x;}
inline bool nativeCardDimPristine(std::span<const uint8_t> r,uint32_t root,uint32_t cursor)noexcept{
 if(r.size()!=0x2000000u||root<0x10000u||(root&15)||root>r.size()-164u*16u||cursor!=root+164u*16u||nativeCardDimWord(r,0x4f9250u)!=root||nativeCardDimWord(r,0x4f9254u)!=cursor)return false;
 for(uint32_t i=0;i<164u;++i)if(nativeCardDimWord(r,0x4f9258u+i*4u)!=root+i*16u)return false;
 return true;
}
inline bool nativeCardDimDiagnosticRequested()noexcept{static const bool on=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_TITLE_CARD_DIM_DIRECT");return v&&v[0]=='1'&&!v[1];}();return on;}
inline void nativeCardDimPreflightDiagnostic(std::span<const uint8_t> r,std::span<const uint32_t,32> g,uint32_t call,uint32_t owner,uint32_t entrySp,uint32_t entryRa)noexcept{
 if(r.size()!=0x2000000u){std::fprintf(stderr,"[native-title-card-dim-diagnostic] stage=preflight ram=invalid size=%zu\n",r.size());return;}
 const bool spOk=g[29]>=0x10000u&&!(g[29]&15u)&&g[29]<=r.size()-0x80u;
 const bool ownerOk=owner==0x50c740u;
 const auto alpha=spOk?nativeCardDimWord(r,g[29]):UINT32_MAX,saved=spOk?nativeCardDimWord(r,g[29]+0x78u):UINT32_MAX;
 const auto mode=ownerOk?nativeCardDimWord(r,owner+0x130u):UINT32_MAX,objectAlpha=ownerOk?nativeCardDimWord(r,owner+0x134u):UINT32_MAX,action=ownerOk?nativeCardDimWord(r,owner+0x154u):UINT32_MAX;
 const auto root=nativeCardDimWord(r,0x4f9250u),cursor=nativeCardDimWord(r,0x4f9254u);
 uint32_t mismatch=UINT32_MAX,got=0,want=0;
 if(root>=0x10000u&&!(root&15u)&&root<=r.size()-164u*16u)for(uint32_t i=0;i<164u;++i){const auto t=nativeCardDimWord(r,0x4f9258u+i*4u);if(t!=root+i*16u){mismatch=i;got=t;want=root+i*16u;break;}}
 if(auto env=readNativeEnvAuthoredState(r,0x4f57d0u)){const auto& g=env->drawGlobal;const auto& c=env->draw1;std::fprintf(stderr,"[native-title-card-dim-diagnostic] stage=authored_env draw=%ux%u global_pabe=%u dither=%u clamp=%u prim_attrs=%u scan=%u context=%u target_color=%u target_depth=%u fb_format=%u z_format=%u fb_mask=%x z_write_off=%u test=%u,%u,%u,%u depth=%u,%u\n",env->drawWidth,env->drawHeight,unsigned(g.perPixelBlend),unsigned(g.dither),unsigned(g.clampColor),unsigned(g.usePrimitiveAttrs),unsigned(g.scanMask),c.context,c.target.colorBase,c.target.depthBase,unsigned(c.target.colorFormat),unsigned(c.target.depthFormat),c.target.colorWriteMask,unsigned(c.target.depthWriteDisabled),unsigned(c.test.alphaTest),unsigned(c.test.alphaCompare),unsigned(c.test.alphaFail),unsigned(c.test.destAlphaTest),unsigned(c.test.depthTest),unsigned(c.test.depthCompare));}
 else std::fprintf(stderr,"[native-title-card-dim-diagnostic] stage=authored_env unavailable=1\n");
 const bool stack=ownerOk&&g[23]==owner&&entryRa&&spOk&&uint64_t(g[29])+0x80u==entrySp&&saved==entryRa;
 const bool args=(call==0x2eeb70u||call==0x2eeba0u)&&g[31]==call+8u&&g[4]==155u&&!g[5]&&!g[6]&&g[7]==640u&&g[8]==480u&&g[9]==8u&&g[10]==8u&&g[11]==8u;
 const bool authored=alpha&&alpha<=128u&&alpha==g[12]&&alpha==objectAlpha&&action!=5u&&(call==0x2eeb70u)==(mode==1u);
 std::fprintf(stderr,"[native-title-card-dim-diagnostic] stage=preflight stack_ok=%u args_ok=%u authored_ok=%u pristine=%u call=%x ra=%x s7=%x owner=%x sp=%x entry_sp=%x entry_ra=%x saved_ra=%x a0=%u a1=%u a2=%u a3=%u t0=%u t1=%u t2=%u t3=%u t4=%u stack_alpha=%u object_alpha=%u mode=%u action=%u root=%x cursor=%x expected_cursor=%x slot155=%x mismatch_idx=%u mismatch_got=%x mismatch_expected=%x\n",unsigned(stack),unsigned(args),unsigned(authored),unsigned(nativeCardDimPristine(r,root,cursor)),call,g[31],g[23],owner,g[29],entrySp,entryRa,saved,g[4],g[5],g[6],g[7],g[8],g[9],g[10],g[11],g[12],alpha,objectAlpha,mode,action,root,cursor,root+164u*16u,nativeCardDimWord(r,0x4f94c4u),mismatch,got,want);
}
inline std::optional<NativeTitleCardDimDirect> nativeCardDimDirectPreflight(std::span<const uint8_t> r,std::span<const uint32_t,32> g,uint32_t call,uint32_t owner,uint32_t cardEntrySp,uint32_t cardEntryRa)noexcept{
 if(r.size()!=0x2000000u||owner!=0x50c740u||g[23]!=owner||cardEntryRa==0||g[29]<0x10000u||(g[29]&15u)||g[29]>r.size()-0x80u||uint64_t(g[29])+0x80u!=cardEntrySp||nativeCardDimWord(r,g[29]+0x78u)!=cardEntryRa)return {};
 if((call!=0x2eeb70u&&call!=0x2eeba0u)||g[31]!=call+8u||g[4]!=155u||g[5]||g[6]||g[7]!=640u||g[8]!=480u||g[9]!=8u||g[10]!=8u||g[11]!=8u)return {};
 const auto a=nativeCardDimWord(r,g[29]);const auto mode=nativeCardDimWord(r,owner+0x130u);if(!a||a>128u||a!=g[12]||a!=nativeCardDimWord(r,owner+0x134u)||nativeCardDimWord(r,owner+0x154u)==5u||(call==0x2eeb70u)!=(mode==1u))return {};
 const auto root=nativeCardDimWord(r,0x4f9250u),cursor=nativeCardDimWord(r,0x4f9254u);if(!nativeCardDimPristine(r,root,cursor))return {};
 return NativeTitleCardDimDirect{root,cursor,g[29],g[31],call,owner,a};
}
inline bool nativeCardDimDirectResumed(const NativeTitleCardDimDirect& t,std::span<const uint8_t> r,uint32_t pc,uint32_t sp,uint32_t ra,uint32_t owner)noexcept{
 return pc==t.ra&&ra==t.ra&&sp==t.sp&&owner==t.owner&&nativeCardDimPristine(r,t.root,t.cursor)&&nativeCardDimWord(r,sp)==t.alpha;
}
}

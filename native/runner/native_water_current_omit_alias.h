#pragma once
// Private conservative alias classifier for an isolated water omission.
// It cannot authorize omitting any draw. Existing actual permission required.
#include "native_water_current_omit_producer.h"
#include "native_gs_suppression_dryrun.h"
namespace drakengard::water_current_omit_private {
enum class AliasResult:uint8_t { Disjoint,ExactDirect,ExistingExactFinalCopy,RejectUnknown };
inline bool touches(const NativeScratchBlocks& stale,const NativeScratchFootprint& f)noexcept{return !f.exact||(stale&f.blocks).any();}
inline AliasResult waterAliasDraw(const NativeScratchBlocks& staleWater,const GSPrimitiveBatch& b,
 NativeGsAuditDraw classification,bool existingMainOrCopyPermission,bool currentDirectOwner)noexcept {
 if(!staleWater.any())return AliasResult::Disjoint;
 const auto& c=b.state.context;const auto& t=c.tex0;
 if(c.scissor.x1<c.scissor.x0||c.scissor.y1<c.scissor.y0)return AliasResult::RejectUnknown;
 const unsigned x=c.scissor.x0,y=c.scissor.y0,w=c.scissor.x1-x+1,h=c.scissor.y1-y+1;
 const bool color=touches(staleWater,nativeScratchBlocks(c.frame.fbp*32,c.frame.fbw,c.frame.psm,x,y,w,h));
 const bool zreads=((c.test>>16)&1u)&&((c.test>>17)&3u)>=2u;
 const bool depth=(zreads||!c.zbuf.zmask)&&touches(staleWater,nativeScratchBlocks(c.zbuf.zbp*32,c.frame.fbw,c.zbuf.psm|48u,x,y,w,h));
 bool texture=false,palette=false;
 if(b.state.prim.tme){
  texture=((c.tex1>>2)&7u)!=0||touches(staleWater,nativeScratchBlocks(t.tbp0,t.tbw,t.psm,0,0,b.state.textureWidth,b.state.textureHeight));
  if(t.psm==GS_PSM_T4||t.psm==GS_PSM_T8||t.psm==GS_PSM_T8H||t.psm==GS_PSM_T4HL||t.psm==GS_PSM_T4HH){
   if(t.csm==0)palette=touches(staleWater,nativeScratchBlocks(t.cbp,1,t.cpsm,0,0,16,16));
   else if(t.csm==1)palette=touches(staleWater,nativeScratchBlocks(t.cbp,std::max<unsigned>(b.state.texclut.cbw,1),t.cpsm,unsigned(b.state.texclut.cou)<<4,b.state.texclut.cov,256,1));
   else palette=true;
  }
 }
 if(!color&&!depth&&!texture&&!palette)return AliasResult::Disjoint;
 // Neither a broad main candidate nor a texture ID is sufficient. The
 // resource owner must separately inspect actual same-generation parser token
 // and actual main permit; additionally no output/depth/palette alias.
 if(!color&&!depth&&!palette&&texture&&classification==NativeGsAuditDraw::MainDisplayCandidate&&existingMainOrCopyPermission&&currentDirectOwner&&waterWorldConsumerState(b))return AliasResult::ExactDirect;
 // Existing exact display copy is separately classified by the original
 // suppression audit. The caller must guarantee it actually omits the copy.
 if(!color&&!depth&&!palette&&texture&&classification==NativeGsAuditDraw::FinalCopyCandidate&&existingMainOrCopyPermission)return AliasResult::ExistingExactFinalCopy;
 return AliasResult::RejectUnknown;
}
}



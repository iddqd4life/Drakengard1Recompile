#pragma once
#include "native_display_authored_environment.h"
#include "native_display_field_resolve_cut.h"
#include "native_display_main_clear_cut.h"
#include "native_terrain_range10.h"
#include "native_display_env_ready_audit.h"
#include "gs_capture_trace_mode.h"
namespace drakengard {
inline bool nativeDisplayTypedEnvAuditEnabled()noexcept{
#if defined(DRAKENGARD_HARD_NATIVE_GRAPHICS) && DRAKENGARD_HARD_NATIVE_GRAPHICS
 static const bool e=gsCaptureTraceEnv("DRAKENGARD_NATIVE_DISPLAY_TYPED_ENV_AUDIT");return e&&nativeRenderExclusive();
#else
 return false;
#endif
}
inline void nativeDisplayEnvReadySource(const uint8_t* mem,uint32_t m,uint32_t phase,uint32_t aux,uint32_t channel,uint32_t dmaRoot,uint64_t df)noexcept{
 if(!nativeDisplayEnvReadyAuditEnabled()||!mem||m!=0x4f57d0u||channel!=0x10009000u||dmaRoot!=m)return;
 const auto& src=nativeTerrainRange10Source;const auto& k=src.key;const auto& pub=src.publication;if(!k||!pub||!pub->nativeEnv)return;
 const auto r=nativeRange10Ram(mem);const auto snapshot=readNativeDisplayObjectSnapshot(r,k.object);if(!snapshot)return;
 const auto& rs=nativeFieldResolveCutState;const auto& cs=nativeMainClearState;
 const bool resolves=nativeFieldResolveCutEnabled()&&nativeFieldResolveDescriptor(mem,m)&&rs.retired[0]&&rs.retired[1]&&rs.build;
 const bool clear=nativeMainClearCutEnabled()&&cs.retired&&cs.build&&cs.cached==nativeMainClearDescriptor(mem);
 nativeDisplayEnvReadyAudit.offer(k,pub,*snapshot,df,m,phase,aux,nativePairSource.sealed&&nativePairSource.key==k,resolves,clear,r);
}
inline void nativeDisplayTypedEnvAudit(const uint8_t* mem,uint32_t m,uint32_t phase,uint32_t aux,uint64_t df)noexcept{
 if(!nativeDisplayTypedEnvAuditEnabled()||!mem||m!=0x4f57d0u)return;
 const auto& src=nativeTerrainRange10Source;const auto& k=src.key;const auto& pub=src.publication;if(!k||!pub||pub->frameId!=k.frame||df!=k.frame+1||!pub->coherent())return;
 static uint64_t count{};const uint64_t serial=++count;if(serial>16&&serial%128)return;
 const auto r=nativeRange10Ram(mem);const auto n=readNativeEnvAuthoredState(r,m);const auto snapshot=readNativeDisplayObjectSnapshot(r,k.object);bool active=bool(snapshot)&&snapshot->root==k.root&&snapshot->stage==0&&!snapshot->done;
 if(active)for(size_t i=0;i<nativeDisplayRanges.size();++i)active&=snapshot->activeRoots[i]==k.root+uint32_t(nativeDisplayRanges[i].first)*16u;
 if(!n){std::fprintf(stderr,"[native-display-typed-env-reject] occurrence=%llu frame=%llu source_frame=%llu root=%x object=%x reason=authored-context\n",(unsigned long long)serial,(unsigned long long)df,(unsigned long long)k.frame,k.root,k.object);return;}
 const auto& rs=nativeFieldResolveCutState;const auto& cs=nativeMainClearState;const bool resolve=nativeFieldResolveCutEnabled()&&nativeFieldResolveDescriptor(mem,m)&&rs.retired[0]&&rs.retired[1];const bool clear=nativeMainClearCutEnabled()&&cs.retired&&cs.cached==nativeMainClearDescriptor(mem)&&n->clearEnabled&&n->clearRgba==pub->clearRgba;
 if(pub->nativeEnv){const auto& e=*pub->nativeEnv;const bool matches=nativeFieldEnvMatchesActualDisplay(e,r);std::fprintf(stderr,"[native-display-env-consumer-source] occurrence=%llu frame=%llu source_frame=%llu source_identity=%016llx root=%x object=%x actual_display_match=%u semantic_closed=0 original_queue_retained=1\n",(unsigned long long)serial,(unsigned long long)df,(unsigned long long)e.frame,(unsigned long long)e.sourceIdentity,k.root,k.object,unsigned(matches));}
 const unsigned diag=unsigned(gsOrderedGeometryEnabled())|unsigned(gsBlurBackendReceiptEnabled())<<1|unsigned(gsBlurSourceTraceEnabled())<<2|unsigned(gsWaterPhysicalTraceEnabled())<<3|unsigned(gsTitleReceiptTraceEnabled())<<4|unsigned(hardNativeIngressProvenanceEnabled())<<5;
 std::fprintf(stderr,"[native-display-typed-env] occurrence=%llu frame=%llu source_frame=%llu gen=%llu root=%x object=%x phase=%u aux=%u active=%u pair_sealed=%u both_resolves=%u clear_match=%u viewport=%ux%u field_extent=%ux%u rgba=%u,%u,%u,%u diagnostics=%x semantic_closed=0 original_queue_retained=1\n",(unsigned long long)serial,(unsigned long long)df,(unsigned long long)k.frame,(unsigned long long)k.generation,k.root,k.object,phase&1u,aux,unsigned(active),unsigned(nativePairSource.sealed&&nativePairSource.key==k),unsigned(resolve),unsigned(clear),n->drawWidth,n->drawHeight,n->fieldWidth,n->fieldHeight,n->clearRgba[0],n->clearRgba[1],n->clearRgba[2],n->clearRgba[3],diag);
 auto global=[&](const char* scope,const NativeEnvRasterGlobal& g){std::fprintf(stderr,"[native-display-typed-env-global] occurrence=%llu scope=%s ta=%u,%u,%u pabe=%u dither=%u dimx_selector=%u color_clamp=%u prim_attrs=%u scan_mask=%u\n",(unsigned long long)serial,scope,g.textureAlpha.alpha0,g.textureAlpha.alpha1,unsigned(g.textureAlpha.zeroRgbTransparent),unsigned(g.perPixelBlend),unsigned(g.dither),g.authoredMatrixSelector,unsigned(g.clampColor),unsigned(g.usePrimitiveAttrs),g.scanMask);};
 auto context=[&](const char* scope,const NativeEnvContext& c){auto t=c.test;auto f=c.target;auto b=c.blend;auto s=c.sampler;auto v=c.clip;std::fprintf(stderr,"[native-display-typed-env-context] occurrence=%llu scope=%s context=%u force_alpha_high=%u test=%u,%u,%u,%u,%u,%u,%u,%u target=%u,%u,%u,%u,%u,%08x,%u clip=%u,%u,%u,%u,%u,%u blend=%u,%u,%u,%u,%u sampler=%u,%u,%u,%u,%u,%u\n",(unsigned long long)serial,scope,c.context,unsigned(c.forceAlphaHigh),unsigned(t.alphaTest),t.alphaCompare,t.alphaReference,t.alphaFail,unsigned(t.destAlphaTest),unsigned(t.destAlphaHigh),unsigned(t.depthTest),t.depthCompare,f.colorBase,f.depthBase,f.rowBlocks,f.colorFormat,f.depthFormat,f.colorWriteMask,unsigned(f.depthWriteDisabled),v.x0,v.x1,v.y0,v.y1,v.originXq4,v.originYq4,b.sourceA,b.sourceB,b.sourceFactor,b.sourceD,b.fixedAlpha,s.uMode,s.vMode,s.uMin,s.uMax,s.vMin,s.vMax);};
 global("resolve",n->resolveGlobal);global("draw",n->drawGlobal);context("resolve",n->resolve);context("draw0",n->draw0);context("draw1",n->draw1);
}
}

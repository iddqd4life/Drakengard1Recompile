#pragma once
#include "native_display_authored_environment.h"
#include "native_scene_mode.h"
#include "gs_capture_trace_mode.h"
namespace drakengard {
// This is an actual host rendering input for the exact neutral field domain.
// Derive from original CPU source descriptors, not cached environment packets.
// This deliberately does not authorize removal of legacy DMA/GS state writes.
struct NativeFieldEnvPlan {
 uint64_t frame{},sourceIdentity{};uint32_t width{},height{},originXq4{},originYq4{};std::array<uint8_t,4> clearRgba{};float depthClear{};
 bool operator==(const NativeFieldEnvPlan&)const=default;
 explicit operator bool()const noexcept{return frame&&sourceIdentity&&width==640&&height==480&&originXq4==27648&&originYq4==28928&&clearRgba[3]==128&&depthClear==1.f;}
};
// Hard-exclusive frontend intentionally bypasses legacy vertex/batch state,
// old presentation latch and raster. State-dependent diagnostic readers are
// incompatible with this neutral native host proof. CPU GS worker env is
// deliberately not a proxy: hard build compiles old queue admission false.
inline bool nativeFieldEnvNoLegacyStateConsumers()noexcept{
#if defined(DRAKENGARD_HARD_NATIVE_GRAPHICS) && DRAKENGARD_HARD_NATIVE_GRAPHICS
 static const bool safe=[](){if(gsOrderedGeometryEnabled()||gsBlurBackendReceiptEnabled()||gsBlurSourceTraceEnabled()||gsWaterPhysicalTraceEnabled()||gsTitleReceiptTraceEnabled()||hardNativeIngressProvenanceEnabled())return false;
  for(const char* key:{"DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SKIP","DRAKENGARD_NATIVE_GS_SUPPRESSION_DRYRUN","DRAKENGARD_GS_METRICS_OUTPUT","DRAKENGARD_GS_FRAGMENT_OUTPUT","DRAKENGARD_GIF_SOURCE_OUTPUT","DRAKENGARD_CAIM_VIF_TRACE","DRAKENGARD_FRAME_OUTPUT","DRAKENGARD_GS_REPLAY_TICK","DRAKENGARD_GS_DISPATCH_SELF_CHECK","DRAKENGARD_GS_GPU_TEST_MODE","DRAKENGARD_GS_GPU_TEST_CYCLE"}){const auto* p=std::getenv(key);if(p&&*p&&std::string_view(p)!="0")return false;}return true;}();return safe&&nativeRenderExclusive();
#else
 return false;
#endif
}
inline bool nativeFieldEnvConsumerEnabled()noexcept{static const bool e=[](){const auto* p=std::getenv("DRAKENGARD_NATIVE_DISPLAY_TYPED_ENV_CONSUMER");return p&&p[0]=='1'&&!p[1];}();return e&&nativeFieldEnvNoLegacyStateConsumers();}
inline bool nativeEnvNeutralGlobal(const NativeEnvRasterGlobal& g)noexcept{return g.textureAlpha.alpha0==0&&g.textureAlpha.alpha1==128&&!g.textureAlpha.zeroRgbTransparent&&!g.perPixelBlend&&!g.dither&&!g.authoredMatrixSelector&&g.clampColor&&g.usePrimitiveAttrs&&!g.scanMask;}
inline std::optional<NativeFieldEnvPlan> readNativeFieldEnvPlan(std::span<const uint8_t> r,uint64_t frame,const char** reason=nullptr)noexcept{
 if(reason)*reason=nullptr;const auto reject=[&](const char* why)->std::optional<NativeFieldEnvPlan>{if(reason)*reason=why;return {};};
 if(!frame||r.size()!=0x2000000u)return reject("source-bounds");constexpr uint32_t m=0x4f57d0u;auto w=[&](uint32_t o){return nativeEnvWord(r,m+o);};auto q=[&](uint32_t o){return nativeEnvField(r,m+o);};
 // Original source28B528 constructs draw FRAME/ZBUF/SCISSOR/XYOFFSET/TEST
 // using these raw CPU fields, and source28B2D4 constructs obsolete resolve.
 if(w(0xff4)!=0x28aa28u||w(0x1018)!=0||w(0x101c)!=0||w(0x1020)!=640||w(0x1024)!=256||q(0x1008)!=0x3f80000080808080ull)return reject("resolve-source");
 if(w(0x1038)!=80||w(0x103c)!=0||w(0x1040)!=640||w(0x1044)!=480)return reject("color-target-source");
 if(w(0x1048)!=27648||w(0x104c)!=28928)return reject("origin-source");
 // 127778 passes full PSMZ16S enum 0x3A to 28B010; 28B018 stores
 // it verbatim. Only decoded ZBUF format is low nibble 0xA, not this field.
 if(w(0x1050)!=230||w(0x1054)!=0x3au||w(0x1058)!=0x50000u)return reject("depth-source");
 if(w(0xfe8)!=1)return reject("clear-disabled");
 if(!nativeEnvNeutralGlobal(nativeEnvGlobal(r,m,0x1108))||!nativeEnvNeutralGlobal(nativeEnvGlobal(r,m,0x1190)))return reject("global-source");
 const auto color=q(0xff8);if((color>>32)!=0&&(color>>32)!=0x3f800000u)return reject("clear-q");if(((color>>24)&255)!=128)return reject("clear-alpha");
 // Identity covers exact source fields, not content of old generated packets.
 uint64_t id=14695981039346656037ull;auto mix=[&](uint64_t x){for(unsigned i=0;i<8;++i)id=(id^uint8_t(x>>(8*i)))*1099511628211ull;};
 for(uint32_t o:{0xff4u,0x1018u,0x101cu,0x1020u,0x1024u,0x1038u,0x103cu,0x1040u,0x1044u,0x1048u,0x104cu,0x1050u,0x1054u,0x1058u,0xfe8u})mix(w(o));mix(color);mix(q(0x1008));for(uint32_t b:{0x1108u,0x1190u})for(uint32_t o=0;o<=0x30;o+=8)mix(q(b+o));
 NativeFieldEnvPlan plan{frame,id,w(0x1040),w(0x1044),w(0x1048),w(0x104c),{uint8_t(color),uint8_t(color>>8),uint8_t(color>>16),uint8_t(color>>24)},1.f};if(!plan)return reject("semantic-plan");return plan;
}
inline bool nativeFieldEnvPlanMatchesHost(const NativeFieldEnvPlan& p,uint64_t frame,float x,float y,float width,float height,const std::array<uint8_t,4>& clear)noexcept{return p&&p.frame==frame&&x==float(p.originXq4)/16.f&&y==float(p.originYq4)/16.f&&width==float(p.width)&&height==float(p.height)&&p.clearRgba==clear;}
inline bool nativeEnvContextNeutral(const NativeEnvContext& c,bool draw,uint32_t index)noexcept{
 const auto t=c.test;const auto f=c.target;const auto v=c.clip;const auto b=c.blend;const auto s=c.sampler;
 return c.context==index&&!c.forceAlphaHigh&&!t.alphaTest&&!t.destAlphaTest&&!t.destAlphaHigh&&t.alphaCompare==0&&t.alphaReference==0&&t.alphaFail==0&&t.depthTest&&t.depthCompare==(draw?2:1)&&f.colorBase==(draw?80:0)&&f.depthBase==(draw?230:0)&&f.rowBlocks==10&&f.colorFormat==0&&f.depthFormat==(draw?10:0)&&f.colorWriteMask==0&&f.depthWriteDisabled!=draw&&v.x0==0&&v.x1==639&&v.y0==0&&v.y1==(draw?479:255)&&v.originXq4==(draw?27648:0)&&v.originYq4==(draw?28928:0)&&b.sourceA==0&&b.sourceB==1&&b.sourceFactor==0&&b.sourceD==1&&b.fixedAlpha==0&&s.uMode==0&&s.vMode==0&&s.uMin==0&&s.uMax==0&&s.vMin==0&&s.vMax==0;
}
inline bool nativeFieldEnvMatchesActualDisplay(const NativeFieldEnvPlan& p,std::span<const uint8_t> ram)noexcept{
 const auto source=readNativeFieldEnvPlan(ram,p.frame);const auto a=readNativeEnvAuthoredState(ram,0x4f57d0u);return source&&*source==p&&a&&a->clearEnabled&&a->clearRgba==p.clearRgba&&a->drawWidth==p.width&&a->drawHeight==p.height&&a->fieldWidth==640&&a->fieldHeight==256&&nativeEnvNeutralGlobal(a->resolveGlobal)&&nativeEnvNeutralGlobal(a->drawGlobal)&&nativeEnvContextNeutral(a->resolve,false,0)&&nativeEnvContextNeutral(a->draw0,true,0)&&nativeEnvContextNeutral(a->draw1,true,1);
}
}

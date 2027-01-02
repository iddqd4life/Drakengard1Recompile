#pragma once
// Independent GL target; original GS execution/presentation remains unchanged.
#include "native_title_live_capture.h"
#include "native_model_pass.h"
#include "native_boot_env_renderer_target.h"
#include "native_title_modal_glyph_gpu.h"
#include "native_title_modal_solid_gpu.h"
#ifdef _WIN32
#define DRAKENGARD_TITLE_GL_CALL __stdcall
#else
#define DRAKENGARD_TITLE_GL_CALL
#endif
namespace drakengard {
struct NativeTitlePreviewTexture {uint32_t texture{};std::shared_ptr<const NativeTitleLiveFrame> frame;uint64_t bootEnvEpoch{};bool bootEnvBlocked{};uint32_t directGlyphs{},directGlyphGroups{};bool directSolid{};};
inline bool nativeTitlePresentEnabled()noexcept{static const bool on=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_TITLE_PRESENT");return v&&v[0]=='1'&&v[1]=='\0';}();return nativeTitlePreviewEnabled()&&on;}
// Caller owns raster GL context; no field renderer state reused. Clear masks
// and scissor are explicitly restored; NativeHudSceneRenderer restores draw state.
struct NativeTitlePreviewPass {native_model_pass_detail::State pass;NativeBootEnvPassLease bootLease;NativeTitleCardDimGpuRenderer dimRenderer;NativeTitleModalGlyphGpuRenderer glyphRenderer;NativeTitleModalSolidGpuRenderer solidRenderer;std::array<uint32_t,3> glyphSourceTarget{};bool solidSourcePrepared{},renderedDirectSolid{};uint32_t renderedDirectGlyphs{},renderedDirectGroups{};uint64_t renderedCycle{},rejectedCycle{};bool saved{},loadSaved{};};
inline NativeTitlePreviewPass& nativeTitlePreviewPass(){static NativeTitlePreviewPass p;return p;}
inline void disableNativeTitleModalGlyphPreflight()noexcept{native_title_modal_solid_detail::rasterReady.store(false,std::memory_order_release);native_title_modal_glyph_detail::rasterReady.store(false,std::memory_order_release);}
inline bool provisionNativeTitleModalGlyphOnRaster()noexcept{
 using namespace native_model_pass_detail;
 if(!nativeTitleModalGlyphSourceRequested()||nativeTitleModalGlyphBootConflict()||!nativeTitlePreviewEnabled()||!nativeRenderExclusive()||!hardNativeStrictEnabled())return false;
 auto& p=nativeTitlePreviewPass();auto& pass=p.pass;
 try{
  // This is the retained actual title renderer target. It is not a test FBO,
  // cannot be borrowed by field/loading, and never published before a real frame.
  if(p.renderedCycle||pass.texture||pass.framebuffer||pass.depth)return false;
  createTarget(pass);std::string err;
  if(!p.glyphRenderer.provision(pass.framebuffer,pass.texture,pass.depth,&err)){std::fprintf(stderr,"[native-title-card-text-gpu-preflight] rejected detail=%s\n",err.c_str());p.glyphRenderer.shutdown();release(pass);return false;}
  p.glyphSourceTarget={pass.framebuffer,pass.texture,pass.depth};
  if(nativeTitleModalSolidSourceRequested()){
    p.solidSourcePrepared=p.solidRenderer.provision(pass.framebuffer,pass.texture,pass.depth,&err);
    if(!p.solidSourcePrepared){std::fprintf(stderr,"[native-title-card-solid-gpu-preflight] rejected detail=%s\n",err.c_str());p.solidRenderer.shutdown();}
  }return true;
 }catch(const std::exception& e){std::fprintf(stderr,"[native-title-card-text-gpu-preflight] error=%s\n",e.what());p.glyphRenderer.shutdown();p.solidRenderer.shutdown();if(pass.texture)release(pass);return false;}
}
inline bool enableNativeTitleModalGlyphPreflightOnRaster()noexcept{
 const auto& p=nativeTitlePreviewPass();
 if(!nativeTitleModalGlyphSourceRequested()||nativeTitleModalGlyphBootConflict()||!p.pass.texture||p.glyphSourceTarget!=std::array<uint32_t,3>{p.pass.framebuffer,p.pass.texture,p.pass.depth})return false;
 native_title_modal_glyph_detail::rasterReady.store(true,std::memory_order_release);
 std::fprintf(stderr,"[native-title-card-text-gpu-preflight] ready=1 retained=1 owner=raster_worker fbo=%u color=%u depth=%u\n",p.pass.framebuffer,p.pass.texture,p.pass.depth);
 if(nativeTitleModalSolidSourceRequested()&&p.solidSourcePrepared){
    native_title_modal_solid_detail::rasterReady.store(true,std::memory_order_release);
    std::fprintf(stderr,"[native-title-card-solid-gpu-preflight] ready=1 retained=1 owner=raster_worker fbo=%u color=%u depth=%u\n",p.pass.framebuffer,p.pass.texture,p.pass.depth);
 }return true;
}
inline void releaseNativeTitlePreviewTexture(bool priorConsumerOrdered){auto& p=nativeTitlePreviewPass();disableNativeTitleModalGlyphPreflight();p.dimRenderer.shutdown();p.glyphRenderer.shutdown();p.solidRenderer.shutdown();if(p.pass.texture){if(!p.bootLease.shutdown(p.pass,priorConsumerOrdered)){hardNativeMarkFatal("boot-title-release-unordered");return;}native_model_pass_detail::release(p.pass);}p.glyphSourceTarget={};p.renderedDirectGlyphs=p.renderedDirectGroups=0;p.solidSourcePrepared=p.renderedDirectSolid=false;p.renderedCycle=p.rejectedCycle=0;p.saved=p.loadSaved=false;}
inline void closeNativeTitleModalGlyphPreflightOnRaster()noexcept{
 disableNativeTitleModalGlyphPreflight();auto& p=nativeTitlePreviewPass();
 // If no frame ever used the retained target, there cannot be a window
 // consumer. Once used, the existing fenced title-release path owns teardown.
 if(!p.renderedCycle&&p.glyphSourceTarget[1])try{releaseNativeTitlePreviewTexture(true);}catch(...){hardNativeMarkFatal("title-card-text-preflight-release");}
}
inline NativeTitlePreviewTexture renderNativeTitlePreviewTexture(bool priorConsumerOrdered){using namespace native_model_pass_detail;if(!nativeTitlePreviewEnabled())return {};auto f=nativeTitleLiveMailbox.latest();if(!f||!f->ui)return {};
 auto& state=nativeTitlePreviewPass();auto& pass=state.pass;auto& renderedCycle=state.renderedCycle;auto& rejectedCycle=state.rejectedCycle;auto& saved=state.saved;
 const bool directGlyphs=f->ui->modal&&!f->ui->modal->directGlyphRanges.empty();
 const bool directSolid=f->ui->modal&&bool(f->ui->modal->solidGpu);
 const bool directFormatter=directGlyphs&&f->ui->modal->directGlyphRanges.front().kind==NativeTitleModalGlyphKind::DirectCardFormattedText;
 const auto reject=[&]{return NativeTitlePreviewTexture{0,{},0,bool(f->bootEnv)||directGlyphs||directSolid||nativeBootTextJointRequested()};};
 const auto rejectDirect=[&](const char* reason){if(directGlyphs||directSolid)hardNativeMarkFatal(reason);return reject();};
 if(nativeBootTextJointRequested()&&(f->bootEnv||!nativeTitleModalGlyphSourceGpuReady()||!pass.texture||state.glyphSourceTarget!=std::array<uint32_t,3>{pass.framebuffer,pass.texture,pass.depth}||!state.bootLease.matchesRendered(pass,{}))){disableNativeTitleModalGlyphPreflight();hardNativeMarkFatal("boot-text-joint-title-target-conflict");return reject();}
 if(f->source.cycle==rejectedCycle)return reject();
 try{if(f->source.cycle!=renderedCycle){
  if((directGlyphs||directSolid)&&(!nativeTitleModalGlyphSourceGpuReady()||f->bootEnv||!priorConsumerOrdered||state.glyphSourceTarget!=std::array<uint32_t,3>{pass.framebuffer,pass.texture,pass.depth}||!pass.texture))return rejectDirect("title-card-source-raster-target");
  if(directSolid&&!nativeTitleModalSolidSourceGpuReady())return rejectDirect("title-card-solid-raster-target");
  if(directFormatter&&(!directSolid||!nativeTitleModalGlyphFormatterRequested()||!nativeTitleModalSolidSourceGpuReady()))return rejectDirect("title-card-formatter-raster-owner");
  if(!state.bootLease.bind(pass,f->bootEnv,NativeBootEnvDrawable::Title,priorConsumerOrdered))return rejectDirect("title-card-text-raster-lease");if(!pass.texture)createTarget(pass);GlState restore;const auto& gl=glApi();
  using GetBoolean=void (DRAKENGARD_TITLE_GL_CALL*)(Enum,unsigned char*);using IsEnabled=unsigned char (DRAKENGARD_TITLE_GL_CALL*)(Enum);using Toggle=void (DRAKENGARD_TITLE_GL_CALL*)(Enum);using ColorMask=void (DRAKENGARD_TITLE_GL_CALL*)(unsigned char,unsigned char,unsigned char,unsigned char);using DepthMask=void (DRAKENGARD_TITLE_GL_CALL*)(unsigned char);
  auto get=load<GetBoolean>("glGetBooleanv");auto enabled=load<IsEnabled>("glIsEnabled");auto enable=load<Toggle>("glEnable");auto disable=load<Toggle>("glDisable");auto cm=load<ColorMask>("glColorMask");auto dm=load<DepthMask>("glDepthMask");
  const auto clear=[&](const std::array<uint8_t,4>& bytes,float depth,int w,int h){if(w!=640||h!=480)return false;if(f->bootEnv){gl.bindFramebuffer(kFramebuffer,pass.framebuffer);return state.bootLease.consumeClear(pass,*f->bootEnv,bytes,depth,w,h);}unsigned char colors[4]{},d{};get(0x0c23,colors);get(0x0b72,&d);const auto scissor=enabled(0x0c11);gl.bindFramebuffer(kFramebuffer,pass.framebuffer);disable(0x0c11);cm(1,1,1,1);dm(1);const float rgba[4]{bytes[0]/255.f,bytes[1]/255.f,bytes[2]/255.f,bytes[3]/255.f};gl.clearBufferfv(kColor,0,rgba);gl.clearBufferfv(kDepth,0,&depth);cm(colors[0],colors[1],colors[2],colors[3]);dm(d);if(scissor)enable(0x0c11);return true;};
  std::string err;NativeHudSceneDrawResult hr{};size_t modalSolids=0;uint32_t expectedGlyphs=0,drawnDirectGlyphs=0,drawnDirectGroups=0;bool drawnDirectSolid=false;
  std::vector<NativeTitleModalGlyphBatchSpan> modalBatches;
  if(directGlyphs){const auto& m=*f->ui->modal;
    if(!coherentNativeTitleModalFrame(m,f->ui->frameId)||!m.composed)return rejectDirect("title-card-text-raster-source-shape");
    const auto batches=nativeTitleModalGlyphBatchSpans(*m.composed,m.directGlyphRanges);if(!batches||batches->empty())return rejectDirect("title-card-text-raster-order");
    modalBatches=*batches;
    for(const auto& batch:modalBatches){expectedGlyphs+=batch.count;
      if(!state.glyphRenderer.prepare(*m.composed,std::span<const NativeTitleModalGlyphRange>(m.directGlyphRanges).subspan(batch.rangeFirst,batch.rangeCount),pass.framebuffer,pass.texture,pass.depth,&err)){
        std::fprintf(stderr,"[native-title-card-text-gpu-reject] frame=%llu detail=%s\n",(unsigned long long)m.frameId,err.c_str());return rejectDirect("title-card-text-raster-preflight");
      }
    }
  }
  if(directSolid){const auto& m=*f->ui->modal;
    if(!coherentNativeTitleModalFrame(m,f->ui->frameId)||!m.composed||!state.solidRenderer.prepare(*m.solidGpu,m.frameId,pass.framebuffer,pass.texture,pass.depth,&err)){
      std::fprintf(stderr,"[native-title-card-solid-gpu-reject] frame=%llu detail=%s\n",(unsigned long long)m.frameId,err.c_str());return rejectDirect("title-card-solid-raster-preflight");
    }
  }
  const auto draw=[&](const NativeHudSceneFrame& hud,int w,int h){
    if(!f->ui->modal){hr=pass.hudRenderer.draw(hud,pass.framebuffer,w,h,640,480,&err,true);return hr.complete&&!hr.failed&&hr.drawn==hud.draws.size();}
    const auto& m=*f->ui->modal;const size_t footer=f->ui->footerStartDraw;
    // Source slots 154/155 (title body), 158 (dialog rectangle), 159/161
    // (dialog text and footer icons), 163 (original title footer).
    hr=pass.hudRenderer.drawRange(hud,0,footer,pass.framebuffer,w,h,640,480,&err,false,nullptr,true);
    if(!hr.complete||hr.failed||hr.drawn!=footer)return false;
    modalSolids=m.solidDraws;
    const auto& composed=*m.composed;
    const auto drawModalRange=[&](size_t first,size_t count){
      if(first>composed.draws.size()||count>composed.draws.size()-first)return false;
      const size_t end=first+count;size_t cursor=first;
      const auto generic=[&](size_t from,size_t n){const auto r=pass.hudRenderer.drawRange(composed,from,n,pass.framebuffer,w,h,640,480,&err,false,nullptr,false);return r.complete&&!r.failed&&r.drawn==n;};
      for(const auto& batch:modalBatches){const size_t begin=batch.first,last=begin+batch.count;
        if(last<=first||begin>=end)continue;
        if(begin<cursor||last>end||!generic(cursor,begin-cursor))return false;
        const auto ranges=std::span<const NativeTitleModalGlyphRange>(m.directGlyphRanges).subspan(batch.rangeFirst,batch.rangeCount);
        if(!state.glyphRenderer.draw(composed,ranges,pass.framebuffer,pass.texture,pass.depth,&err))return false;
        drawnDirectGlyphs+=batch.count;drawnDirectGroups+=uint32_t(batch.rangeCount);cursor=last;
      }
      return generic(cursor,end-cursor);
    };
    // Distinct immutable markers preserve source order. Never submit the
    // direct solid/positive dim as an ordinary synthetic texture rectangle.
    size_t cursor=0;bool dimDrawn=false;
    for(size_t i=0;i<composed.draws.size();++i){const auto& d=composed.draws[i];
      const bool dim=d.sourceFunction==0x2e8874u;
      const bool solid=d.sourceFunction==0x2c1624u&&!d.archive;
      if(!dim&&!solid)continue;
      if(!drawModalRange(cursor,i-cursor))return false;
      if(dim){
        if(dimDrawn||!m.cardDimGpu||!nativeTitleCardDimMarkerMatches(d,*m.cardDimGpu)||!state.dimRenderer.draw(*m.cardDimGpu,m.frameId,pass.framebuffer,pass.texture,pass.depth,&err))return false;
        dimDrawn=true;static unsigned n{};if(n++<16||n%120==0)std::fprintf(stderr,"[native-title-card-dim-gpu] frame=%llu source=%x caller=%x slot=155 alpha=%u exact_integer_rgb=1 preserve_dest_alpha=1 preserve_depth=1\n",(unsigned long long)m.frameId,0x2e8874u,m.cardDimGpu->caller,m.cardDimGpu->alpha);
      }else{
        if(drawnDirectSolid||!m.solidGpu||d.ordinal!=i||!nativeTitleModalSolidMarkerMatches(d,*m.solidGpu)||!state.solidRenderer.draw(*m.solidGpu,m.frameId,pass.framebuffer,pass.texture,pass.depth,&err))return false;
        drawnDirectSolid=true;
      }
      cursor=i+1;
    }
    if(!drawModalRange(cursor,composed.draws.size()-cursor)||dimDrawn!=bool(m.cardDimGpu)||drawnDirectSolid!=bool(m.solidGpu))return false;
    if(drawnDirectGlyphs!=expectedGlyphs||drawnDirectGroups!=m.directGlyphRanges.size())return false;
    const auto tail=pass.hudRenderer.drawRange(hud,footer,hud.draws.size()-footer,pass.framebuffer,w,h,640,480,&err,false,nullptr,true);
    hr.drawn+=tail.drawn;hr.diagnosticTitleLinear+=tail.diagnosticTitleLinear;hr.diagnosticGlyphLinear+=tail.diagnosticGlyphLinear;
    return tail.complete&&!tail.failed&&hr.drawn==hud.draws.size();
  };if(f->ui->modal&&f->ui->modal->cardDimGpu&&!state.dimRenderer.prepare(*f->ui->modal->cardDimGpu,f->ui->frameId,pass.framebuffer,pass.texture,pass.depth,&err)){rejectedCycle=f->source.cycle;std::fprintf(stderr,"[native-title-card-dim-gpu-reject] frame=%llu detail=%s\n",(unsigned long long)f->ui->frameId,err.c_str());return rejectDirect("title-card-text-raster-dim");}
  const auto r=presentNativeTitlePreview(*f->ui,f->ui->frameId,clear,draw);if(!r.submitted){rejectedCycle=f->source.cycle;std::fprintf(stderr,"[native-title-preview] reject cycle=%llu detail=%s\n",(unsigned long long)rejectedCycle,err.c_str());return rejectDirect("title-card-text-raster-submit");}
  state.renderedDirectGlyphs=drawnDirectGlyphs;state.renderedDirectGroups=drawnDirectGroups;state.renderedDirectSolid=drawnDirectSolid;
  if(directSolid){const auto& p=*f->ui->modal->solidGpu;std::fprintf(stderr,"[native-title-card-solid-gpu] frame=%llu cycle=%llu color=%u source=2c1624 caller=%x slot=158 source_primitives=%u native_dispatches=%u terminal_return=%u exact_target=1 raw_y_bits=%08x,%08x integer_rgb=1 preserve_alpha=1 preserve_depth=1 old_packets=0\n",(unsigned long long)p.frame,(unsigned long long)f->source.cycle,pass.texture,p.caller,p.mode1>=2&&p.mode2==0?4u:2u,p.terminalReturn?0u:1u,p.terminalReturn,p.yBits,p.innerYBits);}
  if(directGlyphs){std::fprintf(stderr,directFormatter?"[native-title-card-formatter-gpu] frame=%llu cycle=%llu color=%u groups=%u glyphs=%u exact_target=1 integer_rgb_alpha=1 native_depth_write=1 rational_bilerp=1 old_packets=0\n":"[native-title-card-text-gpu] frame=%llu cycle=%llu color=%u groups=%u glyphs=%u exact_target=1 integer_rgb_alpha=1 native_depth_write=1 rational_bilerp=1 old_packets=0\n",(unsigned long long)f->ui->frameId,(unsigned long long)f->source.cycle,pass.texture,drawnDirectGroups,drawnDirectGlyphs);}
  if(f->ui->modal){const auto& m=*f->ui->modal;static unsigned md=0;static std::array<uint32_t,7> previous{UINT32_MAX};const std::array<uint32_t,7> current{m.selection,m.dialogType,m.dialogMode,m.cardAction,uint32_t(m.sprites),uint32_t(m.glyphAttempts-m.sentinels),uint32_t(modalSolids)};const bool changed=current!=previous;previous=current;if(md++<8||changed||md%30==0)std::fprintf(stderr,"[native-title-modal-present] sub=%u frame=%llu sprites=%zu glyphs=%zu solids=%zu seals=%zu modalOnly=%u selection=%u dialogType=%u dialogMode=%u cardAction=%u cardScope=%u\n",unsigned(f->ui->substate),(unsigned long long)m.frameId,m.sprites,m.glyphAttempts-m.sentinels,modalSolids,m.seals,unsigned(f->ui->modalOnly),m.selection,m.dialogType,m.dialogMode,m.cardAction,unsigned(m.cardScope));}
  if(f->ui->substate==10||f->ui->substate==11){static unsigned lc=0;static uint32_t previous=UINT32_MAX;const uint32_t key=uint32_t(f->ui->substate)|(uint32_t(f->ui->pressMode)<<8);const bool changed=key!=previous;previous=key;if(changed||lc++<8||lc%120==0)std::fprintf(stderr,"[native-title-load-confirmation] sub=%u frame=%llu draws=%zu modal=%u mode=%u row=%u sprites=%zu glyph_attempts=%zu sentinels=%zu\n",unsigned(f->ui->substate),(unsigned long long)f->ui->frameId,hr.drawn,unsigned(bool(f->ui->modal)),unsigned(f->ui->pressMode),f->ui->pressRow,f->ui->sprites,f->ui->glyphAttempts,f->ui->sentinels);}
  renderedCycle=f->source.cycle;if(f->bootEnv){const auto epoch=state.bootLease.renderedEpoch(pass,f->bootEnv);if(!epoch){rejectedCycle=f->source.cycle;return reject();}std::fprintf(stderr,"[native-boot-env-target-draw] serial=%llu epoch=%llu domain=title color=%u exact_same_target=1 clear_consumed=1\n",(unsigned long long)f->bootEnv->key.serial,(unsigned long long)epoch,pass.texture);}static uint64_t n=0;if(++n<=4||n%120==0)std::fprintf(stderr,"[native-title-preview] rendered=%llu outer=%llu generation=%llu cycle=%llu draws=%zu diagnostic=1 title_linear=%zu glyph_linear=%zu\n",(unsigned long long)n,(unsigned long long)f->ui->frameId,(unsigned long long)f->source.generation,(unsigned long long)renderedCycle,hr.drawn,hr.diagnosticTitleLinear,hr.diagnosticGlyphLinear);
  if(f->ui->substate==6&&hr.drawn==265){const auto* path=std::getenv("DRAKENGARD_NATIVE_LOAD_SCREENSHOT");if(path&&*path&&!state.loadSaved){std::error_code ec;if(!std::filesystem::exists(path,ec)&&!ec&&captureFieldPpm(pass,path)){state.loadSaved=true;std::fprintf(stderr,"[native-load-preview] screenshot frame=%llu cycle=%llu draws=%zu sprites=8 glyphs=257\n",(unsigned long long)f->ui->frameId,(unsigned long long)renderedCycle,hr.drawn);}}}
  if(!saved&&f->ui->substate==1){const auto* path=std::getenv("DRAKENGARD_NATIVE_TITLE_SCREENSHOT");if(path&&*path){std::error_code ec;if(!std::filesystem::exists(path,ec)&&!ec&&captureFieldPpm(pass,path)){saved=true;std::fprintf(stderr,"[native-title-preview] native-only screenshot cycle=%llu outer=%llu diagnostic=1\n",(unsigned long long)renderedCycle,(unsigned long long)f->ui->frameId);}}}
 }
 const auto epoch=state.bootLease.renderedEpoch(pass,f->bootEnv);if(!state.bootLease.matchesRendered(pass,f->bootEnv))return rejectDirect("title-card-text-raster-rendered-lease");if(!nativeTitleLiveMailbox.isCurrent(f))return reject();return NativeTitlePreviewTexture{pass.texture,std::move(f),epoch,false,state.renderedDirectGlyphs,state.renderedDirectGroups,state.renderedDirectSolid};
 }catch(const std::exception& e){rejectedCycle=f->source.cycle;std::fprintf(stderr,"[native-title-preview] exception=%s\n",e.what());return rejectDirect("title-card-text-raster-exception");}}
} // namespace drakengard

#undef DRAKENGARD_TITLE_GL_CALL

#pragma once
// Independent GL target; original GS execution/presentation remains unchanged.
#include "native_title_live_capture.h"
#include "native_model_pass.h"
#ifdef _WIN32
#define DRAKENGARD_TITLE_GL_CALL __stdcall
#else
#define DRAKENGARD_TITLE_GL_CALL
#endif
namespace drakengard {
struct NativeTitlePreviewTexture {uint32_t texture{};std::shared_ptr<const NativeTitleLiveFrame> frame;};
inline bool nativeTitlePresentEnabled()noexcept{static const bool on=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_TITLE_PRESENT");return v&&v[0]=='1'&&v[1]=='\0';}();return nativeTitlePreviewEnabled()&&on;}
// Caller owns raster GL context; no field renderer state reused. Clear masks
// and scissor are explicitly restored; NativeHudSceneRenderer restores draw state.
struct NativeTitlePreviewPass {native_model_pass_detail::State pass;uint64_t renderedCycle{},rejectedCycle{};bool saved{},loadSaved{};};
inline NativeTitlePreviewPass& nativeTitlePreviewPass(){static NativeTitlePreviewPass p;return p;}
inline void releaseNativeTitlePreviewTexture(){auto& p=nativeTitlePreviewPass();if(p.pass.texture)native_model_pass_detail::release(p.pass);p.renderedCycle=p.rejectedCycle=0;p.saved=p.loadSaved=false;}
inline NativeTitlePreviewTexture renderNativeTitlePreviewTexture(){using namespace native_model_pass_detail;if(!nativeTitlePreviewEnabled())return {};auto f=nativeTitleLiveMailbox.latest();if(!f||!f->ui)return {};
 auto& state=nativeTitlePreviewPass();auto& pass=state.pass;auto& renderedCycle=state.renderedCycle;auto& rejectedCycle=state.rejectedCycle;auto& saved=state.saved;
 if(f->source.cycle==rejectedCycle)return {};
 try{if(f->source.cycle!=renderedCycle){if(!pass.texture)createTarget(pass);GlState restore;const auto& gl=glApi();
  using GetBoolean=void (DRAKENGARD_TITLE_GL_CALL*)(Enum,unsigned char*);using IsEnabled=unsigned char (DRAKENGARD_TITLE_GL_CALL*)(Enum);using Toggle=void (DRAKENGARD_TITLE_GL_CALL*)(Enum);using ColorMask=void (DRAKENGARD_TITLE_GL_CALL*)(unsigned char,unsigned char,unsigned char,unsigned char);using DepthMask=void (DRAKENGARD_TITLE_GL_CALL*)(unsigned char);
  auto get=load<GetBoolean>("glGetBooleanv");auto enabled=load<IsEnabled>("glIsEnabled");auto enable=load<Toggle>("glEnable");auto disable=load<Toggle>("glDisable");auto cm=load<ColorMask>("glColorMask");auto dm=load<DepthMask>("glDepthMask");
  const auto clear=[&](const std::array<uint8_t,4>& bytes,float depth,int w,int h){if(w!=640||h!=480)return false;unsigned char colors[4]{},d{};get(0x0c23,colors);get(0x0b72,&d);const auto scissor=enabled(0x0c11);gl.bindFramebuffer(kFramebuffer,pass.framebuffer);disable(0x0c11);cm(1,1,1,1);dm(1);const float rgba[4]{bytes[0]/255.f,bytes[1]/255.f,bytes[2]/255.f,bytes[3]/255.f};gl.clearBufferfv(kColor,0,rgba);gl.clearBufferfv(kDepth,0,&depth);cm(colors[0],colors[1],colors[2],colors[3]);dm(d);if(scissor)enable(0x0c11);return true;};
  std::string err;NativeHudSceneDrawResult hr{};size_t modalSolids=0;const auto draw=[&](const NativeHudSceneFrame& hud,int w,int h){
    if(!f->ui->modal){hr=pass.hudRenderer.draw(hud,pass.framebuffer,w,h,640,480,&err,true);return hr.complete&&!hr.failed&&hr.drawn==hud.draws.size();}
    const auto& m=*f->ui->modal;const size_t footer=f->ui->footerStartDraw;
    // Source slots 154/155 (title body), 158 (dialog rectangle), 159/161
    // (dialog text and footer icons), 163 (original title footer).
    hr=pass.hudRenderer.drawRange(hud,0,footer,pass.framebuffer,w,h,640,480,&err,false,nullptr,true);
    if(!hr.complete||hr.failed||hr.drawn!=footer)return false;
    modalSolids=m.solidDraws;const auto mr=pass.hudRenderer.draw(*m.composed,pass.framebuffer,w,h,640,480,&err,false);if(!mr.complete||mr.failed)return false;
    const auto tail=pass.hudRenderer.drawRange(hud,footer,hud.draws.size()-footer,pass.framebuffer,w,h,640,480,&err,false,nullptr,true);
    hr.drawn+=tail.drawn;hr.diagnosticTitleLinear+=tail.diagnosticTitleLinear;hr.diagnosticGlyphLinear+=tail.diagnosticGlyphLinear;
    return tail.complete&&!tail.failed&&hr.drawn==hud.draws.size();
  };const auto r=presentNativeTitlePreview(*f->ui,f->ui->frameId,clear,draw);if(!r.submitted){rejectedCycle=f->source.cycle;std::fprintf(stderr,"[native-title-preview] reject cycle=%llu detail=%s\n",(unsigned long long)rejectedCycle,err.c_str());return {};}
  if(f->ui->modal){const auto& m=*f->ui->modal;static unsigned md=0;static std::array<uint32_t,7> previous{UINT32_MAX};const std::array<uint32_t,7> current{m.selection,m.dialogType,m.dialogMode,m.cardAction,uint32_t(m.sprites),uint32_t(m.glyphAttempts-m.sentinels),uint32_t(modalSolids)};const bool changed=current!=previous;previous=current;if(md++<8||changed||md%30==0)std::fprintf(stderr,"[native-title-modal-present] sub=%u frame=%llu sprites=%zu glyphs=%zu solids=%zu seals=%zu modalOnly=%u selection=%u dialogType=%u dialogMode=%u cardAction=%u cardScope=%u\n",unsigned(f->ui->substate),(unsigned long long)m.frameId,m.sprites,m.glyphAttempts-m.sentinels,modalSolids,m.seals,unsigned(f->ui->modalOnly),m.selection,m.dialogType,m.dialogMode,m.cardAction,unsigned(m.cardScope));}
  if(f->ui->substate==10||f->ui->substate==11){static unsigned lc=0;static uint32_t previous=UINT32_MAX;const uint32_t key=uint32_t(f->ui->substate)|(uint32_t(f->ui->pressMode)<<8);const bool changed=key!=previous;previous=key;if(changed||lc++<8||lc%120==0)std::fprintf(stderr,"[native-title-load-confirmation] sub=%u frame=%llu draws=%zu modal=%u mode=%u row=%u sprites=%zu glyph_attempts=%zu sentinels=%zu\n",unsigned(f->ui->substate),(unsigned long long)f->ui->frameId,hr.drawn,unsigned(bool(f->ui->modal)),unsigned(f->ui->pressMode),f->ui->pressRow,f->ui->sprites,f->ui->glyphAttempts,f->ui->sentinels);}
  renderedCycle=f->source.cycle;static uint64_t n=0;if(++n<=4||n%120==0)std::fprintf(stderr,"[native-title-preview] rendered=%llu outer=%llu generation=%llu cycle=%llu draws=%zu diagnostic=1 title_linear=%zu glyph_linear=%zu\n",(unsigned long long)n,(unsigned long long)f->ui->frameId,(unsigned long long)f->source.generation,(unsigned long long)renderedCycle,hr.drawn,hr.diagnosticTitleLinear,hr.diagnosticGlyphLinear);
  if(f->ui->substate==6&&hr.drawn==265){const auto* path=std::getenv("DRAKENGARD_NATIVE_LOAD_SCREENSHOT");if(path&&*path&&!state.loadSaved){std::error_code ec;if(!std::filesystem::exists(path,ec)&&!ec&&captureFieldPpm(pass,path)){state.loadSaved=true;std::fprintf(stderr,"[native-load-preview] screenshot frame=%llu cycle=%llu draws=%zu sprites=8 glyphs=257\n",(unsigned long long)f->ui->frameId,(unsigned long long)renderedCycle,hr.drawn);}}}
  if(!saved&&f->ui->substate==1){const auto* path=std::getenv("DRAKENGARD_NATIVE_TITLE_SCREENSHOT");if(path&&*path){std::error_code ec;if(!std::filesystem::exists(path,ec)&&!ec&&captureFieldPpm(pass,path)){saved=true;std::fprintf(stderr,"[native-title-preview] native-only screenshot cycle=%llu outer=%llu diagnostic=1\n",(unsigned long long)renderedCycle,(unsigned long long)f->ui->frameId);}}}
 }
 return nativeTitleLiveMailbox.isCurrent(f)?NativeTitlePreviewTexture{pass.texture,std::move(f)}:NativeTitlePreviewTexture{};
 }catch(const std::exception& e){rejectedCycle=f->source.cycle;std::fprintf(stderr,"[native-title-preview] exception=%s\n",e.what());return {};}}
} // namespace drakengard

#undef DRAKENGARD_TITLE_GL_CALL

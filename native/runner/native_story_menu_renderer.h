#pragma once
#include "native_story_menu_live.h"
#include "native_loading_live.h"
#include "native_model_pass.h"
#include "native_boot_env_renderer_target.h"
#ifdef _WIN32
#define STORY_GL_CALL __stdcall
#else
#define STORY_GL_CALL
#endif
namespace drakengard {
struct NativeStoryMenuTexture{uint32_t texture{};std::shared_ptr<const NativeStoryMenuFrame> frame;uint64_t epoch{},bootEnvEpoch{};bool bootEnvBlocked{};};
struct NativeStoryMenuPass{native_model_pass_detail::State pass;NativeBootEnvPassLease bootLease;uint64_t rendered{},rejected{};};
inline NativeStoryMenuPass& nativeStoryMenuPass(bool loading=false){static NativeStoryMenuPass s,l;return loading?l:s;}
inline void releaseNativeStoryMenuTexture(bool priorConsumerOrdered){for(bool loading:{false,true}){auto& s=nativeStoryMenuPass(loading);if(s.pass.texture){if(!s.bootLease.shutdown(s.pass,priorConsumerOrdered)){hardNativeMarkFatal("boot-story-release-unordered");return;}native_model_pass_detail::release(s.pass);}s.rendered=s.rejected=0;}}
inline NativeStoryMenuTexture renderNativeStoryMenuTexture(bool loading,bool priorConsumerOrdered){using namespace native_model_pass_detail;if(loading?!nativeLoadingOwnsPresent():!nativeStoryMenuEnabled())return {};auto& mailbox=loading?nativeLoadingMailbox:nativeStoryMenuMailbox;const auto ticket=mailbox.acquire();auto f=ticket.frame;if(!f||!f->ordered)return {};auto& s=nativeStoryMenuPass(loading);auto& pass=s.pass;const auto reject=[&]{return NativeStoryMenuTexture{0,{},0,0,bool(f->bootEnv)};};if(f->cycle==s.rejected)return reject();
 try{if(f->cycle!=s.rendered){const auto domain=loading?NativeBootEnvDrawable::Loading:NativeBootEnvDrawable::Story;if(!s.bootLease.bind(pass,f->bootEnv,domain,priorConsumerOrdered))return reject();if(!pass.texture)createTarget(pass);GlState restore;const auto& gl=glApi();using GetBoolean=void (STORY_GL_CALL*)(Enum,unsigned char*);using IsEnabled=unsigned char (STORY_GL_CALL*)(Enum);using Toggle=void (STORY_GL_CALL*)(Enum);using ColorMask=void (STORY_GL_CALL*)(unsigned char,unsigned char,unsigned char,unsigned char);using DepthMask=void (STORY_GL_CALL*)(unsigned char);
  auto get=load<GetBoolean>("glGetBooleanv");auto enabled=load<IsEnabled>("glIsEnabled");auto enable=load<Toggle>("glEnable");auto disable=load<Toggle>("glDisable");auto cm=load<ColorMask>("glColorMask");auto dm=load<DepthMask>("glDepthMask");if(f->bootEnv){gl.bindFramebuffer(kFramebuffer,pass.framebuffer);if(!s.bootLease.consumeClear(pass,*f->bootEnv,f->clear,1.f,640,480)){s.rejected=f->cycle;return reject();}}else{unsigned char colors[4]{},d{};get(0x0c23,colors);get(0x0b72,&d);const auto scissor=enabled(0x0c11);gl.bindFramebuffer(kFramebuffer,pass.framebuffer);disable(0x0c11);cm(1,1,1,1);dm(1);const float rgba[4]{f->clear[0]/255.f,f->clear[1]/255.f,f->clear[2]/255.f,f->clear[3]/255.f};const float depth=1;gl.clearBufferfv(kColor,0,rgba);gl.clearBufferfv(kDepth,0,&depth);cm(colors[0],colors[1],colors[2],colors[3]);dm(d);if(scissor)enable(0x0c11);}
  std::string err;const auto hr=pass.hudRenderer.draw(*f->ordered,pass.framebuffer,640,480,640,480,&err,false);if(!hr.complete||hr.failed||hr.drawn!=f->ordered->draws.size()){s.rejected=f->cycle;std::fprintf(stderr,"[native-story-menu] gpu_reject state=%u cycle=%llu error=%s\n",f->state,(unsigned long long)f->cycle,err.c_str());return reject();}s.rendered=f->cycle;if(f->bootEnv){const auto epoch=s.bootLease.renderedEpoch(pass,f->bootEnv);if(!epoch){s.rejected=f->cycle;return reject();}std::fprintf(stderr,"[native-boot-env-target-draw] serial=%llu epoch=%llu domain=%s color=%u exact_same_target=1 clear_consumed=1\n",(unsigned long long)f->bootEnv->key.serial,(unsigned long long)epoch,loading?"loading":"story",pass.texture);}}
  const auto epoch=s.bootLease.renderedEpoch(pass,f->bootEnv);if(!s.bootLease.matchesRendered(pass,f->bootEnv)||!mailbox.admit(ticket).accepted||(loading&&!nativeLoadingOwnsPresent()))return reject();return NativeStoryMenuTexture{pass.texture,std::move(f),ticket.epoch,epoch,false};
 }catch(const std::exception& e){s.rejected=f->cycle;std::fprintf(stderr,"[native-story-menu] gpu_exception=%s\n",e.what());return reject();}}
}
#undef STORY_GL_CALL

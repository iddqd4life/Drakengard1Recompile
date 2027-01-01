#pragma once
#include "native_actor_impostor_plan.h"
#include "native_model_renderer.h"
#include "native_actor_overlay_blend.h"
#include <stdexcept>
#include <cstdio>
namespace drakengard {
// The same nearest CT32 sampling rule applies to both verified source sizes.
// Derive the wrap mask and framebuffer Y inversion from the actual texture.
inline constexpr const char* nativeActorImpostorSizedFragment=R"GLSL(#version 330 core
uniform sampler2D uSource,uPreviousColor;uniform uvec4 uTint;uniform uint uDepth;uniform uvec4 uFog;
noperspective in vec2 uv;out vec4 outColor;
void main(){
 int n=textureSize(uSource,0).x;
 ivec2 texel=n==192?clamp(ivec2(floor(uv)),ivec2(0),ivec2(n-1)):ivec2(floor(uv)) & ivec2(n-1);
 uvec4 texelRaw=uvec4(floor(texelFetch(uSource,ivec2(texel.x,n-1-texel.y),0)*255.0+0.5));
 uvec4 raw=min((texelRaw*uTint)>>7u,uvec4(255));
 if(raw.a<6u)discard;
 raw.rgb=((raw.rgb*uFog.a)>>8u)+((uFog.rgb*(255u-uFog.a))>>8u);
 if(uTint.a!=128u){
  ivec3 dst=ivec3(floor(texelFetch(uPreviousColor,ivec2(gl_FragCoord.xy),0).rgb*255.0+0.5));
  ivec3 src=ivec3(raw.rgb);raw.rgb=uvec3(clamp(dst+(((src-dst)*int(uTint.a))>>7),ivec3(0),ivec3(255)));
 }
 gl_FragDepth=1.0-float(uDepth)*(1.0/65535.0);
 outColor=vec4(raw)/255.0;
})GLSL";
// Private prototype. Requires the source mode patch to Renderer::drawStripBatch.
// DSA allocation is fail-closed when unavailable; no legacy GS render target used.
class NativeActorImpostorRenderer {
#if defined(_WIN32)
#define IMP_CALL __stdcall
#else
#define IMP_CALL
#endif
    using U=uint32_t;using I=int32_t;using B=uint8_t;using F=float;
    template<class P>static P proc(const char* n){auto p=reinterpret_cast<P>(gpuProc(n));if(!p)throw std::runtime_error(n);return p;}
    static void verifyDsa(){
        using GetInt=void(IMP_CALL*)(U,I*);using GetStringi=const uint8_t*(IMP_CALL*)(U,U);
        auto get=proc<GetInt>("glGetIntegerv");I major{},minor{},count{};get(0x821b,&major);get(0x821c,&minor);
        if(major>4||(major==4&&minor>=5))return;
        if(major>=3){get(0x821d,&count);auto getString=proc<GetStringi>("glGetStringi");
            for(I i=0;i<count;++i)if(const auto* raw=getString(0x1f03,U(i)))
                if(std::string_view(reinterpret_cast<const char*>(raw))=="GL_ARB_direct_state_access")return;
        }
        throw std::runtime_error("Impostor renderer needs GL 4.5 or ARB_direct_state_access");
    }
    struct Api {
#define P(r,n,...) using n##T=r(IMP_CALL*)(__VA_ARGS__);n##T n=proc<n##T>("gl" #n)
        P(void,CreateTextures,U,I,U*);P(void,TextureStorage2D,U,I,U,I,I);P(void,TextureParameteri,U,U,I);P(void,DeleteTextures,I,const U*);
        P(void,CreateRenderbuffers,I,U*);P(void,NamedRenderbufferStorage,U,U,I,I);P(void,DeleteRenderbuffers,I,const U*);
        P(void,CreateFramebuffers,I,U*);P(void,NamedFramebufferTexture,U,U,U,I);P(void,NamedFramebufferRenderbuffer,U,U,U,U);P(U,CheckNamedFramebufferStatus,U,U);P(void,DeleteFramebuffers,I,const U*);
        P(void,GetNamedFramebufferAttachmentParameteriv,U,U,U,I*);
        P(void,BindFramebuffer,U,U);P(void,ClearBufferfv,U,I,const F*);P(void,Viewport,I,I,I,I);P(void,ColorMask,B,B,B,B);P(void,DepthMask,B);P(void,DepthFunc,U);P(void,Enable,U);P(void,Disable,U);P(B,IsEnabled,U);P(void,GetIntegerv,U,I*);
        P(U,CreateShader,U);P(void,ShaderSource,U,I,const char*const*,const I*);P(void,CompileShader,U);P(void,GetShaderiv,U,U,I*);P(void,DeleteShader,U);P(U,CreateProgram);P(void,AttachShader,U,U);P(void,LinkProgram,U);P(void,GetProgramiv,U,U,I*);P(void,DeleteProgram,U);P(void,UseProgram,U);
        P(void,CreateVertexArrays,I,U*);P(void,DeleteVertexArrays,I,const U*);P(void,BindVertexArray,U);P(void,DrawArrays,U,I,I);P(I,GetUniformLocation,U,const char*);P(void,Uniform1i,I,I);P(void,Uniform1ui,I,U);P(void,Uniform2f,I,F,F);P(void,Uniform4f,I,F,F,F,F);P(void,Uniform4ui,I,U,U,U,U);P(void,ActiveTexture,U);P(void,BindTexture,U,U);P(void,BindSampler,U,U);P(void,GetIntegeri_v,U,U,I*);
#undef P
    };
#undef IMP_CALL
    std::unique_ptr<Api> a_;native_model::Renderer model_;NativeActorOverlayColorCopy sourceCopy_,fadeCopy_;
    U fbo_{},color_{},depth_{},program_{},vao_{},otherFbo_{},otherColor_{},otherDepth_{},thirdFbo_{},thirdColor_{},thirdDepth_{},activeSize_{128},otherSize_{},thirdSize_{};
    std::shared_ptr<const NativeActorSceneFrame> sourceFrame_;uint32_t sourceOrdinal_{UINT32_MAX},lastConsumerSlot_{UINT32_MAX};
    uint32_t sourcePrimary_{UINT32_MAX},sourceSecondary_{UINT32_MAX},sourceFog_{};
    struct Restore {
        Api& a;I fbo{},program{},vao{},vp[4]{},df{},dm{},cm[4]{},act{},tex{},sampler{},tex1{},sampler1{};
        U caps[5]{0x0b71,0x0be2,0x0b44,0x0c11,0x8db9}; B enabled[5]{};
        explicit Restore(Api& x):a(x){a.GetIntegerv(0x8ca6,&fbo);a.GetIntegerv(0x8b8d,&program);a.GetIntegerv(0x85b5,&vao);a.GetIntegerv(0x0ba2,vp);a.GetIntegerv(0x0b74,&df);a.GetIntegerv(0x0b72,&dm);a.GetIntegerv(0x0c23,cm);a.GetIntegerv(0x84e0,&act);a.ActiveTexture(0x84c0);a.GetIntegerv(0x8069,&tex);a.GetIntegeri_v(0x8919,0,&sampler);a.ActiveTexture(0x84c1);a.GetIntegerv(0x8069,&tex1);a.GetIntegeri_v(0x8919,1,&sampler1);a.ActiveTexture(0x84c0);for(int i=0;i<5;++i)enabled[i]=a.IsEnabled(caps[i]);}
        ~Restore(){a.ActiveTexture(0x84c0);a.BindTexture(0x0de1,U(tex));a.BindSampler(0,U(sampler));a.ActiveTexture(0x84c1);a.BindTexture(0x0de1,U(tex1));a.BindSampler(1,U(sampler1));a.ActiveTexture(U(act));for(int i=0;i<5;++i)(enabled[i]?a.Enable:a.Disable)(caps[i]);a.ColorMask(B(cm[0]),B(cm[1]),B(cm[2]),B(cm[3]));a.DepthMask(B(dm));a.DepthFunc(U(df));a.Viewport(vp[0],vp[1],vp[2],vp[3]);a.BindFramebuffer(0x8ca9,U(fbo));a.UseProgram(U(program));a.BindVertexArray(U(vao));}
    };
    U compile(U kind,const char* source){auto& a=*a_;U s=a.CreateShader(kind);a.ShaderSource(s,1,&source,nullptr);a.CompileShader(s);I ok{};a.GetShaderiv(s,0x8b81,&ok);if(!ok){a.DeleteShader(s);throw std::runtime_error("Impostor shader compile");}return s;}
    void init(U size){auto& a=*a_;
        if(size!=128&&size!=192&&size!=256)throw std::runtime_error("Unsupported impostor source size");
        if(size!=activeSize_){if(!otherSize_||size==otherSize_){std::swap(fbo_,otherFbo_);std::swap(color_,otherColor_);std::swap(depth_,otherDepth_);otherSize_=activeSize_;}else if(!thirdSize_||size==thirdSize_){std::swap(fbo_,thirdFbo_);std::swap(color_,thirdColor_);std::swap(depth_,thirdDepth_);thirdSize_=activeSize_;}else throw std::runtime_error("Unsupported impostor allocation cache");activeSize_=size;}
        if(!fbo_){
            if(color_||depth_)throw std::runtime_error("Incomplete impostor allocation");
            a.CreateTextures(0x0de1,1,&color_);a.TextureStorage2D(color_,1,0x8058,I(size),I(size));a.TextureParameteri(color_,0x2801,0x2600);a.TextureParameteri(color_,0x2800,0x2600);
            a.CreateRenderbuffers(1,&depth_);a.NamedRenderbufferStorage(depth_,0x81a6,I(size),I(size));
            a.CreateFramebuffers(1,&fbo_);a.NamedFramebufferTexture(fbo_,0x8ce0,color_,0);a.NamedFramebufferRenderbuffer(fbo_,0x8d00,0x8d41,depth_);if(a.CheckNamedFramebufferStatus(fbo_,0x8d40)!=0x8cd5)throw std::runtime_error("Incomplete impostor FBO");
        }
        if(program_&&vao_)return;
        if(program_||vao_)throw std::runtime_error("Incomplete impostor program");
        U vs{},fs{};try{vs=compile(0x8b31,nativeActorImpostorVertex);fs=compile(0x8b30,nativeActorImpostorSizedFragment);program_=a.CreateProgram();a.AttachShader(program_,vs);a.AttachShader(program_,fs);a.LinkProgram(program_);I ok{};a.GetProgramiv(program_,0x8b82,&ok);if(!ok)throw std::runtime_error("Impostor shader link");a.CreateVertexArrays(1,&vao_);}catch(...){if(vs)a.DeleteShader(vs);if(fs)a.DeleteShader(fs);throw;}a.DeleteShader(vs);a.DeleteShader(fs);
    }
    static auto matrix(const NativeActorSceneMatrix& m){return std::span<const uint8_t,64>(reinterpret_cast<const uint8_t*>(m.words.data()),64);}
public:
    uint32_t sourceFramebuffer()const noexcept{return fbo_;}
    uint32_t sourceTexture()const noexcept{return color_;}
    // fogPacked MUST come from a verified same-frame source fog setup (near=0/far=100000) and RGB,
    // not inferred from screenshot; high byte1 marks validated setup.
    bool renderSource(const NativeActorImpostorFrame& frame,uint32_t fogPacked,std::string* error=nullptr){
        sourceFrame_.reset();sourceOrdinal_=lastConsumerSlot_=UINT32_MAX;
        if(error)error->clear();try{
            if((frame.sourceSize!=128&&frame.sourceSize!=192&&frame.sourceSize!=256)||frame.groups.size()>1||!frame.actors||frame.frameId!=frame.actors->frameId||frame.sourceOrdinal>=frame.actors->draws.size()||frame.sprites.empty()||frame.sprites.size()>256||(fogPacked>>24u)!=1u||fogPacked!=frame.fogPacked||frame.sourcePrimarySlot>0xa2u||frame.sourceSecondarySlot!=frame.sourcePrimarySlot+1)throw std::runtime_error("Invalid impostor frame or unverified fog");
            const auto& first=frame.actors->draws[frame.sourceOrdinal];
            if(!nativeActorIsOffscreen(first)||!first.passInputs.hasSlots||first.passInputs.primarySlot!=frame.sourcePrimarySlot||first.passInputs.secondarySlot!=frame.sourceSecondarySlot)throw std::runtime_error("Invalid impostor source slot");
            if(!a_){verifyDsa();a_=std::make_unique<Api>();}auto& a=*a_;Restore restore(a);init(frame.sourceSize);
            a.Disable(0x0c11);a.Disable(0x8db9);a.Disable(0x0be2);a.ColorMask(1,1,1,1);a.DepthMask(1);a.BindFramebuffer(0x8ca9,fbo_);a.Viewport(0,0,I(activeSize_),I(activeSize_));const F zero[4]{},one=1.f;a.ClearBufferfv(0x1800,0,zero);a.ClearBufferfv(0x1801,0,&one);
            // Several model draws may contribute to the same producer slot.
            // Preserve their captured order and clear the shared target only once.
            // The original queue emits all opaque strips before the deferred
            // type-1 strips, preserving capture order within each phase.
            for(unsigned phase=0;phase<2;++phase) for(const auto& d:frame.actors->draws){
                if(!nativeActorIsOffscreen(d)||!d.passInputs.hasSlots||d.passInputs.primarySlot!=frame.sourcePrimarySlot||d.passInputs.secondarySlot!=frame.sourceSecondarySlot)continue;
                if(!d.mesh||!d.material||!d.ordinaryLighting)throw std::runtime_error("Invalid impostor source");
                std::vector<native_model::StripPass> ops;U index=0;
                size_t partIndex=0;
                for(const auto& part:d.mesh->parsed.mesh.parts){
                    size_t groupIndex=0;
                    for(const auto& g:part.drawGroups){
                        if((part.modelFlags!=0&&part.modelFlags!=1)||(g.flags!=0&&g.flags!=1)||g.material>=d.material->parsed.textures.size()){
                            char detail[256];std::snprintf(detail,sizeof(detail),"Unsupported impostor group slot=%u secondary=%u frame=%llu part=%zu group=%zu modelFlags=0x%x groupFlags=0x%x material=%u textures=%zu ordinary=%u",frame.sourcePrimarySlot,frame.sourceSecondarySlot,(unsigned long long)frame.frameId,partIndex,groupIndex,unsigned(part.modelFlags),unsigned(g.flags),unsigned(g.material),d.material->parsed.textures.size(),unsigned(d.ordinaryLighting));
                            // GPU presentation has a single owning thread. Keep
                            // detailed diagnostics bounded during repeated rejects.
                            static uint32_t reports=0;
                            if(reports!=UINT32_MAX)++reports;
                            throw std::runtime_error(reports<=8||reports%120==0?detail:"Unsupported impostor group (details sampled)");
                        }
                        for(const auto& s:g.strips){
                            if(s.count<3)throw std::runtime_error("Invalid impostor strip");
                            const U strip=index++;
                            if(g.flags!=phase)continue;
                            native_model::StripPass p{};p.stripIndex=strip;p.material=g.material;
                            if(phase==0){p.kind=native_model::StripPassKind::Opaque;p.test=0x5006b;p.alpha=128;}
                            else{p.kind=native_model::StripPassKind::DeferredType1;p.test=0x5340d;p.alpha=0x44;p.colorTexture=color_;p.scratch=&sourceCopy_;}
                            ops.push_back(p);
                        }
                        ++groupIndex;
                    }
                    ++partIndex;
                }
                if(ops.empty())continue;
                if(ops.size()>65536)throw std::runtime_error("Invalid impostor ops");
                auto pose=std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(d.pose.data()),d.pose.size()*sizeof(NativeActorSceneMatrix));
                const F size=F(activeSize_),origin=2048.f-size*0.5f;
                if(!model_.setPose(pose,error)||!model_.setProjection(matrix(d.camera),matrix(d.scale),{origin,origin},{size,size})||!model_.setLighting(matrix(d.light),matrix(d.color))||!model_.drawStripBatch(d.mesh->bytes,d.mesh->parsed.mesh,fbo_,I(activeSize_),I(activeSize_),d.material->bytes,ops,error,fogPacked,false,d.mesh,d.material))return false;
            }
            sourceFrame_=frame.actors;sourceOrdinal_=frame.sourceOrdinal;lastConsumerSlot_=frame.sourcePrimarySlot;
            if(const auto* proof=std::getenv("DRAKENGARD_NATIVE_ACTOR_OFFSCREEN_DIRECT");proof&&proof[0]=='1'&&!proof[1])std::fprintf(stderr,"[native-actor-offscreen-fbo] frame=%llu source_slot=%u consumer_slot=%u size=%u sprites=%zu source_draw=1\n",(unsigned long long)frame.frameId,frame.sourcePrimarySlot,frame.sourceSecondarySlot,frame.sourceSize,frame.sprites.size());
            sourcePrimary_=frame.sourcePrimarySlot;sourceSecondary_=frame.sourceSecondarySlot;sourceFog_=fogPacked;
            return true;
        }catch(const std::exception& e){if(error)*error=e.what();return false;}catch(...){if(error)*error="Impostor source failed";return false;}
    }
    bool renderConsumers(const NativeActorImpostorFrame& frame,uint32_t queueSlot,uint32_t mainFbo,I width,I height,std::string* error=nullptr){
        if(error)error->clear();try{
            if(!a_||!sourceFrame_||frame.sourceSize!=activeSize_||sourceFrame_!=frame.actors||sourceFrame_->frameId!=frame.frameId||sourceOrdinal_!=frame.sourceOrdinal||sourcePrimary_!=frame.sourcePrimarySlot||sourceSecondary_!=frame.sourceSecondarySlot||sourceFog_!=frame.fogPacked||queueSlot<=lastConsumerSlot_||queueSlot>0xa3u||width<=0||height<=0)throw std::runtime_error("Missing matching ordered impostor source");
            // Single producer, ordered consumer slots, own FBO never aliased.
            if(mainFbo==fbo_)throw std::runtime_error("Impostor feedback alias");
            const auto count=std::count_if(frame.sprites.begin(),frame.sprites.end(),[&](const auto& s){return s.queueSlot==queueSlot;});
            if(!count)throw std::runtime_error("No impostor consumers for slot");
            auto& a=*a_;Restore restore(a);a.Disable(0x0c11);a.Disable(0x8db9);a.ColorMask(1,1,1,1);
            a.BindFramebuffer(0x8ca9,mainFbo);a.Viewport(0,0,width,height);a.Enable(0x0b71);a.DepthFunc(0x0203);a.DepthMask(1);a.Disable(0x0be2);a.Disable(0x0b44);a.UseProgram(program_);a.BindVertexArray(vao_);a.ActiveTexture(0x84c0);a.BindSampler(0,0);a.BindTexture(0x0de1,color_);
            // Avoid binding the current draw attachment to the active
            // destination sampler even on the alpha128 no-read branch.
            a.ActiveTexture(0x84c1);a.BindSampler(1,0);a.BindTexture(0x0de1,color_);a.ActiveTexture(0x84c0);
            auto u=[&](const char* n){I v=a.GetUniformLocation(program_,n);if(v<0)throw std::runtime_error(n);return v;};
            a.Uniform1i(u("uSource"),0);a.Uniform1i(u("uPreviousColor"),1);a.Uniform2f(u("uOrigin"),1728.f,1808.f);a.Uniform2f(u("uSize"),640.f,480.f);const I rect=u("uRect"),uv=u("uUv"),tint=u("uTint"),z=u("uDepth");
            U mainColor=0;
            for(const auto& s:frame.sprites){if(s.queueSlot!=queueSlot)continue;const U alpha=s.rgba>>24;
                if((activeSize_!=192&&s.fog!=255)||s.depth>65535||alpha==0||alpha>128)throw std::runtime_error("Unsupported impostor sprite");
                // Original fade is fixed-alpha integer source-over. Copy the
                // actual main color before EACH sprite, preserving overlap
                // order, depth and the original source alpha output. Opaque
                // alpha128 takes the exact existing no-copy route.
                if(alpha!=128){
                    if(!mainColor){I type{},name{},level{};a.GetNamedFramebufferAttachmentParameteriv(mainFbo,0x8ce0,0x8cd0,&type);a.GetNamedFramebufferAttachmentParameteriv(mainFbo,0x8ce0,0x8cd1,&name);a.GetNamedFramebufferAttachmentParameteriv(mainFbo,0x8ce0,0x8cd2,&level);if(type!=0x1702||name<=0||level!=0)throw std::runtime_error("Unsupported impostor fade target");mainColor=U(name);}
                    a.ActiveTexture(0x84c1);a.BindSampler(1,0);if(!fadeCopy_.copy(mainColor,width,height))throw std::runtime_error("Impostor fade color copy failed");a.BindTexture(0x0de1,fadeCopy_.texture());a.ActiveTexture(0x84c0);
                }
                a.Uniform4f(rect,F(s.x0),F(s.y0),F(s.x1),F(s.y1));a.Uniform4f(uv,F(s.u0),F(s.v0),F(s.u1),F(s.v1));a.Uniform4ui(tint,s.rgba&255,(s.rgba>>8)&255,(s.rgba>>16)&255,alpha);a.Uniform1ui(z,s.depth);a.Uniform4ui(u("uFog"),sourceFog_&255,(sourceFog_>>8)&255,(sourceFog_>>16)&255,s.fog);a.DrawArrays(0x0004,0,6);}
            lastConsumerSlot_=queueSlot;
            if(frame.direct128Pairs)std::fprintf(stderr,"[native-impostor-consumer-direct-draw] frame=%llu slot=%u size=128 direct_pairs=%u sprites=%zu\n",(unsigned long long)frame.frameId,queueSlot,frame.direct128Pairs,size_t(count));
            if(const auto* proof=std::getenv("DRAKENGARD_NATIVE_ACTOR_OFFSCREEN_DIRECT");proof&&proof[0]=='1'&&!proof[1])std::fprintf(stderr,"[native-actor-offscreen-consumed] frame=%llu source_slot=%u consumer_slot=%u size=%u sprites=%zu\n",(unsigned long long)frame.frameId,frame.sourcePrimarySlot,queueSlot,activeSize_,size_t(count));
            if(activeSize_==192){static unsigned reports=0;if(reports++<32)std::fprintf(stderr,"[native-impostor192-consumed] frame=%llu source_slot=%u consumer_slot=%u quads=%zu\n",(unsigned long long)frame.frameId,frame.sourcePrimarySlot,queueSlot,size_t(count));}
            if(activeSize_==256){
                static unsigned reports=0;
                if(reports<3){++reports;std::fprintf(stderr,"[native-impostor-256-consumed] frame=%llu source_slot=%u consumer_slot=%u size=%u strips=%zu\n",
                    (unsigned long long)frame.frameId,frame.sourcePrimarySlot,queueSlot,activeSize_,size_t(count));}
            }
            return true;
        }catch(const std::exception& e){if(error)*error=e.what();return false;}catch(...){if(error)*error="Impostor consumer failed";return false;}
    }
    // Convenience for offline smoke only. Live renderer schedules separate
    // renderSource / renderConsumers at actual OT keys, not as one flat pass.
    bool draw(const NativeActorImpostorFrame& frame,uint32_t mainFbo,I width,I height,uint32_t fogPacked,std::string* error=nullptr){
        if(!renderSource(frame,fogPacked,error))return false;
        std::vector<uint32_t> slots;for(const auto& s:frame.sprites)slots.push_back(s.queueSlot);
        std::sort(slots.begin(),slots.end());slots.erase(std::unique(slots.begin(),slots.end()),slots.end());
        for(auto slot:slots)if(!renderConsumers(frame,slot,mainFbo,width,height,error))return false;return true;
    }
    void shutdown()noexcept{sourceFrame_.reset();sourceOrdinal_=lastConsumerSlot_=UINT32_MAX;sourceCopy_.release();fadeCopy_.release();model_.shutdown();if(a_){if(vao_)a_->DeleteVertexArrays(1,&vao_);if(program_)a_->DeleteProgram(program_);if(fbo_)a_->DeleteFramebuffers(1,&fbo_);if(depth_)a_->DeleteRenderbuffers(1,&depth_);if(color_)a_->DeleteTextures(1,&color_);if(otherFbo_)a_->DeleteFramebuffers(1,&otherFbo_);if(otherDepth_)a_->DeleteRenderbuffers(1,&otherDepth_);if(otherColor_)a_->DeleteTextures(1,&otherColor_);if(thirdFbo_)a_->DeleteFramebuffers(1,&thirdFbo_);if(thirdColor_)a_->DeleteTextures(1,&thirdColor_);if(thirdDepth_)a_->DeleteRenderbuffers(1,&thirdDepth_);}vao_=program_=fbo_=depth_=color_=otherFbo_=otherColor_=otherDepth_=thirdFbo_=thirdColor_=thirdDepth_=0;activeSize_=128;otherSize_=thirdSize_=0;a_.reset();}
};
}

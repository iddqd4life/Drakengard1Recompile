#pragma once
#include "native_aerial_effect_source.h"
#include <stdexcept>
#include <string>
#include <utility>
namespace drakengard {
void* gpuProc(const char*);
// Private native execution backend. No legacy framebuffer or guest command input.
// The caller binds the exact immutable source sprite through sourceDraw(maskFbo,id).
// Native main target must already contain the preceding ordered world passes.
class NativeAerialEffectRenderer {
#if defined(_WIN32)
#define AER_CALL __stdcall
#else
#define AER_CALL
#endif
    using U=uint32_t;using I=int32_t;using B=uint8_t;using F=float;
    struct Api {
#define AER_FN(ret,n,...) using n##T=ret(AER_CALL*)(__VA_ARGS__);n##T n=reinterpret_cast<n##T>(gpuProc("gl" #n))
        AER_FN(void,GenTextures,I,U*);AER_FN(void,DeleteTextures,I,const U*);AER_FN(void,BindTexture,U,U);AER_FN(void,TexStorage2D,U,I,U,I,I);AER_FN(void,TexParameteri,U,U,I);AER_FN(void,ActiveTexture,U);
        AER_FN(void,GenFramebuffers,I,U*);AER_FN(void,DeleteFramebuffers,I,const U*);AER_FN(void,BindFramebuffer,U,U);AER_FN(void,FramebufferTexture2D,U,U,U,U,I);AER_FN(void,FramebufferRenderbuffer,U,U,U,U);AER_FN(U,CheckFramebufferStatus,U);
        AER_FN(void,CopyImageSubData,U,U,I,I,I,I,U,U,I,I,I,I,I,I,I);
        AER_FN(U,CreateShader,U);AER_FN(void,ShaderSource,U,I,const char* const*,const I*);AER_FN(void,CompileShader,U);AER_FN(void,GetShaderiv,U,U,I*);AER_FN(void,GetShaderInfoLog,U,I,I*,char*);AER_FN(void,DeleteShader,U);
        AER_FN(U,CreateProgram);AER_FN(void,AttachShader,U,U);AER_FN(void,LinkProgram,U);AER_FN(void,GetProgramiv,U,U,I*);AER_FN(void,GetProgramInfoLog,U,I,I*,char*);AER_FN(void,DeleteProgram,U);AER_FN(void,UseProgram,U);AER_FN(I,GetUniformLocation,U,const char*);AER_FN(void,Uniform4iv,I,I,const I*);AER_FN(void,Uniform2i,I,I,I);AER_FN(void,Uniform1i,I,I);
        AER_FN(void,GenVertexArrays,I,U*);AER_FN(void,DeleteVertexArrays,I,const U*);AER_FN(void,BindVertexArray,U);AER_FN(void,DrawArrays,U,I,I);
        AER_FN(void,GetIntegerv,U,I*);AER_FN(void,GetBooleanv,U,B*);AER_FN(B,IsEnabled,U);AER_FN(void,Enable,U);AER_FN(void,Disable,U);AER_FN(void,Viewport,I,I,I,I);AER_FN(void,DepthMask,B);AER_FN(void,ColorMask,B,B,B,B);AER_FN(void,BlendFuncSeparate,U,U,U,U);AER_FN(void,BlendEquationSeparate,U,U);AER_FN(U,GetError);
#undef AER_FN
    };
#undef AER_CALL
    static constexpr U Tex2d=0x0de1,DrawFbo=0x8ca9,Rgba8=0x8058,Color0=0x8ce0,Depth=0x8d00,Renderbuffer=0x8d41;
    static constexpr std::array<U,6> Caps{0x0be2,0x0b71,0x0b44,0x0c11,0x0bd0,0x8db9};
    struct Saved {Api&a;I fbo{},program{},vao{},active{},tex{},sr{},dr{},sa{},da{},er{},ea{};std::array<I,4> vp{};std::array<B,4> mask{};std::array<B,6> caps{};B depth{};
        explicit Saved(Api&x):a(x){a.GetIntegerv(0x8ca6,&fbo);a.GetIntegerv(0x8b8d,&program);a.GetIntegerv(0x85b5,&vao);a.GetIntegerv(0x84e0,&active);a.ActiveTexture(0x84c0);a.GetIntegerv(0x8069,&tex);a.GetIntegerv(0x0ba2,vp.data());a.GetIntegerv(0x80c9,&sr);a.GetIntegerv(0x80c8,&dr);a.GetIntegerv(0x80cb,&sa);a.GetIntegerv(0x80ca,&da);a.GetIntegerv(0x8009,&er);a.GetIntegerv(0x883d,&ea);a.GetBooleanv(0x0c23,mask.data());a.GetBooleanv(0x0b72,&depth);for(size_t i=0;i<Caps.size();++i)caps[i]=a.IsEnabled(Caps[i]);}
        ~Saved(){a.BindTexture(Tex2d,U(tex));a.ActiveTexture(U(active));a.BlendFuncSeparate(sr,dr,sa,da);a.BlendEquationSeparate(er,ea);a.ColorMask(mask[0],mask[1],mask[2],mask[3]);a.DepthMask(depth);for(size_t i=0;i<Caps.size();++i)(caps[i]?a.Enable:a.Disable)(Caps[i]);a.BindVertexArray(vao);a.UseProgram(program);a.BindFramebuffer(DrawFbo,fbo);a.Viewport(vp[0],vp[1],vp[2],vp[3]);}
    };
    std::unique_ptr<Api> a_;std::array<U,4> tex_{};std::array<U,2> fbo_{};U program_{},vao_{};I dst_{},uv_{},shade_{},size_{},mode_{};
    static constexpr const char* VS=R"GLSL(#version 430 core
uniform ivec4 dst,uv;uniform ivec2 targetSize;out vec2 q;
void main(){ vec2 p=vec2(gl_VertexID&1,gl_VertexID>>1);vec2 xy=mix(vec2(dst.xy),vec2(dst.zw),p)/16.;q=mix(vec2(uv.xy),vec2(uv.zw),p);gl_Position=vec4(xy.x*2./targetSize.x-1.,1.-xy.y*2./targetSize.y,0.,1.);}
)GLSL";
    static constexpr const char* FS=R"GLSL(#version 430 core
layout(binding=0) uniform sampler2D image;uniform ivec4 shade;uniform int mode;in vec2 q;out vec4 color;
ivec3 tap(ivec2 p){ivec2 sz=textureSize(image,0);p=clamp(p,ivec2(0),sz-1);return ivec3(round(texelFetch(image,ivec2(p.x,sz.y-1-p.y),0).rgb*255.));}
ivec3 sampleQ(){ivec2 uv=ivec2(floor(q));if((mode&4)!=0)return tap(uv>>4);uv-=8;ivec2 p=uv>>4,f=uv-(p<<4);return (tap(p)*(16-f.x)*(16-f.y)+tap(p+ivec2(1,0))*f.x*(16-f.y)+tap(p+ivec2(0,1))*(16-f.x)*f.y+tap(p+ivec2(1))*f.x*f.y+128)>>8;}
void main(){ivec3 rgb=shade.rgb;if((mode&1)!=0)rgb=clamp((sampleQ()*rgb)>>7,ivec3(0),ivec3(255));if((mode&2)!=0)rgb=clamp((rgb*shade.a)>>7,ivec3(0),ivec3(255));color=vec4(vec3(rgb),shade.a)/255.;}
)GLSL";
    U compile(U type,const char* source){auto&a=*a_;U s=a.CreateShader(type);a.ShaderSource(s,1,&source,nullptr);a.CompileShader(s);I ok{};a.GetShaderiv(s,0x8b81,&ok);if(!ok){char msg[2048]{};a.GetShaderInfoLog(s,sizeof(msg),nullptr,msg);a.DeleteShader(s);throw std::runtime_error(msg);}return s;}
    void init(){auto&a=*a_;if(program_)return;const U v=compile(0x8b31,VS);U f{};try{f=compile(0x8b30,FS);}catch(...){a.DeleteShader(v);throw;}program_=a.CreateProgram();a.AttachShader(program_,v);a.AttachShader(program_,f);a.LinkProgram(program_);a.DeleteShader(v);a.DeleteShader(f);I ok{};a.GetProgramiv(program_,0x8b82,&ok);if(!ok){char msg[2048]{};a.GetProgramInfoLog(program_,sizeof(msg),nullptr,msg);a.DeleteProgram(program_);program_=0;throw std::runtime_error(msg);}
        dst_=a.GetUniformLocation(program_,"dst");uv_=a.GetUniformLocation(program_,"uv");shade_=a.GetUniformLocation(program_,"shade");size_=a.GetUniformLocation(program_,"targetSize");mode_=a.GetUniformLocation(program_,"mode");a.GenVertexArrays(1,&vao_);a.GenTextures(I(tex_.size()),tex_.data());a.GenFramebuffers(I(fbo_.size()),fbo_.data());for(size_t i=0;i<tex_.size();++i){a.BindTexture(Tex2d,tex_[i]);a.TexStorage2D(Tex2d,1,Rgba8,i<2?640:128,i<2?480:64);a.TexParameteri(Tex2d,0x2801,0x2600);a.TexParameteri(Tex2d,0x2800,0x2600);}for(size_t i=0;i<2;++i){a.BindFramebuffer(DrawFbo,fbo_[i]);a.FramebufferTexture2D(DrawFbo,Color0,Tex2d,tex_[i*2],0);}}
    void snapshot(size_t i){auto&a=*a_;const I w=i==0?640:128,h=i==0?480:64;a.CopyImageSubData(tex_[2*i],Tex2d,0,0,0,0,tex_[2*i+1],Tex2d,0,0,0,0,w,h,1);}
public:
    NativeAerialEffectRenderer()=default;NativeAerialEffectRenderer(const NativeAerialEffectRenderer&)=delete;NativeAerialEffectRenderer& operator=(const NativeAerialEffectRenderer&)=delete;
    void shutdown(){if(!a_)return;auto&a=*a_;if(program_)a.DeleteProgram(program_);if(vao_)a.DeleteVertexArrays(1,&vao_);a.DeleteTextures(I(tex_.size()),tex_.data());a.DeleteFramebuffers(I(fbo_.size()),fbo_.data());a_.reset();program_=vao_=0;tex_={};fbo_={};}
    template<typename SpriteDraw> bool draw(const AerialPlan& p,U mainFbo,U mainDepth,SpriteDraw&& sourceDraw,std::string* err=nullptr){
        try{if(!p.textureId||!mainFbo||!mainDepth)throw std::runtime_error("Aerial effect source/target absent");if(!a_)a_=std::make_unique<Api>();auto&a=*a_;Saved restore(a);if(a.GetError()!=0)throw std::runtime_error("preexisting GL error");init();a.BindFramebuffer(DrawFbo,fbo_[0]);a.FramebufferRenderbuffer(DrawFbo,Depth,Renderbuffer,mainDepth);if(a.CheckFramebufferStatus(DrawFbo)!=0x8cd5)throw std::runtime_error("mask framebuffer incomplete");a.BindFramebuffer(DrawFbo,fbo_[1]);if(a.CheckFramebufferStatus(DrawFbo)!=0x8cd5)throw std::runtime_error("reduction framebuffer incomplete");
            // Scratch is written only by this effect. Source sample consumes only
            // initialized bbox/panel footprints. No screen draw until scratch complete.
            for(size_t i=0;i<p.draws.size();++i){const auto& d=p.draws[i];if(d.sample==AerialSample::OriginalZim){if(i!=1||d.target!=AerialTarget::Mask||!sourceDraw(fbo_[0],p.textureId))throw std::runtime_error("original source sprite not rendered to mask");continue;}
                if(i==3)snapshot(0);if(i==16)snapshot(1);if(i==32&&a.GetError()!=0)throw std::runtime_error("incomplete scratch stage");
                const bool red=d.target==AerialTarget::Reduction;const U target=d.target==AerialTarget::Main?mainFbo:fbo_[red?1:0];const I w=red?128:640,h=red?64:480;const I ox=red?0x6bf8:0x6c00,oy=red?0x70f8:0x7100;
                a.BindFramebuffer(DrawFbo,target);a.Viewport(0,0,w,h);for(U cap:Caps)a.Disable(cap);a.DepthMask(0);a.ColorMask(1,1,1,1);if(d.additive){a.Enable(0x0be2);a.BlendEquationSeparate(0x8006,0x8006);a.BlendFuncSeparate(1,1,1,0);}
                U input=0;switch(d.sample){case AerialSample::Solid:break;case AerialSample::MaskBeforeCrop:input=tex_[1];break;case AerialSample::MaskAfterCrop:input=tex_[0];break;case AerialSample::ReductionBeforeFeedback:input=tex_[3];break;case AerialSample::ReductionAfterFeedback:input=tex_[2];break;default:throw std::runtime_error("invalid semantic source");}
                a.ActiveTexture(0x84c0);a.BindTexture(Tex2d,input);a.UseProgram(program_);a.BindVertexArray(vao_);const AerialQ4 dst{d.dst[0]-ox,d.dst[1]-oy,d.dst[2]-ox,d.dst[3]-oy};const AerialQ4 shade{d.rgba[0],d.rgba[1],d.rgba[2],d.rgba[3]};a.Uniform4iv(dst_,1,dst.data());a.Uniform4iv(uv_,1,d.uv.data());a.Uniform4iv(shade_,1,shade.data());a.Uniform2i(size_,w,h);a.Uniform1i(mode_,(input?1:0)|(d.additive?2:0)|(d.nearest?4:0));a.DrawArrays(0x0005,0,4);
            }if(a.GetError()!=0)throw std::runtime_error("native aerial effect GL failure");return true;
        }catch(const std::exception& e){if(err)*err=e.what();return false;}}
};
} // namespace drakengard

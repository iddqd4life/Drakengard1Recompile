#pragma once
// Private source-equation fixture for original untextured fn2C1624, slot158.
// Source capture/cut must establish exact actual ownership separately.
#include "native_title_modal_solid_plan.h"
#include <cstdio>
#include <stdexcept>
#include <string>
#include <string_view>
namespace drakengard {
// Original TEST_2=53001 (alpha NEVER/RGB_ONLY, GEQUAL), source Z=FFFF,
// ALPHA_2=8000000044, PRIM=246 untextured sprite. Every valid 16-bit
// destination depth passes, RGB-only write preserves A/Z. All original
// rectangle bounds and border mode derive directly from authored source bits
// on GPU, in actual primitive order. No texture, guest vertices, or packet replay.
inline constexpr std::string_view nativeTitleModalSolidGpuShader=R"GLSL(#version 430 core
layout(local_size_x=8,local_size_y=8) in;
layout(rgba8,binding=0) uniform coherent image2D colorTarget;
uniform uvec4 uGeometry; // raw C48/C54 float bits, mode C42/C43
uniform uvec4 uColor;    // raw RGB/A
uniform uvec3 uEdge;     // raw border RGB, fixed A=128
ivec3 applySolid(ivec3 dst,ivec3 src,int a){
 return clamp(dst+(((src-dst)*a)>>7),ivec3(0),ivec3(255));
}
void main(){
 ivec2 pixel=ivec2(gl_GlobalInvocationID.xy);
 if(any(greaterThanEqual(pixel,ivec2(640,480))))return;
 int y=479-pixel.y;
 int top=int(uintBitsToFloat(uGeometry.x)),inner=int(uintBitsToFloat(uGeometry.y));
 bool outerCovered=y>=top&&y<480-top&&uColor.a!=0u;
 bool innerCovered=y>=inner&&y<480-inner;
 bool borders=uGeometry.z>=2u&&uGeometry.w==0u;
 bool upper=borders&&y>=inner&&y<inner+2;
 bool lower=borders&&y>=478-inner&&y<480-inner;
 if(!outerCovered&&!innerCovered&&!upper&&!lower)return;
 ivec4 dst=ivec4(round(imageLoad(colorTarget,pixel)*255.0));
 if(outerCovered)dst.rgb=applySolid(dst.rgb,ivec3(uColor.rgb),int(uColor.a));
 if(innerCovered)dst.rgb=applySolid(dst.rgb,ivec3(uColor.rgb),0x4d);
 if(upper)dst.rgb=applySolid(dst.rgb,ivec3(uEdge),128);
 if(lower)dst.rgb=applySolid(dst.rgb,ivec3(uEdge),128);
 imageStore(colorTarget,pixel,vec4(dst)/255.0);
}
)GLSL";
void* gpuProc(const char* name);
#if defined(_WIN32)
#define DRAKENGARD_MODAL_SOLID_CALL __stdcall
#else
#define DRAKENGARD_MODAL_SOLID_CALL
#endif
class NativeTitleModalSolidGpuRenderer {
    using U=uint32_t;using I=int32_t;using B=uint8_t;
    static constexpr U DrawFbo=0x8ca9,Tex2D=0x0de1,Rbo=0x8d41,Rgba8=0x8058,Depth24=0x81a6;
    static constexpr U ImageBarrier=0x20,TextureFetchBarrier=0x8,FramebufferBarrier=0x400;
    struct Api {
#define SOLID_FN(R,N,...) using N##T=R(DRAKENGARD_MODAL_SOLID_CALL*)(__VA_ARGS__);N##T N=load<N##T>("gl" #N)
        SOLID_FN(U,GetError);SOLID_FN(void,GetIntegerv,U,I*);SOLID_FN(void,GetIntegeri_v,U,U,I*);
        SOLID_FN(void,BindFramebuffer,U,U);SOLID_FN(U,CheckFramebufferStatus,U);SOLID_FN(void,GetFramebufferAttachmentParameteriv,U,U,U,I*);
        SOLID_FN(void,BindTexture,U,U);SOLID_FN(void,GetTexLevelParameteriv,U,I,U,I*);SOLID_FN(void,GetTexParameteriv,U,U,I*);SOLID_FN(void,BindRenderbuffer,U,U);SOLID_FN(void,GetRenderbufferParameteriv,U,U,I*);
        SOLID_FN(U,CreateShader,U);SOLID_FN(void,ShaderSource,U,I,const char*const*,const I*);SOLID_FN(void,CompileShader,U);SOLID_FN(void,GetShaderiv,U,U,I*);SOLID_FN(void,GetShaderInfoLog,U,I,I*,char*);SOLID_FN(void,DeleteShader,U);
        SOLID_FN(U,CreateProgram);SOLID_FN(void,AttachShader,U,U);SOLID_FN(void,LinkProgram,U);SOLID_FN(void,GetProgramiv,U,U,I*);SOLID_FN(void,GetProgramInfoLog,U,I,I*,char*);SOLID_FN(void,DeleteProgram,U);SOLID_FN(void,UseProgram,U);SOLID_FN(I,GetUniformLocation,U,const char*);SOLID_FN(void,Uniform4uiv,I,I,const U*);SOLID_FN(void,Uniform3uiv,I,I,const U*);
        SOLID_FN(void,BindImageTexture,U,U,I,B,I,U,U);SOLID_FN(void,DispatchCompute,U,U,U);SOLID_FN(void,MemoryBarrier,U);
#undef SOLID_FN
        template<class T>static T load(const char* n){auto p=reinterpret_cast<T>(gpuProc(n));if(!p)throw std::runtime_error(std::string("missing title modal solid GL API ")+n);return p;}
    };
    std::optional<Api> api_;U program_{};I geometry_{-1},color_{-1},edge_{-1};
    struct Bindings {
        Api& a;I fbo{},texture{},rbo{},program{};std::array<I,6> image{};
        explicit Bindings(Api& api):a(api){a.GetIntegerv(0x8ca6,&fbo);a.GetIntegerv(0x8069,&texture);a.GetIntegerv(0x8ca7,&rbo);a.GetIntegerv(0x8b8d,&program);const std::array<U,6> e{0x8f3a,0x8f3b,0x8f3c,0x8f3d,0x8f3e,0x906e};for(size_t i=0;i<e.size();++i)a.GetIntegeri_v(e[i],0,&image[i]);}
        ~Bindings(){a.BindFramebuffer(DrawFbo,U(fbo));a.BindTexture(Tex2D,U(texture));a.BindRenderbuffer(Rbo,U(rbo));a.UseProgram(U(program));a.BindImageTexture(0,U(image[0]),image[1],B(image[2]),image[3],U(image[4]),U(image[5]));}
    };
    static bool target(Api& a,U fbo,U color,U depth)noexcept {
        if(!fbo||!color||!depth)return false;
        a.BindFramebuffer(DrawFbo,fbo);
        if(a.CheckFramebufferStatus(DrawFbo)!=0x8cd5)return false;
        auto attachment=[&](U slot,U param){I v{};a.GetFramebufferAttachmentParameteriv(DrawFbo,slot,param,&v);return U(v);};
        if(attachment(0x8ce0,0x8cd0)!=0x1702||attachment(0x8ce0,0x8cd1)!=color||attachment(0x8ce0,0x8cd2)!=0||attachment(0x8ce0,0x8da7)!=0||attachment(0x8d00,0x8cd0)!=Rbo||attachment(0x8d00,0x8cd1)!=depth)return false;
        a.BindTexture(Tex2D,color);I w{},h{},fmt{};a.GetTexLevelParameteriv(Tex2D,0,0x1000,&w);a.GetTexLevelParameteriv(Tex2D,0,0x1001,&h);a.GetTexLevelParameteriv(Tex2D,0,0x1003,&fmt);
        if(w!=640||h!=480||fmt!=I(Rgba8))return false;
        I minf{},magf{},base{};a.GetTexParameteriv(Tex2D,0x2801,&minf);a.GetTexParameteriv(Tex2D,0x2800,&magf);a.GetTexParameteriv(Tex2D,0x813c,&base);
        if(minf!=0x2600||magf!=0x2600||base!=0)return false; // exact complete native target; incomplete images can silently do nothing
        a.BindRenderbuffer(Rbo,depth);I samples{};a.GetRenderbufferParameteriv(Rbo,0x8d42,&w);a.GetRenderbufferParameteriv(Rbo,0x8d43,&h);a.GetRenderbufferParameteriv(Rbo,0x8d44,&fmt);a.GetRenderbufferParameteriv(Rbo,0x8cab,&samples);
        return w==640&&h==480&&fmt==I(Depth24)&&samples==0&&!a.GetError();
    }
    void initialize(Api& a){
        if(program_)return;const U shader=a.CreateShader(0x91b9);if(!shader)throw std::runtime_error("title modal solid shader allocation failed");U p{};
        try{const auto* code=nativeTitleModalSolidGpuShader.data();const I length=I(nativeTitleModalSolidGpuShader.size());a.ShaderSource(shader,1,&code,&length);a.CompileShader(shader);I ok{};a.GetShaderiv(shader,0x8b81,&ok);if(!ok){char log[4096]{};a.GetShaderInfoLog(shader,sizeof(log),nullptr,log);throw std::runtime_error(log);}p=a.CreateProgram();if(!p)throw std::runtime_error("title modal solid program allocation failed");a.AttachShader(p,shader);a.LinkProgram(p);a.GetProgramiv(p,0x8b82,&ok);if(!ok){char log[4096]{};a.GetProgramInfoLog(p,sizeof(log),nullptr,log);throw std::runtime_error(log);}const auto geometry=a.GetUniformLocation(p,"uGeometry"),color=a.GetUniformLocation(p,"uColor"),edge=a.GetUniformLocation(p,"uEdge");if(geometry<0||color<0||edge<0)throw std::runtime_error("title modal solid uniforms missing");program_=p;geometry_=geometry;color_=color;edge_=edge;a.DeleteShader(shader);}
        catch(...){a.DeleteShader(shader);if(p)a.DeleteProgram(p);throw;}
    }
public:
    NativeTitleModalSolidGpuRenderer()=default;NativeTitleModalSolidGpuRenderer(const NativeTitleModalSolidGpuRenderer&)=delete;NativeTitleModalSolidGpuRenderer& operator=(const NativeTitleModalSolidGpuRenderer&)=delete;
    // Prepare may run before frame clear. No target writes or CPU GPU waits.
    bool provision(U fbo,U color,U depth,std::string* err=nullptr)noexcept{
        try{if(!api_)api_.emplace();auto& a=*api_;if(a.GetError()){if(err)*err="title modal solid prior GL error";return false;}Bindings restore(a);if(!target(a,fbo,color,depth)){if(err)*err="title modal solid target mismatch";return false;}initialize(a);return !a.GetError();}catch(const std::exception& e){if(err)*err=e.what();return false;}
    }
    bool prepare(const NativeTitleModalSolidGpuPlan& p,uint64_t frame,U fbo,U color,U depth,std::string* err=nullptr)noexcept{
        if(!nativeTitleModalSolidGpuPlanValid(p)||p.frame!=frame){if(err)*err="title modal solid semantic plan mismatch";return false;}
        return provision(fbo,color,depth,err);
    }
    // Must run in the actual native title raster owner, at source slot158.
    bool draw(const NativeTitleModalSolidGpuPlan& p,uint64_t frame,U fbo,U color,U depth,std::string* err=nullptr)noexcept{
        if(!prepare(p,frame,fbo,color,depth,err))return false;
        // Terminal V0=1 is an authentic source marker with alpha0, degenerate inner and no border. Actual target validated; no dispatch or pixel write.
        if(p.terminalReturn)return true;
        try{auto& a=*api_;Bindings restore(a);a.BindFramebuffer(DrawFbo,0);a.MemoryBarrier(FramebufferBarrier|ImageBarrier);
            a.UseProgram(program_);a.BindImageTexture(0,color,0,0,0,0x88ba,Rgba8);const std::array<U,4> geometry{p.yBits,p.innerYBits,p.mode1,p.mode2};a.Uniform4uiv(geometry_,1,geometry.data());a.Uniform4uiv(color_,1,p.color.data());a.Uniform3uiv(edge_,1,p.edge.data());if(a.GetError()){if(err)*err="title modal solid GPU bind failed";return false;}
            a.DispatchCompute(80,60,1);a.MemoryBarrier(FramebufferBarrier|ImageBarrier|TextureFetchBarrier);
            if(a.GetError()){if(err)*err="title modal solid GPU dispatch failed";return false;}return true;
        }catch(const std::exception& e){if(err)*err=e.what();return false;}
    }
    void shutdown()noexcept{if(program_&&api_)api_->DeleteProgram(program_);program_=0;geometry_=color_=edge_=-1;api_.reset();}
};
#undef DRAKENGARD_MODAL_SOLID_CALL
}

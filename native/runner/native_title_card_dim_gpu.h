#pragma once
// Native untextured memory-card dim at original fn2E8874, slot155.
// This consumes only immutable source-authored context and the native color
// target. It does not interpret packets, sample legacy memory or emulate GS.
#include "native_display_authored_environment.h"
#include <array>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
namespace drakengard {
struct NativeTitleCardDimGpuPlan {
    uint64_t frame{};
    uint32_t caller{}, alpha{}, width{}, height{};
    NativeEnvRasterGlobal global{};
    NativeEnvContext context{};
};
// 2E8978 ALPHA_2=(Cs-Cd)*As/128+Cd, 2E8A0C TEST_2=53001:
// alpha NEVER/RGB_ONLY, destination alpha test off, GEQUAL, no Z or A writes.
// 2E8AA0 PRIM=246 untextured sprite, ABE, context2. 2E8B20 and both
// XYZ stores at 2E8B48/58: Z=65535. RGB is raw 8,8,8 at 2E8B1C/30/50.
// 16-bit unsigned Z max passes GEQUAL for every valid destination Z. The
// reversed host depth mapping is therefore trivially LEQUAL at zero, even
// without sampling any depth. No depth write or CPU geometry is necessary.
inline bool nativeTitleCardDimGpuPlanValid(const NativeTitleCardDimGpuPlan& p)noexcept {
    const auto& g=p.global;const auto& c=p.context;const auto& t=c.target;const auto& v=c.clip;
    return p.frame&&(p.caller==0x2eeb78u||p.caller==0x2eeba8u)&&p.alpha<=128u&&p.width==640u&&p.height==480u&&
        !g.perPixelBlend&&!g.dither&&g.clampColor&&g.usePrimitiveAttrs&&!g.scanMask&&
        c.context==1&&!c.forceAlphaHigh&&t.colorBase==80&&t.depthBase==230&&t.rowBlocks==10&&t.colorFormat==0&&t.depthFormat==10&&t.colorWriteMask==0&&
        v.x0==0&&v.x1==639&&v.y0==0&&v.y1==479&&v.originXq4==27648&&v.originYq4==28928;
}
inline std::optional<NativeTitleCardDimGpuPlan> readNativeTitleCardDimGpuPlan(std::span<const uint8_t> ram,uint64_t frame,uint32_t caller,uint32_t alpha)noexcept {
    constexpr uint32_t m=0x4f57d0u;
    const auto a=readNativeEnvAuthoredState(ram,m);if(!a)return {};
    // Raw high-level source fields and decoded context must agree. fn28B528
    // establishes these values; the dim leaf only overrides test/blend/PRIM.
    if(nativeEnvWord(ram,m+0x1038)!=80u||nativeEnvWord(ram,m+0x103c)!=0u||nativeEnvWord(ram,m+0x1050)!=230u||nativeEnvWord(ram,m+0x1054)!=0x3au||
       nativeEnvWord(ram,m+0x1048)!=27648u||nativeEnvWord(ram,m+0x104c)!=28928u)return {};
    NativeTitleCardDimGpuPlan p{frame,caller,alpha,a->drawWidth,a->drawHeight,a->drawGlobal,a->draw1};
    if(!nativeTitleCardDimGpuPlanValid(p))return {};return p;
}
// All RGB integer math is one native GPU invocation per target pixel. The
// ordinary fixed-function alpha blend rounds differently for many values.
// Signed right shift gives the authored divide-by-128 arithmetic, including
// negative differences when dimming. Alpha is written back unchanged.
inline constexpr std::string_view nativeTitleCardDimGpuShader=R"GLSL(#version 430 core
layout(local_size_x=8,local_size_y=8) in;
layout(rgba8,binding=0) uniform coherent image2D colorTarget;
uniform uint uAlpha;
void main(){
 ivec2 pixel=ivec2(gl_GlobalInvocationID.xy);
 if(any(greaterThanEqual(pixel,ivec2(640,480)))||uAlpha==0u)return;
 ivec4 dst=ivec4(round(imageLoad(colorTarget,pixel)*255.0));
 dst.rgb=clamp(dst.rgb+(((ivec3(8)-dst.rgb)*int(uAlpha))>>7),ivec3(0),ivec3(255));
 imageStore(colorTarget,pixel,vec4(dst)/255.0);
}
)GLSL";
void* gpuProc(const char* name);
#if defined(_WIN32)
#define DRAKENGARD_CARD_DIM_CALL __stdcall
#else
#define DRAKENGARD_CARD_DIM_CALL
#endif
class NativeTitleCardDimGpuRenderer {
    using U=uint32_t;using I=int32_t;using B=uint8_t;
    static constexpr U DrawFbo=0x8ca9,Tex2D=0x0de1,Rbo=0x8d41,Rgba8=0x8058,Depth24=0x81a6;
    static constexpr U ImageBarrier=0x20,TextureFetchBarrier=0x8,FramebufferBarrier=0x400;
    struct Api {
#define CARD_FN(R,N,...) using N##T=R(DRAKENGARD_CARD_DIM_CALL*)(__VA_ARGS__);N##T N=load<N##T>("gl" #N)
        CARD_FN(U,GetError);CARD_FN(void,GetIntegerv,U,I*);CARD_FN(void,GetIntegeri_v,U,U,I*);
        CARD_FN(void,BindFramebuffer,U,U);CARD_FN(U,CheckFramebufferStatus,U);CARD_FN(void,GetFramebufferAttachmentParameteriv,U,U,U,I*);
        CARD_FN(void,BindTexture,U,U);CARD_FN(void,GetTexLevelParameteriv,U,I,U,I*);CARD_FN(void,GetTexParameteriv,U,U,I*);CARD_FN(void,BindRenderbuffer,U,U);CARD_FN(void,GetRenderbufferParameteriv,U,U,I*);
        CARD_FN(U,CreateShader,U);CARD_FN(void,ShaderSource,U,I,const char*const*,const I*);CARD_FN(void,CompileShader,U);CARD_FN(void,GetShaderiv,U,U,I*);CARD_FN(void,GetShaderInfoLog,U,I,I*,char*);CARD_FN(void,DeleteShader,U);
        CARD_FN(U,CreateProgram);CARD_FN(void,AttachShader,U,U);CARD_FN(void,LinkProgram,U);CARD_FN(void,GetProgramiv,U,U,I*);CARD_FN(void,GetProgramInfoLog,U,I,I*,char*);CARD_FN(void,DeleteProgram,U);CARD_FN(void,UseProgram,U);CARD_FN(I,GetUniformLocation,U,const char*);CARD_FN(void,Uniform1ui,I,U);
        CARD_FN(void,BindImageTexture,U,U,I,B,I,U,U);CARD_FN(void,DispatchCompute,U,U,U);CARD_FN(void,MemoryBarrier,U);
#undef CARD_FN
        template<class T>static T load(const char* n){auto p=reinterpret_cast<T>(gpuProc(n));if(!p)throw std::runtime_error(std::string("missing title dim GL API ")+n);return p;}
    };
    std::optional<Api> api_;U program_{};I alpha_{-1};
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
        if(program_)return;const U shader=a.CreateShader(0x91b9);if(!shader)throw std::runtime_error("title dim shader allocation failed");U p{};
        try{const auto* code=nativeTitleCardDimGpuShader.data();const I length=I(nativeTitleCardDimGpuShader.size());a.ShaderSource(shader,1,&code,&length);a.CompileShader(shader);I ok{};a.GetShaderiv(shader,0x8b81,&ok);if(!ok){char log[4096]{};a.GetShaderInfoLog(shader,sizeof(log),nullptr,log);throw std::runtime_error(log);}p=a.CreateProgram();if(!p)throw std::runtime_error("title dim program allocation failed");a.AttachShader(p,shader);a.LinkProgram(p);a.GetProgramiv(p,0x8b82,&ok);if(!ok){char log[4096]{};a.GetProgramInfoLog(p,sizeof(log),nullptr,log);throw std::runtime_error(log);}const auto alpha=a.GetUniformLocation(p,"uAlpha");if(alpha<0)throw std::runtime_error("title dim alpha uniform missing");program_=p;alpha_=alpha;a.DeleteShader(shader);}
        catch(...){a.DeleteShader(shader);if(p)a.DeleteProgram(p);throw;}
    }
public:
    NativeTitleCardDimGpuRenderer()=default;NativeTitleCardDimGpuRenderer(const NativeTitleCardDimGpuRenderer&)=delete;NativeTitleCardDimGpuRenderer& operator=(const NativeTitleCardDimGpuRenderer&)=delete;
    // Prepare may run before frame clear. No target writes or CPU GPU waits.
    bool prepare(const NativeTitleCardDimGpuPlan& p,uint64_t frame,U fbo,U color,U depth,std::string* err=nullptr)noexcept{
        if(!nativeTitleCardDimGpuPlanValid(p)||p.frame!=frame){if(err)*err="title dim semantic plan mismatch";return false;}if(!p.alpha)return true;
        try{if(!api_)api_.emplace();auto& a=*api_;if(a.GetError()){if(err)*err="title dim prior GL error";return false;}Bindings restore(a);if(!target(a,fbo,color,depth)){if(err)*err="title dim target mismatch";return false;}initialize(a);return !a.GetError();}catch(const std::exception& e){if(err)*err=e.what();return false;}
    }
    // Must run in the actual native title raster owner, at source slot155.
    bool draw(const NativeTitleCardDimGpuPlan& p,uint64_t frame,U fbo,U color,U depth,std::string* err=nullptr)noexcept{
        if(!prepare(p,frame,fbo,color,depth,err))return false;if(!p.alpha)return true;
        try{auto& a=*api_;Bindings restore(a);a.BindFramebuffer(DrawFbo,0);a.MemoryBarrier(FramebufferBarrier|ImageBarrier);
            a.UseProgram(program_);a.BindImageTexture(0,color,0,0,0,0x88ba,Rgba8);a.Uniform1ui(alpha_,p.alpha);if(a.GetError()){if(err)*err="title dim GPU bind failed";return false;}
            a.DispatchCompute(80,60,1);a.MemoryBarrier(FramebufferBarrier|ImageBarrier|TextureFetchBarrier);
            if(a.GetError()){if(err)*err="title dim GPU dispatch failed";return false;}return true;
        }catch(const std::exception& e){if(err)*err=e.what();return false;}
    }
    void shutdown()noexcept{if(program_&&api_)api_->DeleteProgram(program_);program_=0;alpha_=-1;api_.reset();}
};
#undef DRAKENGARD_CARD_DIM_CALL
}

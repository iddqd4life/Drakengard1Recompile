#pragma once
#include "native_field_gradient_scene.h"
#include <stdexcept>
#include <string>

namespace drakengard {
void* gpuProc(const char* name);
struct NativeFieldGradientDrawResult {size_t quads{},failed{};bool submitted{},diagnostic{};};
// Native GL gradient pass. Source rows are calculated by native CPU math
// and consumed as ordinary vertex colors. No depth write, texture, packet,
// GS buffer or overlay of a captured image. Call after world/deferred actors
// and before HUD. The alpha destination lane must receive raw GS alpha;
// secondary-source blending supplies the distinct /128 RGB factor.
class NativeFieldGradientRenderer {
#if defined(_WIN32)
#define GRAD_CALL __stdcall
#else
#define GRAD_CALL
#endif
    using U=uint32_t;using I=int32_t;using F=float;using B=uint8_t;
    struct Api {
        template<class T>static T load(const char* name){auto p=reinterpret_cast<T>(gpuProc(name));if(!p)throw std::runtime_error(name);return p;}
#define GRAD_FN(ret,name,...) using name##Type=ret(GRAD_CALL*)(__VA_ARGS__);name##Type name=load<name##Type>("gl" #name)
        GRAD_FN(U,CreateShader,U);GRAD_FN(void,ShaderSource,U,I,const char* const*,const I*);GRAD_FN(void,CompileShader,U);GRAD_FN(void,GetShaderiv,U,U,I*);GRAD_FN(void,GetShaderInfoLog,U,I,I*,char*);GRAD_FN(void,DeleteShader,U);
        GRAD_FN(U,CreateProgram);GRAD_FN(void,AttachShader,U,U);GRAD_FN(void,LinkProgram,U);GRAD_FN(void,GetProgramiv,U,U,I*);GRAD_FN(void,GetProgramInfoLog,U,I,I*,char*);GRAD_FN(void,DeleteProgram,U);GRAD_FN(void,UseProgram,U);GRAD_FN(I,GetUniformLocation,U,const char*);GRAD_FN(void,Uniform4fv,I,I,const F*);GRAD_FN(void,Uniform2f,I,F,F);
        GRAD_FN(void,GenVertexArrays,I,U*);GRAD_FN(void,DeleteVertexArrays,I,const U*);GRAD_FN(void,BindVertexArray,U);GRAD_FN(void,DrawArrays,U,I,I);
        GRAD_FN(void,GetIntegerv,U,I*);GRAD_FN(void,GetBooleanv,U,B*);GRAD_FN(B,IsEnabled,U);GRAD_FN(void,Enable,U);GRAD_FN(void,Disable,U);GRAD_FN(void,Viewport,I,I,I,I);GRAD_FN(void,BindFramebuffer,U,U);GRAD_FN(void,DepthMask,B);GRAD_FN(void,ColorMask,B,B,B,B);GRAD_FN(void,BlendFuncSeparate,U,U,U,U);GRAD_FN(void,BlendEquationSeparate,U,U);
#undef GRAD_FN
    };
#undef GRAD_CALL
    static constexpr std::array<U,7> capabilities{0x0be2,0x0b71,0x0b44,0x0c11,0x0bd0,0x8db9,0x0bf2}; // blend/depth/cull/scissor/dither/sRGB/logic-op
    struct Saved {
        Api& a;I fbo{},program{},vao{},srcRgb{},dstRgb{},srcAlpha{},dstAlpha{},eqRgb{},eqAlpha{};std::array<I,4> viewport{};
        B depthWrite{};std::array<B,4> colorMask{};std::array<B,7> enabled{};
        explicit Saved(Api& api):a(api){
            a.GetIntegerv(0x8ca6,&fbo);a.GetIntegerv(0x8b8d,&program);a.GetIntegerv(0x85b5,&vao);a.GetIntegerv(0x0ba2,viewport.data());
            a.GetIntegerv(0x80c9,&srcRgb);a.GetIntegerv(0x80c8,&dstRgb);a.GetIntegerv(0x80cb,&srcAlpha);a.GetIntegerv(0x80ca,&dstAlpha);a.GetIntegerv(0x8009,&eqRgb);a.GetIntegerv(0x883d,&eqAlpha);
            a.GetBooleanv(0x0b72,&depthWrite);a.GetBooleanv(0x0c23,colorMask.data());for(size_t i=0;i<enabled.size();++i)enabled[i]=a.IsEnabled(capabilities[i]);
        }
        ~Saved(){
            a.BlendEquationSeparate(U(eqRgb),U(eqAlpha));a.BlendFuncSeparate(U(srcRgb),U(dstRgb),U(srcAlpha),U(dstAlpha));a.DepthMask(depthWrite);a.ColorMask(colorMask[0],colorMask[1],colorMask[2],colorMask[3]);for(size_t i=0;i<enabled.size();++i)(enabled[i]?a.Enable:a.Disable)(capabilities[i]);
            a.BindVertexArray(U(vao));a.UseProgram(U(program));a.BindFramebuffer(0x8ca9,U(fbo));a.Viewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        }
    };
    std::unique_ptr<Api> a_;U program_{},vao_{};I rows_{-1},y_{-1};
    static constexpr const char* Vertex=R"GLSL(#version 430 core
uniform vec4 uRows[5];
uniform vec2 uY;
noperspective out vec4 vColor;
void main(){
    const int corners[6]=int[6](0,1,2,2,1,3);
    int quad=gl_VertexID/6,corner=corners[gl_VertexID%6];
    int column=quad/4,row=quad%4+(corner>>1);
    vec2 p=vec2(float(column+(corner&1))*64.,uY.x+float(row)*uY.y);
    gl_Position=vec4(p.x/320.-1.,1.-p.y/240.,0.,1.);
    vColor=uRows[row];
}
)GLSL";
    static constexpr const char* Fragment=R"GLSL(#version 430 core
noperspective in vec4 vColor;
layout(location=0,index=0) out vec4 color;
layout(location=0,index=1) out vec4 blendFactor;
void main(){
    // GS Gouraud interpolant is truncated before byte color blending.
    vec4 raw=clamp(floor(vColor),0.,255.);
    color=raw/255.;
    blendFactor=vec4(0.,0.,0.,raw.a/128.);
}
)GLSL";
    U compile(U kind,const char* code){auto& a=*a_;U s=a.CreateShader(kind);if(!s)throw std::runtime_error("Gradient shader allocation");a.ShaderSource(s,1,&code,nullptr);a.CompileShader(s);I ok{};a.GetShaderiv(s,0x8b81,&ok);if(!ok){char msg[2048]{};a.GetShaderInfoLog(s,sizeof(msg),nullptr,msg);a.DeleteShader(s);throw std::runtime_error(msg);}return s;}
    void initialize(){
        if(program_)return;auto& a=*a_;I maxDual{};a.GetIntegerv(0x88fc,&maxDual);if(maxDual<1)throw std::runtime_error("Gradient dual-source blend unavailable");
        U vs{},fs{},p{},vao{};
        try{vs=compile(0x8b31,Vertex);fs=compile(0x8b30,Fragment);p=a.CreateProgram();if(!p)throw std::runtime_error("Gradient program allocation");a.AttachShader(p,vs);a.AttachShader(p,fs);a.LinkProgram(p);I ok{};a.GetProgramiv(p,0x8b82,&ok);if(!ok){char msg[2048]{};a.GetProgramInfoLog(p,sizeof(msg),nullptr,msg);throw std::runtime_error(msg);}
            const I rows=a.GetUniformLocation(p,"uRows[0]"),y=a.GetUniformLocation(p,"uY");if(rows<0||y<0)throw std::runtime_error("Gradient uniforms missing");a.GenVertexArrays(1,&vao);if(!vao)throw std::runtime_error("Gradient VAO allocation");
            program_=p;vao_=vao;rows_=rows;y_=y;p=vao=0;
        }catch(...){if(p)a.DeleteProgram(p);if(vao)a.DeleteVertexArrays(1,&vao);if(vs)a.DeleteShader(vs);if(fs)a.DeleteShader(fs);throw;}
        a.DeleteShader(vs);a.DeleteShader(fs);
    }
public:
    NativeFieldGradientRenderer()=default;NativeFieldGradientRenderer(const NativeFieldGradientRenderer&)=delete;NativeFieldGradientRenderer& operator=(const NativeFieldGradientRenderer&)=delete;
    NativeFieldGradientDrawResult draw(const NativeFieldGradientSceneFrame& frame,uint32_t framebuffer,int32_t width,int32_t height,std::string* error=nullptr)noexcept {
        if(error)error->clear();NativeFieldGradientDrawResult result;
        try{
            if(!validNativeFieldGradientSceneFrame(frame)||width<=0||height<=0)throw std::runtime_error("Invalid gradient frame/viewport");
            if(!frame.enabled)return result;
            NativeFieldGradientQuads quads;if(!buildNativeFieldGradient(frame.input,quads))throw std::runtime_error("Unsupported gradient input");
            std::array<F,20> colors{};
            for(size_t row=0;row<5;++row){const auto& c=row==4?quads[3][2].rgba:quads[row][0].rgba;if(c[3]>128)throw std::runtime_error("Unverified gradient alpha above 128");for(size_t channel=0;channel<4;++channel)colors[row*4+channel]=c[channel];}
            if(!a_)a_=std::make_unique<Api>();auto& a=*a_;Saved restore(a);initialize();
            a.BindFramebuffer(0x8ca9,framebuffer);a.Viewport(0,0,width,height);a.UseProgram(program_);a.BindVertexArray(vao_);
            a.Enable(0x0be2);for(size_t i=1;i<capabilities.size();++i)a.Disable(capabilities[i]);a.DepthMask(0);a.ColorMask(1,1,1,1);
            // GS ALPHA 0x44: (Cs-Cd)*As/128+Cd. FB_ONLY writes color and raw
            // alpha; source factor comes from second fragment output, not raw alpha/255.
            a.BlendEquationSeparate(0x8006,0x8006);a.BlendFuncSeparate(0x8589,0x88fb,1,0);
            a.Uniform4fv(rows_,5,colors.data());a.Uniform2f(y_,F(quads[0][0].y),F(quads[0][2].y-quads[0][0].y));a.DrawArrays(4,0,240);
            result.quads=40;result.submitted=true;return result;
        }catch(const std::exception& e){if(error)*error=e.what();result.failed=frame.enabled?40:1;result.diagnostic=true;return result;}catch(...){if(error)*error="Gradient draw failed";result.failed=frame.enabled?40:1;result.diagnostic=true;return result;}
    }
    // Explicit shutdown on the owning GL context, as with other native passes.
    void shutdown()noexcept{if(!a_)return;if(vao_)a_->DeleteVertexArrays(1,&vao_);if(program_)a_->DeleteProgram(program_);program_=vao_=0;rows_=y_=-1;a_.reset();}
};
} // namespace drakengard

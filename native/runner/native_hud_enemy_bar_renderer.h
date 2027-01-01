#pragma once
#include "native_hud_enemy_bar_order.h"
#include "native_scene_depth.h"
#include <array>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace drakengard {
void* gpuProc(const char* name);
struct NativeHudEnemyBarDrawResult {size_t drawn{},alphaRejected{},failed{};bool complete{};size_t diagnosticBlendRounding{};};
// GL owner-context-only, no clear, no guest resource, no guessed depth. The
// original tested bar uses FRAME_2=0xa0050 (CT32, FBMSK=0), ZBUF_2=0x3a0000e6
// (Z16S, ZMSK=0), FBA_2=0, TEST_2=0x5008b, ALPHA_2=0x8000000044, PRIM0x246.
// Native shared logical depth16 is inverted (D16 or D24 backing), so GEQUAL maps to GL_LEQUAL. Alpha <=8
// keeps color/depth; passing fragments store raw alpha and new depth. RGB
// fixed-function rounding is diagnostic vs original signed integer blending.
class NativeHudEnemyBarRenderer {
#ifdef _WIN32
#define BAR_CALL __stdcall
#else
#define BAR_CALL
#endif
    using U=uint32_t;using I=int32_t;using F=float;using B=uint8_t;
    struct Api {
#define BAR_FN(ret,name,...) using name##Type=ret(BAR_CALL*)(__VA_ARGS__);name##Type name=reinterpret_cast<name##Type>(gpuProc("gl" #name))
        BAR_FN(U,CreateShader,U);BAR_FN(void,ShaderSource,U,I,const char* const*,const I*);BAR_FN(void,CompileShader,U);BAR_FN(void,GetShaderiv,U,U,I*);BAR_FN(void,GetShaderInfoLog,U,I,I*,char*);BAR_FN(void,DeleteShader,U);
        BAR_FN(U,CreateProgram);BAR_FN(void,AttachShader,U,U);BAR_FN(void,LinkProgram,U);BAR_FN(void,GetProgramiv,U,U,I*);BAR_FN(void,GetProgramInfoLog,U,I,I*,char*);BAR_FN(void,DeleteProgram,U);BAR_FN(void,UseProgram,U);BAR_FN(I,GetUniformLocation,U,const char*);
        BAR_FN(void,Uniform4fv,I,I,const F*);BAR_FN(void,Uniform4uiv,I,I,const U*);BAR_FN(void,Uniform1ui,I,U);BAR_FN(void,Uniform2f,I,F,F);
        BAR_FN(void,GenVertexArrays,I,U*);BAR_FN(void,BindVertexArray,U);BAR_FN(void,DeleteVertexArrays,I,const U*);BAR_FN(void,DrawArrays,U,I,I);
        BAR_FN(void,GetIntegerv,U,I*);BAR_FN(void,GetBooleanv,U,B*);BAR_FN(B,IsEnabled,U);BAR_FN(void,Enable,U);BAR_FN(void,Disable,U);
        BAR_FN(void,Viewport,I,I,I,I);BAR_FN(void,BindFramebuffer,U,U);BAR_FN(U,CheckFramebufferStatus,U);BAR_FN(void,GetFramebufferAttachmentParameteriv,U,U,U,I*);
        BAR_FN(void,DepthMask,B);BAR_FN(void,DepthFunc,U);BAR_FN(void,ColorMask,B,B,B,B);BAR_FN(void,BlendFuncSeparate,U,U,U,U);BAR_FN(void,BlendEquationSeparate,U,U);
#undef BAR_FN
    };
#undef BAR_CALL
    static constexpr U DrawFbo=0x8ca9;
    static constexpr std::array<U,7> caps{0x0be2,0x0b71,0x0b44,0x0c11,0x0bd0,0x8db9,0x8c89}; // blend,depth,cull,scissor,dither,sRGB,rasterizer discard
    struct Saved {
        Api& a;I fbo{},program{},vao{},depthFunc{},srcRgb{},dstRgb{},srcAlpha{},dstAlpha{},eqRgb{},eqAlpha{};std::array<I,4> viewport{};
        B depthWrite{};std::array<B,4> colorMask{};std::array<B,caps.size()> enabled{};
        explicit Saved(Api& api):a(api){a.GetIntegerv(0x8ca6,&fbo);a.GetIntegerv(0x8b8d,&program);a.GetIntegerv(0x85b5,&vao);a.GetIntegerv(0x0ba2,viewport.data());a.GetIntegerv(0x0b74,&depthFunc);
            a.GetIntegerv(0x80c9,&srcRgb);a.GetIntegerv(0x80c8,&dstRgb);a.GetIntegerv(0x80cb,&srcAlpha);a.GetIntegerv(0x80ca,&dstAlpha);a.GetIntegerv(0x8009,&eqRgb);a.GetIntegerv(0x883d,&eqAlpha);
            a.GetBooleanv(0x0b72,&depthWrite);a.GetBooleanv(0x0c23,colorMask.data());for(size_t i=0;i<caps.size();++i)enabled[i]=a.IsEnabled(caps[i]);}
        ~Saved(){a.BlendEquationSeparate(U(eqRgb),U(eqAlpha));a.BlendFuncSeparate(U(srcRgb),U(dstRgb),U(srcAlpha),U(dstAlpha));a.DepthMask(depthWrite);a.DepthFunc(U(depthFunc));a.ColorMask(colorMask[0],colorMask[1],colorMask[2],colorMask[3]);
            for(size_t i=0;i<caps.size();++i)(enabled[i]?a.Enable:a.Disable)(caps[i]);a.BindVertexArray(U(vao));a.UseProgram(U(program));a.BindFramebuffer(DrawFbo,U(fbo));a.Viewport(viewport[0],viewport[1],viewport[2],viewport[3]);}
    };
    std::unique_ptr<Api> a_;U program_{},vao_{};I rect16_{-1},canvas_{-1},rgba_{-1},depth_{-1};
    U compile(U kind,const std::string& code){auto& a=*a_;const U shader=a.CreateShader(kind);const char* p=code.c_str();if(!shader)throw std::runtime_error("Enemy bar shader create failed");a.ShaderSource(shader,1,&p,nullptr);a.CompileShader(shader);I ok{};a.GetShaderiv(shader,0x8b81,&ok);if(!ok){char log[4096]{};a.GetShaderInfoLog(shader,sizeof(log),nullptr,log);a.DeleteShader(shader);throw std::runtime_error(log);}return shader;}
    void initialize(){if(program_)return;auto& a=*a_;I dual{};a.GetIntegerv(0x88fc,&dual);if(dual<1)throw std::runtime_error("Enemy bar requires dual-source blend");U vs=0,fs=0,p=0;
        try{
            vs=compile(0x8b31,R"GLSL(#version 430 core
uniform vec4 uRect16;
uniform vec2 uCanvas;
void main(){vec2 corner=vec2(gl_VertexID&1,gl_VertexID>>1);vec2 xy=mix(uRect16.xy,uRect16.zw,corner)/16.0;
    gl_Position=vec4(xy.x/uCanvas.x*2.0-1.0,1.0-xy.y/uCanvas.y*2.0,0.0,1.0);}
)GLSL");
            fs=compile(0x8b30,"#version 430 core\n"+std::string(nativeSceneDepthGlsl)+R"GLSL(
uniform uvec4 uRgba;
uniform uint uDepth;
layout(location=0,index=0) out vec4 outColor;
layout(location=0,index=1) out vec4 outFactor;
void main(){if(uRgba.a<=8u||!nativeSceneDepth16InRange(uDepth))discard;
    gl_FragDepth=nativeSceneDepth16(uDepth);
    outColor=vec4(uRgba)/255.0;outFactor=vec4(0.0,0.0,0.0,float(uRgba.a)/128.0);}
)GLSL");
            p=a.CreateProgram();if(!p)throw std::runtime_error("Enemy bar program create failed");a.AttachShader(p,vs);a.AttachShader(p,fs);a.LinkProgram(p);I ok{};a.GetProgramiv(p,0x8b82,&ok);if(!ok){char log[4096]{};a.GetProgramInfoLog(p,sizeof(log),nullptr,log);throw std::runtime_error(log);}
            rect16_=a.GetUniformLocation(p,"uRect16");canvas_=a.GetUniformLocation(p,"uCanvas");rgba_=a.GetUniformLocation(p,"uRgba");depth_=a.GetUniformLocation(p,"uDepth");if(rect16_<0||canvas_<0||rgba_<0||depth_<0)throw std::runtime_error("Enemy bar shader uniforms missing");
            a.GenVertexArrays(1,&vao_);if(!vao_)throw std::runtime_error("Enemy bar VAO failed");program_=p;p=0;
        }catch(...){if(p)a.DeleteProgram(p);if(vs)a.DeleteShader(vs);if(fs)a.DeleteShader(fs);throw;}a.DeleteShader(vs);a.DeleteShader(fs);
    }
public:
    NativeHudEnemyBarRenderer()=default;NativeHudEnemyBarRenderer(const NativeHudEnemyBarRenderer&)=delete;NativeHudEnemyBarRenderer& operator=(const NativeHudEnemyBarRenderer&)=delete;
    NativeHudEnemyBarDrawResult draw(std::span<const NativeHudEnemyBarQuad> orderedRange,U framebuffer,I width,I height,bool verifiedSharedDepth16,F canvasWidth=640,F canvasHeight=480,std::string* error=nullptr){
        NativeHudEnemyBarDrawResult result{};if(error)error->clear();const auto fail=[&](const char* why){result.failed=orderedRange.size()-result.drawn-result.alphaRejected;if(error&&error->empty())*error=why;return result;};
        if(orderedRange.empty()){result.complete=true;return result;}
        if(!verifiedSharedDepth16||!framebuffer||width<=0||height<=0||!std::isfinite(canvasWidth)||!std::isfinite(canvasHeight)||canvasWidth<=0||canvasHeight<=0||orderedRange.size()>640)return fail("Enemy bar requires verified shared depth16 target");
        // Fail closed on unsupported Z rather than draw an always-on-top bar.
        for(const auto& q:orderedRange)if(q.depth>65535u||q.rgba[3]>128||q.rect16[0]>=q.rect16[2]||q.rect16[1]>=q.rect16[3])return fail("Enemy bar depth/rectangle out of supported range");
        try{if(!a_)a_=std::make_unique<Api>();auto& a=*a_;Saved restore(a);initialize();a.BindFramebuffer(DrawFbo,framebuffer);
            I bits{};a.GetFramebufferAttachmentParameteriv(DrawFbo,0x8d00,0x8216,&bits);if((bits!=16&&bits!=24)||a.CheckFramebufferStatus(DrawFbo)!=0x8cd5)return fail("Enemy bar framebuffer lacks complete logical depth16-compatible attachment");
            a.Viewport(0,0,width,height);a.UseProgram(program_);a.BindVertexArray(vao_);a.Uniform2f(canvas_,canvasWidth,canvasHeight);
            a.Enable(0x0be2);a.Enable(0x0b71);for(size_t i=2;i<caps.size();++i)a.Disable(caps[i]);a.DepthFunc(0x0203);a.DepthMask(1);a.ColorMask(1,1,1,1);
            // Dual source: RGB blend factor is A/128, destination alpha stores raw A/255.
            a.BlendEquationSeparate(0x8006,0x8006);a.BlendFuncSeparate(0x8589,0x88fb,1,0);
            for(const auto& q:orderedRange){if(q.rgba[3]<=8){++result.alphaRejected;continue;}
                const std::array<F,4> rect{F(q.rect16[0]),F(q.rect16[1]),F(q.rect16[2]),F(q.rect16[3])};const std::array<U,4> rgba{q.rgba[0],q.rgba[1],q.rgba[2],q.rgba[3]};
                a.Uniform4fv(rect16_,1,rect.data());a.Uniform4uiv(rgba_,1,rgba.data());a.Uniform1ui(depth_,q.depth);a.DrawArrays(0x0005,0,4);++result.drawn;if(q.rgba[3]!=128)++result.diagnosticBlendRounding;
            }
        }catch(const std::exception& e){return fail(e.what());}
        result.complete=result.drawn+result.alphaRejected==orderedRange.size();return result;
    }
    void shutdown(){if(!a_)return;if(vao_)a_->DeleteVertexArrays(1,&vao_);if(program_)a_->DeleteProgram(program_);vao_=program_=0;a_.reset();}
};
} // namespace drakengard

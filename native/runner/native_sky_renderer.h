#pragma once
#include "native_sky_assets.h"
#include "native_sky_projection.h"
#include "native_sky_sun.h"
#include <array>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace drakengard {
void* gpuProc(const char* name);
struct NativeSkyDrawResult { size_t quads{},failed{}; bool submitted{}; };
// Native GL consumer of original private sky texture + semantic sky quads.
// Call on the same graphics context as other scene passes, after clear and
// before terrain/actors/HUD. Does not clear or write world depth. Current
// CPU projection and nearest indexed sampling require live parity validation.
class NativeSkyRenderer {
#if defined(_WIN32)
#define SKY_CALL __stdcall
#else
#define SKY_CALL
#endif
    using U=uint32_t;using I=int32_t;using F=float;using B=uint8_t;
    struct Api {
#define SKY_FN(ret,name,...) using name##Type=ret(SKY_CALL*)(__VA_ARGS__); name##Type name=reinterpret_cast<name##Type>(gpuProc("gl" #name))
        SKY_FN(void,GenBuffers,I,U*);SKY_FN(void,DeleteBuffers,I,const U*);SKY_FN(void,BindBuffer,U,U);SKY_FN(void,BindBufferBase,U,U,U);SKY_FN(void,BufferData,U,ptrdiff_t,const void*,U);
        SKY_FN(U,CreateShader,U);SKY_FN(void,ShaderSource,U,I,const char* const*,const I*);SKY_FN(void,CompileShader,U);SKY_FN(void,GetShaderiv,U,U,I*);SKY_FN(void,GetShaderInfoLog,U,I,I*,char*);SKY_FN(void,DeleteShader,U);
        SKY_FN(U,CreateProgram);SKY_FN(void,AttachShader,U,U);SKY_FN(void,LinkProgram,U);SKY_FN(void,GetProgramiv,U,U,I*);SKY_FN(void,GetProgramInfoLog,U,I,I*,char*);SKY_FN(void,DeleteProgram,U);SKY_FN(void,UseProgram,U);SKY_FN(I,GetUniformLocation,U,const char*);SKY_FN(void,Uniform2f,I,F,F);SKY_FN(void,Uniform1ui,I,U);
        SKY_FN(void,GenVertexArrays,I,U*);SKY_FN(void,BindVertexArray,U);SKY_FN(void,DeleteVertexArrays,I,const U*);SKY_FN(void,DrawArrays,U,I,I);
        SKY_FN(void,GetIntegerv,U,I*);SKY_FN(void,GetIntegeri_v,U,U,I*);SKY_FN(void,GetBooleanv,U,B*);SKY_FN(B,IsEnabled,U);SKY_FN(void,Enable,U);SKY_FN(void,Disable,U);
        SKY_FN(void,Viewport,I,I,I,I);SKY_FN(void,BindFramebuffer,U,U);SKY_FN(void,DepthMask,B);SKY_FN(void,ColorMask,B,B,B,B);SKY_FN(void,BlendFuncSeparate,U,U,U,U);SKY_FN(void,BlendEquationSeparate,U,U);
#undef SKY_FN
    };
#undef SKY_CALL
    static constexpr U Ssbo=0x90d2,DrawFbo=0x8ca9;
    static constexpr std::array<U,6> capabilities{0x0be2,0x0b71,0x0b44,0x0c11,0x0bd0,0x8db9}; // blend,depth,cull,scissor,dither,sRGB
    struct Saved {
        Api& a;I fbo{},program{},vao{},ssbo{},ssbo0{},ssbo1{};std::array<I,4> viewport{};
        I sourceRgb{},destRgb{},sourceAlpha{},destAlpha{},eqRgb{},eqAlpha{};B depthWrite{};std::array<B,4> colorMask{};std::array<B,6> enable{};
        explicit Saved(Api& api):a(api){
            a.GetIntegerv(0x8ca6,&fbo);a.GetIntegerv(0x8b8d,&program);a.GetIntegerv(0x85b5,&vao);a.GetIntegerv(0x90d3,&ssbo);a.GetIntegeri_v(0x90d3,0,&ssbo0);a.GetIntegeri_v(0x90d3,1,&ssbo1);
            a.GetIntegerv(0x0ba2,viewport.data());a.GetIntegerv(0x80c9,&sourceRgb);a.GetIntegerv(0x80c8,&destRgb);a.GetIntegerv(0x80cb,&sourceAlpha);a.GetIntegerv(0x80ca,&destAlpha);a.GetIntegerv(0x8009,&eqRgb);a.GetIntegerv(0x883d,&eqAlpha);
            a.GetBooleanv(0x0b72,&depthWrite);a.GetBooleanv(0x0c23,colorMask.data());for(size_t i=0;i<enable.size();++i)enable[i]=a.IsEnabled(capabilities[i]);
        }
        ~Saved(){
            a.BlendEquationSeparate(U(eqRgb),U(eqAlpha));a.BlendFuncSeparate(U(sourceRgb),U(destRgb),U(sourceAlpha),U(destAlpha));a.DepthMask(depthWrite);a.ColorMask(colorMask[0],colorMask[1],colorMask[2],colorMask[3]);for(size_t i=0;i<enable.size();++i)(enable[i]?a.Enable:a.Disable)(capabilities[i]);
            a.BindBufferBase(Ssbo,0,U(ssbo0));a.BindBufferBase(Ssbo,1,U(ssbo1));a.BindBuffer(Ssbo,U(ssbo));a.BindVertexArray(U(vao));a.UseProgram(U(program));a.BindFramebuffer(DrawFbo,U(fbo));a.Viewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        }
    };
    std::unique_ptr<Api> a_;
    U program_{},vao_{},texture_{},vertices_{};I canvas_{-1},sunLayer_{-1};uint64_t uploads_{};bool assetReady_{};std::vector<uint8_t> assetBytes_;
    static std::string vertexShader(){return R"GLSL(#version 430 core
layout(std430,binding=1) readonly buffer SkyVertices { vec4 skyVertex[]; };
uniform vec2 uCanvas;
out vec2 uv;
out float opacity;
void main(){
    vec4 p=skyVertex[gl_VertexID*2];
    gl_Position=vec4(p.x/uCanvas.x*2.-1.,1.-p.y/uCanvas.y*2.,0.,1.);
    uv=p.zw;opacity=skyVertex[gl_VertexID*2+1].x;
}
)GLSL";}
    static std::string fragmentShader(){return "#version 430 core\n"+std::string(nativeHudSampleGlsl)+R"GLSL(
in vec2 uv;
in float opacity;
out vec4 color;
// Secondary sky source 64x64 PSMT4 layers: TEX1=0x60 linear, inset UV.
uniform uint uSunLayer; // 0 ring, 1 first normal blend, 2 second additive
uvec4 sampleSun(vec2 uv) {
    uint t=uSunLayer==1u?0x1e0u:0xaa0u,p=uSunLayer==1u?0x1360u:0x1460u;
    ivec2 q=ivec2(floor((uv-0.5)*16.0)),i=q>>4;uvec2 f=uvec2(q&15);
    uvec2 p00=uvec2(clamp(i,ivec2(0),ivec2(63))),p10=uvec2(clamp(i+ivec2(1,0),ivec2(0),ivec2(63)));
    uvec2 p01=uvec2(clamp(i+ivec2(0,1),ivec2(0),ivec2(63))),p11=uvec2(clamp(i+ivec2(1),ivec2(0),ivec2(63)));
    uvec4 a=sampleNativeHudRaw(t,p,4u,64u,p00),b=sampleNativeHudRaw(t,p,4u,64u,p10);
    uvec4 c=sampleNativeHudRaw(t,p,4u,64u,p01),d=sampleNativeHudRaw(t,p,4u,64u,p11);
    return ((a*(16u-f.x)+b*f.x)*(16u-f.y)+(c*(16u-f.x)+d*f.x)*f.y+uvec4(128u))>>8u;
}
void main(){
    // Original sky primitive: repeat U, clamp V; nearest indexed sample.
    // Texel source and CSM1 CLUT are original validated private efsky_a.zim.
    uvec2 xy=uvec2(mod(floor(uv.x),1024.),clamp(floor(uv.y),0.,319.));
    uvec4 raw=uSunLayer==0u?sampleNativeHudRaw(352u,328224u,8u,1024u,xy):sampleSun(uv);
    // RGB modulation 128/128 is unity. Original palette alpha128; fade from
    // interpolated vertex alpha/128. No forced world lighting or fog.
    color=vec4(vec3(raw.rgb)/255.,clamp(float(raw.a)/128.*opacity,0.,1.));
}
)GLSL";}
    U compile(U kind,const std::string& code){
        auto& a=*a_;const U shader=a.CreateShader(kind);const char* p=code.c_str();if(!shader)throw std::runtime_error("Sky shader create failed");a.ShaderSource(shader,1,&p,nullptr);a.CompileShader(shader);I ok{};a.GetShaderiv(shader,0x8b81,&ok);
        if(!ok){char log[4096]{};a.GetShaderInfoLog(shader,sizeof(log),nullptr,log);a.DeleteShader(shader);throw std::runtime_error(log);}return shader;
    }
    void initialize(){
        if(program_)return;auto& a=*a_;U vs=0,fs=0,p=0,vao=0,buffers[2]{};
        try{vs=compile(0x8b31,vertexShader());fs=compile(0x8b30,fragmentShader());p=a.CreateProgram();if(!p)throw std::runtime_error("Sky shader program failed");a.AttachShader(p,vs);a.AttachShader(p,fs);a.LinkProgram(p);I ok{};a.GetProgramiv(p,0x8b82,&ok);if(!ok){char log[4096]{};a.GetProgramInfoLog(p,sizeof(log),nullptr,log);throw std::runtime_error(log);}
            const I canvas=a.GetUniformLocation(p,"uCanvas"),sunLayer=a.GetUniformLocation(p,"uSunLayer");if(canvas<0||sunLayer<0)throw std::runtime_error("Sky canvas uniform missing");a.GenVertexArrays(1,&vao);a.GenBuffers(2,buffers);if(!vao||!buffers[0]||!buffers[1])throw std::runtime_error("Sky resource allocation failed");
            program_=p;vao_=vao;texture_=buffers[0];vertices_=buffers[1];canvas_=canvas;sunLayer_=sunLayer;p=vao=buffers[0]=buffers[1]=0;
        }catch(...){if(p)a.DeleteProgram(p);if(vs)a.DeleteShader(vs);if(fs)a.DeleteShader(fs);if(vao)a.DeleteVertexArrays(1,&vao);if(buffers[0]||buffers[1])a.DeleteBuffers(2,buffers);throw;}
        a.DeleteShader(vs);a.DeleteShader(fs);
    }
    void uploadAsset(const NativeSkyAsset& asset){
        if(assetReady_&&assetBytes_==asset.zim)return;
        if(!nativeSkyTextureLayout(asset)||(!nativeSkyRuntimeAssetsEnabled()&&nativeSkyDigest(asset.zim)!=0x353ec257b44eaa98ull))throw std::runtime_error("Unverified sky texture");
        auto& a=*a_;a.BindBuffer(Ssbo,texture_);a.BufferData(Ssbo,ptrdiff_t(asset.zim.size()),asset.zim.data(),0x88e4);assetBytes_=asset.zim;assetReady_=true;++uploads_;
    }
public:
    NativeSkyRenderer()=default;NativeSkyRenderer(const NativeSkyRenderer&)=delete;NativeSkyRenderer& operator=(const NativeSkyRenderer&)=delete;
    uint64_t assetUploads()const noexcept{return uploads_;}
    NativeSkyDrawResult draw(const NativeSkyProjection& sky,const NativeSkyAsset& asset,U framebuffer,I width,I height,F canvasWidth=640,F canvasHeight=480,std::string* error=nullptr){
        NativeSkyDrawResult result{};if(error)error->clear();
        const auto report=[&](const char* p){if(error)*error=p;result.failed=sky.quads.size();};
        if(width<=0||height<=0||!(canvasWidth>0)||!(canvasHeight>0)||sky.quads.size()>640){report("Invalid sky viewport or quad count");return result;}
        if(sky.quads.empty()){result.submitted=true;return result;}
        try{
            std::vector<std::array<float,8>> vertices;vertices.reserve(sky.quads.size()*6);
            constexpr std::array<unsigned,6> order{0,1,2,2,1,3};
            for(const auto& q:sky.quads)for(unsigned j:order){const auto& v=q.vertices[j];if(!std::isfinite(v.x)||!std::isfinite(v.y)||!std::isfinite(v.u)||!std::isfinite(v.v)||v.alpha>128)throw std::runtime_error("Unsupported sky vertex");vertices.push_back({v.x,v.y,v.u,v.v,float(v.alpha)/128.f,0,0,0});}
            if(!a_)a_=std::make_unique<Api>();auto& a=*a_;Saved restore(a);initialize();uploadAsset(asset);
            a.BindFramebuffer(DrawFbo,framebuffer);a.Viewport(0,0,width,height);a.UseProgram(program_);a.BindVertexArray(vao_);
            a.Enable(0x0be2);for(size_t i=1;i<capabilities.size();++i)a.Disable(capabilities[i]);a.DepthMask(0);a.ColorMask(1,1,1,1);
            // GS ALPHA 0x44: (Cs-Cd)*As+Cd. Preserve destination alpha; sky
            // is not a world depth or postprocess texture.
            a.BlendEquationSeparate(0x8006,0x8006);a.BlendFuncSeparate(0x0302,0x0303,0,1);a.Uniform2f(canvas_,canvasWidth,canvasHeight);a.Uniform1ui(sunLayer_,0u);
            a.BindBufferBase(Ssbo,0,texture_);a.BindBuffer(Ssbo,vertices_);a.BufferData(Ssbo,ptrdiff_t(vertices.size()*sizeof(vertices[0])),vertices.data(),0x88e0);a.BindBufferBase(Ssbo,1,vertices_);
            a.DrawArrays(0x0004,0,I(vertices.size()));result.quads=sky.quads.size();result.submitted=true;
        }catch(const std::exception& e){report(e.what());}
        return result;
    }
    NativeSkyDrawResult drawSun(const NativeSkySunFrame& sun,NativeSkyViewport origin,U framebuffer,I width,I height,F canvasWidth,F canvasHeight,std::string* error=nullptr){
        NativeSkyDrawResult result{};if(error)error->clear();
        if(!sun.asset||!nativeSunSourceLayout(sun.asset->bytes)||!sun.frameId||width<=0||height<=0||!(canvasWidth>0)||!(canvasHeight>0))return {0,2,false};
        try{
            if(!a_)a_=std::make_unique<Api>();auto& a=*a_;Saved restore(a);initialize();
            if(!assetReady_||assetBytes_!=sun.asset->bytes){a.BindBuffer(Ssbo,texture_);a.BufferData(Ssbo,ptrdiff_t(sun.asset->bytes.size()),sun.asset->bytes.data(),0x88e4);assetBytes_=sun.asset->bytes;assetReady_=true;++uploads_;}
            a.BindFramebuffer(DrawFbo,framebuffer);a.Viewport(0,0,width,height);a.UseProgram(program_);a.BindVertexArray(vao_);
            a.Enable(0x0be2);for(size_t i=1;i<capabilities.size();++i)a.Disable(capabilities[i]);a.DepthMask(0);a.ColorMask(1,1,1,1);
            a.BlendEquationSeparate(0x8006,0x8006);a.Uniform2f(canvas_,canvasWidth,canvasHeight);a.BindBufferBase(Ssbo,0,texture_);
            constexpr std::array<unsigned,6> order{0,1,2,2,1,3};
            for(unsigned layer=0;layer<2;++layer){std::array<std::array<float,8>,6> verts{};
                for(size_t j=0;j<order.size();++j){const auto& v=sun.quads[layer][order[j]];verts[j]={float(v.x)/16.f-origin.originX,float(v.y)/16.f-origin.originY,float(v.u)/16.f,float(v.v)/16.f,1.f,0,0,0};}
                // Original ALPHA2 0x44 then 0x48: source-over then additive.
                a.BlendFuncSeparate(0x0302,layer?1u:0x0303u,0,1);a.Uniform1ui(sunLayer_,layer+1u);
                a.BindBuffer(Ssbo,vertices_);a.BufferData(Ssbo,ptrdiff_t(sizeof(verts)),verts.data(),0x88e0);a.BindBufferBase(Ssbo,1,vertices_);a.DrawArrays(0x0004,0,6);++result.quads;
            }
            result.submitted=result.quads==2;
        }catch(const std::exception& e){if(error)*error=e.what();result.failed=2-result.quads;}
        return result;
    }
    void shutdown(){if(!a_)return;U buffers[2]{texture_,vertices_};a_->DeleteBuffers(2,buffers);if(vao_)a_->DeleteVertexArrays(1,&vao_);if(program_)a_->DeleteProgram(program_);program_=vao_=texture_=vertices_=0;assetReady_=false;assetBytes_.clear();uploads_=0;a_.reset();}
};
} // namespace drakengard

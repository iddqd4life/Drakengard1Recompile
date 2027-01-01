#pragma once
#include "native_hud_scene.h"
#include "native_sprite_corners.h"
#include "native_aerial_effect_renderer.h"
#include "native_hud_title_sampling.h"
#include "native_hud_font.h"
#include "native_hud_player_health.h"
#include "native_hud_bonus_state.h"
#include "native_pause_simple_map.h"
#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

namespace drakengard {
void* gpuProc(const char* name);
// Translation of nativeSpriteMath's bounded scalar reducer and kernels.
// This is ordinary float arithmetic, not an emulation of PS2 instructions.
// Each operation is isolated and precise to prevent contraction/reassociation;
// GPU/compiler implementations can still differ in their final rounding.
inline constexpr std::string_view nativeSpriteMathGlsl=R"GLSL(
float nbits(uint x) { return uintBitsToFloat(x); }
float nnormal(float x) {
    uint b=floatBitsToUint(x);
    return (b&0x7f800000u)!=0u?x:uintBitsToFloat(b&0x80000000u);
}
float nadd(float a,float b) { precise float r=a+b; return nnormal(r); }
float nsub(float a,float b) { precise float r=a-b; return nnormal(r); }
float nmul(float a,float b) { precise float r=a*b; return nnormal(r); }
float nneg(float a) { return uintBitsToFloat(floatBitsToUint(a)^0x80000000u); }
float ncosKernel(float x,float y) {
    uint a=floatBitsToUint(x)&0x7fffffffu;
    if(a<=0x31ffffffu)return 1.0;
    float z=nmul(x,x),p=nbits(0xad47d74eu);
    p=nadd(nmul(z,p),nbits(0x310f74f5u)); p=nadd(nmul(z,p),nbits(0xb493f27bu));
    p=nadd(nmul(z,p),nbits(0x37d00d00u)); p=nadd(nmul(z,p),nbits(0xbab60b60u));
    p=nadd(nmul(z,p),nbits(0x3d2aaaaau));
    float zp=nmul(z,p),t=nsub(nmul(z,zp),nmul(x,y)),h=nmul(z,0.5);
    if(a<=0x3e999999u)return nsub(1.0,nsub(h,t));
    float q=a>0x3f480000u?nbits(0x3e900000u):nbits(a-0x01000000u);
    return nsub(nsub(1.0,q),nsub(nsub(h,q),t));
}
float nsinKernel(float x,float y,bool tail) {
    uint a=floatBitsToUint(x)&0x7fffffffu;
    if(a<=0x31ffffffu)return x;
    float z=nmul(x,x),v=nmul(z,x),p=nbits(0x2f2ec9d2u);
    p=nadd(nmul(z,p),nbits(0xb2d72f34u)); p=nadd(nmul(z,p),nbits(0x3638ef1au));
    p=nadd(nmul(z,p),nbits(0xb9500d01u)); p=nadd(nmul(z,p),nbits(0x3c088889u));
    float s1=nbits(0xbe2aaaaau);
    if(!tail)return nadd(x,nmul(v,nadd(nmul(z,p),s1)));
    return nsub(x,nsub(nsub(nmul(z,nsub(nmul(y,0.5),nmul(v,p))),y),nmul(v,s1)));
}
bool nsincos(float angle,out float s,out float c) {
    uint bits=floatBitsToUint(angle),k=bits&0x7fffffffu; bool negative=(bits>>31u)!=0u;
    if(k>0x43490f80u)return false;
    float x=angle,y=0.0;int quadrant=0;
    if(k>0x3f490fd8u) {
        float p1=nbits(0x3fc90f80u),p1t=nbits(0x37354442u),p2=nbits(0x373543ffu),p2t=nbits(0x2e85a308u);
        if(k<=0x4016cbe3u) {
            float z=negative?nadd(angle,p1):nsub(angle,p1),d=p1t;
            if((k&0xfffffff0u)==0x3fc90fd0u){z=negative?nadd(z,p2):nsub(z,p2);d=p2t;}
            float y0=negative?nadd(z,d):nsub(z,d);
            x=y0;y=negative?nadd(nsub(z,y0),d):nsub(nsub(z,y0),d);quadrant=negative?-1:1;
        } else {
            float a=nbits(k);int n=int(nadd(nmul(a,nbits(0x3f22f984u)),0.5));
            float nf=float(n),z=nsub(a,nmul(nf,p1)),w=nmul(nf,p1t),y0=nsub(z,w);
            int loss=int(k>>23u)-int((floatBitsToUint(y0)>>23u)&255u);
            uint tableValue=0u;
            switch(n){
              case 1:tableValue=0x3fc90f00u;break;case 2:tableValue=0x40490f00u;break;case 3:tableValue=0x4096cb00u;break;
              case 4:tableValue=0x40c90f00u;break;case 5:tableValue=0x40fb5300u;break;case 6:tableValue=0x4116cb00u;break;
              case 7:tableValue=0x412fed00u;break;case 8:tableValue=0x41490f00u;break;case 9:tableValue=0x41623100u;break;
              case 10:tableValue=0x417b5300u;break;case 11:tableValue=0x418a3a00u;break;case 12:tableValue=0x4196cb00u;break;
              case 13:tableValue=0x41a35c00u;break;case 14:tableValue=0x41afed00u;break;case 15:tableValue=0x41bc7e00u;break;
              case 16:tableValue=0x41c90f00u;break;case 17:tableValue=0x41d5a000u;break;case 18:tableValue=0x41e23100u;break;
              case 19:tableValue=0x41eec200u;break;case 20:tableValue=0x41fb5300u;break;case 21:tableValue=0x4203f200u;break;
              case 22:tableValue=0x420a3a00u;break;case 23:tableValue=0x42108300u;break;case 24:tableValue=0x4216cb00u;break;
              case 25:tableValue=0x421d1400u;break;case 26:tableValue=0x42235c00u;break;case 27:tableValue=0x4229a500u;break;
              case 28:tableValue=0x422fed00u;break;case 29:tableValue=0x42363600u;break;case 30:tableValue=0x423c7e00u;break;
              case 31:tableValue=0x4242c700u;break;default:break;
            }
            if((n>=32||(k&0xffffff00u)==tableValue)&&loss>=9) {
                float t=z;w=nmul(nf,p2);z=nsub(z,w);w=nsub(nmul(nf,p2t),nsub(nsub(t,z),w));y0=nsub(z,w);
                loss=int(k>>23u)-int((floatBitsToUint(y0)>>23u)&255u);
                if(loss>=26){float q=z;w=nmul(nf,nbits(0x2e85a300u));z=nsub(z,w);w=nsub(nmul(nf,nbits(0x248d3131u)),nsub(nsub(q,z),w));y0=nsub(z,w);}
            }
            float y1=nsub(nsub(z,y0),w);x=negative?nneg(y0):y0;y=negative?nneg(y1):y1;quadrant=negative?-n:n;
        }
    }
    bool tail=k>0x3f490fd8u;s=nsinKernel(x,y,tail);c=ncosKernel(x,y);
    switch(uint(quadrant)&3u){case 0u:break;case 1u:{float t=c;c=nneg(s);s=t;break;}case 2u:s=nneg(s);c=nneg(c);break;default:{float t=c;c=s;s=nneg(t);break;}}
    return true;
}
)GLSL";
struct NativeHudSceneDrawResult {
    size_t drawn{}, diagnosticDepth{}, failed{};
    bool complete{}; // only coverage of submitted rectangles, not full HUD fidelity
    size_t playerHealthSolid{},playerHealthGlow{},diagnosticPlayerGlow{},bonusAdditive{},bonusGlyphRgbOnly{};
    size_t diagnosticTitleLinear{}; // title-only raw palette interpolation, not exact GS parity
    size_t diagnosticGlyphLinear{}; // 4-bit interpolation arithmetic still needs live parity
};
// Shared production shader source. The isolated WGL test compiles this exact
// source and captures gl_Position; it does not carry a second math shader.
inline std::string nativeHudSceneVertexShaderSource(){
    std::string shader(nativeHudRectVertex);
    const auto main=shader.find("void main()");
    if(main==std::string::npos)throw std::runtime_error("HUD vertex shader main missing");
    shader.insert(main,"out vec2 nativeHudCornerPosition;\nuniform vec4 uAlternateAnchorScale;\nuniform vec4 uAlternateMode;\nuniform vec4 uExactX;\nuniform vec4 uExactY;\n"+std::string(nativeHudAlternatePositionGlsl)+std::string(nativeSpriteMathGlsl)+R"GLSL(
// Exact authored sprite corner sequence. Inputs are admitted as bounded
// integral pixels on the CPU; all corner arithmetic is performed here.
vec2 nativeSpriteExactPosition(vec2 corner) {
    int x=int(uDestination.x),y=int(uDestination.y);
    int w=int(uDestination.z),h=int(uDestination.w);
    bool alternate=uAlternateMode.x!=0.0;
    int ox=alternate?int(uAlternateAnchorScale.x):-w/2;
    int oy=alternate?int(uAlternateAnchorScale.y):-h/2;
    float sx=alternate?uAlternateAnchorScale.z:uTransform.z;
    float sy=alternate?uAlternateAnchorScale.w:uTransform.z;
    bool rotate=!alternate||uAlternateMode.z!=0.0;
    float angle=alternate?uAlternateMode.y:uTransform.y;
    precise float pxOffset=float(ox+(corner.x!=0.0?w:0))*sx;
    precise float pyOffset=float(oy+(corner.y!=0.0?h:0))*sy;
    precise float pxValue=float(x)+pxOffset;
    precise float pyValue=float(y)+pyOffset;
    int px=int(pxValue),py=int(pyValue);
    if(!rotate)return vec2(float(px),float(py));
    precise float s,c;
    if(!nsincos(angle,s,c))return vec2(float(px),float(py));
    precise float dx=float(px-x),dy=float(py-y);
    precise float xx=c*dx,xy=s*dy,yx=(-s)*dx,yy=c*dy;
    precise float xsum=xx+xy,ysum=yx+yy;
    precise float xrot=xsum+float(x),yrot=ysum+float(y);
    int rx=int(xrot),ry=int(yrot);
    return vec2(float(rx),float(ry));
}
)GLSL");
    const auto oldTransform=shader.find("if (uTransform.x != 0.0)");
    if(oldTransform==std::string::npos)throw std::runtime_error("HUD vertex transform missing");
    shader.replace(oldTransform,std::string("if (uTransform.x != 0.0)").size(),"if (uTransform.x != 0.0 && uAlternateMode.w==0.0)");
    const auto position=shader.find("    gl_Position=");
    if(position==std::string::npos)throw std::runtime_error("HUD vertex shader position missing");
    shader.insert(position,"    if(uAlternateMode.w>1.0) pos=nativeSpriteExactPosition(corner);\n    else if(uAlternateMode.w!=0.0) pos=vec2(uExactX[gl_VertexID],uExactY[gl_VertexID]);\n    else if(uAlternateMode.x!=0.0) pos=nativeHudAlternatePosition(uDestination,uAlternateAnchorScale.xy,uAlternateAnchorScale.zw,uAlternateMode.y,uAlternateMode.z!=0.0,corner);\n    nativeHudCornerPosition=pos;\n");
    return shader;
}
// GL-context-bound native HUD consumer. Caller clears the external shared
// color framebuffer once, renders opaque terrain/actors, then invokes HUD.
// This pass does not clear or use guest packets/GS memory. Shutdown on same
// GL context. Blend is the verified source-over test mode; original less
// common blend/depth/alpha-test modes still require game-frame evidence.
class NativeHudSceneRenderer {
#if defined(_WIN32)
#define HUD_CALL __stdcall
#else
#define HUD_CALL
#endif
    using U=uint32_t;using I=int32_t;using F=float;using B=uint8_t;
    struct Api {
#define HUD_FN(ret,name,...) using name##Type=ret(HUD_CALL*)(__VA_ARGS__); name##Type name=reinterpret_cast<name##Type>(gpuProc("gl" #name))
        HUD_FN(void,GenBuffers,I,U*);HUD_FN(void,DeleteBuffers,I,const U*);HUD_FN(void,BindBuffer,U,U);HUD_FN(void,BindBufferBase,U,U,U);HUD_FN(void,BufferData,U,ptrdiff_t,const void*,U);
        HUD_FN(U,CreateShader,U);HUD_FN(void,ShaderSource,U,I,const char* const*,const I*);HUD_FN(void,CompileShader,U);HUD_FN(void,GetShaderiv,U,U,I*);HUD_FN(void,GetShaderInfoLog,U,I,I*,char*);HUD_FN(void,DeleteShader,U);
        HUD_FN(U,CreateProgram);HUD_FN(void,AttachShader,U,U);HUD_FN(void,LinkProgram,U);HUD_FN(void,GetProgramiv,U,U,I*);HUD_FN(void,GetProgramInfoLog,U,I,I*,char*);HUD_FN(void,DeleteProgram,U);HUD_FN(void,UseProgram,U);HUD_FN(I,GetUniformLocation,U,const char*);
        HUD_FN(void,Uniform4fv,I,I,const F*);HUD_FN(void,Uniform4uiv,I,I,const U*);HUD_FN(void,Uniform1ui,I,U);HUD_FN(void,Uniform2f,I,F,F);
        HUD_FN(void,GenVertexArrays,I,U*);HUD_FN(void,BindVertexArray,U);HUD_FN(void,DeleteVertexArrays,I,const U*);HUD_FN(void,DrawArrays,U,I,I);
        HUD_FN(void,GetIntegerv,U,I*);HUD_FN(void,GetIntegeri_v,U,U,I*);HUD_FN(void,GetBooleanv,U,B*);HUD_FN(B,IsEnabled,U);HUD_FN(void,Enable,U);HUD_FN(void,Disable,U);
        HUD_FN(void,GetFramebufferAttachmentParameteriv,U,U,U,I*);HUD_FN(void,Viewport,I,I,I,I);HUD_FN(void,BindFramebuffer,U,U);HUD_FN(void,DepthMask,B);HUD_FN(void,DepthFunc,U);HUD_FN(void,ColorMask,B,B,B,B);HUD_FN(void,BlendFuncSeparate,U,U,U,U);HUD_FN(void,BlendEquationSeparate,U,U);
#undef HUD_FN
    };
#undef HUD_CALL
    static constexpr U Ssbo=0x90d2, DrawFbo=0x8ca9;
    static constexpr std::array<U,7> capabilities{0x0be2,0x0b71,0x0b44,0x0c11,0x0bd0,0x8db9,0x0bc0}; // blend,depth,cull,scissor,dither,sRGB,alpha test (compat only)
    // Never touch legacy ALPHA_TEST in a core profile; shader owns alpha.
    struct Saved {
        Api& a;I fbo{},program{},vao{},ssbo{},ssbo0{};std::array<I,4> viewport{};
        I sourceRgb{},destRgb{},sourceAlpha{},destAlpha{},eqRgb{},eqAlpha{},depthFunc{};
        B depthWrite{};std::array<B,4> colorMask{};std::array<B,6> enables{};
        explicit Saved(Api& api):a(api){
            a.GetIntegerv(0x8ca6,&fbo);a.GetIntegerv(0x8b8d,&program);a.GetIntegerv(0x85b5,&vao);a.GetIntegerv(0x90d3,&ssbo);a.GetIntegeri_v(0x90d3,0,&ssbo0);
            a.GetIntegerv(0x0ba2,viewport.data());a.GetIntegerv(0x80c9,&sourceRgb);a.GetIntegerv(0x80c8,&destRgb);a.GetIntegerv(0x80cb,&sourceAlpha);a.GetIntegerv(0x80ca,&destAlpha);a.GetIntegerv(0x8009,&eqRgb);a.GetIntegerv(0x883d,&eqAlpha);
            a.GetIntegerv(0x0b74,&depthFunc);a.GetBooleanv(0x0b72,&depthWrite);a.GetBooleanv(0x0c23,colorMask.data());for(size_t i=0;i<enables.size();++i)enables[i]=a.IsEnabled(capabilities[i]);
        }
        ~Saved(){
            a.BlendEquationSeparate(U(eqRgb),U(eqAlpha));a.BlendFuncSeparate(U(sourceRgb),U(destRgb),U(sourceAlpha),U(destAlpha));a.DepthMask(depthWrite);a.DepthFunc(U(depthFunc));a.ColorMask(colorMask[0],colorMask[1],colorMask[2],colorMask[3]);
            for(size_t i=0;i<enables.size();++i)(enables[i]?a.Enable:a.Disable)(capabilities[i]);
            a.BindBufferBase(Ssbo,0,U(ssbo0));a.BindBuffer(Ssbo,U(ssbo));a.BindVertexArray(U(vao));a.UseProgram(U(program));a.BindFramebuffer(DrawFbo,U(fbo));a.Viewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        }
    };
    struct Buffer {NativeHudArchiveRef archive;U name{};};
    std::unique_ptr<Api> a_;
    NativeAerialEffectRenderer aerialRenderer_;
    U program_{},vao_{}; std::vector<Buffer> buffers_;uint64_t uploads_{},evictions_{},cacheHits_{};
    I destination_{-1},source_{-1},color_{-1},texture_{-1},textureHeight_{-1},canvas_{-1},transform_{-1},alternateAnchorScale_{-1},alternateMode_{-1},exactX_{-1},exactY_{-1},glyphLinear_{-1},titleSampling_{-1},enemyDepth_{-1},healthMode_{-1};
    U compile(U kind,const std::string& code){
        auto& a=*a_;const U shader=a.CreateShader(kind);const char* p=code.c_str();if(!shader)throw std::runtime_error("HUD shader create failed");
        a.ShaderSource(shader,1,&p,nullptr);a.CompileShader(shader);I ok{};a.GetShaderiv(shader,0x8b81,&ok);
        if(!ok){char log[4096]{};a.GetShaderInfoLog(shader,sizeof(log),nullptr,log);a.DeleteShader(shader);throw std::runtime_error(log);}return shader;
    }
    static std::string sceneVertexShader(){
        return nativeHudSceneVertexShaderSource();
    }
    static std::string sceneFragmentShader(){
        std::string shader(nativeHudRectFragment());
        const auto output=shader.find("out vec4 nativeHudColor;");if(output==std::string::npos)throw std::runtime_error("HUD fragment output missing");
        shader.replace(output,std::string("out vec4 nativeHudColor;").size(),"layout(location=0,index=0) out vec4 nativeHudColor;\nlayout(location=0,index=1) out vec4 nativeHudFactor;");
        const auto main=shader.find("void main()");
        if(main==std::string::npos)throw std::runtime_error("HUD fragment shader main missing");
        shader.insert(main,R"GLSL(
// Known built-in glyph TEX1=0x61 linear; palette RGBA interpolation, never indices.
// Quantize 1/16-texel fractions and round once at the final RGBA result. Exact
// fractional precision vs original hardware/live raster needs parity testing.
uniform uint uGlyphLinear;
uniform uint uEnemyDepth; // UINT_MAX means ordinary depth-independent HUD
uniform uint uHealthMode; // 0 generic, 1 HP additive, 2 HP solid, 3 MP pips, 4 MP additive green flash, 5 MP solid
bool sampleNativeHudGlyphLinear(vec2 uv,out uvec4 raw) {
    // Validated original glyph footprint is 24x24; do not sample outside it.
    ivec2 q=ivec2(floor((uv-0.5)*16.0));
    ivec2 i=q>>4;uvec2 f=uvec2(q&15);
    if(any(lessThan(i,ivec2(0)))||any(greaterThan(i,ivec2(23))))return false;
    if((f.x!=0u&&i.x==23)||(f.y!=0u&&i.y==23))return false;
    uvec4 c00=sampleNativeHudRaw(uTexture.x,uTexture.y,uTexture.z,uTexture.w,uvec2(i));
    uvec4 c10=c00,c01=c00,c11=c00;
    if(f.x!=0u)c10=sampleNativeHudRaw(uTexture.x,uTexture.y,uTexture.z,uTexture.w,uvec2(i+ivec2(1,0)));
    if(f.y!=0u)c01=sampleNativeHudRaw(uTexture.x,uTexture.y,uTexture.z,uTexture.w,uvec2(i+ivec2(0,1)));
    if(f.x!=0u&&f.y!=0u)c11=sampleNativeHudRaw(uTexture.x,uTexture.y,uTexture.z,uTexture.w,uvec2(i+ivec2(1,1)));
    uvec4 lo=c00*(16u-f.x)+c10*f.x,hi=c01*(16u-f.x)+c11*f.x;
    raw=(lo*(16u-f.y)+hi*f.y+uvec4(128u))>>8u;return true;
}
)GLSL");
        const auto titleMain=shader.find("void main()");if(titleMain==std::string::npos)throw std::runtime_error("HUD title shader main missing");shader.insert(titleMain,nativeHudTitleLinearGlsl);
        auto sample=shader.find("    // This probe supports");
        if(sample==std::string::npos)throw std::runtime_error("HUD fragment sample missing");
        shader.insert(sample,"    if(uGlyphLinear!=0u&&!sampleNativeHudGlyphLinear(nativeHudUv,raw)) discard;\n    if(uTitleSampling.x!=0u&&!sampleNativeHudTitleLinear(nativeHudUv,raw)) discard;\n");
        auto sampleBegin=shader.find("    vec2 upper=");if(sampleBegin==std::string::npos)throw std::runtime_error("HUD sample start missing");
        shader.insert(sampleBegin,"    nativeHudFactor=vec4(0.0); if(uHealthMode==2u||uHealthMode==5u){nativeHudColor=(uHealthMode==2u?vec4(100,100,0,32):vec4(0,128,0,32))/255.0;gl_FragDepth=0.0;return;}\n");
        auto colorEnd=shader.find("    nativeHudColor=clamp(c,0.0,1.0);");
        if(colorEnd==std::string::npos)throw std::runtime_error("HUD fragment output missing");
        shader.insert(colorEnd,"    if(uHealthMode==1u||uHealthMode==6u){uint a=uint(floor(float(raw.a)*uColor.a));nativeHudColor=vec4(vec3(raw.rgb)*uColor.rgb/255.0,float(a)/255.0);nativeHudFactor.a=float(a)/128.0;gl_FragDepth=uHealthMode==6u?1.0:gl_FragCoord.z;return;}\n    if(uHealthMode==3u||uHealthMode==4u){uint a=uint(min(255.0,floor(float(raw.a)*uColor.a)));vec3 rgb=min(vec3(255.0),floor(vec3(raw.rgb)*uColor.rgb));nativeHudColor=vec4(rgb/255.0,float(a)/255.0);nativeHudFactor.a=float(a)/128.0;gl_FragDepth=uHealthMode==3u?0.0:gl_FragCoord.z;return;}\n    gl_FragDepth=gl_FragCoord.z; if(uEnemyDepth!=0xffffffffu){if(floor(float(raw.a)*uColor.a)<=8.0)discard; gl_FragDepth=1.0-float(uEnemyDepth)*(1.0/65535.0);}\n");
        return shader;
    }
    void initialize(){
        if(program_)return;auto& a=*a_;U vs=0,fs=0,p=0;
        try{vs=compile(0x8b31,sceneVertexShader());fs=compile(0x8b30,sceneFragmentShader());p=a.CreateProgram();if(!p)throw std::runtime_error("HUD program create failed");a.AttachShader(p,vs);a.AttachShader(p,fs);a.LinkProgram(p);I ok{};a.GetProgramiv(p,0x8b82,&ok);if(!ok){char log[4096]{};a.GetProgramInfoLog(p,sizeof(log),nullptr,log);throw std::runtime_error(log);}
            destination_=a.GetUniformLocation(p,"uDestination");source_=a.GetUniformLocation(p,"uSource");color_=a.GetUniformLocation(p,"uColor");texture_=a.GetUniformLocation(p,"uTexture");textureHeight_=a.GetUniformLocation(p,"uTextureHeight");canvas_=a.GetUniformLocation(p,"uCanvas");transform_=a.GetUniformLocation(p,"uTransform");alternateAnchorScale_=a.GetUniformLocation(p,"uAlternateAnchorScale");alternateMode_=a.GetUniformLocation(p,"uAlternateMode");exactX_=a.GetUniformLocation(p,"uExactX");exactY_=a.GetUniformLocation(p,"uExactY");glyphLinear_=a.GetUniformLocation(p,"uGlyphLinear");titleSampling_=a.GetUniformLocation(p,"uTitleSampling");enemyDepth_=a.GetUniformLocation(p,"uEnemyDepth");healthMode_=a.GetUniformLocation(p,"uHealthMode");
            if(destination_<0||source_<0||color_<0||texture_<0||textureHeight_<0||canvas_<0||transform_<0||alternateAnchorScale_<0||alternateMode_<0||exactX_<0||exactY_<0||glyphLinear_<0||titleSampling_<0||enemyDepth_<0||healthMode_<0)throw std::runtime_error("HUD uniforms missing");
            a.GenVertexArrays(1,&vao_);if(!vao_)throw std::runtime_error("HUD VAO allocation failed");program_=p;p=0;
        }catch(...){if(p)a.DeleteProgram(p);if(vs)a.DeleteShader(vs);if(fs)a.DeleteShader(fs);throw;}
        a.DeleteShader(vs);a.DeleteShader(fs);
    }
    U buffer(const NativeHudArchiveRef& archive,U current,U savedSsbo,U savedSsbo0){
        auto existing=std::find_if(buffers_.begin(),buffers_.end(),[&](const Buffer& b){
            return b.archive==archive||(b.archive->rootIndex==archive->rootIndex&&b.archive->identities==archive->identities&&b.archive->bytes==archive->bytes);
        });
        if(existing!=buffers_.end()){const U name=existing->name;++cacheHits_;std::rotate(existing,existing+1,buffers_.end());return name;}
        auto& a=*a_;
        // Bound resident GPU buffers. Do not delete the current shader binding
        // or a caller-owned binding which Saved must restore, even if an old
        // internal buffer name was visible through the context. GL retains
        // submitted command references until the draw completes.
        if(buffers_.size()>=32){
            const auto victim=std::find_if(buffers_.begin(),buffers_.end(),[&](const Buffer& b){return b.name!=current&&b.name!=savedSsbo&&b.name!=savedSsbo0;});
            if(victim==buffers_.end())throw std::runtime_error("HUD archive GPU cache has no evictable buffer");
            a.DeleteBuffers(1,&victim->name);buffers_.erase(victim);++evictions_;
        }
        U name{};a.GenBuffers(1,&name);if(!name)throw std::runtime_error("HUD buffer allocation failed");
        try{
            a.BindBuffer(Ssbo,name);const auto& data=archive->bytes;
            if(data.size()%4==0)a.BufferData(Ssbo,ptrdiff_t(data.size()),data.data(),0x88e4);
            else {auto padded=data;padded.resize((padded.size()+3)&~size_t(3));a.BufferData(Ssbo,ptrdiff_t(padded.size()),padded.data(),0x88e4);}
            buffers_.push_back({archive,name});++uploads_;return name;
        }catch(...){a.DeleteBuffers(1,&name);throw;}
    }

public:
    NativeHudSceneRenderer()=default;NativeHudSceneRenderer(const NativeHudSceneRenderer&)=delete;NativeHudSceneRenderer& operator=(const NativeHudSceneRenderer&)=delete;
    uint64_t archiveUploads()const noexcept{return uploads_;}
    uint64_t archiveEvictions()const noexcept{return evictions_;}
    uint64_t archiveCacheHits()const noexcept{return cacheHits_;}
    size_t residentArchives()const noexcept{return buffers_.size();}
    NativeHudSceneDrawResult drawRange(const NativeHudSceneFrame& frame,size_t first,size_t count,U framebuffer,I width,I height,
                                      F canvasWidth=640,F canvasHeight=480,std::string* error=nullptr,bool sharedEnemyDepth=false,const NativeHudPlayerHealthPlan* playerHealth=nullptr,bool titleLinearRepeat=false,bool aerialScratch=false){
        NativeHudSceneDrawResult result{};if(error)error->clear();
        const auto report=[&](const char* s){if(error&&error->empty())*error=s;};
        if(first>frame.draws.size()||count>frame.draws.size()-first||width<=0||height<=0||!(canvasWidth>0)||!(canvasHeight>0)){result.failed=count?count:1;report("Invalid HUD range/viewport");return result;}
        if(!count){result.complete=true;return result;}
        if(playerHealth&&(playerHealth->frameId!=frame.frameId||playerHealth->width>400||playerHealth->beforeMergedOrdinal>=frame.draws.size()||!nativeHudPlayerHealthPip(frame.draws[playerHealth->beforeMergedOrdinal]))){result.failed=count;report("Invalid same-frame player health plan");return result;}
        try{
            if(!a_)a_=std::make_unique<Api>();auto& a=*a_;Saved restore(a);initialize();
            a.BindFramebuffer(DrawFbo,framebuffer);a.Viewport(0,0,width,height);a.UseProgram(program_);a.BindVertexArray(vao_);
            a.Enable(0x0be2);for(size_t i=1;i<6;++i)a.Disable(capabilities[i]);a.DepthMask(0);a.ColorMask(1,1,1,1);
            a.BlendEquationSeparate(0x8006,0x8006);a.BlendFuncSeparate(0x0302,0x0303,0x0302,0x0303);a.Uniform2f(canvas_,canvasWidth,canvasHeight);
            U current=0;
            const auto drawHealthSolid=[&](uint32_t width){
                if(!width)return;
                const std::array<F,4> dst{80,456,F(width),4},src{0,0,1,1},zero{};
                a.Uniform4fv(destination_,1,dst.data());a.Uniform4fv(source_,1,src.data());a.Uniform4fv(transform_,1,zero.data());a.Uniform4fv(alternateMode_,1,zero.data());a.Uniform4fv(alternateAnchorScale_,1,zero.data());
                a.Uniform1ui(healthMode_,2);a.Disable(0x0be2);a.Enable(0x0b71);a.DepthFunc(0x0203);a.DepthMask(1);a.ColorMask(1,1,1,1);a.DrawArrays(0x0005,0,4);++result.playerHealthSolid;
                a.Enable(0x0be2);a.Disable(0x0b71);a.DepthMask(0);
            };
            const auto drawMagicSolid=[&](uint32_t width,float x=80){
                if(!width)return;
                const std::array<F,4> dst{x,423,F(width),4},src{0,0,1,1},zero{};
                a.Uniform4fv(destination_,1,dst.data());a.Uniform4fv(source_,1,src.data());a.Uniform4fv(transform_,1,zero.data());a.Uniform4fv(alternateMode_,1,zero.data());a.Uniform4fv(alternateAnchorScale_,1,zero.data());
                a.Uniform1ui(healthMode_,5);a.Disable(0x0be2);a.Enable(0x0b71);a.DepthFunc(0x0203);a.DepthMask(1);a.ColorMask(1,1,1,1);a.DrawArrays(0x0005,0,4);
                a.Enable(0x0be2);a.Disable(0x0b71);a.DepthMask(0);
            };
            for(size_t i=first;i<first+count;++i){const auto& d=frame.draws[i];
                if(d.ordinal!=i||!d.archive||d.entryIndex>=d.archive->textures.size()||d.entryIndex>=d.archive->identities.size()||d.archive->identities[d.entryIndex]!=d.contentId){++result.failed;report("Invalid HUD submission");continue;}
                if(nativeHudAerialEffectCaller(d.sourceFunction,d.gameCaller)&&nativeHudAerialEffectDirectEnabled()&&!aerialScratch){
                    if(!d.aerialPlan||d.aerialPlan->frame!=frame.frameId||d.aerialPlan->textureId!=d.contentId||!sharedEnemyDepth||width!=640||height!=480){++result.failed;report("Incomplete native aerial effect plan");continue;}
                    I depthType{},depthName{};a.GetFramebufferAttachmentParameteriv(DrawFbo,0x8d00,0x8cd0,&depthType);a.GetFramebufferAttachmentParameteriv(DrawFbo,0x8d00,0x8cd1,&depthName);
                    if(depthType!=0x8d41||depthName<=0){++result.failed;report("Missing native aerial world depth");continue;}
                    std::string err;const bool ok=aerialRenderer_.draw(*d.aerialPlan,framebuffer,U(depthName),[&](U mask,uint64_t id){if(id!=d.contentId)return false;const auto s=drawRange(frame,i,1,mask,640,480,640,480,&err,true,nullptr,false,true);return s.complete&&s.drawn==1&&!s.failed;},&err);
                    if(!ok){++result.failed;report(err.c_str());continue;}++result.drawn;static const bool flightProof=[]{const char* q=std::getenv("DRAKENGARD_NATIVE_FLIGHT_PROOF");return q&&q[0]=='1'&&q[1]=='\0';}();static unsigned samples{};if(flightProof||samples<16||samples%120==0)std::fprintf(stderr,"[native-aerial-direct-render] frame=%llu slot=143 ops=43 legacy_read=0\n",(unsigned long long)frame.frameId);++samples;continue;
                }
                const auto& t=d.archive->textures[d.entryIndex];if(d.rect.texture!=std::array<U,4>{t.texelOffset,t.paletteOffset,t.bitsPerTexel,t.width}||d.rect.textureHeight!=t.height){++result.failed;report("Invalid HUD texture binding");continue;}
                const bool glyph=d.sourceFunction==0x2a6708u;
                const bool fontArchive=d.archive->rootIndex==NativeHudBuiltinFontRootIndex;
                if(glyph!=fontArchive||(glyph&&(t.width!=24||t.height!=24||t.bitsPerTexel!=4||t.texelBytes!=288||t.paletteBytes!=64||
                    d.rect.source!=std::array<F,4>{0,0,24,24}||d.alternateQuad||d.rect.transform!=std::array<F,4>{}))){++result.failed;report("Invalid native glyph footprint");continue;}
                NativeHudTitleSampling titleSpec{};const bool titleLinear=titleLinearRepeat&&!glyph;
                if(titleLinear&&!nativeHudTitleSamplingSpec(d,titleSpec)){static unsigned samples{};if(samples++<24)std::fprintf(stderr,"[native-title-sampling-reject] frame=%llu index=%zu pc=%x caller=%x row=%u dst=%g,%g,%g,%g src=%g,%g,%g,%g size=%u,%u depth=%x\n",(unsigned long long)frame.frameId,i,d.sourceFunction,d.gameCaller,d.entryIndex,d.rect.destination[0],d.rect.destination[1],d.rect.destination[2],d.rect.destination[3],d.rect.source[0],d.rect.source[1],d.rect.source[2],d.rect.source[3],unsigned(t.width),unsigned(t.height),d.rect.depth);++result.failed;report("Unverified title linear-repeat binding/UV footprint");continue;}
                const bool pauseOption=nativePauseMenuOptionDraw(d),pauseTint=nativePauseSimpleTintDraw(d),pausePanel=nativePauseSimplePanelDraw(d),pauseMarker=nativePauseStableMarkerDraw(d),pauseFooterBand=nativePauseStableFooterBand(d),pauseFooterSprite=nativePauseStableFooterSprite(d);if((d.gameCaller==0x271ad8u&&!pauseOption)||(d.sourceFunction==0x270088u&&!pauseTint)||(d.sourceFunction==0x26f9d8u&&!pausePanel)||((d.gameCaller==0x26e1d0u||d.gameCaller==0x26e55cu||d.gameCaller==0x26e958u)&&!pauseMarker)||(d.sourceFunction==0x26f024u&&!pauseFooterBand)||((d.gameCaller==0x26f6b4u||d.gameCaller==0x26f740u)&&!pauseFooterSprite)){++result.failed;report("Unverified native pause draw source");continue;}
                const bool playerPip=nativeHudPlayerHealthPip(d);const bool aerialEffect=nativeHudAerialEffectSprite(d);if(nativeHudAerialEffectCaller(d.sourceFunction,d.gameCaller)&&!aerialEffect){++result.failed;report("Unverified Aerial effect sprite");continue;}
                const bool magicPip=nativeHudMagicPip(d),magicGlow=nativeHudMagicGlow(d);
                if((nativeHudMagicPipCaller(d.sourceFunction,d.gameCaller)&&!magicPip)||(nativeHudMagicGlowCaller(d.sourceFunction,d.gameCaller)&&!magicGlow)||!nativeHudMagicCoreMetadata(d)){++result.failed;report("Unverified MP pip/glow state");continue;}
                if(d.magicCoreWidth!=NativeHudMagicNoCore){const auto bands=nativeHudMagicCoreBands(d.magicCoreWidth);for(size_t b=0;b<bands.size();++b)drawMagicSolid(bands[b],80.f+72.f*float(b));}
                const bool bonusCaller=nativeHudBonusSpriteCaller(d.sourceFunction,d.gameCaller),bonusAdditive=nativeHudBonusSpriteMaterial(d),bonusGlyph=nativeHudBonusGlyphRgbOnly(d.sourceFunction,d.gameCaller);
                if(bonusCaller&&!bonusAdditive){++result.failed;report("Unverified bonus HUD material/state");continue;}
                if(d.gameCaller==NativeHudPlayerHealthPipCaller&&!playerPip){++result.failed;report("Player health pip material mismatch");continue;}
                if(playerHealth&&i==playerHealth->beforeMergedOrdinal)drawHealthSolid(playerHealth->width);
                const bool enemyMarker=sharedEnemyDepth&&d.sourceFunction==0x2a931c&&d.gameCaller==0x2b12f0;
                if(enemyMarker&&(d.archive->rootIndex!=1028||d.entryIndex!=28||d.rect.depth>65535u||t.width!=16||t.height!=16||t.bitsPerTexel!=4)){++result.failed;report("Invalid enemy marker logical depth/material");continue;}
                try{const U ssbo=buffer(d.archive,current,U(restore.ssbo),U(restore.ssbo0));if(ssbo!=current){a.BindBufferBase(Ssbo,0,ssbo);current=ssbo;}
                    a.Uniform4fv(destination_,1,d.rect.destination.data());a.Uniform4fv(source_,1,d.rect.source.data());a.Uniform4fv(color_,1,d.rect.rgbaScale.data());a.Uniform4fv(transform_,1,d.rect.transform.data());
                    const std::array<F,4> alternateAnchorScale{d.alternateAnchorOffset[0],d.alternateAnchorOffset[1],d.alternateScaleXY[0],d.alternateScaleXY[1]};
                    std::array<F,4> alternateMode{d.alternateQuad?1.f:0.f,d.alternateAngle,d.alternateRotate?1.f:0.f,0.f};std::optional<NativeSpriteCorners> exactCorners;
                    if(pausePanel){exactCorners=NativeSpriteCorners{d.pausePanelX,d.pausePanelY};a.Uniform4fv(exactX_,1,d.pausePanelX.data());a.Uniform4fv(exactY_,1,d.pausePanelY.data());alternateMode[3]=1.f;}
                    else if(pauseMarker||(nativeSpriteExactCornersEnabled()&&(d.alternateQuad||d.rect.transform[0]!=0.f))){
                        const auto& dst=d.rect.destination;
                        const auto integral=[](float v){return std::isfinite(v)&&std::abs(v)<=65535.f&&std::trunc(v)==v;};
                        if(!std::all_of(dst.begin(),dst.end(),integral)||(d.alternateQuad&&(!integral(d.alternateAnchorOffset[0])||!integral(d.alternateAnchorOffset[1])))){++result.failed;report("Invalid authored integer sprite bounds");continue;}
                        const int32_t x=int32_t(dst[0]),y=int32_t(dst[1]),w=int32_t(dst[2]),h=int32_t(dst[3]);
                        const int32_t ox=d.alternateQuad?int32_t(d.alternateAnchorOffset[0]):-w/2,oy=d.alternateQuad?int32_t(d.alternateAnchorOffset[1]):-h/2;
                        const float sx=d.alternateQuad?d.alternateScaleXY[0]:d.rect.transform[2],sy=d.alternateQuad?d.alternateScaleXY[1]:d.rect.transform[2];
                        if(!nativeSpriteExactCornersAdmitted(x,y,w,h,ox,oy,sx,sy,d.alternateQuad?d.alternateAngle:d.rect.transform[1],!d.alternateQuad||d.alternateRotate)){++result.failed;report("Unverified authored sprite rotation range");continue;}
                        alternateMode[3]=2.f;
                    }
                    a.Uniform4fv(alternateAnchorScale_,1,alternateAnchorScale.data());a.Uniform4fv(alternateMode_,1,alternateMode.data());
                    a.Uniform4uiv(texture_,1,d.rect.texture.data());a.Uniform1ui(textureHeight_,d.rect.textureHeight);a.Uniform1ui(glyphLinear_,glyph?1u:0u);const std::array<U,4> titleUniform{titleLinear?1u:0u,titleSpec.maskX,titleSpec.maskY,0u};a.Uniform4uiv(titleSampling_,1,titleUniform.data());
                    // Verified marker sits between the black backing and four
                    // normal enemy bar solids; preserve GREATER8/GEQUAL+Z write.
                    a.Uniform1ui(enemyDepth_,enemyMarker?d.rect.depth:UINT32_MAX);a.Uniform1ui(healthMode_,aerialEffect?6u:magicPip?3u:magicGlow?4u:(playerPip||bonusAdditive||pauseOption||pauseTint||pausePanel||pauseMarker||pauseFooterBand||pauseFooterSprite)?1u:0u);
                    // Original ALPHA48 additive: (Cs-0)*As/128+Cd. TEST21001
                    // alpha NEVER/FB_ONLY still writes RGB/raw alpha, no Z write.
                    // Dual source separates blend factor from stored alpha byte.
                    if(playerPip||bonusAdditive||magicGlow||aerialEffect||pauseOption||pausePanel||pauseMarker)a.BlendFuncSeparate(0x8589,1,1,0);else if(pauseTint||pauseFooterBand||pauseFooterSprite||magicPip)a.BlendFuncSeparate(0x8589,0x88fb,1,0);else a.BlendFuncSeparate(0x0302,0x0303,0x0302,0x0303);
                    a.ColorMask(1,1,1,(bonusGlyph||pauseOption||(pausePanel&&d.pausePanelTest!=0x30000u)||(pauseMarker&&d.pausePanelTest==0x33001u)||pauseFooterSprite)?0:1);
                    if(enemyMarker||magicPip||aerialEffect){a.Enable(0x0b71);a.DepthFunc(0x0203);a.DepthMask(aerialEffect?0:1);}else{a.Disable(0x0b71);a.DepthMask(0);}
                    a.DrawArrays(0x0005,0,4);++result.drawn;
                    if(exactCorners||alternateMode[3]>1.f){static unsigned samples{};if(samples<12||samples%240==0)std::fprintf(stderr,"[native-sprite-exact-corners-draw] frame=%llu source=%x caller=%x angle=%g scale=%g,%g corners=gpu legacy_read=0\n",(unsigned long long)frame.frameId,d.sourceFunction,d.gameCaller,d.alternateQuad?d.alternateAngle:d.rect.transform[1],d.alternateQuad?d.alternateScaleXY[0]:d.rect.transform[2],d.alternateQuad?d.alternateScaleXY[1]:d.rect.transform[2]);++samples;}
                    if(playerPip){++result.playerHealthGlow;++result.diagnosticPlayerGlow;}if(bonusAdditive)++result.bonusAdditive;if(bonusGlyph)++result.bonusGlyphRgbOnly;if(glyph)++result.diagnosticGlyphLinear;if(titleLinear)++result.diagnosticTitleLinear;
                    if(d.magicChargeWidthAfter!=NativeHudMagicNoCore)drawMagicSolid(d.magicChargeWidthAfter);
                    if(!glyph&&!enemyMarker&&!aerialEffect&&!pauseOption&&!pauseTint&&!pausePanel&&!pauseMarker&&!pauseFooterBand&&!pauseFooterSprite&&d.rect.depth!=0xffffu)++result.diagnosticDepth; // rendered ordered, depth mapping not verified
                }catch(const std::exception& e){++result.failed;report(e.what());}
            }
        }catch(const std::exception& e){result.failed=count-result.drawn;report(e.what());}
        result.complete=result.drawn==count&&!result.failed&&!result.diagnosticDepth;return result;
    }
    NativeHudSceneDrawResult draw(const NativeHudSceneFrame& frame,U framebuffer,I width,I height,F canvasWidth=640,F canvasHeight=480,std::string* error=nullptr,bool titleLinearRepeat=false){return drawRange(frame,0,frame.draws.size(),framebuffer,width,height,canvasWidth,canvasHeight,error,false,nullptr,titleLinearRepeat);}
    void shutdown(){aerialRenderer_.shutdown();if(!a_)return;for(auto& b:buffers_)a_->DeleteBuffers(1,&b.name);buffers_.clear();if(vao_)a_->DeleteVertexArrays(1,&vao_);if(program_)a_->DeleteProgram(program_);vao_=program_=0;uploads_=evictions_=cacheHits_=0;a_.reset();}
};
} // namespace drakengard

#pragma once
#include "native_field_blur_reference.h"
#include <memory>
#include <string>
#include <stdexcept>
#include <array>
namespace drakengard {void* gpuProc(const char*);}
namespace native_feedback_copy {
inline constexpr const char* shader=R"GLSL(#version 430 core
layout(local_size_x=8,local_size_y=8,local_size_z=1) in;
layout(binding=0) uniform sampler2D mainSource;
layout(binding=1) uniform usampler2DArray intermediate;
layout(binding=0,rgba8ui) uniform uimage2DArray copies;
layout(binding=1,rgba8) uniform image2D mainTarget;
uniform int stage;
uniform ivec2 activeSize,storageSize;
uniform ivec4 scissorRect,copyShade,firstShade,secondShade;
uniform uint finalMask;
int fdiv(int x,int y){return x>=0?x/y:-((-x+y-1)/y);}
int ceilQ4(int x){return -fdiv(-x,16);}
int uvQ4(ivec4 a,int x){int d=a.y-a.x;return a.z+fdiv((x*16+8-a.x)*(a.w-a.z)+d/2,d);}
ivec4 downAxis(int width,int x,int layer){
 int n=width/32;for(int j=0;j<n;++j){ivec4 a=ivec4(j*4096/n,(j+1)*4096/n,j*512+layer*16,(j+1)*512+layer*16);
 if(x>=ceilQ4(a.x)&&x<ceilQ4(a.y))return a;}return ivec4(0,4096,0,0);
}
ivec4 finalAxis(int width,int x,int layer){
 int n=width/64,j=x/64,s=12-8*layer;return ivec4(j*1024,(j+1)*1024,j*4096/n+s,(j+1)*4096/n+s);
}
ivec4 fetchPixel(bool original,ivec2 p,int layer){
 if(original){
  // The host rejects missing logical taps unless explicitly diagnostic.
  p=clamp(p,ivec2(0),ivec2(1023));p=min(p,storageSize-1);
  return ivec4(round(texelFetch(mainSource,ivec2(p.x,storageSize.y-1-p.y),0)*255.0));
 }
 return ivec4(texelFetch(intermediate,ivec3(clamp(p,ivec2(0),textureSize(intermediate,0).xy-1),layer),0));
}
ivec4 sampleQ4(bool original,ivec2 q,int layer){
 q-=ivec2(8);ivec2 p=ivec2(fdiv(q.x,16),fdiv(q.y,16)),f=q-p*16;
 ivec4 a=fetchPixel(original,p,layer),b=f.x!=0?fetchPixel(original,p+ivec2(1,0),layer):a;
 ivec4 c=f.y!=0?fetchPixel(original,p+ivec2(0,1),layer):a;
 ivec4 d=f.x!=0&&f.y!=0?fetchPixel(original,p+ivec2(1,1),layer):f.x!=0?b:c;
 return (a*(16-f.x)*(16-f.y)+b*f.x*(16-f.y)+c*(16-f.x)*f.y+d*f.x*f.y+128)>>8;
}
ivec4 modulate(ivec4 t,ivec4 k){return ivec4(clamp((t.rgb*k.rgb)>>7,ivec3(0),ivec3(255)),k.a);}
ivec4 blendFinal(ivec4 src,ivec4 dst,bool additive){
 // fn232C40 forces a3=0, so fn2328A4's final ALPHA_2 at 232BA0/232BAC is 0x48.
 // fn232DF4 level-zero blur final ALPHA_2 is 0x44, not the magic overlay's additive blend.
 ivec3 rgb=clamp(((src.rgb-(additive?ivec3(0):dst.rgb))*src.a>>7)+dst.rgb,ivec3(0),ivec3(255));
 uvec4 m=(uvec4(finalMask)>>uvec4(0u,8u,16u,24u))&255u;
 return ivec4((uvec4(rgb,src.a)&(~m&255u))|(uvec4(dst)&m));
}
void main(){
 ivec3 p=ivec3(gl_GlobalInvocationID);
 if(stage==0){
  if(any(greaterThanEqual(p,ivec3(256,256,2))))return;
  ivec2 q=ivec2(uvQ4(downAxis(activeSize.x,p.x,p.z),p.x),uvQ4(ivec4(0,4096,16*p.z,activeSize.y*16+16*p.z),p.y));
  ivec4 c=modulate(sampleQ4(true,q,0),copyShade);
  // TCC0 final passes never read intermediate alpha; mask preserves it.
  c.a=int(imageLoad(copies,p).a);imageStore(copies,p,uvec4(c));return;
 }
 // Native type2's authored 232078 pyramid: each stage halves the source
 // and produces two samples shifted one source texel in X and Y.
 // Exact source/destination endpoints are 512/504 and 256/252 Q4 per
 // strip; the resulting slope is exactly 2, including the vertical extent.
 if(stage==4||stage==5){
  int n=stage==4?128:64,num=stage==4?4:8;
  if(any(greaterThanEqual(p,ivec3(n,n,num))))return;
  ivec2 uv=p.xy*32+ivec2(16+16*(p.z&1));
  ivec4 c=modulate(sampleQ4(false,uv,p.z/2),ivec4(128));
  c.a=int(imageLoad(copies,p).a);imageStore(copies,p,uvec4(c));return;
 }
 if(stage==2|| (stage>=8&&stage<=12)){
  if(any(greaterThanEqual(p,ivec3(64,64,8))))return;
  ivec4 c=ivec4(texelFetch(intermediate,p,0));
  // Original fn2323E8: ALPHA42 at 2324A0 before untextured solid PRIM246.
  // SUBTRACT firstShade from the existing 64x64 view, never fill with it.
  if(stage==2)c.rgb=clamp(c.rgb-((firstShade.rgb*firstShade.a)>>7),ivec3(0),ivec3(255));
  else {
   // ALPHA48 at 232548 before five textured PRIM356 sprites. The FBP table
   // 466FF0 and TEX0 table466F80 name the SAME view; each ordered native
   // draw reads the preceding completed view via disjoint ping-pong textures.
   int k=stage-8,x0=-40+16*k,y0=-16,x1=x0+1024,y1=y0+1024;
   if(p.x>=ceilQ4(x0)&&p.x<ceilQ4(x1)&&p.y>=ceilQ4(y0)&&p.y<ceilQ4(y1)){
    ivec2 q=p.xy*16+ivec2(56-16*k,32);
    ivec4 src=modulate(sampleQ4(false,q,p.z),secondShade);
    c.rgb=clamp(c.rgb+((src.rgb*src.a)>>7),ivec3(0),ivec3(255));
   }
  }
  c.a=int(imageLoad(copies,p).a);imageStore(copies,p,uvec4(c));return;
 }
 // fn232218 authored reverse pyramid: combine each sibling pair into
 // its parent. First sprite alpha=128 overwrites RGB, second alpha=64
 // uses ALPHA 0x44. Exact slope 1/2, offsets 12 and 4 Q4.
 if(stage==6||stage==7){
  int n=stage==6?128:256,num=stage==6?4:2;
  if(any(greaterThanEqual(p,ivec3(n,n,num))))return;
  ivec2 q=p.xy*8+ivec2(4);
  ivec4 c=sampleQ4(false,q+ivec2(12),p.z*2);
  ivec4 rhs=sampleQ4(false,q+ivec2(4),p.z*2+1);
  c.rgb=clamp(((rhs.rgb-c.rgb)*64>>7)+c.rgb,ivec3(0),ivec3(255));
  c.a=int(imageLoad(copies,p).a);imageStore(copies,p,uvec4(c));return;
 }
 if(any(greaterThanEqual(p.xy,activeSize))||any(lessThan(p.xy,scissorRect.xy))||any(greaterThan(p.xy,scissorRect.zw)))return;
 ivec2 at=ivec2(p.x,storageSize.y-1-p.y);
 ivec4 dst=ivec4(round(imageLoad(mainTarget,at)*255.0));
 for(int i=0;i<2;++i){
  int shift=12-8*i;
  ivec2 q=ivec2(uvQ4(finalAxis(activeSize.x,p.x,i),p.x),uvQ4(ivec4(0,activeSize.y*16,shift,4096+shift),p.y));
  ivec4 shade=stage==3?ivec4(128,128,128,64):(i==0?firstShade:secondShade);
  dst=blendFinal(modulate(sampleQ4(false,q,i),shade),dst,stage==3);
 }
 imageStore(mainTarget,at,vec4(dst)/255.0);
}
)GLSL";

class Renderer {
#if defined(_WIN32)
#define FEED_CALL __stdcall
#else
#define FEED_CALL
#endif
    using U=uint32_t;using I=int32_t;using B=uint8_t;
    template<class P>static P proc(const char* n){auto p=reinterpret_cast<P>(drakengard::gpuProc(n));if(!p)throw std::runtime_error(n);return p;}
    struct Api {
#define F(ret,name,...) using name##T=ret(FEED_CALL*)(__VA_ARGS__);name##T name=proc<name##T>("gl" #name)
        F(void,GenTextures,I,U*);F(void,DeleteTextures,I,const U*);F(void,BindTexture,U,U);F(void,ActiveTexture,U);
        F(void,BindSampler,U,U);F(void,TexStorage3D,U,I,U,I,I,I);F(void,TexSubImage3D,U,I,I,I,I,I,I,I,U,U,const void*);
        F(void,TexParameteri,U,U,I);F(void,GetTexLevelParameteriv,U,I,U,I*);
        F(void,BindBuffer,U,U);F(void,PixelStorei,U,I);F(void,GetIntegerv,U,I*);F(void,GetIntegeri_v,U,U,I*);
        F(U,CreateShader,U);F(void,ShaderSource,U,I,const char*const*,const I*);F(void,CompileShader,U);F(void,GetShaderiv,U,U,I*);
        F(void,GetShaderInfoLog,U,I,I*,char*);F(void,DeleteShader,U);F(U,CreateProgram);F(void,AttachShader,U,U);F(void,LinkProgram,U);
        F(void,GetProgramiv,U,U,I*);F(void,GetProgramInfoLog,U,I,I*,char*);F(void,DeleteProgram,U);F(void,UseProgram,U);
        F(I,GetUniformLocation,U,const char*);F(void,Uniform1i,I,I);F(void,Uniform1ui,I,U);F(void,Uniform2i,I,I,I);F(void,Uniform4iv,I,I,const I*);
        F(void,BindImageTexture,U,U,I,B,I,U,U);F(void,DispatchCompute,U,U,U);F(void,MemoryBarrier,U);F(U,GetError);
#undef F
    };
#undef FEED_CALL
    static constexpr U tex2d=0x0de1,array=0x8c1a,tex0=0x84c0,rgba8=0x8058,rgba8ui=0x8d7c,unpack=0x88ec;
    static constexpr std::array<U,6> pixelNames{0x0cf5,0x0cf2,0x806e,0x0cf4,0x0cf3,0x806d};
    struct Saved{
        Api& a;I active{},program{},unpackBuffer{},source{},intermediate{},sampler0{},sampler1{};
        std::array<I,6> pixel{};std::array<std::array<I,6>,2> image{};
        explicit Saved(Api& v):a(v){
            a.GetIntegerv(0x84e0,&active);a.GetIntegerv(0x8b8d,&program);a.GetIntegerv(0x88ef,&unpackBuffer);
            for(size_t i=0;i<pixel.size();++i)a.GetIntegerv(pixelNames[i],&pixel[i]);
            constexpr std::array<U,6> names{0x8f3a,0x8f3b,0x8f3c,0x8f3d,0x8f3e,0x906e};
            for(U k=0;k<2;++k)for(size_t i=0;i<names.size();++i)a.GetIntegeri_v(names[i],k,&image[k][i]);
            a.ActiveTexture(tex0);a.GetIntegerv(0x8069,&source);a.GetIntegerv(0x8919,&sampler0);
            a.ActiveTexture(tex0+1);a.GetIntegerv(0x8c1d,&intermediate);a.GetIntegerv(0x8919,&sampler1);
        }
        ~Saved(){
            a.UseProgram(U(program));
            for(U i=0;i<2;++i){const auto& v=image[i];a.BindImageTexture(i,U(v[0]),v[1],B(v[2]),v[3],v[0]?U(v[4]):0x88b9u,v[0]?U(v[5]):rgba8ui);}
            a.ActiveTexture(tex0);a.BindTexture(tex2d,U(source));a.BindSampler(0,U(sampler0));
            a.ActiveTexture(tex0+1);a.BindTexture(array,U(intermediate));a.BindSampler(1,U(sampler1));
            a.ActiveTexture(U(active));a.BindBuffer(unpack,U(unpackBuffer));for(size_t i=0;i<pixel.size();++i)a.PixelStorei(pixelNames[i],pixel[i]);
        }
    };
    std::unique_ptr<Api> a_;U program_{},scratch_{},down128_{},down64_{},filtered_{};std::array<I,8> locations_{};uint64_t dispatches_{},allocations_{};
    void initialize(){
        if(program_)return;auto& a=*a_;U s=0,p=0,t=0,u=0,v=0,z=0;
        try{
            s=a.CreateShader(0x91b9);const char* q=shader;a.ShaderSource(s,1,&q,nullptr);a.CompileShader(s);
            I okay{};a.GetShaderiv(s,0x8b81,&okay);if(!okay){char log[4096]{};a.GetShaderInfoLog(s,sizeof(log),nullptr,log);throw std::runtime_error(log);}
            p=a.CreateProgram();a.AttachShader(p,s);a.LinkProgram(p);a.GetProgramiv(p,0x8b82,&okay);
            if(!okay){char log[4096]{};a.GetProgramInfoLog(p,sizeof(log),nullptr,log);throw std::runtime_error(log);}
            const std::array<const char*,8> names{"stage","activeSize","storageSize","scissorRect","copyShade","firstShade","secondShade","finalMask"};
            for(size_t i=0;i<names.size();++i){locations_[i]=a.GetUniformLocation(p,names[i]);if(locations_[i]<0)throw std::runtime_error(names[i]);}
            // All logical effect surfaces are independent native resources;
            // the two higher levels are overwritten during reverse pyramid.
            a.ActiveTexture(tex0+1);a.BindBuffer(unpack,0);
            for(size_t i=0;i<pixelNames.size();++i)a.PixelStorei(pixelNames[i],i==0?1:0);
            auto allocate=[&](U& id,I n,I layers){
                a.GenTextures(1,&id);a.BindTexture(array,id);a.TexStorage3D(array,1,rgba8ui,n,n,layers);
                a.TexParameteri(array,0x2801,0x2600);a.TexParameteri(array,0x2800,0x2600);
                // CT24 texture reads ignore alpha; intermediate FRAME masks retain it.
                std::vector<uint8_t> zero(size_t(n)*n*layers*4);
                a.TexSubImage3D(array,0,0,0,0,n,n,layers,0x8d99,0x1401,zero.data());
                if(!id||a.GetError())throw std::runtime_error("Effect texture allocation/upload");
            };
            allocate(t,256,2);allocate(u,128,4);allocate(v,64,8);allocate(z,64,8);
            program_=p;scratch_=t;down128_=u;down64_=v;filtered_=z;p=t=u=v=z=0;++allocations_;
        }catch(...){if(t)a.DeleteTextures(1,&t);if(u)a.DeleteTextures(1,&u);if(v)a.DeleteTextures(1,&v);if(z)a.DeleteTextures(1,&z);if(p)a.DeleteProgram(p);if(s)a.DeleteShader(s);throw;}
        a.DeleteShader(s);
    }
public:
    bool draw(U main,const Input& f,std::string* error=nullptr){
        if(error)error->clear();
        if(!main||!valid(f)||(f.edge==Edge::RejectMissing&&!sourceTapsFit(f))){if(error)*error="Unsupported feedback input or missing source border";return false;}
        try{
            if(!a_)a_=std::make_unique<Api>();auto& a=*a_;Saved restore(a);
            a.ActiveTexture(tex0);a.BindTexture(tex2d,main);
            I w{},h{},fmt{};a.GetTexLevelParameteriv(tex2d,0,0x1000,&w);a.GetTexLevelParameteriv(tex2d,0,0x1001,&h);a.GetTexLevelParameteriv(tex2d,0,0x1003,&fmt);
            if(w!=I(f.storageWidth)||h!=I(f.storageHeight)||fmt!=I(rgba8)||a.GetError())throw std::runtime_error("Source texture format/extent mismatch");
            initialize();a.UseProgram(program_);a.ActiveTexture(tex0);a.BindTexture(tex2d,main);a.BindSampler(0,0);
            a.ActiveTexture(tex0+1);a.BindTexture(array,0);a.BindSampler(1,0);
            a.BindImageTexture(0,scratch_,0,1,0,0x88ba,rgba8ui);
            a.BindImageTexture(1,0,0,0,0,0x88b9,rgba8);
            a.Uniform2i(locations_[1],I(f.width),I(f.height));a.Uniform2i(locations_[2],w,h);
            a.Uniform4iv(locations_[3],1,f.scissor.data());auto color=[&](size_t k,const auto& c){std::array<I,4> v{c[0],c[1],c[2],c[3]};a.Uniform4iv(locations_[k],1,v.data());};
            color(4,f.copyShade);color(5,f.firstShade);color(6,f.secondShade);a.Uniform1ui(locations_[7],f.finalPreserveMask);
            a.MemoryBarrier(0x20|0x8|0x400); // preceding main color writes -> immutable copy reads
            a.Uniform1i(locations_[0],0);a.DispatchCompute(32,32,2);++dispatches_;
            a.MemoryBarrier(0x20|0x8);
            a.BindImageTexture(0,0,0,0,0,0x88b9,rgba8ui);
            a.ActiveTexture(tex0);a.BindTexture(tex2d,0);a.ActiveTexture(tex0+1);a.BindTexture(array,scratch_);
            if(f.colorOverlay||f.level==1){
                auto pyramid=[&](int stage,U source,U target,U tiles,U layers){
                    a.BindTexture(array,source);a.BindImageTexture(0,target,0,1,0,0x88ba,rgba8ui);
                    a.Uniform1i(locations_[0],stage);a.DispatchCompute(tiles,tiles,layers);++dispatches_;
                    a.MemoryBarrier(0x20|0x8);
                    a.BindImageTexture(0,0,0,0,0,0x88b9,rgba8ui);
                };
                pyramid(4,scratch_,down128_,16,4);
                if(f.colorOverlay){pyramid(5,down128_,down64_,8,8);
                pyramid(2,down64_,filtered_,8,8);
                 U colorResult=filtered_;
                 if(f.secondShade[3]&&(f.secondShade[0]||f.secondShade[1]||f.secondShade[2])){
                     for(int k=0;k<5;++k){const U target=colorResult==filtered_?down64_:filtered_;pyramid(8+k,colorResult,target,8,8);colorResult=target;}
                 }
                 pyramid(6,colorResult,down128_,16,4);}
                pyramid(7,down128_,scratch_,32,2);
                a.BindTexture(array,scratch_);
            }
            a.BindImageTexture(1,main,0,0,0,0x88ba,rgba8);
            a.Uniform1i(locations_[0],f.colorOverlay?3:1);a.DispatchCompute((f.width+7)/8,(f.height+7)/8,1);++dispatches_;
            // For subsequent framebuffer draw/presentation/readback.
            a.MemoryBarrier(0x20|0x8|0x400|0x100);
            if(a.GetError())throw std::runtime_error("Native feedback dispatch GL error");return true;
        }catch(const std::exception& e){if(error)*error=e.what();return false;}
    }
    U scratchTexture()const{return scratch_;}uint64_t dispatches()const{return dispatches_;}uint64_t allocations()const{return allocations_;}
    void shutdown(){if(!a_)return;if(scratch_)a_->DeleteTextures(1,&scratch_);if(down128_)a_->DeleteTextures(1,&down128_);if(down64_)a_->DeleteTextures(1,&down64_);if(filtered_)a_->DeleteTextures(1,&filtered_);if(program_)a_->DeleteProgram(program_);a_.reset();scratch_=down128_=down64_=filtered_=program_=0;}
};
} // namespace native_feedback_copy


#pragma once
// Context-owned native dynamic efwater material. Immutable original indexed
// source upload; one compact compute dispatch on animation/filter changes.
#include "native_water_material.h"
#include "native_water_assets.h"
#include "native_water_ready_types.h"
#include <atomic>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace drakengard {
void* gpuProc(const char* name);
enum class NativeWaterFilter : uint8_t {NearestRepeat,LinearRepeatApprox};
struct NativeWaterStats {uint64_t sourceUploads{},dispatches{},cacheHits{};};

class NativeWaterRenderer {
#if defined(_WIN32)
#define WATER_CALL __stdcall
#else
#define WATER_CALL
#endif
    using U=uint32_t;using I=int32_t;using B=uint8_t;
    template<class P> static P proc(const char* name){
        auto p=reinterpret_cast<P>(gpuProc(name));if(!p)throw std::runtime_error(name);return p;
    }
    struct Api {
#define WATER_FN(ret,name,...) using name##Type=ret(WATER_CALL*)(__VA_ARGS__); name##Type name=proc<name##Type>("gl" #name)
        WATER_FN(void,GenTextures,I,U*);WATER_FN(void,DeleteTextures,I,const U*);WATER_FN(void,BindTexture,U,U);
        WATER_FN(void,ActiveTexture,U);WATER_FN(void,TexStorage2D,U,I,U,I,I);WATER_FN(void,TexStorage3D,U,I,U,I,I,I);
        WATER_FN(void,TexSubImage2D,U,I,I,I,I,I,U,U,const void*);WATER_FN(void,TexSubImage3D,U,I,I,I,I,I,I,I,U,U,const void*);
        WATER_FN(void,TexParameteri,U,U,I);WATER_FN(void,PixelStorei,U,I);WATER_FN(void,BindBuffer,U,U);
        WATER_FN(void,GetIntegerv,U,I*);WATER_FN(void,GetIntegeri_v,U,U,I*);
        WATER_FN(U,CreateShader,U);WATER_FN(void,ShaderSource,U,I,const char* const*,const I*);WATER_FN(void,CompileShader,U);
        WATER_FN(void,GetShaderiv,U,U,I*);WATER_FN(void,GetShaderInfoLog,U,I,I*,char*);WATER_FN(void,DeleteShader,U);
        WATER_FN(U,CreateProgram);WATER_FN(void,AttachShader,U,U);WATER_FN(void,LinkProgram,U);WATER_FN(void,GetProgramiv,U,U,I*);
        WATER_FN(void,GetProgramInfoLog,U,I,I*,char*);WATER_FN(void,DeleteProgram,U);WATER_FN(void,UseProgram,U);
        WATER_FN(I,GetUniformLocation,U,const char*);WATER_FN(void,Uniform2iv,I,I,const I*);WATER_FN(void,Uniform1i,I,I);
        WATER_FN(void,BindImageTexture,U,U,I,B,I,U,U);WATER_FN(void,DispatchCompute,U,U,U);WATER_FN(void,MemoryBarrier,U);
#undef WATER_FN
    };
#undef WATER_CALL
    static constexpr U Tex2d=0x0de1,TexArray=0x8c1a,Tex0=0x84c0,R8ui=0x8232,Rgba8ui=0x8d7c;
    static constexpr U PixelUnpackBuffer=0x88ec;
    static constexpr std::array<U,6> pixelNames{0x0cf5,0x0cf2,0x806e,0x0cf4,0x0cf3,0x806d};
    struct Saved {
        Api& a;I active{},program{},unpack{},array0{},tex1{},tex2{};
        std::array<I,6> pixel{},image{};
        explicit Saved(Api& api):a(api){
            a.GetIntegerv(0x84e0,&active);a.GetIntegerv(0x8b8d,&program);a.GetIntegerv(0x88ef,&unpack);
            for(size_t i=0;i<pixel.size();++i)a.GetIntegerv(pixelNames[i],&pixel[i]);
            constexpr std::array<U,6> imageNames{0x8f3a,0x8f3b,0x8f3c,0x8f3d,0x8f3e,0x906e};
            for(size_t i=0;i<image.size();++i)a.GetIntegeri_v(imageNames[i],0,&image[i]);
            a.ActiveTexture(Tex0);a.GetIntegerv(0x8c1d,&array0);
            a.ActiveTexture(Tex0+1);a.GetIntegerv(0x8069,&tex1);
            a.ActiveTexture(Tex0+2);a.GetIntegerv(0x8069,&tex2);
        }
        ~Saved(){
            a.UseProgram(U(program));
            a.BindImageTexture(0,U(image[0]),image[1],B(image[2]),image[3],image[0]?U(image[4]):0x88b9u,image[0]?U(image[5]):Rgba8ui);
            a.ActiveTexture(Tex0);a.BindTexture(TexArray,U(array0));
            a.ActiveTexture(Tex0+1);a.BindTexture(Tex2d,U(tex1));
            a.ActiveTexture(Tex0+2);a.BindTexture(Tex2d,U(tex2));
            a.ActiveTexture(U(active));a.BindBuffer(PixelUnpackBuffer,U(unpack));
            for(size_t i=0;i<pixel.size();++i)a.PixelStorei(pixelNames[i],pixel[i]);
        }
    };
    std::unique_ptr<Api> a_;
    U program_{},indices_{},palettes_{},target_{};I offsets_{-1},filter_{-1};
    std::vector<uint8_t> source_;
    native_terrain::WaterAnimation last_{};NativeWaterFilter lastFilter_{};
    bool ready_{};
    NativeWaterStats stats_{};
    inline static std::atomic<uint64_t> traceSerial_{};
    uint64_t traceSourceSerial_{},traceContentSerial_{},traceDigest_{};

    static std::string shaderCode(){
        return "#version 430 core\n"+std::string(native_terrain::nativeWaterGlsl)+R"GLSL(
layout(local_size_x=8,local_size_y=8) in;
layout(binding=0) uniform usampler2DArray uIndices;
layout(binding=1) uniform usampler2D uPalettes;
layout(rgba8ui,binding=0) writeonly uniform uimage2D uTarget;
uniform ivec2 uOffsets[3];
uniform bool uLinear;
void main(){
    ivec2 p=ivec2(gl_GlobalInvocationID.xy);
    imageStore(uTarget,p,uvec4(nativeWaterCompose(uIndices,uPalettes,vec2(p)+0.5,uOffsets,uLinear)));
}
)GLSL";
    }
    void initialize(){
        if(program_)return;
        auto& a=*a_;U s=0,p=0;
        try{
            s=a.CreateShader(0x91b9);if(!s)throw std::runtime_error("Water compute shader create failed");
            const auto code=shaderCode();const char* ptr=code.c_str();a.ShaderSource(s,1,&ptr,nullptr);a.CompileShader(s);
            I ok{};a.GetShaderiv(s,0x8b81,&ok);
            if(!ok){char log[4096]{};a.GetShaderInfoLog(s,sizeof(log),nullptr,log);throw std::runtime_error(log);}
            p=a.CreateProgram();if(!p)throw std::runtime_error("Water program create failed");
            a.AttachShader(p,s);a.LinkProgram(p);a.GetProgramiv(p,0x8b82,&ok);
            if(!ok){char log[4096]{};a.GetProgramInfoLog(p,sizeof(log),nullptr,log);throw std::runtime_error(log);}
            const I o=a.GetUniformLocation(p,"uOffsets[0]"),f=a.GetUniformLocation(p,"uLinear");
            if(o<0||f<0)throw std::runtime_error("Water uniforms missing");
            program_=p;offsets_=o;filter_=f;p=0;
        }catch(...){if(p)a.DeleteProgram(p);if(s)a.DeleteShader(s);throw;}
        a.DeleteShader(s);
    }
    static void nearest(Api& a,U target){
        a.TexParameteri(target,0x2801,0x2600);a.TexParameteri(target,0x2800,0x2600);
        a.TexParameteri(target,0x2802,0x2901);a.TexParameteri(target,0x2803,0x2901);
    }
public:
    NativeWaterRenderer()=default;
    NativeWaterRenderer(const NativeWaterRenderer&)=delete;NativeWaterRenderer& operator=(const NativeWaterRenderer&)=delete;
    // Explicit shutdown in owning context; like other native renderer passes.
    NativeWaterStats stats()const noexcept{return stats_;}
    U texture()const noexcept{return ready_?target_:0;}
    NativeWaterReadyTexture readyTrace()const noexcept {return ready_?NativeWaterReadyTexture{traceDigest_,traceSourceSerial_,traceContentSerial_,target_,last_,lastFilter_==NativeWaterFilter::LinearRepeatApprox}:NativeWaterReadyTexture{};} // GL_RGBA8UI, 256x256, top-left source convention.
    bool setSource(std::span<const uint8_t> bytes,std::string* error=nullptr){
        if(error)error->clear();
        native_terrain::WaterSource src;
        if(!native_terrain::parseWaterSource(bytes,src)){if(error)*error="Invalid original efwater source";return false;}
        if(source_.size()==bytes.size() && std::equal(source_.begin(),source_.end(),bytes.begin()))return true;
        try{
            std::vector<uint8_t> original(bytes.begin(),bytes.end());
            if(!a_)a_=std::make_unique<Api>();auto& a=*a_;Saved restore(a);initialize();
            U textures[3]{};a.GenTextures(3,textures);
            if(!textures[0]||!textures[1]||!textures[2]){a.DeleteTextures(3,textures);throw std::runtime_error("Water texture allocation failed");}
            a.BindBuffer(PixelUnpackBuffer,0);
            for(size_t i=0;i<pixelNames.size();++i)a.PixelStorei(pixelNames[i],i==0?1:0);
            a.ActiveTexture(Tex0);a.BindTexture(TexArray,textures[0]);a.TexStorage3D(TexArray,1,R8ui,64,64,2);nearest(a,TexArray);
            for(I i=0;i<2;++i)a.TexSubImage3D(TexArray,0,0,0,i,64,64,1,0x8d94,0x1401,original.data()+src.images[i].imageOffset);
            a.ActiveTexture(Tex0+1);a.BindTexture(Tex2d,textures[1]);a.TexStorage2D(Tex2d,1,Rgba8ui,256,2);nearest(a,Tex2d);
            for(I i=0;i<2;++i)a.TexSubImage2D(Tex2d,0,0,i,256,1,0x8d99,0x1401,original.data()+src.images[i].paletteOffset);
            a.ActiveTexture(Tex0+2);a.BindTexture(Tex2d,textures[2]);a.TexStorage2D(Tex2d,1,Rgba8ui,256,256);nearest(a,Tex2d);
            U old[3]{indices_,palettes_,target_};a.DeleteTextures(3,old);
            // Do not restore references to old resources deleted above.
            if(U(restore.array0)==indices_)restore.array0=0;
            if(U(restore.tex1)==palettes_||U(restore.tex1)==target_)restore.tex1=0;
            if(U(restore.tex2)==palettes_||U(restore.tex2)==target_)restore.tex2=0;
            if(U(restore.image[0])==target_)restore.image[0]=0;
            indices_=textures[0];palettes_=textures[1];target_=textures[2];
            source_=std::move(original);ready_=false;++stats_.sourceUploads;
            if(gsWaterReadyTraceEnabled()){traceSourceSerial_=++traceSerial_;traceContentSerial_=0;traceDigest_=nativeWaterDigest(source_);}
            return true;
        }catch(const std::exception& e){if(error)*error=e.what();return false;}
    }
    bool update(const native_terrain::WaterAnimation& animation,NativeWaterFilter filter,std::string* error=nullptr){
        if(error)error->clear();
        if(!target_||!a_||uint8_t(filter)>1){if(error)*error="Water source/filter unavailable";return false;}
        for(const auto& uv:animation.uv)for(uint16_t c:uv)if(c>1023){if(error)*error="Invalid water animation";return false;}
        if(ready_ && last_.uv==animation.uv && lastFilter_==filter){++stats_.cacheHits;return true;}
        try{
            auto& a=*a_;Saved restore(a);std::array<I,6> coords{};
            for(size_t i=0;i<3;++i){coords[i*2]=animation.uv[i][0];coords[i*2+1]=animation.uv[i][1];}
            a.UseProgram(program_);a.ActiveTexture(Tex0);a.BindTexture(TexArray,indices_);
            a.ActiveTexture(Tex0+1);a.BindTexture(Tex2d,palettes_);
            a.BindImageTexture(0,target_,0,0,0,0x88b9,Rgba8ui);
            a.Uniform2iv(offsets_,3,coords.data());a.Uniform1i(filter_,filter==NativeWaterFilter::LinearRepeatApprox);
            a.DispatchCompute(32,32,1);
            // Image writes are available to later world texture fetch, image
            // reads, and diagnostic texture readback; no CPU synchronization.
            a.MemoryBarrier(0x20|0x8|0x100);
            last_=animation;lastFilter_=filter;ready_=true;++stats_.dispatches;
            if(gsWaterReadyTraceEnabled())traceContentSerial_=++traceSerial_;return true;
        }catch(const std::exception& e){if(error)*error=e.what();return false;}
    }
    void shutdown(){
        if(!a_)return;U t[3]{indices_,palettes_,target_};a_->DeleteTextures(3,t);if(program_)a_->DeleteProgram(program_);
        a_.reset();source_.clear();program_=indices_=palettes_=target_=0;ready_=false;stats_={};traceSourceSerial_=traceContentSerial_=traceDigest_=0;
    }
};
} // namespace drakengard


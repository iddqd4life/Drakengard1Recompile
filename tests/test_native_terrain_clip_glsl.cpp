#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../native/runner/gs_gpu_wgl.h"
#include "../native/runner/native_terrain_clip.h"
#include "../native/runner/native_terrain_clip_glsl.h"
#include <array>
#include <cstddef>
#include <cmath>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
using namespace native_terrain;
using namespace native_terrain::clip_reference;
namespace {
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<typename T>T proc(const char* name){auto p=reinterpret_cast<T>(drakengard::gpuProc(name));if(!p)throw std::runtime_error(name);return p;}
struct Input {
    std::array<std::array<float,4>,3> h{},uv{},rgba{};
    std::array<float,4> bounds{},fog{};
};
struct Final {std::array<uint32_t,4> xyzf{};std::array<float,4> stqw{},rgba{};};
struct Output {std::array<uint32_t,4> header{};std::array<Final,7> vertices{};};
static_assert(sizeof(Input)==176 && sizeof(Final)==48 && sizeof(Output)==352);
struct Capture {int x{},y{},z{},fog{};double w{},u{},v{};};
struct Case {
    Bounds bounds{};Fog fog{};std::array<Vertex,3> source{};std::vector<Capture> actual;
    std::string label;
};
struct Error {int x{},y{},z{},fog{};double w{},u{},v{};};
void merge(Error& a,const Error& b){
    a.x=std::max(a.x,b.x);a.y=std::max(a.y,b.y);a.z=std::max(a.z,b.z);a.fog=std::max(a.fog,b.fog);
    a.w=std::max(a.w,b.w);a.u=std::max(a.u,b.u);a.v=std::max(a.v,b.v);
}
Error compare(const Final& q,const Capture& a){
    return {std::abs(int(q.xyzf[0])-a.x),std::abs(int(q.xyzf[1])-a.y),
            std::abs(int(q.xyzf[2])-a.z),std::abs(int(q.xyzf[3])-a.fog),
            std::abs(double(q.stqw[3])-a.w),
            std::abs(double(q.stqw[0])/q.stqw[2]-a.u),std::abs(double(q.stqw[1])/q.stqw[2]-a.v)};
}
bool close(const Error& e,bool captured){
    return captured?
        e.x<=5 && e.y<=5 && e.z<=8 && e.fog==0 && e.w<=.30 && e.u<=.0025 && e.v<=.0025:
        e.x<=1 && e.y<=1 && e.z<=1 && e.fog<=1 && e.w<=.02 && e.u<=.0001 && e.v<=.0001;
}
bool match(const std::vector<Capture>& expected,const Output& out,bool captured,Error& maxError){
    if(expected.size()!=out.header[1])return false;
    const auto n=expected.size();std::vector<bool> used(n);std::vector<Error> errors(n);
    std::function<bool(size_t)> find=[&](size_t i){
        if(i==n)return true;
        for(size_t j=0;j<n;++j)if(!used[j]){
            auto e=compare(out.vertices[j],expected[i]);if(!close(e,captured))continue;
            used[j]=true;errors[i]=e;
            if(find(i+1))return true;
            used[j]=false;
        }
        return false;
    };
    if(!find(0))return false;
    for(const auto& e:errors)merge(maxError,e);
    return true;
}
Vertex v(double x,double y,double z,double w,double u=0,double t=0){
    return {{x,y,z,w},{u,t},{128,64,255,128}};
}
std::vector<Case> synthetic(){
    const Bounds b{0,10,0,10};const Fog f{0,2,{100,120,140}};
    std::vector<Case> c{
        {b,f,{v(2,2,100,1),v(8,2,100,1,1,0),v(2,8,100,1,0,1)},{},"inside"},
        {b,f,{v(5,5,100,1),v(15,5,100,1,1,0),v(5,9,100,1,0,1)},{},"right plane UV"},
        {b,f,{v(5,4,100,1),v(8,-5,100,1,1,0),v(2,4,100,1,0,1)},{},"explicit top plane"},
        {b,f,{v(-2,2,100,1),v(-1,4,100,1),v(-4,8,100,1)},{},"outside"},
        {b,f,{v(2,8,100,1),v(8,8,100,1),v(-5,-1,100,-1)},{},"negative W crossing"},
        {b,f,{v(0,0,100,0),v(2,8,100,1),v(8,8,100,1)},{},"singular W"},
        {b,f,{v(std::numeric_limits<double>::quiet_NaN(),2,100,1),v(8,2,100,1),v(2,8,100,1)},{},"nonfinite"},
        {b,f,{v(-4,3,200,1,0,0),v(8,-4,300,1,1,0),v(14,14,400,1,1,1)},{},"several clip planes"}
    };
    return c;
}
void readActual(const char* path,std::vector<Case>& cases){
    std::ifstream in(path);std::string magic;size_t count{};Bounds bounds;Fog fog;uint32_t r,g,b;
    require(bool(in>>magic>>count>>bounds.xmin>>bounds.xmax>>bounds.ymin>>bounds.ymax
                      >>fog.nearDistance>>fog.farDistance>>r>>g>>b) && magic=="CLIP_CAPTURE_V1" && count==14,"fixture header");
    fog.color={uint8_t(r),uint8_t(g),uint8_t(b)};
    for(size_t sample=0;sample<count;++sample){
        uint32_t tag,offset,tri,n;
        require(bool(in>>tag>>offset>>tri>>n)&&n>=3&&n<=7,"fixture record");
        Case c;c.bounds=bounds;c.fog=fog;c.label="captured tag "+std::to_string(tag);
        for(auto& q:c.source){
            for(auto& x:q.h)require(bool(in>>x),"source H");
            for(auto& x:q.uv)require(bool(in>>x),"source UV");
            for(auto& x:q.rgba)require(bool(in>>x),"source RGBA");
        }
        c.actual.resize(n);
        for(auto& a:c.actual)require(bool(in>>a.x>>a.y>>a.z>>a.fog>>a.w>>a.u>>a.v),"actual vertex");
        cases.push_back(std::move(c));
    }
    std::string trailing;require(!(in>>trailing),"unexpected fixture data");
}
Input input(const Case& c){
    Input out;
    for(size_t i=0;i<3;++i){
        for(size_t j=0;j<4;++j){out.h[i][j]=float(c.source[i].h[j]);out.rgba[i][j]=float(c.source[i].rgba[j]);}
        for(size_t j=0;j<2;++j)out.uv[i][j]=float(c.source[i].uv[j]);
    }
    out.bounds={float(c.bounds.xmin),float(c.bounds.xmax),float(c.bounds.ymin),float(c.bounds.ymax)};
    out.fog={c.fog.nearDistance,c.fog.farDistance,0,0};
    return out;
}
std::vector<Output> gpu(const std::vector<Input>& inputs){
    using U=uint32_t;using I=int32_t;
    using CreateShader=U(APIENTRY*)(U);using ShaderSource=void(APIENTRY*)(U,I,const char*const*,const I*);
    using Shader=void(APIENTRY*)(U);using Getiv=void(APIENTRY*)(U,U,I*);
    using GetLog=void(APIENTRY*)(U,I,I*,char*);using CreateProgram=U(APIENTRY*)();
    using Attach=void(APIENTRY*)(U,U);using Generate=void(APIENTRY*)(I,U*);
    using Bind=void(APIENTRY*)(U,U);using BindBase=void(APIENTRY*)(U,U,U);
    using BufferData=void(APIENTRY*)(U,ptrdiff_t,const void*,U);using GetBuffer=void(APIENTRY*)(U,ptrdiff_t,ptrdiff_t,void*);
    using Dispatch=void(APIENTRY*)(U,U,U);using Barrier=void(APIENTRY*)(U);
    using DeleteBuffers=void(APIENTRY*)(I,const U*);
    auto createShader=proc<CreateShader>("glCreateShader");auto createProgram=proc<CreateProgram>("glCreateProgram");
    auto shaderSource=proc<ShaderSource>("glShaderSource");
    auto compile=proc<Shader>("glCompileShader"),deleteShader=proc<Shader>("glDeleteShader"),
         link=proc<Shader>("glLinkProgram"),deleteProgram=proc<Shader>("glDeleteProgram"),use=proc<Shader>("glUseProgram");
    auto getShader=proc<Getiv>("glGetShaderiv"),getProgram=proc<Getiv>("glGetProgramiv");
    auto shaderLog=proc<GetLog>("glGetShaderInfoLog"),programLog=proc<GetLog>("glGetProgramInfoLog");
    auto attach=proc<Attach>("glAttachShader");auto gen=proc<Generate>("glGenBuffers");
    auto bind=proc<Bind>("glBindBuffer");auto bindBase=proc<BindBase>("glBindBufferBase");
    auto data=proc<BufferData>("glBufferData");auto get=proc<GetBuffer>("glGetBufferSubData");
    auto dispatch=proc<Dispatch>("glDispatchCompute");auto barrier=proc<Barrier>("glMemoryBarrier");
    auto deleteBuffers=proc<DeleteBuffers>("glDeleteBuffers");
    std::string shaderText="#version 430 core\n";
    shaderText+=drakengard::nativeSceneDepthGlsl;shaderText+=nativeTerrainFogGlsl;shaderText+=nativeTerrainClipGlsl;
    shaderText+=R"GLSL(
layout(local_size_x=32) in;
struct InputCase{vec4 h[3];vec4 uv[3];vec4 rgba[3];vec4 bounds;vec4 fog;};
struct OutputCase{uvec4 header;NativeTerrainClipFinal vertices[7];};
layout(std430,binding=0) readonly buffer InputBuffer{InputCase cases[];};
layout(std430,binding=1) writeonly buffer OutputBuffer{OutputCase outputs[];};
void main(){
    uint id=gl_GlobalInvocationID.x;if(id>=cases.length())return;
    InputCase c=cases[id];NativeTerrainClipVertex tri[3],poly[7];uint count;
    for(uint i=0u;i<3u;++i){tri[i].h=c.h[i];tri[i].uv=c.uv[i].xy;tri[i].rgba=c.rgba[i];}
    uint status=nativeTerrainClipHomogeneousTriangle(c.bounds,tri,poly,count);
    for(uint i=0u;i<count;++i){
        NativeTerrainClipFinal f;
        if(!nativeTerrainClipFinalize(poly[i],c.fog.xy,f)){status=NATIVE_TERRAIN_CLIP_INVALID;count=0u;break;}
        outputs[id].vertices[i]=f;
    }
    outputs[id].header=uvec4(status,count,0u,0u);
}
)GLSL";
    U shader=createShader(0x91b9),program=0,buffers[2]{};
    auto cleanup=[&]{use(0);if(buffers[0]||buffers[1])deleteBuffers(2,buffers);if(program)deleteProgram(program);if(shader)deleteShader(shader);};
    try{
        const char* text=shaderText.c_str();shaderSource(shader,1,&text,nullptr);compile(shader);
        I ok{};getShader(shader,0x8b81,&ok);
        if(!ok){std::array<char,4096> log{};shaderLog(shader,static_cast<I>(log.size()),nullptr,log.data());throw std::runtime_error(log.data());}
        program=createProgram();attach(program,shader);link(program);getProgram(program,0x8b82,&ok);
        if(!ok){std::array<char,4096> log{};programLog(program,static_cast<I>(log.size()),nullptr,log.data());throw std::runtime_error(log.data());}
        gen(2,buffers);std::vector<Output> outputs(inputs.size());
        bind(0x90d2,buffers[0]);data(0x90d2,inputs.size()*sizeof(Input),inputs.data(),0x88e4);bindBase(0x90d2,0,buffers[0]);
        bind(0x90d2,buffers[1]);data(0x90d2,outputs.size()*sizeof(Output),nullptr,0x88e8);bindBase(0x90d2,1,buffers[1]);
        use(program);dispatch(static_cast<U>((inputs.size()+31)/32),1,1);
        barrier(0x2000|0x0200);bind(0x90d2,buffers[1]);get(0x90d2,0,outputs.size()*sizeof(Output),outputs.data());
        cleanup();return outputs;
    }catch(...){cleanup();throw;}
}
void report(const char* label,const Error& e){
    std::cout<<label<<" XY raw="<<e.x<<","<<e.y<<" Z="<<e.z<<" F="<<e.fog
             <<" W="<<e.w<<" UV="<<e.u<<","<<e.v<<"\n";
}
}
int main(int argc,char** argv){
    try{
        auto cases=synthetic();const size_t syntheticCount=cases.size();
        if(argc==2)readActual(argv[1],cases);
        std::vector<Input> inputs;for(const auto& c:cases)inputs.push_back(input(c));
        std::vector<Output> outputs;
        drakengard::initializeRasterDevice();
        drakengard::runGpuTask([&]{drakengard::GpuContextScope ctx;outputs=gpu(inputs);});
        Error cpuMax{},captureMax{};size_t generated=0,actualN=0,maxSize=0;
        for(size_t i=0;i<cases.size();++i){
            const auto& c=cases[i];const auto& out=outputs[i];
            auto p=clipTriangle(c.bounds,c.source);
            uint32_t status=p.status==Status::Inside?1:p.status==Status::Outside?2:p.status==Status::Clipped?3:0;
            if(out.header[0]!=status || out.header[1]!=p.vertices.size()){
                std::cerr<<c.label<<" CPU status/count "<<status<<"/"<<p.vertices.size()<<" GPU "<<out.header[0]<<"/"<<out.header[1]<<"\n";
                require(false,"GPU clipping status/count mismatch");
            }
            maxSize=std::max(maxSize,p.vertices.size());if(status==3)++generated;
            std::vector<Capture> expected;
            for(const auto& v:p.vertices){
                Quantized q{};require(quantize(v,c.fog,q),"CPU reference finalization failed");
                expected.push_back({int(q.x),int(q.y),int(q.z),int(q.fog),q.w,q.s/q.q,q.t/q.q});
            }
            if(!match(expected,out,false,cpuMax)){
                std::cerr<<c.label<<" GPU vs CPU unmatched\n";
                for(size_t j=0;j<expected.size();++j){const auto& a=expected[j];const auto& b=out.vertices[j];std::cerr<<"CPU "<<a.x<<","<<a.y<<","<<a.z<<","<<a.fog<<" W"<<a.w<<" UV"<<a.u<<","<<a.v
                            <<" GPU "<<b.xyzf[0]<<","<<b.xyzf[1]<<","<<b.xyzf[2]<<","<<b.xyzf[3]<<" W"<<b.stqw[3]<<" UV"<<b.stqw[0]/b.stqw[2]<<","<<b.stqw[1]/b.stqw[2]<<"\n";}
                require(false,"GPU clip reference vertex mismatch");
            }
            if(!c.actual.empty()){
                if(!match(c.actual,out,true,captureMax)){std::cerr<<c.label<<" captured generated vertices unmatched\n";require(false,"GPU vs actual generated vertices mismatch");}
                actualN+=c.actual.size();
            }
        }
        std::cout<<"Native GPU clip synthetic="<<syntheticCount<<" actual polygons="<<cases.size()-syntheticCount
                 <<" actual vertices="<<actualN<<" generated cases="<<generated<<" max polygon="<<maxSize<<" passed\n";
        report("GPU vs CPU max",cpuMax);if(actualN)report("GPU vs captured max",captureMax);
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}


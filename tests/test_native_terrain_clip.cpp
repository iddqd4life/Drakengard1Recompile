#include "../native/runner/native_terrain_clip.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <functional>
using namespace native_terrain;
using namespace native_terrain::clip_reference;
namespace {
void require(bool b,const char* why){if(!b)throw std::runtime_error(why);}
Vertex vertex(double x,double y,double z,double w,double u=0,double v=0){
    return {{x,y,z,w},{u,v},{128,128,128,128}};
}
void synthetic(){
    const Bounds b{0,10,0,10};
    const std::array<Vertex,3> all{vertex(2,2,100,1),vertex(8,2,100,1,1,0),vertex(2,8,100,1,0,1)};
    auto inside=clipTriangle(b,all);require(inside.status==Status::Inside && inside.vertices.size()==3,"inside triangle changed");
    Quantized q{};require(quantize(inside.vertices[0],Fog{0,2,{100,120,140}},q),"inside quantize");
    require(q.x==32 && q.y==32 && q.z==100 && q.fog==127 && q.q==1,"quantization/fog");
    auto right=clipTriangle(b,{vertex(5,5,100,1,0,0),vertex(15,5,100,1,1,0),vertex(5,9,100,1,0,1)});
    require(right.status==Status::Clipped && right.vertices.size()==4,"right plane expected quad");
    bool interpolated=false;
    for(const auto& v:right.vertices){require(v.h[0]<=10*v.h[3]+1e-10,"right plane violation");if(std::abs(v.h[0]-10)<1e-8 && std::abs(v.uv[0]-.5)<1e-8)interpolated=true;}
    require(interpolated,"UV intersection not linear before divide");
    auto top=clipTriangle(b,{vertex(5,4,100,1),vertex(8,-5,100,1,1,0),vertex(2,4,100,1,0,1)});
    require(top.status==Status::Clipped && top.vertices.size()==4,"explicit top plane");
    auto out=clipTriangle(b,{vertex(-2,2,100,1),vertex(-1,4,100,1),vertex(-4,8,100,1)});
    require(out.status==Status::Outside && out.vertices.empty(),"all outside accepted");
    auto crossing=clipTriangle(b,{vertex(2,8,100,1),vertex(8,8,100,1),vertex(-5,-1,100,-1)});
    require(crossing.status==Status::Clipped && crossing.vertices.size()>=3,"negative-W crossing");
    for(const auto& v:crossing.vertices){require(v.h[3]>0,"crossing generated nonpositive W");require(quantize(v,Fog{0,2,{0,0,0}},q),"crossing output not projectable");}
    auto singular=clipTriangle(b,{vertex(0,0,100,0),vertex(2,8,100,1),vertex(8,8,100,1)});
    require(singular.status==Status::InvalidOrSingular,"guessed W=0 epsilon");
    auto bad=all;bad[0].h[0]=std::numeric_limits<double>::quiet_NaN();
    require(clipTriangle(b,bad).status==Status::InvalidOrSingular,"invalid coordinate accepted");
    std::cout<<"Homogeneous CPU reference synthetic inside, outside, explicit bounds, UV, W-crossing, singular and FTOI4/fog passed\n";
}
struct Capture {int x{},y{},z{},fog{};double w{},u{},v{};};
struct Error {int x{},y{},z{},fog{};double w{},u{},v{};};
Error compare(const Quantized& t,const Capture& a){
    return {std::abs(int(t.x)-a.x),std::abs(int(t.y)-a.y),std::abs(int(t.z)-a.z),std::abs(int(t.fog)-a.fog),
            std::abs(t.w-a.w),std::abs(t.s/t.q-a.u),std::abs(t.t/t.q-a.v)};
}
bool close(const Error& e){return e.x<=4 && e.y<=4 && e.z<=6 && e.fog==0 && e.w<=.21 && e.u<=.002 && e.v<=.002;}
void actual(const char* path){
    std::ifstream in(path);std::string magic;size_t count{};Bounds bounds;Fog fog;uint32_t r,g,b;
    require(bool(in>>magic>>count>>bounds.xmin>>bounds.xmax>>bounds.ymin>>bounds.ymax
                      >>fog.nearDistance>>fog.farDistance>>r>>g>>b) && magic=="CLIP_CAPTURE_V1" && count==14,"fixture header");
    fog.color={uint8_t(r),uint8_t(g),uint8_t(b)};
    Error maximum{};size_t total=0;
    for(size_t sample=0;sample<count;++sample){
        uint32_t tag,offset,tri,n;
        require(bool(in>>tag>>offset>>tri>>n) && n>=3 && n<=7,"fixture record");
        std::array<Vertex,3> source;
        for(auto& q:source){
            for(auto& x:q.h)require(bool(in>>x),"source H");
            for(auto& x:q.uv)require(bool(in>>x),"source UV");
            for(auto& x:q.rgba)require(bool(in>>x),"source RGBA");
        }
        std::vector<Capture> captured(n);
        for(auto& c:captured)require(bool(in>>c.x>>c.y>>c.z>>c.fog>>c.w>>c.u>>c.v),"captured XY/Z/F/Q/UV");
        auto clipped=clipTriangle(bounds,source);
        require(clipped.status==Status::Clipped && clipped.vertices.size()==captured.size(),"generated polygon size/status");
        std::vector<Quantized> predicted;
        for(const auto& v:clipped.vertices){Quantized q{};require(quantize(v,fog,q),"generated vertex not projectable");predicted.push_back(q);}
        // Match a bijection of generated vertex sets; original GIF strip
        // order/rotation and near-degenerate duplication are not asserted.
        std::vector<bool> used(n);std::vector<Error> errors(n);
        std::function<bool(size_t)> match=[&](size_t i){
            if(i==n)return true;
            for(size_t j=0;j<n;++j)if(!used[j]){
                auto e=compare(predicted[j],captured[i]);
                if(!close(e))continue;
                used[j]=true;errors[i]=e;
                if(match(i+1))return true;
                used[j]=false;
            }
            return false;
        };
        if(!match(0)){
            std::cerr<<"Unmatched actual tag "<<tag<<" raw position offset "<<std::hex<<offset<<std::dec<<" tri "<<tri<<"\n";
            for(const auto& q:predicted)std::cerr<<"pred "<<q.x<<" "<<q.y<<" "<<q.z<<" "<<int(q.fog)<<" "<<q.w<<" "<<q.s/q.q<<" "<<q.t/q.q<<"\n";
            require(false,"captured generated vertex set mismatched");
        }
        for(const auto& e:errors){
            maximum.x=std::max(maximum.x,e.x);maximum.y=std::max(maximum.y,e.y);
            maximum.z=std::max(maximum.z,e.z);maximum.fog=std::max(maximum.fog,e.fog);
            maximum.w=std::max(maximum.w,e.w);maximum.u=std::max(maximum.u,e.u);maximum.v=std::max(maximum.v,e.v);
            ++total;
        }
    }
    std::string trailing;require(!(in>>trailing),"unexpected fixture data");
    std::cout<<"Actual pair53 generated polygons="<<count<<" vertices="<<total<<" max XY raw="<<maximum.x<<","<<maximum.y
             <<" Z="<<maximum.z<<" fog="<<maximum.fog<<" W="<<maximum.w<<" UV="<<maximum.u<<","<<maximum.v
             <<" (vertex sets, no original strip-order claim; top/near plane not validated)\n";
}
}
int main(int argc,char** argv){
    try{synthetic();if(argc==2)actual(argv[1]);return 0;}
    catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}


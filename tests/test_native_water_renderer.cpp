#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "gs_gpu_wgl.h"
#include "native_water_renderer.h"
#include <GL/gl.h>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>
#include <fcntl.h>
#include <io.h>
namespace {
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void put(std::vector<uint8_t>& b,size_t at,uint32_t v){for(int i=0;i<4;++i)b.at(at+i)=uint8_t(v>>(8*i));}
std::vector<uint8_t> synthetic(){
    std::vector<uint8_t> b(11328);
    uint32_t hdr[]{0x4d495a77,100,2,2,32,112,192,0};
    for(size_t i=0;i<8;++i)put(b,i*4,hdr[i]);
    const uint32_t image[]{320,4608},pal[]{8896,10112};
    for(size_t j=0;j<2;++j){
        size_t t=32+j*40,p=112+j*16;
        put(b,t,image[j]);put(b,t+4,j);put(b,t+12,0x00400040);put(b,t+20,4096);put(b,t+32,0x260);
        put(b,p,pal[j]);put(b,p+4,1024);put(b,image[j]+144,0x8100);put(b,image[j]+148,0x08000000);
        put(b,pal[j]+144,0x8040);put(b,pal[j]+148,0x08000000);
        for(int y=0;y<64;++y)for(int x=0;x<64;++x)b[image[j]+160+y*64+x]=uint8_t(x*7+y*13+j*19);
        for(int i=0;i<256;++i){size_t o=pal[j]+160+i*4;b[o]=uint8_t(i*3+17*j);b[o+1]=uint8_t(i*5+23*j);b[o+2]=uint8_t(i*11+57*j);b[o+3]=uint8_t((i*3+j*13)%129);}
    }
    return b;
}
using Pixel=std::array<uint8_t,4>;
Pixel fetch(const std::vector<uint8_t>& b,const native_terrain::WaterSource& s,int j,int x,int y){
    const auto& im=s.images[j];uint8_t idx=b[im.imageOffset+(y&63)*64+(x&63)];
    unsigned c=(idx&~24u)|((idx&8u)<<1u)|((idx&16u)>>1u);
    Pixel p{};for(size_t i=0;i<4;++i)p[i]=b[im.paletteOffset+c*4+i];return p;
}
Pixel sample(const std::vector<uint8_t>& b,const native_terrain::WaterSource& s,int j,float x,float y,bool linear){
    if(!linear)return fetch(b,s,j,int(std::floor(x)),int(std::floor(y)));
    x-=0.5f;y-=0.5f;int ix=int(std::floor(x)),iy=int(std::floor(y));float fx=x-ix,fy=y-iy;
    auto a=fetch(b,s,j,ix,iy),b1=fetch(b,s,j,ix+1,iy),c=fetch(b,s,j,ix,iy+1),d=fetch(b,s,j,ix+1,iy+1);
    Pixel result{};
    for(size_t i=0;i<4;++i){float lo=a[i]*(1-fx)+b1[i]*fx,hi=c[i]*(1-fx)+d[i]*fx;result[i]=uint8_t(std::round(lo*(1-fy)+hi*fy));}
    return result;
}
Pixel expected(const std::vector<uint8_t>& b,const native_terrain::WaterSource& s,const native_terrain::WaterAnimation& a,int x,int y,bool linear){
    const auto at=[&](size_t k,int j,int scale){
        return sample(b,s,j,(a.uv[k][0]+(x+0.5f)*scale)/16.f,(a.uv[k][1]+(y+0.5f)*scale)/16.f,linear);
    };
    auto p=at(0,1,4),q=at(1,0,8),r=at(2,0,16);Pixel result{};
    for(size_t i=0;i<3;++i)result[i]=native_terrain::waterNext(r[i],native_terrain::waterNext(q[i],native_terrain::waterFirst(p[i],p[3]),q[3]),r[3]);
    result[3]=48;return result;
}
std::vector<uint8_t> read(GLuint id){
    GLint saved{};glGetIntegerv(GL_TEXTURE_BINDING_2D,&saved);glBindTexture(GL_TEXTURE_2D,id);
    std::vector<uint8_t> out(256*256*4);glGetTexImage(GL_TEXTURE_2D,0,0x8d99,GL_UNSIGNED_BYTE,out.data());
    glBindTexture(GL_TEXTURE_2D,saved);require(glGetError()==GL_NO_ERROR,"Water texture readback GL error");return out;
}
void verify(const std::vector<uint8_t>& b,const native_terrain::WaterSource& s,const native_terrain::WaterAnimation& a,const std::vector<uint8_t>& px,bool linear){
    unsigned maxError=0,mismatches=0;
    for(int y=0;y<256;++y)for(int x=0;x<256;++x){
        auto v=expected(b,s,a,x,y,linear);
        for(size_t i=0;i<4;++i){unsigned d=unsigned(std::abs(int(v[i])-int(px[(y*256+x)*4+i])));maxError=std::max(maxError,d);mismatches+=d!=0;require(i!=3||d==0,"Water alpha not exactly 48");}
    }
    std::cout<<"Water "<<(linear?"linear approximate":"nearest")<<": max channel error="<<maxError<<" differing channels="<<mismatches<<"\n";
    require(maxError<=(linear?4u:0u),"Water CPU/GPU sample mismatch");
}
}
int main(int argc,char** argv){
    try{
        std::vector<uint8_t> bytes;
        if(argc>1){_setmode(_fileno(stdin),_O_BINARY);std::cin.sync_with_stdio(false);bytes.assign(std::istreambuf_iterator<char>(std::cin),{});}
        else bytes=synthetic();
        native_terrain::WaterSource src;require(native_terrain::parseWaterSource(bytes,src),"Water source import");
        native_terrain::WaterAnimation a,b;require(native_terrain::waterAnimation(9.7f,0,a)&&native_terrain::waterAnimation(9.8f,0,b),"Water animation");
        drakengard::initializeRasterDevice();
        drakengard::runGpuTask([&]{
            drakengard::GpuContextScope ctx;drakengard::NativeWaterRenderer w;
            using Filter=drakengard::NativeWaterFilter;
            std::string err;
            require(w.setSource(bytes,&err),err.c_str());require(w.setSource(bytes,&err),err.c_str());
            require(w.stats().sourceUploads==1 && w.texture()==0,"Water source cache");
            require(w.update(a,Filter::NearestRepeat,&err),err.c_str());auto id=w.texture();require(id!=0,"Water texture missing");
            auto px=read(id);verify(bytes,src,a,px,false);
            require(w.update(a,Filter::NearestRepeat,&err),err.c_str());
            require(w.stats().dispatches==1&&w.stats().cacheHits==1&&w.texture()==id,"Water animation cache");
            require(w.update(b,Filter::NearestRepeat,&err),err.c_str());auto next=read(id);verify(bytes,src,b,next,false);
            require(next!=px && w.texture()==id && w.stats().sourceUploads==1,"Water dynamic output/resident source");
            require(w.update(a,Filter::LinearRepeatApprox,&err),err.c_str());verify(bytes,src,a,read(id),true);
            require(w.stats().dispatches==3,"Water filter update");
            w.shutdown();require(w.texture()==0,"Water shutdown");
        });
        std::cout<<"Native water GPU: full 256x256 CPU parity, cached source, changing animation, explicit filter passed\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}


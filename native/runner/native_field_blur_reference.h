#pragma once
// Private native feedback-copy reference, actual two-copy event only.
// Original Q4 UV/XY retained. Pixel coverage and rounding are explicit
// diagnostic choices until original intermediate readback confirms them.
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <vector>
#include <stdexcept>
namespace native_feedback_copy {
using Pixel=std::array<uint8_t,4>;
enum class Edge:uint8_t {RejectMissing,ClampActiveDiagnostic};
struct Input {
    uint32_t width{},height{},storageWidth{},storageHeight{};
    std::array<int32_t,4> scissor{}; // inclusive x0,y0,x1,y1 in top-left units
    std::array<uint8_t,4> copyShade{},firstShade{},secondShade{};
    uint32_t finalPreserveMask{}; // explicit captured FRAME mask only
    Edge edge{Edge::RejectMissing};
    bool colorOverlay{}; // Type 2 uses an additional tiled feedback pass.
    uint32_t level{}; // Type 3 original 232df4 level0/level1 only.
};
struct Image {uint32_t width{},height{};std::vector<Pixel> pixels;};
inline int floorDiv(int n,int d){return n>=0?n/d:-((-n+d-1)/d);}
inline int ceilQ4(int x){return -floorDiv(-x,16);}
struct Axis {int d0{},d1{},u0{},u1{};};
inline bool covers(Axis a,int x){return x>=ceilQ4(a.d0)&&x<ceilQ4(a.d1);}
inline int sampleQ4(Axis a,int x){
    // Pixel center in Q4, exact original endpoints and nearest integer Q4.
    const int d=a.d1-a.d0,n=(x*16+8-a.d0)*(a.u1-a.u0);
    return a.u0+floorDiv(n+d/2,d);
}
inline bool valid(const Input& f){
    if(!f.width||!f.height||f.width>1024||f.height>1024||f.width%64||
       f.storageWidth<f.width||f.storageHeight<f.height||
       f.storageWidth>1024||f.storageHeight>1024||uint8_t(f.edge)>1||f.level>1||(f.colorOverlay&&f.level)||
       (f.finalPreserveMask!=0&&f.finalPreserveMask!=0xff000000u)||
       f.copyShade!=std::array<uint8_t,4>{128,128,128,128}||f.firstShade[3]>128||f.secondShade[3]>128)return false;
    auto s=f.scissor;return s[0]>=0&&s[1]>=0&&s[2]>=s[0]&&s[3]>=s[1]&&
        s[2]<int(f.width)&&s[3]<int(f.height);
}
inline Axis downX(uint32_t width,int x,int layer){
    const int n=int(width/32);
    for(int j=0;j<n;++j){
        Axis a{j*4096/n,(j+1)*4096/n,j*512+16*layer,(j+1)*512+16*layer};
        if(covers(a,x))return a;
    }
    throw std::runtime_error("Uncovered copy strip");
}
inline Axis downY(uint32_t height,int layer){return {0,4096,16*layer,int(height)*16+16*layer};}
inline Axis finalX(uint32_t width,int x,int layer){
    int n=int(width/64),j=x/64,shift=12-8*layer;
    return {j*1024,(j+1)*1024,j*4096/n+shift,(j+1)*4096/n+shift};
}
inline Axis finalY(uint32_t height,int layer){int shift=12-8*layer;return {0,int(height)*16,shift,4096+shift};}
inline int clampByte(int x){return std::clamp(x,0,255);}
inline Pixel modulate(Pixel tex,Pixel shade){
    for(int i=0;i<3;++i)tex[i]=uint8_t(clampByte((int(tex[i])*shade[i])>>7));
    tex[3]=shade[3];return tex; // observed TCC0, TFX MODULATE
}
inline Pixel mixColor(Pixel src,Pixel dst,uint32_t mask,bool additive=false){
    // fn2328A4 final stage 0x48 for the 232C40 semantic source; level-zero 0x44 otherwise.
    for(int i=0;i<3;++i)src[i]=uint8_t(clampByte(floorDiv((int(src[i])-(additive?0:dst[i]))*src[3],128)+dst[i]));
    for(int i=0;i<4;++i){uint8_t m=uint8_t(mask>>(8*i));src[i]=(src[i]&~m)|(dst[i]&m);}
    return src;
}
inline bool tapsFit(Axis axis,int x,int physical,int logical){
    int q=sampleQ4(axis,x)-8,a=floorDiv(q,16),f=q-a*16;
    return std::clamp(a,0,logical-1)<physical&&(!f||std::clamp(a+1,0,logical-1)<physical);
}
inline bool sourceTapsFit(const Input& f){
    if(!valid(f))return false;
    for(int layer=0;layer<2;++layer)for(int x=0;x<256;++x){
        if(!tapsFit(downX(f.width,x,layer),x,int(f.storageWidth),1024)||
           !tapsFit(downY(f.height,layer),x,int(f.storageHeight),1024))return false;
    }
    return true;
}
inline Pixel sample(const Image& im,int u,int v,int logicalWidth,int logicalHeight,Edge edge){
    if(im.pixels.size()!=size_t(im.width)*im.height)throw std::runtime_error("Bad image");
    u-=8;v-=8;int x=floorDiv(u,16),y=floorDiv(v,16),fx=u-x*16,fy=v-y*16;
    const auto at=[&](int a,int b){
        a=std::clamp(a,0,logicalWidth-1);b=std::clamp(b,0,logicalHeight-1);
        if(a>=int(im.width)||b>=int(im.height)){
            if(edge!=Edge::ClampActiveDiagnostic)throw std::runtime_error("Missing native source border");
            a=std::min(a,int(im.width)-1);b=std::min(b,int(im.height)-1);
        }
        return im.pixels[size_t(b)*im.width+a];
    };
    Pixel a=at(x,y),b=fx?at(x+1,y):a,c=fy?at(x,y+1):a,d=fx&&fy?at(x+1,y+1):fx?b:c,out{};
    for(int k=0;k<4;++k)out[k]=uint8_t((a[k]*(16-fx)*(16-fy)+b[k]*fx*(16-fy)+c[k]*(16-fx)*fy+d[k]*fx*fy+128)>>8);
    return out;
}
// Type2 native authored effect pyramid, corresponding 1:1 to calls in
// fn2328A4: two down, solid+five shifted subtract, two up, final composite.
inline Image type2Down(const Image& src,int jitter){
    const uint32_t n=src.width/2;Image dst{n,n,std::vector<Pixel>(size_t(n)*n)};
    for(int y=0;y<int(n);++y)for(int x=0;x<int(n);++x){
        auto p=sample(src,x*32+16+16*jitter,y*32+16+16*jitter,src.width,src.height,Edge::RejectMissing);
        p[3]=0;dst.pixels[size_t(y)*n+x]=p;
    }
    return dst;
}
inline Image type2Color(const Image& src,Pixel first,Pixel second){
    Image dst=src;
    // fn2323E8 source order: subtract untextured first (ALPHA42), then
    // additive shifted textured source (ALPHA48) from the same 64x64 view.
    for(auto& c:dst.pixels){for(int j=0;j<3;++j)c[j]=uint8_t(clampByte(int(c[j])-(int(first[j])*first[3]>>7)));c[3]=0;}
    if(!second[3]||!(second[0]||second[1]||second[2]))return dst;
    for(int k=0;k<5;++k){Image prior=dst;Axis ax{-40+16*k,984+16*k,8,1032},ay{-16,1008,8,1032};
        for(int y=0;y<64;++y)for(int x=0;x<64;++x){if(!covers(ax,x)||!covers(ay,y))continue;
            const auto v=modulate(sample(prior,sampleQ4(ax,x),sampleQ4(ay,y),64,64,Edge::RejectMissing),second);
            auto& c=dst.pixels[size_t(y)*64+x];for(int j=0;j<3;++j)c[j]=uint8_t(clampByte(int(c[j])+(int(v[j])*v[3]>>7)));
        }
    }
    return dst;
}
inline Image type2Up(const Image& a,const Image& b){
    const uint32_t n=a.width*2;Image dst{n,n,std::vector<Pixel>(size_t(n)*n)};
    for(int y=0;y<int(n);++y)for(int x=0;x<int(n);++x){
        auto p=sample(a,x*8+16,y*8+16,a.width,a.height,Edge::RejectMissing);
        auto q=sample(b,x*8+8,y*8+8,b.width,b.height,Edge::RejectMissing);q[3]=64;
        p=mixColor(q,p,0xff000000u);p[3]=0;dst.pixels[size_t(y)*n+x]=p;
    }
    return dst;
}
inline void executeType2Pyramid(std::array<Image,2>& scratch,Pixel first,Pixel second){
    std::array<Image,4> level1;std::array<Image,8> level2;
    for(int i=0;i<4;++i)level1[i]=type2Down(scratch[i/2],i&1);
    for(int i=0;i<8;++i)level2[i]=type2Color(type2Down(level1[i/2],i&1),first,second);
    for(int i=0;i<4;++i)level1[i]=type2Up(level2[2*i],level2[2*i+1]);
    for(int i=0;i<2;++i){auto next=type2Up(level1[2*i],level1[2*i+1]);
        for(size_t p=0;p<next.pixels.size();++p)next.pixels[p][3]=scratch[i].pixels[p][3];scratch[i]=std::move(next);}
}
inline void executeLevelOneBlur(std::array<Image,2>& scratch){
    std::array<Image,4> level1;
    for(int i=0;i<4;++i)level1[i]=type2Down(scratch[i/2],i&1);
    for(int i=0;i<2;++i){auto next=type2Up(level1[2*i],level1[2*i+1]);
        for(size_t p=0;p<next.pixels.size();++p)next.pixels[p][3]=scratch[i].pixels[p][3];scratch[i]=std::move(next);}
}
inline bool execute(const Input& f,Image& main,std::array<Image,2>& scratch){
    if(!valid(f)||main.width!=f.storageWidth||main.height!=f.storageHeight||
       main.pixels.size()!=size_t(main.width)*main.height||
       (f.edge==Edge::RejectMissing&&!sourceTapsFit(f)))return false;
    for(int layer=0;layer<2;++layer){
        auto& dst=scratch[layer];
        if(dst.width!=256||dst.height!=256||dst.pixels.size()!=65536){
            dst={256,256,std::vector<Pixel>(65536)};
        }
        for(int y=0;y<256;++y)for(int x=0;x<256;++x){
            Pixel t=modulate(sample(main,sampleQ4(downX(f.width,x,layer),x),sampleQ4(downY(f.height,layer),y),1024,1024,f.edge),f.copyShade);
            // Intermediate mask FF000000: preserve prior alpha. It is not
            // read by either observed final pass because TCC=0.
            t[3]=dst.pixels[size_t(y)*256+x][3];dst.pixels[size_t(y)*256+x]=t;
        }
    }
    if(f.colorOverlay)executeType2Pyramid(scratch,f.firstShade,f.secondShade);else if(f.level==1)executeLevelOneBlur(scratch);
    for(int y=f.scissor[1];y<=f.scissor[3];++y)for(int x=f.scissor[0];x<=f.scissor[2];++x){
        auto& c=main.pixels[size_t(y)*main.width+x];
        for(int layer=0;layer<2;++layer){
            auto src=sample(scratch[layer],sampleQ4(finalX(f.width,x,layer),x),sampleQ4(finalY(f.height,layer),y),256,256,Edge::RejectMissing);
            const Pixel shade=f.colorOverlay?Pixel{128,128,128,64}:(layer?f.secondShade:f.firstShade);
            c=mixColor(modulate(src,shade),c,f.finalPreserveMask,f.colorOverlay);
        }
    }
    return true;
}
} // namespace native_feedback_copy


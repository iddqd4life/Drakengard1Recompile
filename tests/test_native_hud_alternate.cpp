#include "native_hud_alternate.h"
#include <cassert>
#include <cmath>
using namespace drakengard;
int main(){
    const NativeHudTexture texture{0,0x500,0x160,64,0x300,64,10,7,4};
    std::array<uint32_t,32> g{};g[4]=0x1000;g[6]=100;g[7]=50;g[8]=0xffff;g[9]=3;g[10]=1;g[11]=64;g[29]=0x2000;g[31]=0x2c1218;
    std::array<uint32_t,10> stack={128,96,32,UINT32_MAX,UINT32_MAX,2,1,6,5,UINT32_MAX};
    auto read=[&](uint32_t p,uint32_t& v){if(p==0x1000){v=0x1234;return true;}if(p==0x20a8){v=0x2bbb0c;return true;}if(p==0x2098){v=0x2bc000;return true;}if(p<0x2000||p>0x2048||(p-0x2000)%8)return false;v=stack[(p-0x2000)/8];return true;};
    NativeHudAlternateArgs a;assert(captureNativeHudAlternateArgs(0x2c04c8,g,read,1.57079632679f,2,a));
    assert(a.rect.zimAddress==0x1234&&a.rect.red==128&&a.rect.green==96&&a.rect.blue==32&&a.rect.alpha==64&&a.rect.w==-1&&a.rect.sw==6&&a.rect.sh==5&&a.rect.sx==2&&a.rect.sy==1);
    assert(nativeHudAlternateOuterCaller(g,read)==0x2bbb0c);
    NativeHudAlternateQuad q;assert(decodeNativeHudAlternateQuad(a,texture,q));assert(q.rotate&&q.angle>1.5f&&q.scaleXY[0]==2&&q.scaleXY[1]==1&&q.anchorOffset[0]==-10&&q.anchorOffset[1]==0);
    assert(q.rect.destination[0]==100&&q.rect.destination[1]==50&&q.rect.destination[2]==10&&q.rect.destination[3]==7&&q.rect.source[2]==6&&q.rect.source[3]==5);
    const std::array<std::array<float,2>,10> anchors={{{-5,-3},{0,0},{-5,0},{-10,0},{0,-3},{-10,-3},{0,-7},{-5,-7},{-10,-7},{-172,-260}}};
    for(uint32_t i=0;i<anchors.size();++i){a.alignment=i;assert(decodeNativeHudAlternateQuad(a,texture,q));assert(q.anchorOffset==anchors[i]);}
    a.alignment=100;a.scaleMode=2;assert(decodeNativeHudAlternateQuad(a,texture,q));assert(q.anchorOffset==anchors[0]&&q.scaleXY[0]==1&&q.scaleXY[1]==2);
    // Alternate sibling uses different ABI (source alpha etc.) and uniform
    // scale from f12 around center, with no second rotation/truncation.
    g[9]=128;g[10]=96;g[11]=32;g[31]=0x2c131c;stack={64,UINT32_MAX,UINT32_MAX,2,1,6,5,UINT32_MAX,0,0};
    assert(captureNativeHudAlternateArgs(0x2c0c28,g,read,2,999,a));assert(nativeHudAlternateOuterCaller(g,read)==0x2bc000);
    assert(a.rect.red==96&&a.rect.green==32&&a.rect.blue==64&&a.rect.alpha==128&&a.angle==0&&a.scale==2);
    assert(decodeNativeHudAlternateQuad(a,texture,q));assert(!q.rotate&&q.anchorOffset==anchors[0]&&q.scaleXY[0]==2&&q.scaleXY[1]==2);
    // CPU oracle for GPU corner metadata; centered w=10,h=7, odd h uses
    // integer half=3, so native extent is [90,110]x[44,58], not symmetric.
    auto position=[&](int cx,int cy){return std::array<float,2>{std::trunc(q.rect.destination[0]+(q.anchorOffset[0]+cx*q.rect.destination[2])*q.scaleXY[0]),std::trunc(q.rect.destination[1]+(q.anchorOffset[1]+cy*q.rect.destination[3])*q.scaleXY[1])};};
    assert((position(0,0)==std::array<float,2>{90,44}));assert((position(1,1)==std::array<float,2>{110,58}));
    g[29]=0xffffffffu;assert(!captureNativeHudAlternateArgs(0x2c0c28,g,read,1,1,a));a.scale=NAN;assert(!decodeNativeHudAlternateQuad(a,texture,q));
    assert(nativeHudAlternatePositionGlsl.find("trunc")!=std::string_view::npos);
}

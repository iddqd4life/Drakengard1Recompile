#include "native_pause_simple_map.h"
#include <cassert>
#include <cstdio>

using namespace drakengard;
constexpr uint32_t Sp=0x1000, Leaf=Sp-0x50;
constexpr std::array<uint32_t,4> Return{0x26fe84u,0x26ff14u,0x26ffa0u,0x270010u};
constexpr std::array<int32_t,4> X{-14,4,-14,4},Y{-5,-5,6,6};
static void word(std::span<uint8_t> b,uint32_t addr,uint32_t value){
 for(unsigned i=0;i<4;i++)b[addr+i]=uint8_t(value>>(i*8));
}
static NativePauseMapPanel panel(uint32_t caller,uint32_t branch,uint32_t seal,uint32_t test,uint32_t depth){
 NativePauseMapPanel p{};p.caller=caller;p.branch=branch;p.depth=depth;p.test=test;p.pivotX=-2;p.pivotY=-1;p.angle=0;p.scale=1.5f;
 const NativeHudTexture tex{0,0,0,0,0,0,16,16,8};auto& d=p.draw;
 d.sourceFunction=0x26f9d8u;d.gameCaller=caller;d.pausePanelTest=test;d.ordinal=1;d.contentId=0x1234;
 d.archive=std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{NativeHudLiveSourceRoot,{},{tex},{d.contentId}});
 d.rect.destination={-10,-4,12,8};d.rect.source={0,0,16,16};d.rect.depth=depth;d.rect.rgbaScale={1,1,1,.5f};
 d.alternateQuad=d.alternateRotate=true;d.alternateScaleXY={1.5f,1.5f};d.alternateAnchorOffset={-2,-1};
 auto&e=p.evidence;e.frameId=124;e.generation=137;e.root=0x5000;e.ordinal=1;e.contentId=d.contentId;e.caller=caller;e.branch=branch;e.seal=seal;e.depth=depth;e.test=test;e.originalAngleBits=std::bit_cast<uint32_t>(p.angle);e.scaleBits=std::bit_cast<uint32_t>(p.scale);e.sourceWidth=e.sourceHeight=16;e.textureAddress=0x2400;e.panelSp=Sp+0xe0;e.pivotX=p.pivotX;e.pivotY=p.pivotY;e.left=-10;e.top=-4;
 return p;
}
static void capture(NativePauseMapPanel& p){
 std::vector<uint8_t> ram(0x3000);std::array<uint32_t,32> g{};
 g[29]=Sp;g[4]=Sp+0x18;g[5]=Sp+0x1c;g[8]=std::bit_cast<uint32_t>(p.pivotX);g[9]=std::bit_cast<uint32_t>(p.pivotY);
 word(ram,Sp+0x20,g[9]);word(ram,Sp+0x24,p.depth);word(ram,Sp+0x28,std::bit_cast<uint32_t>(int32_t(-10)));word(ram,Sp+0x2c,std::bit_cast<uint32_t>(int32_t(-4)));word(ram,Sp+0x30,64);word(ram,Sp+0x48,2);word(ram,Sp+0x50,4);
 for(unsigned i=0;i<4;i++){
  g[31]=Return[i];g[6]=std::bit_cast<uint32_t>(X[i]);g[7]=std::bit_cast<uint32_t>(Y[i]);
  word(ram,Leaf+0x20,Return[i]);
  assert(!nativePauseMapCornerInput(p,ram,g,0,p.scale,float(p.pivotX),float(p.pivotY),(i+1)%4));
  assert(nativePauseMapCornerInput(p,ram,g,0,p.scale,float(p.pivotX),float(p.pivotY),i));
  assert(!nativePauseMapCornerStore(p,ram,Leaf,0x26f960u,Sp+0x1c,g[7],i)); // wrong order
  assert(!nativePauseMapCornerStore(p,ram,Leaf,0x26f910u,Sp+0x20,g[6],i)); // wrong address
  assert(nativePauseMapCornerStore(p,ram,Leaf,0x26f910u,Sp+0x18,g[6],i));
  assert(nativePauseMapCornerStore(p,ram,Leaf,0x26f960u,Sp+0x1c,g[7],i));
  word(ram,Sp+0x18,g[6]+1);word(ram,Sp+0x1c,g[7]);
  assert(!nativePauseMapCornerReceipt(p,ram,Sp,Return[i],i)); // actual return mismatch
  word(ram,Sp+0x18,g[6]);
  assert(nativePauseMapCornerReceipt(p,ram,Sp,Return[i],i));
 }
 assert(p.evidence.inputX==X&&p.evidence.inputY==Y&&p.evidence.storeX==X&&p.evidence.storeY==Y&&p.evidence.returnX==X&&p.evidence.returnY==Y);
 assert(p.evidence.right==2&&p.evidence.bottom==4&&p.evidence.receiptMask==15);
 p.draw.pausePanelEvidence=p.evidence;
}
static void check(NativePauseMapPanel p){
 capture(p);const auto& d=p.draw;
 assert(nativePauseSimplePanelDraw(d));assert(nativePauseSimplePanelEvidenceMatches(d,124,137,0x5000,p.branch));
 assert(!nativePauseSimplePanelEvidenceMatches(d,125,137,0x5000,p.branch));
 assert(!nativePauseSimplePanelEvidenceMatches(d,124,138,0x5000,p.branch));
 assert(!nativePauseSimplePanelEvidenceMatches(d,124,137,0x5100,p.branch));
 assert(!nativePauseSimplePanelEvidenceMatches(d,124,137,0x5000,1));
 auto bad=d;bad.pausePanelEvidence.reset();assert(!nativePauseSimplePanelDraw(bad));
 bad=d;bad.ordinal++;assert(!nativePauseSimplePanelDraw(bad));
 bad=d;bad.pausePanelEvidence->receiptMask=7;assert(!nativePauseSimplePanelDraw(bad));
 bad=d;bad.pausePanelEvidence->seal++;assert(!nativePauseSimplePanelDraw(bad));
 bad=d;bad.pausePanelEvidence->returnPc[1]++;assert(!nativePauseSimplePanelDraw(bad));
 bad=d;bad.pausePanelEvidence->storeAddressY[1]++;assert(!nativePauseSimplePanelDraw(bad));
 bad=d;bad.pausePanelEvidence->returnX[1]++;assert(!nativePauseSimplePanelDraw(bad));
 bad=d;bad.pausePanelEvidence->right++;assert(!nativePauseSimplePanelDraw(bad));
 bad=d;bad.pausePanelEvidence->scaleBits++;assert(!nativePauseSimplePanelDraw(bad));
 bad=d;bad.pausePanelEvidence->inputX[0]++;assert(nativePauseSimplePanelDraw(bad)); // only GPU may authorize geometry
}
int main(){
 check(panel(0x26d638u,3,0x26d748u,0x30000u,51000u));
 check(panel(0x26dc0cu,5,0x26defcu,0x53001u,51000u));
 check(panel(0x26eb50u,5,0x26ec6cu,0x33001u,55000u));
 std::puts("PASS exact signed pause panel/compass evidence and negative identity/receipt tests; no GPU admission claim");
}
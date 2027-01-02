#include "native_field_scene_publication.h"
#include "native_loading_live.h"
#include <cassert>
#include <cstdio>

using namespace drakengard;

static NativeHudArchiveRef archive(uint32_t root,uint64_t id,uint8_t value=7){
 NativeHudTexture tex{0,0,0,0,0,0,16,16,8};
 return std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{root,{value},{tex},{id}});
}
static NativeHudSceneSubmission panel(uint64_t frame,uint64_t generation,uint32_t root,uint32_t branch,uint32_t textureAddress,uint8_t value){
 NativeHudSceneSubmission d{};d.ordinal=1;d.sourceFunction=0x26f9d8u;d.gameCaller=branch==5?0x26dc0cu:0x26d638u;d.pausePanelTest=branch==5?0x53001u:0x30000u;
 d.contentId=0x1234;d.archive=archive(NativeHudLiveSourceRoot,d.contentId,value);
 d.rect.destination={0,0,16,16};d.rect.source={0,0,16,16};d.rect.rgbaScale={1,1,1,.5f};d.rect.depth=51000;d.alternateQuad=d.alternateRotate=true;
 NativePausePanelEvidence e{};e.frameId=frame;e.generation=generation;e.root=root;e.branch=branch;e.ordinal=1;e.contentId=d.contentId;e.caller=d.gameCaller;e.seal=branch==5?0x26defcu:0x26d748u;e.depth=d.rect.depth;e.test=d.pausePanelTest;e.receiptMask=15;
 e.scaleBits=std::bit_cast<uint32_t>(1.f);e.sourceWidth=e.sourceHeight=16;e.textureAddress=textureAddress;e.panelSp=0x10e0;e.right=e.bottom=16;
 e.returnPc={0x26fe84u,0x26ff14u,0x26ffa0u,0x270010u};e.parentSp.fill(0x1000);e.storeAddressX.fill(0x1018);e.storeAddressY.fill(0x101c);
 d.pausePanelEvidence=e;assert(nativePauseSimplePanelDraw(d));return d;
}
static NativeFieldSceneStage field(uint64_t frame,uint64_t gen,uint32_t root,uint32_t branch=3,uint32_t owner=0x3b4c20u,uint32_t textureAddress=0x2400,uint8_t value=7,uint64_t loadingStamp=0){
 auto terrain=std::make_shared<NativeTerrainSceneFrame>();terrain->frameId=frame;terrain->sourceEmptyConfirmed=true;terrain->viewport={1728,1808,640,480};
 auto hud=std::make_shared<NativeHudSceneFrame>();hud->frameId=frame;
 auto pause=std::make_shared<NativePauseSimpleFrame>();pause->primary=frame;pause->generation=gen;pause->root=root;pause->branch=branch;pause->draws.frameId=frame;pause->glyphAttempts.fill(1);
 if(branch!=1){
  NativeHudSceneSubmission tint{};tint.sourceFunction=0x270088u;tint.gameCaller=branch==5?0x26d918u:0x26d32cu;tint.archive=archive(0x504d544eu,9);
  tint.rect.destination={0,0,640,480};tint.rect.source={0,0,1,1};tint.rect.depth=50000;tint.rect.rgbaScale={15.f/128,13.f/128,10.f/128,.25f};
  pause->draws.draws.push_back(tint);pause->draws.draws.push_back(panel(frame,gen,root,branch,textureAddress,value));
 }
 pause->optionStart=pause->draws.draws.size();
 for(unsigned i=0;i<4;i++){NativeHudSceneSubmission d{};d.ordinal=uint32_t(pause->draws.draws.size());d.sourceFunction=0x2a931cu;d.gameCaller=0x271ad8u;d.contentId=0x999;d.archive=archive(NativeHudLiveSourceRoot,d.contentId);
  d.rect.destination={0,float(15+32*i),16,16};d.rect.source={0,0,16,16};d.rect.texture={0,0,8,16};d.rect.textureHeight=16;d.rect.depth=60000;d.rect.rgbaScale={1,1,1,.5f};pause->draws.draws.push_back(d);}
 pause->stageStart=pause->draws.draws.size();assert(pause->coherent());
 NativeFieldSceneStage s{};s.frameId=frame;s.terrain=terrain;s.baseHud=hud;s.pauseSimple=pause;s.pausePrimaryOwner=owner;s.pauseLoadingStamp=loadingStamp;assert(s.coherent());return s;
}
static void commit(NativeFieldScenePublication& m,NativeFieldSceneStage s){auto a=std::make_shared<const NativeActorSceneFrame>(NativeActorSceneFrame{s.frameId,{}});assert(m.stage(std::move(s)));assert(m.commitActor(a));}
int main(){
 NativeFieldScenePublication m;
 commit(m,field(100,10,0x5000));
 auto pin=m.acquirePausePanel();assert(pin);assert(m.admitPausePanel(pin).permitsActualFrame(pin,100,0));
 commit(m,field(102,11,0x6000));
 auto alternate=m.admitPausePanel(pin);assert(alternate.accepted&&alternate.queued&&!alternate.rootCurrent&&!alternate.permitsActualFrame(pin,100,0));
 commit(m,field(104,12,0x5000));auto later=m.admitPausePanel(pin);assert(later.accepted&&later.rootCurrent&&later.queued&&later.currentFrame==104);
 assert(later.permitsActualFrame(pin,100,99));assert(!later.permitsActualFrame(pin,104,99));assert(!later.permitsActualFrame(pin,100,101));
 assert(!m.admitPausePanel(pin,pin.publication()->publishedAt+std::chrono::milliseconds(251)).accepted);
 NativeFieldScenePublication foreign;commit(foreign,field(100,10,0x5000));assert(!foreign.admitPausePanel(pin).accepted);
 commit(m,field(106,13,0x6000,8));commit(m,field(108,14,0x5000,3));assert(!m.admitPausePanel(pin).accepted);
 auto afterSwitch=m.acquirePausePanel();assert(afterSwitch);assert(m.discard(110));commit(m,field(112,15,0x5000));assert(!m.admitPausePanel(afterSwitch).accepted);
 auto afterDiscard=m.acquirePausePanel();assert(afterDiscard);assert(m.stage(field(114,16,0x6000)));commit(m,field(116,17,0x5000));assert(!m.admitPausePanel(afterDiscard).accepted);
 auto afterAbandon=m.acquirePausePanel();assert(afterAbandon);commit(m,field(118,18,0x5000,3,0x3b4c20u,0x2400,8));assert(!m.admitPausePanel(afterAbandon).accepted); // same content ID but different immutable bytes
 auto afterBytes=m.acquirePausePanel();assert(afterBytes);commit(m,field(120,19,0x5000,3,0x3b4c20u,0x2500,8));assert(!m.admitPausePanel(afterBytes).accepted);
 auto afterAddress=m.acquirePausePanel();assert(afterAddress);commit(m,field(122,20,0x5000,3,0u,0x2500,8));assert(!m.admitPausePanel(afterAddress).accepted&&!m.acquirePausePanel());
 commit(m,field(124,21,0x5000));auto beforeLoading=m.acquirePausePanel();const auto initial=nativeLoadingScopeStamp();assert(!(initial&1u));assert(!nativeLoadingSetOwner(true));assert(nativeLoadingScopeStamp()==initial+3u);assert(nativeLoadingSetOwner(false));assert(nativeLoadingScopeStamp()==initial+4u);
 commit(m,field(126,22,0x5000,3,0x3b4c20u,0x2400,7,nativeLoadingScopeStamp()));assert(!m.admitPausePanel(beforeLoading).accepted);
 std::puts("PASS exact immutable pause lease: alternate root pending, same root older actual frame, intermediate switch/discard/owner/archive/loading invalidation, no stale relabel");
}

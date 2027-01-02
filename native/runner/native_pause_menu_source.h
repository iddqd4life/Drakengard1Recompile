#pragma once
// Distinct R3 tactical map/pause menu source. Kind1 initializes kind3; kind2
// initializes kind4, which alone uses 1A3754. This receipt is source-only,
// never a claim that the very different kind3 HUD/map scene is rendered.
#include "native_hud_guest.h"
#include "native_scene_mode.h"
#include "native_hud_glyph_guest.h"
#include "native_pause_simple_map.h"
#include <array>
#include <span>
#include <cstdio>
#include <cstdlib>
namespace drakengard {
inline bool nativePauseMenuSourceEnabled()noexcept{static bool enabled=[](){auto* v=std::getenv("DRAKENGARD_NATIVE_PAUSE_PROOF");return v&&v[0]=='1'&&!v[1];}();return (enabled||nativePauseSimpleEnabled())&&nativeRenderExclusive();}
inline bool nativePauseMenuOwner(uint32_t obj,uint32_t mode,uint32_t flags,uint32_t kind)noexcept{return obj==0x3b4c20u&&mode==3&&(flags&0x104u)==0x104u&&kind==3;}
inline bool nativePauseTransitionDirectEnabled()noexcept{static bool enabled=[](){auto*v=std::getenv("DRAKENGARD_NATIVE_PAUSE_TRANSITION_DIRECT");return v&&v[0]=='1'&&!v[1];}();return enabled&&nativePauseSimpleEnabled();}
struct NativePauseMenuSourceReceipt{uint64_t generation{},serial{};uint32_t root{},object{},menuState{},detailMode{},menuBranch{};std::array<uint32_t,9> direct{};uint32_t sprites{},glyphs{},nativePanels{};};
class NativePauseMenuSource {
 uint64_t generation_{},serial_{};uint32_t root_{},entrySp_{};bool active_{},returned_{},bad_{};NativePauseMenuSourceReceipt current_{};
 static std::span<const uint8_t> bytes(const uint8_t* mem)noexcept{return mem?std::span<const uint8_t>(mem,0x2000000):std::span<const uint8_t>{};}
 static uint32_t root(std::span<const uint8_t> b)noexcept{return nativeHudRange(0x4f9250,4,b.size())?nativeHudU32(b,0x4f9250):0;}
 static bool owner(std::span<const uint8_t> b)noexcept{constexpr uint32_t o=0x3b4c20u;return nativeHudRange(o,0x8c,b.size())&&nativePauseMenuOwner(o,nativeHudU32(b,o+4),nativeHudU32(b,o+0x7c),nativeHudU32(b,o+0x84));}
 unsigned logs_{};NativePauseSimpleCapture simple_;std::shared_ptr<const NativePauseSimpleFrame> joined_;
public:
 void rootWrite(const uint8_t* m,uint32_t pc)noexcept{if(!nativePauseMenuSourceEnabled()||(pc!=0x27f4f8u&&pc!=0x284df4u))return;auto b=bytes(m);uint32_t r=root(b);if((active_||returned_)&&logs_++<24)std::fprintf(stderr,"[native-pause-menu-root-boundary] old_gen=%llu old_root=%x new_root=%x pc=%x complete=%u active=%u\n",(unsigned long long)generation_,root_,r,pc,unsigned(returned_),unsigned(active_));++generation_;root_=r;active_=returned_=bad_=false;current_={};simple_.reset();joined_.reset();}
 bool active()const noexcept{return active_&&!bad_;}
 void begin(const uint8_t* m,uint32_t obj,uint32_t sp,uint32_t ra,uint32_t gp)noexcept{if(!nativePauseMenuSourceEnabled()||ra!=0x1a3664u)return;auto b=bytes(m);
  if(!owner(b)||obj!=0x346fc0u||!nativeHudRange(sp,8,b.size())||nativeHudU32(b,sp)!=0x140404u||gp<0x1b88u||!nativeHudRange(gp-0x1b88u,8,b.size()))return;
  if(active_||returned_){bad_=true;return;}if(!generation_||!root_||root(b)!=root_){if(logs_++<24)std::fprintf(stderr,"[native-pause-menu-begin-reject] generation=%llu root=%x read=%x\n",(unsigned long long)generation_,root_,root(b));return;}
  uint32_t menu=nativeHudU32(b,gp-0x1b88u),detail=nativeHudU32(b,gp-0x1b84u);if(!nativeHudRange(menu,8,b.size())||!nativeHudRange(detail,0x10,b.size()))return;
  current_={generation_,++serial_,root_,obj,nativeHudU32(b,menu),nativeHudU32(b,detail+0xc),nativeHudU32(b,menu+4)};entrySp_=sp;active_=true;bad_=false;simple_.begin(generation_,root_,current_.menuState,current_.menuBranch,current_.detailMode,nativeHudU32(b,detail+4)==0,(nativeHudU32(b,0x4077d8)>>22)&31u);
 }
 bool simpleActive()const noexcept{return simple_.active();}
 NativePauseSimpleCapture& simple()noexcept{return simple_;}
 std::shared_ptr<const NativePauseSimpleFrame> joined(uint64_t frame)const noexcept{return joined_&&joined_->primary==frame?joined_:nullptr;}
 bool transitionCandidate()const noexcept{return active()&&current_.menuState==1u&&(current_.menuBranch==3u||current_.menuBranch==8u);}
 bool transitionStarted()const noexcept{return simple_.transitionStarted();}
 std::optional<NativePauseTransitionPlan> prepareTransition(const uint8_t* m,std::span<const uint32_t,32>g){
  if(!transitionCandidate()||current_.direct!=std::array<uint32_t,9>{1,0,0,0,1,0,0,0,0}||current_.nativePanels||current_.sprites||current_.glyphs)return {};
  return simple_.prepareTransition(bytes(m),g);
 }
 bool claimTransition(const uint8_t* m,std::span<const uint32_t,32>g,float angle,float scale){
  if(!transitionCandidate()||current_.nativePanels||current_.direct[8]||!simple_.claimTransition(bytes(m),g,angle,scale))return false;
  ++current_.nativePanels;return true;
 }
 bool resumeTransition(const uint8_t* m,uint32_t pc,uint32_t sp,uint32_t ra){return active()&&current_.nativePanels==1u&&!current_.direct[8]&&simple_.resumeTransition(bytes(m),pc,sp,ra);}
 bool attachTransitionOption(const uint8_t* m,uint32_t pc){return active()&&current_.nativePanels==1u&&current_.direct[2]==1u&&current_.direct[8]==0u&&simple_.attachTransitionOption(bytes(m),pc);}
 void sprite(uint32_t pc)noexcept{if(active()){if(pc==0x2a931cu||pc==0x2a9754u||pc==0x2c04c8u||pc==0x2c0c28u)++current_.sprites;else bad_=true;}}
 void glyph()noexcept{if(active())++current_.glyphs;}
 // Source call tree branch leaves; count source calls not decoded packets.
 void direct(uint32_t pc)noexcept{if(!active())return;constexpr std::array<uint32_t,9> entries{0x26d120u,0x26ece4u,0x271718u,0x275268u,0x270088u,0x2e8570u,0x2e8478u,0x2a8228u,0x26f9d8u};for(size_t i=0;i<entries.size();++i)if(pc==entries[i]){++current_.direct[i];return;}}
 void leave(const uint8_t* m,uint32_t sp,uint32_t ra)noexcept{if(!active_)return;active_=false;if(bad_||ra!=0x1a3664u||uint64_t(sp)+16u!=entrySp_||root(bytes(m))!=current_.root||current_.generation!=generation_||current_.direct[0]+current_.direct[1]!=1||current_.direct[2]!=1){bad_=true;return;}returned_=true;try{const bool defaultOptions=current_.menuBranch==1&&current_.direct==std::array<uint32_t,9>{1,0,1,0,0,0,0,1,0};const bool mapOptions=current_.menuBranch!=1&&current_.direct[0]==1&&current_.direct[1]==0&&current_.direct[2]==1&&current_.direct[3]==0&&current_.direct[4]==1&&current_.direct[8]+current_.nativePanels==1&&(!current_.nativePanels||(current_.direct[8]==0u&&current_.direct[7]==1u&&simple_.transitionComplete()));const bool stableMap=!current_.nativePanels&&current_.menuBranch==5&&current_.direct[0]==1&&current_.direct[1]==0&&current_.direct[2]==1&&current_.direct[3]==0&&current_.direct[4]==1&&current_.direct[5]<=1&&current_.direct[6]==0&&current_.direct[7]>0&&(current_.direct[8]==1||current_.direct[8]==2)&&current_.sprites>=4;simple_.finish(stableMap||((defaultOptions||mapOptions)&&current_.sprites==4),current_.glyphs,current_.sprites);}catch(...){}
  if(logs_++<24||logs_%120==0)std::fprintf(stderr,"[native-pause-menu-source] serial=%llu generation=%llu root=%x menu_state=%u menu_branch=%u detail=%u source_groups=%u,%u,%u,%u tint=%u predicates=%u,%u texture_uploads=%u map_panels=%u native_panel_sources=%u sprites=%u glyphs=%u rendered=0\n",(unsigned long long)current_.serial,(unsigned long long)current_.generation,current_.root,current_.menuState,current_.menuBranch,current_.detailMode,current_.direct[0],current_.direct[1],current_.direct[2],current_.direct[3],current_.direct[4],current_.direct[5],current_.direct[6],current_.direct[7],current_.direct[8]+current_.nativePanels,current_.nativePanels,current_.sprites,current_.glyphs);
 }
 void primary(const uint8_t* m,uint64_t frame,uint32_t obj)noexcept{if(!nativePauseMenuSourceEnabled()||obj!=0x3b4c20u||!owner(bytes(m)))return;const bool ok=returned_&&!bad_&&generation_==current_.generation&&root(bytes(m))==current_.root;if(logs_++<24||logs_%120==0)std::fprintf(stderr,"[native-pause-menu-primary] frame=%llu generation=%llu root=%x source_generation=%llu source_root=%x source_serial=%llu matched=%u rendered=0\n",(unsigned long long)frame,(unsigned long long)generation_,root(bytes(m)),(unsigned long long)current_.generation,current_.root,(unsigned long long)current_.serial,unsigned(ok));if(ok){returned_=false;try{joined_=simple_.join(frame,generation_,root(bytes(m)));if(joined_)std::fprintf(stderr,"[native-pause-simple-source] frame=%llu branch=%u selection=%u draws=%zu root=%x generation=%llu\n",(unsigned long long)frame,joined_->branch,joined_->selection,joined_->draws.draws.size(),joined_->root,(unsigned long long)joined_->generation);}catch(...){joined_.reset();}}}
};
inline thread_local NativePauseMenuSource nativePauseMenuSource;
}

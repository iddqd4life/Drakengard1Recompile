#pragma once
// PRIVATE source-only native title candidate. Reuse verified local archive,
// exact HUD geometry/font import, immutable CPU frames. No GS data/readback.
#include "native_menu_scene_proposal.h"
#include "native_logo_direct.h"
#include "native_title_modal.h"
#include <cstdlib>
#include <limits>
#include "native_scene_mode.h"
namespace drakengard {
inline bool nativeTitlePreviewEnabled()noexcept{static const bool on=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_TITLE_PREVIEW");const auto* pack=std::getenv("DRAKENGARD_NATIVE_TITLE_PACK");const auto* elf=std::getenv("DRAKENGARD_NATIVE_FIELD_BOOT_ELF");return (v&&v[0]=='1'&&v[1]=='\0')||(nativeRenderMode()==NativeRenderMode::Exclusive&&pack&&*pack&&elf&&*elf); }();return on;}
inline constexpr uint32_t NativeTitleManager=0x4f57d0u,NativeTitleObject=0x504b40u,NativeTitleRoot=1075u;
struct NativeTitleMainClearState {
 uint32_t enabled{},width{},height{};uint64_t rgbaq{};
 bool operator==(const NativeTitleMainClearState&)const=default;
 std::array<uint8_t,4> rgba()const noexcept{return {uint8_t(rgbaq),uint8_t(rgbaq>>8),uint8_t(rgbaq>>16),uint8_t(rgbaq>>24)};}
};
inline bool validNativeTitleMainClearState(const NativeTitleMainClearState& s)noexcept{
 // Narrow first preview: full-canvas active opaque main clear. The color is
 // never hardcoded; Q=1 is the exact observed RGBAQ source form, alpha raw.
 return s.enabled==1&&s.width==640&&s.height==480&&uint32_t(s.rgbaq>>32)==0x3f800000u&&uint8_t(s.rgbaq>>24)==128;
}
inline bool readNativeTitleMainClearState(std::span<const uint8_t> ram,uint32_t manager,NativeTitleMainClearState& out)noexcept{
 if(manager!=NativeTitleManager||!nativeHudRange(manager,0x1048,ram.size()))return false;
 NativeTitleMainClearState s{nativeHudU32(ram,manager+0xfe8),nativeHudU32(ram,manager+0x1040),nativeHudU32(ram,manager+0x1044),nativeHudU64(ram,manager+0xff8)};
 if(!validNativeTitleMainClearState(s))return false;out=s;return true;
}
// Correlation supplied only by the independent actual title/display hook
// transaction. Source snapshots at outer begin/end alone are NOT evidence of
// attach or matching display cycle. Dirty rebuild may occur long before frame.
struct NativeTitleMainClearProof {
 uint64_t titleFrame{},displayCycle{},descriptorVersion{};
 uint32_t manager{},rebuildPc{},attachPc{};
 bool opaqueBranchVerified{},sourceCycleMatched{};
 NativeTitleMainClearState state{};
};
inline bool validNativeTitleMainClearProof(const NativeTitleMainClearProof& p,uint64_t frame,const NativeTitleMainClearState& state)noexcept{
 return frame&&p.titleFrame==frame&&p.displayCycle&&p.descriptorVersion&&p.manager==NativeTitleManager&&p.rebuildPc==0x28ba40u&&p.attachPc==0x28c004u&&p.opaqueBranchVerified&&p.sourceCycleMatched&&p.state==state&&validNativeTitleMainClearState(p.state);
}
inline constexpr uint8_t NativeLogoSubstate=254; // separate phase0 sentinel, never title/loading route
struct NativeTitleSpriteSource {uint32_t function{},caller{},row{};bool operator==(const NativeTitleSpriteSource&)const=default;};
inline constexpr NativeTitleSpriteSource NativeTitleSprites6[]={{0x2c04c8,0x2e1b4c,116},{0x2a931c,0x2e1ba4,119},{0x2a931c,0x2e1c14,0},{0x2a931c,0x2e1d00,121},{0x2a931c,0x2e1e30,124},{0x2a931c,0x2e1f34,36}};
inline constexpr NativeTitleSpriteSource NativeTitleSprites8[]={{0x2c04c8,0x2e1b4c,116},{0x2a931c,0x2e1ba4,119},{0x2a931c,0x2e1ca8,52},{0x2a931c,0x2e1d00,120},{0x2a931c,0x2e1e30,124},{0x2a931c,0x2e1e8c,124},{0x2a931c,0x2e1edc,124},{0x2a931c,0x2e1f34,36}};
inline constexpr NativeTitleSpriteSource NativeTitleSpritesTransition[]={{0x2c04c8,0x2e1b4c,116},{0x2a931c,0x2e1ba4,119},{0x2a931c,0x2e1c14,52},{0x2a931c,0x2e1d00,121},{0x2a931c,0x2e1e30,124},{0x2a931c,0x2e1e8c,124},{0x2a931c,0x2e1edc,124},{0x2a931c,0x2e1f34,36}};
inline constexpr NativeTitleSpriteSource NativeTitleSpritesMode2[]={{0x2c04c8,0x2e1b4c,116},{0x2a931c,0x2e1ba4,119},{0x2a931c,0x2e1d60,52},{0x2a931c,0x2e1db8,122},{0x2a931c,0x2e1e30,124},{0x2a931c,0x2e1e8c,124},{0x2a931c,0x2e1edc,124},{0x2a931c,0x2e1f34,36}};
inline constexpr uint32_t nativeTitlePressCaller(uint8_t mode) noexcept {return mode==0?0x2e1c14u:mode==1?0x2e1ca8u:mode==2?0x2e1d60u:0;}
// Source fn2e190c selects layout via object+0x1d (2e1bb0), while
// 2e1e38 selects the extra option stripes via substate >=3. In sub6
// all three modes occur; footer text index 0x11/0x12/0x13 is also mode-selected.
inline constexpr bool nativeTitleOptionConfirmation(uint8_t sub) noexcept {return sub==10||sub==11;}
inline constexpr bool nativeTitleOptionLayout(uint8_t sub) noexcept {return sub==6||nativeTitleOptionConfirmation(sub);}
inline constexpr bool nativeTitleTransitionLayout(uint8_t sub,uint8_t mode) noexcept {return sub==3||sub==4||(nativeTitleOptionLayout(sub)&&mode==0);}
inline constexpr size_t nativeTitleLoadGlyphAttempts(uint8_t mode) noexcept {return mode==0?291:mode==2?290:295;}
inline constexpr bool nativeTitleMode2(uint8_t sub,uint8_t mode) noexcept {return nativeTitleOptionLayout(sub)&&mode==2;}
inline constexpr bool nativeTitleSupportedPressMode(uint8_t sub,uint8_t mode) noexcept {return mode<=1||nativeTitleMode2(sub,mode);}
inline constexpr NativeTitleSpriteSource nativeTitleEightSprite(uint8_t sub,uint8_t mode,size_t i) noexcept {
 return nativeTitleMode2(sub,mode)?NativeTitleSpritesMode2[i]:nativeTitleTransitionLayout(sub,mode)?NativeTitleSpritesTransition[i]:NativeTitleSprites8[i];
}
// Semantic order proof for actual title 795/796/797 and load914/1034. Only
// this narrow known family is accepted. Dynamic source alpha/scales/glyphs
// are recorded, not reconstructed from screenshots or static expected counts.
class NativeTitleOrder {
 bool failed_{},spriteSeal_{},footerSeal_{};size_t sprites_{},glyphAttempts_{},sentinels_{},lastGlyphSeal_{},lastSealSentinels_{},footerStartDraw_{},textSeals_{};bool match6_{true},match8_{true};uint32_t logoRow_{UINT32_MAX},pressRow_{UINT32_MAX};uint8_t pressMode_{255},substate_{255};
public:
 void reset()noexcept{*this={};}
 void selectSubstate(uint8_t sub)noexcept{substate_=sub;}
 bool selectPressRow(uint32_t row,uint8_t mode)noexcept{if(failed_||sprites_!=2||pressRow_!=UINT32_MAX||!nativeTitleSupportedPressMode(substate_,mode)||row>=128)return reject();pressRow_=row;pressMode_=mode;return true;}
 uint32_t pressRow()const noexcept{return pressRow_;}uint8_t pressMode()const noexcept{return pressMode_;}
 void selectLogo(uint32_t row)noexcept{logoRow_=row;}
 bool directLogo(uint32_t row)noexcept{if(failed_||logoRow_!=row||sprites_||spriteSeal_||glyphAttempts_)return reject();sprites_=1;spriteSeal_=true;return true;}
 bool reject()noexcept{failed_=true;return false;}
 bool sprite(NativeTitleSpriteSource s)noexcept{
  if(failed_||spriteSeal_||glyphAttempts_)return reject();
  if(logoRow_!=UINT32_MAX){if(sprites_||s!=NativeTitleSpriteSource{0x2a931c,0x2e17dc,logoRow_})return reject();++sprites_;return true;}
  auto match=[&](NativeTitleSpriteSource e){if(sprites_==2&&pressRow_!=UINT32_MAX){e.row=pressRow_;if(e.caller!=nativeTitlePressCaller(pressMode_))return false;}return e==s;};
  match6_&=sprites_<std::size(NativeTitleSprites6)&&match(NativeTitleSprites6[sprites_]);
  match8_&=sprites_<std::size(NativeTitleSprites8)&&match(nativeTitleEightSprite(substate_,pressMode_,sprites_));
  if(!match6_&&!match8_)return reject();++sprites_;return true;
 }
 bool glyph(uint32_t caller,bool sentinel)noexcept{if(logoRow_!=UINT32_MAX||failed_||!spriteSeal_||footerSeal_||caller!=0x2a6c7cu||glyphAttempts_>=4096)return reject();++glyphAttempts_;sentinels_+=sentinel;return true;}
 bool seal(uint32_t producer,uint32_t pc,uint32_t address)noexcept{
  if(failed_)return false;
  if(logoRow_!=UINT32_MAX){if(spriteSeal_||sprites_!=1||glyphAttempts_||producer!=0x2e1604u||pc!=0x2e1830u||address!=0x4f94c0u)return reject();spriteSeal_=true;return true;}
  if(producer==0x2e190cu&&pc==0x2e1f88u&&address==0x4f94c0u){if(spriteSeal_||glyphAttempts_||!((match6_&&sprites_==std::size(NativeTitleSprites6))||(match8_&&sprites_==std::size(NativeTitleSprites8))))return reject();spriteSeal_=true;return true;}
  if(producer==0x2bf9c8u&&pc==0x2bfdf0u&&address==0x4f94c4u){if(!spriteSeal_||textSeals_>=16||glyphAttempts_<=lastGlyphSeal_)return reject();++textSeals_;lastGlyphSeal_=glyphAttempts_;lastSealSentinels_=sentinels_;return true;}
  if(producer==0x2dca38u&&pc==0x2dcd74u&&address==0x4f94e4u){if(!spriteSeal_||footerSeal_||textSeals_!=16||glyphAttempts_<=lastGlyphSeal_)return reject();footerStartDraw_=sprites_+lastGlyphSeal_-lastSealSentinels_;footerSeal_=true;++textSeals_;lastGlyphSeal_=glyphAttempts_;return true;}
  return reject();
 }
 bool complete()const noexcept{if(logoRow_!=UINT32_MAX)return !failed_&&spriteSeal_&&sprites_==1&&!glyphAttempts_&&!textSeals_;return !failed_&&spriteSeal_&&footerSeal_&&textSeals_==17&&lastGlyphSeal_==glyphAttempts_&&glyphAttempts_>sentinels_;}
 size_t sprites()const noexcept{return sprites_;}size_t glyphAttempts()const noexcept{return glyphAttempts_;}size_t sentinels()const noexcept{return sentinels_;}size_t textSeals()const noexcept{return textSeals_;}size_t footerStartDraw()const noexcept{return footerStartDraw_;}
};
struct NativeTitleUiFrame {
 uint64_t frameId{};uint8_t substate{};NativeTitleMainClearState clear{};NativeTitleMainClearProof clearProof{};
 std::shared_ptr<const NativeHudSceneFrame> ordered;
 size_t sprites{},glyphAttempts{},sentinels{},textSeals{};
 std::shared_ptr<const NativeTitleModalFrame> modal;
 size_t footerStartDraw{};
 bool modalOnly{};uint32_t pressRow{UINT32_MAX};uint8_t pressMode{255};
};
inline bool coherentNativeTitleUiFrame(const NativeTitleUiFrame& f)noexcept{
 if(f.modalOnly)return validNativeTitleMainClearProof(f.clearProof,f.frameId,f.clear)&&f.ordered&&f.ordered->frameId==f.frameId&&f.ordered->draws.empty()&&!f.sprites&&!f.glyphAttempts&&!f.sentinels&&!f.textSeals&&!f.footerStartDraw&&f.modal&&coherentNativeTitleModalFrame(*f.modal,f.frameId)&&!f.modal->composed->draws.empty();
 if(f.modal&&(!nativeModalTitleState(f.substate)||!coherentNativeTitleModalFrame(*f.modal,f.frameId)||!f.ordered||f.footerStartDraw<f.sprites||f.footerStartDraw>f.ordered->draws.size()))return false;
 if(f.substate==NativeLogoSubstate){if(!validNativeTitleMainClearProof(f.clearProof,f.frameId,f.clear)||!f.ordered||f.ordered->frameId!=f.frameId||f.sprites!=1||f.glyphAttempts||f.sentinels||f.textSeals||f.ordered->draws.size()!=1)return false;const auto& d=f.ordered->draws.front();return d.ordinal==0&&d.archive&&d.archive->rootIndex==NativeTitleRoot&&d.entryIndex<128&&d.entryIndex<d.archive->textures.size()&&d.entryIndex<d.archive->identities.size()&&d.contentId&&d.archive->identities[d.entryIndex]==d.contentId&&((d.sourceFunction==0x2a931cu&&d.gameCaller==0x2e17dcu)||(d.sourceFunction==0x2e1604u&&d.gameCaller==0x2e4f24u))&&d.rect.depth==0xffffu&&!d.alternateQuad;}
 if(f.pressMode==2&&(!nativeTitleMode2(f.substate,f.pressMode)||f.pressRow>=128))return false;
 if(!validNativeTitleMainClearProof(f.clearProof,f.frameId,f.clear)||!f.ordered||f.ordered->frameId!=f.frameId||f.textSeals!=17||(!nativeTitleMode2(f.substate,f.pressMode)&&f.sentinels!=38)||!((f.sprites==6&&f.glyphAttempts==291&&(f.substate==0||f.substate==1||f.substate==2))||(f.sprites==8&&f.glyphAttempts==291&&(f.substate==3||f.substate==4))||(f.sprites==8&&nativeTitleOptionLayout(f.substate)&&nativeTitleSupportedPressMode(f.substate,f.pressMode)&&f.pressRow<128&&f.glyphAttempts==nativeTitleLoadGlyphAttempts(f.pressMode))||(f.sprites==8&&f.glyphAttempts==295&&f.substate==5))||f.glyphAttempts<=f.sentinels||f.ordered->draws.size()!=f.sprites+f.glyphAttempts-f.sentinels)return false;
 for(size_t i=0;i<f.ordered->draws.size();++i){const auto& d=f.ordered->draws[i];if(d.ordinal!=i||!d.archive||d.entryIndex>=d.archive->textures.size()||d.entryIndex>=d.archive->identities.size()||!d.contentId||d.archive->identities[d.entryIndex]!=d.contentId)return false;if(i<f.sprites){auto e=f.sprites==6?NativeTitleSprites6[i]:nativeTitleEightSprite(f.substate,f.pressMode,i);if(i==2&&f.pressRow!=UINT32_MAX){if(f.pressRow>=128||!nativeTitleSupportedPressMode(f.substate,f.pressMode)||e.caller!=nativeTitlePressCaller(f.pressMode))return false;e.row=f.pressRow;}if(d.archive->rootIndex!=NativeTitleRoot||d.sourceFunction!=e.function||d.gameCaller!=e.caller||d.entryIndex!=e.row||d.rect.depth!=0xffffu)return false;}
  else if(d.sourceFunction!=0x2a6708u||d.archive->rootIndex!=NativeHudBuiltinFontRootIndex||d.rect.depth!=0xffffu)return false;}
 return true;
}
class NativeTitleUiBridge {
 NativeHudSceneCollector sprites_;NativeHudGlyphLiveBridge glyphs_;NativeHudBuiltinFont font_;std::shared_ptr<const NativeMenuUiResource> resource_;
 uint32_t cardDimOuterDiag_{};
 NativeTitleOrder order_;NativeTitleModalCapture modal_;std::thread::id owner_{};uint64_t active_{};uint32_t outerSp_{},titleSp_{},titlePack_{},logoRow_{UINT32_MAX};uint8_t substate_{},logoAlpha_{};bool titleActive_{},titleSeen_{},titleReturned_{},poisoned_{};NativeTitleMainClearState clear_{};
 mutable std::mutex mutex_;std::thread::id producer_{};uint64_t observed_{},lastDisplayCycle_{},lastDescriptorVersion_{};std::shared_ptr<const NativeTitleUiFrame> pending_,latest_;
 bool own()const noexcept{return active_&&owner_==std::this_thread::get_id();}
 bool reject(unsigned reason=0)noexcept{if((substate_<=11||substate_==NativeLogoSubstate)&&!poisoned_){static std::array<std::array<bool,128>,256> seen{};if(reason<128&&!seen[substate_][reason]){seen[substate_][reason]=true;std::fprintf(stderr,"[native-title-ui] reject sub=%u reason=%u frame=%llu sprites=%zu glyphs=%zu sentinels=%zu seals=%zu\n",unsigned(substate_),reason,(unsigned long long)active_,order_.sprites(),order_.glyphAttempts(),order_.sentinels(),order_.textSeals());}}poisoned_=true;order_.reject();return false;}
 void abortCollectors(uint64_t id)noexcept{sprites_.abort(id);glyphs_.abort(id);}
 void abandon()noexcept{if(active_)abortCollectors(active_);active_=0;owner_={};titleActive_=false;}
public:
 template<class VerifySha256> bool preload(std::vector<uint8_t> bytes,VerifySha256&& verify){if(active_||resource_)return false;resource_=importNativeMenuUiResource(NativeTitleRoot,std::move(bytes),std::forward<VerifySha256>(verify));return bool(resource_);}
 bool setFont(std::span<const uint8_t> elf){return !active_&&!font_.archive&&importNativeHudBuiltinFont(elf,font_);}
 // Called for every observed outer generation, including unsupported ones;
 // never retain stale pending candidate when another frame starts.
 bool beginOuter(uint64_t id,uint32_t pc,uint32_t sp,uint32_t ra,std::span<const uint8_t> ram)noexcept{
  cardDimOuterDiag_=1;if(!nativeTitlePreviewEnabled())return false;try{{std::lock_guard l(mutex_);const auto caller=std::this_thread::get_id();if(producer_==std::thread::id{})producer_=caller;cardDimOuterDiag_=2;if(producer_!=caller||!id||id<=observed_)return false;observed_=id;pending_.reset();}
   cardDimOuterDiag_=3;if(active_){abandon();return false;}cardDimOuterDiag_=4;if(!resource_||!font_.archive||pc!=0x27f774u||ra!=0x2793b0u||sp<0x10020u||sp>=0x2000000u||(sp&15u)||!readNativeTitleMainClearState(ram,NativeTitleManager,clear_))return false;
   cardDimOuterDiag_=5;if(!sprites_.begin(id))return false;cardDimOuterDiag_=6;if(!glyphs_.begin(id)){sprites_.abort(id);return false;}cardDimOuterDiag_=0;active_=id;owner_=std::this_thread::get_id();outerSp_=sp;titleSp_=titlePack_=0;titleActive_=titleSeen_=titleReturned_=poisoned_=false;order_.reset();modal_.reset(id);logoRow_=UINT32_MAX;logoAlpha_=0;return true;
  }catch(...){abandon();return false;}}
 bool titleEnter(uint32_t pc,uint32_t object,uint32_t ra,uint32_t sp,std::span<const uint8_t> ram)noexcept{
  if(!own())return false;if(poisoned_||titleSeen_||pc!=0x2e4f00u||object!=NativeTitleObject||ra!=0x150848u||sp>outerSp_-0x20u||(sp&15u)||!nativeHudRange(object,0x19cu,ram.size())||((ram[object+0x10]!=0)&&(ram[object+0x10]!=1||ram[object+0x1c]==17)))return reject(20);
  titlePack_=nativeHudU32(ram,object+0x198);if(!titlePack_||!nativeHudRange(titlePack_,resource_->archive->bytes.size(),ram.size()))return reject(21);
  titleSp_=sp;substate_=ram[object+0x1c];if(ram[object+0x10]==0){if(!nativeHudU32(ram,object+0x194)||int8_t(ram[object+0x12])<=0||ram[object+0x16]>=128)return reject(20);substate_=NativeLogoSubstate;logoRow_=ram[object+0x16];logoAlpha_=ram[object+0x17];order_.selectLogo(logoRow_);}else order_.selectSubstate(substate_);titleSeen_=titleActive_=true;return true;
 }
 std::optional<NativeLogoDirectPlan> directLogo(std::span<const uint8_t> ram,uint32_t pc,uint32_t caller,uint32_t object)noexcept{if(!own()||poisoned_||!titleActive_||substate_!=NativeLogoSubstate||!resource_){std::fprintf(stderr,"[native-logo-direct-reject] stage=ui frame=%llu own=%u poisoned=%u titleActive=%u sub=%u resource=%u\n",(unsigned long long)active_,unsigned(own()),unsigned(poisoned_),unsigned(titleActive_),unsigned(substate_),unsigned(bool(resource_)));return {};}NativeHudSceneSubmission draw{};auto plan=prepareNativeLogoDirectPlan(ram,active_,pc,caller,object,titlePack_,logoRow_,logoAlpha_,*resource_,draw);if(!plan)return {};try{if(!order_.directLogo(logoRow_)||!sprites_.add(active_,std::move(draw)))return {};}catch(...){return {};}return plan;}
 // All sprite/glyph hooks must call these whenever the outer title candidate
 // is active, including before/after title: a draw outside inner gate rejects.
 bool sprite(uint32_t pc,std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr,float angle=0,float scale=1)noexcept{
  if(!own())return false;if(poisoned_||!titleActive_)return reject(27);try{
   auto word=[&](uint32_t p,uint32_t& v){if(!nativeHudRange(p,4,ram.size()))return false;v=nativeHudU32(ram,p);return true;};
   NativeHudRectArgs a{};NativeHudAlternateArgs alt{};NativeHudTexture t{};const bool alternate=pc==0x2c04c8u;
   if(alternate){if(!captureNativeHudAlternateArgs(pc,gpr,word,angle,scale,alt))return reject(30);a=alt.rect;}else if(pc!=0x2a931cu||!captureNativeHudRectArgs(gpr,word,a))return reject(30);
   uint64_t id{};if(a.depth!=0xffffu||!readNativeHudGuestTexture(ram,a.zimAddress,t)||!nativeHudContentIdentity(ram,t,id))return reject(31);
   NativeMenuUiSelection selection{NativeTitleRoot,titlePack_,logoRow_==UINT32_MAX?std::optional<uint32_t>{}:std::optional<uint32_t>{logoRow_}};auto row=resolveNativeMenuUiRow(*resource_,selection,ram,t,id);if(!row)return reject(32);
   if(substate_==NativeLogoSubstate&&(pc!=0x2a931cu||gpr[31]!=0x2a9e60u||nativeHudOuterCaller(gpr,word)!=0x2e17dcu||a.x||a.y||a.w!=-1||a.h!=-1||a.sx||a.sy||a.sw!=-1||a.sh!=-1||(a.alpha&255u)!=logoAlpha_||a.red!=128||a.green!=128||a.blue!=128))return reject(32);
   NativeHudSceneSubmission d{};d.ordinal=uint32_t(order_.sprites());d.sourceFunction=pc;d.gameCaller=alternate?nativeHudAlternateOuterCaller(gpr,word):nativeHudOuterCaller(gpr,word);d.archive=resource_->archive;d.entryIndex=*row;d.contentId=id;
   if(alternate){NativeHudAlternateQuad q{};if(!decodeNativeHudAlternateQuad(alt,d.archive->textures[*row],q))return reject(34);d.rect=q.rect;d.alternateQuad=true;d.alternateAnchorOffset=q.anchorOffset;d.alternateScaleXY=q.scaleXY;d.alternateAngle=q.angle;d.alternateRotate=q.rotate;}
   else if(!decodeNativeHudRect(a,d.archive->textures[*row],d.rect))return reject(35);
   // The original 2e1bb0 selects branch using object+1d and loads row
   // from object+3e in its delay slot. Validate actual table row against
   // that live source, not a row hardcoded from one locale/reset history.
   const auto sourceMode=ram[NativeTitleObject+0x1d];const uint32_t sourceRow=nativeHudU16(ram,NativeTitleObject+0x3e);bool sourceMatch=true;
   if(substate_!=NativeLogoSubstate&&order_.sprites()==2)sourceMatch=pc==0x2a931cu&&nativeTitleSupportedPressMode(substate_,sourceMode)&&sourceRow==*row&&d.gameCaller==nativeTitlePressCaller(sourceMode)&&order_.selectPressRow(sourceRow,sourceMode);
   if(sourceMatch&&substate_!=NativeLogoSubstate&&order_.sprites()==2){static std::array<uint32_t,256> last=[] {std::array<uint32_t,256> a{};a.fill(UINT32_MAX);return a;}();const uint32_t key=sourceRow|(uint32_t(sourceMode)<<16);if(last[substate_]!=key){last[substate_]=key;std::fprintf(stderr,"[native-title-press-source] sub=%u frame=%llu sourceMode=%u sourceRow=%u caller=%x\n",unsigned(substate_),(unsigned long long)active_,unsigned(sourceMode),sourceRow,d.gameCaller);}}
   if(!sourceMatch||!order_.sprite({pc,d.gameCaller,*row})){
    static std::array<bool,256> reported{};if(!reported[substate_]){reported[substate_]=true;std::fprintf(stderr,"[native-title-transition-sprite] sub=%u frame=%llu index=%zu pc=%x caller=%x row=%u sourceMode=%u sourceRow=%u matched=%u\n",unsigned(substate_),(unsigned long long)active_,order_.sprites(),pc,d.gameCaller,unsigned(*row),unsigned(sourceMode),sourceRow,unsigned(sourceMatch));}
    return reject(36);
   }
   if(!sprites_.add(active_,std::move(d)))return reject(36);return true;
  }catch(...){return reject(37);}}
 bool glyph(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr)noexcept{
  if(!own())return false;if(poisoned_||!titleActive_)return reject(39);NativeHudGlyphTraceData d{};if(!decodeNativeHudGlyphTrace(ram,gpr,d)||d.depth!=0xffffu||!matchNativeHudGlyphSource(font_,ram,d.font,d.code)||!order_.glyph(gpr[31],d.sentinel)||!glyphs_.capture(active_,order_.sprites(),ram,gpr))return reject(39);return true;
 }
 bool seal(uint32_t producer,uint32_t pc,uint32_t address)noexcept{if(!own())return false;if(poisoned_||!titleActive_||!order_.seal(producer,pc,address))return reject(41);return true;}
 bool modalActive()const noexcept{return own()&&modal_.active();}
 bool modalSeen()const noexcept{return own()&&modal_.seen();}
 bool titleSeen()const noexcept{return own()&&titleSeen_;}
 uint8_t pressMode()const noexcept{return own()?order_.pressMode():uint8_t(255);}
 bool modalBad()const noexcept{return own()&&modal_.bad();}
 bool cardEnter(std::span<const uint8_t> ram,uint32_t object,uint32_t sp,uint32_t ra)noexcept{if(!own())return false;return modal_.beginCard(ram,object,sp,ra);}
 void cardLeave(uint32_t sp,uint32_t ra)noexcept{if(own())modal_.endCard(sp,ra);}
 void cardTextEnd(std::span<const uint8_t> ram,uint32_t sp)noexcept{if(modalActive())modal_.cardTextEnd(ram,sp);}
 bool cardTextSourceActive()const noexcept{return modal_.cardTextSourceActive();}bool cardTextSourceHasGroups()const noexcept{return modal_.cardTextSourceHasGroups();}
 bool cardTextSourceBegin(std::span<const uint8_t> r,std::span<const uint32_t,32> g,uint32_t call,const NativeCardTextBankReceipt& bank)noexcept{return modalActive()&&!poisoned_&&!titleSeen_&&!titleActive_&&resource_&&font_.archive&&modal_.cardTextSourceBegin(r,g,call,bank,font_);}
 bool cardTextSourceWrapperEnter(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return modalActive()&&modal_.cardTextSourceWrapperEnter(r,g);}
 bool cardTextSourceGlyphEnter(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return modalActive()&&modal_.cardTextSourceGlyphEnter(r,g);}
 bool cardTextSourceGlyphBodySkip(std::span<const uint32_t,32> g)noexcept{return modalActive()&&modal_.cardTextSourceGlyphBodySkip(g);}
 bool cardTextSourceGlyphReturn(std::span<const uint32_t,32> g)noexcept{return modalActive()&&modal_.cardTextSourceGlyphReturn(g);}
 bool cardTextSourceIteratorReturn(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return modalActive()&&modal_.cardTextSourceIteratorReturn(r,g);}
 bool cardTextSourceWrapperReturn(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return modalActive()&&font_.archive&&modal_.cardTextSourceWrapperReturn(r,g,font_);}
 bool cardTextSourceResume(std::span<const uint8_t> r,std::span<const uint32_t,32> g,uint32_t pc)noexcept{return modalActive()&&modal_.cardTextSourceResume(r,g,pc);}
 bool formatterSourceActive()const noexcept{return modal_.formatterSourceActive();}bool formatterRetainedActive()const noexcept{return modal_.formatterRetainedActive();}
 bool formatterSourceBegin(std::span<const uint8_t> r,std::span<const uint32_t,32> g,uint32_t call,const NativeCardFormatterAssetReceipt& asset)noexcept{return modalActive()&&!poisoned_&&!titleSeen_&&!titleActive_&&resource_&&font_.archive&&modal_.formatterSourceBegin(r,g,call,asset,font_);}
 bool formatterRetainedBegin(std::span<const uint8_t> r,std::span<const uint32_t,32> g,uint32_t call,const NativeCardFormatterAssetReceipt& asset)noexcept{return modalActive()&&!poisoned_&&!titleSeen_&&!titleActive_&&resource_&&font_.archive&&modal_.formatterRetainedBegin(r,g,call,asset,font_);}
 bool formatterSourceEnter(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return modalActive()&&modal_.formatterSourceEnter(r,g);}
 bool formatterSourceSetup(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return modalActive()&&modal_.formatterSourceSetup(r,g);}
 bool formatterSourceIteratorEnter(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return modalActive()&&modal_.formatterSourceIteratorEnter(r,g);}
 bool formatterSourceIteratorReturn(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return modalActive()&&modal_.formatterSourceIteratorReturn(r,g);}
 bool formatterSourceFooter(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return modalActive()&&modal_.formatterSourceFooter(r,g);}
 bool formatterSourceMeasureEnter(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return modalActive()&&modal_.formatterSourceMeasureEnter(r,g);}
 bool formatterSourceMeasureReturn(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return modalActive()&&modal_.formatterSourceMeasureReturn(r,g);}
 bool formatterSourceReturn(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return modalActive()&&font_.archive&&modal_.formatterSourceReturn(r,g,font_);}
 bool formatterSourceWrapperReturn(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return modalActive()&&modal_.formatterSourceWrapperReturn(r,g);}
 bool formatterSourceResume(std::span<const uint8_t> r,std::span<const uint32_t,32> g,uint32_t pc)noexcept{return modalActive()&&modal_.formatterSourceResume(r,g,pc);}
 bool formatterRetainedResume(std::span<const uint8_t> r,std::span<const uint32_t,32> g,uint32_t pc)noexcept{return modalActive()&&modal_.formatterRetainedResume(r,g,pc);}
 void directCardDimDiagnostic(std::span<const uint8_t> ram,std::span<const uint32_t,32> regs,uint32_t call)const noexcept{
  NativeTitleMainClearState now{};const bool valid=readNativeTitleMainClearState(ram,NativeTitleManager,now);
  std::fprintf(stderr,"[native-title-card-dim-diagnostic] stage=ui outer_begin_reject=%u active=%llu own=%u modalActive=%u poisoned=%u titleSeen=%u titleActive=%u resource=%u font=%u outer_sp=%x clear_valid=%u\n",cardDimOuterDiag_,(unsigned long long)active_,unsigned(own()),unsigned(modalActive()),unsigned(poisoned_),unsigned(titleSeen_),unsigned(titleActive_),unsigned(bool(resource_)),unsigned(bool(font_.archive)),outerSp_,unsigned(valid));
  modal_.directCardDimDiagnostic(ram,regs,call);
 }
 std::optional<NativeTitleCardDimZero> zeroCardDim(std::span<const uint8_t> ram,std::span<const uint32_t,32> regs,uint32_t call)noexcept{
  if(!modalActive()||poisoned_||titleSeen_||titleActive_||!resource_||!font_.archive)return {};return modal_.zeroCardDim(ram,regs,call);
 }
 bool endZeroCardDim(uint32_t sp,uint32_t ra,const NativeTitleCardDimZero& t)noexcept{return own()&&modal_.endZeroCardDim(sp,ra,t);}
 bool endZeroCardOuter(uint32_t pc,uint32_t sp,uint32_t ra,std::span<const uint8_t> ram)noexcept{
  NativeTitleMainClearState now{};if(!own()||poisoned_||titleSeen_||titleActive_||modal_.seen()||modal_.bad()||modal_.active()||pc!=0x27f7f4u||ra!=0x2793b0u||uint64_t(sp)+0x20u!=outerSp_||!readNativeTitleMainClearState(ram,NativeTitleManager,now)||now!=clear_||order_.sprites()||order_.glyphAttempts()||order_.textSeals())return false;
  const auto id=active_;abortCollectors(id);active_=0;owner_={};return true; // no pending frame is synthesized
 }
 std::optional<NativeTitleCardDimDirect> directCardDim(std::span<const uint8_t> ram,std::span<const uint32_t,32> regs,uint32_t call)noexcept{if(!modalActive()||poisoned_||titleSeen_||titleActive_||!resource_||!font_.archive)return {};return modal_.directCardDim(ram,regs,call);}
 void cardDim(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr)noexcept{if(modalActive())modal_.cardDim(ram,gpr);}
 bool modalEnter(std::span<const uint8_t> ram,uint32_t object,uint32_t sp,uint32_t ra)noexcept{if(!own())return false;return modal_.begin(ram,object,sp,ra);}
 void modalLeave(uint32_t sp,uint32_t ra)noexcept{if(own())modal_.end(sp,ra);}
 bool directSolidSettled()const noexcept{return modal_.directSolidSettled();}
 bool solidSourceClaim(std::span<const uint8_t> ram,std::span<const uint32_t,32> g,uint64_t v0,uint64_t t7)noexcept{if(!modalActive()||poisoned_||titleSeen_||titleActive_||!resource_||!font_.archive)return false;return modal_.solidSourceClaim(ram,g,v0,t7);}
 bool solidSourceResume(std::span<const uint8_t> ram,uint32_t pc,uint32_t sp,uint32_t ra,uint32_t owner,uint64_t v0,uint64_t s0,uint64_t s1)noexcept{return modalActive()&&modal_.solidSourceResume(ram,pc,sp,ra,owner,v0,s0,s1);}
 bool solidSourceContinuation(std::span<const uint8_t> ram,uint32_t pc,uint32_t sp,uint32_t owner,uint64_t v0,uint64_t a1=0,uint64_t s0=0)noexcept{return modalActive()&&modal_.solidSourceContinuation(ram,pc,sp,owner,v0,a1,s0);}
 void modalSolid(std::span<const uint8_t> ram,uint32_t object,uint32_t arg2,uint32_t link)noexcept{if(modalActive())modal_.nativeSolid(ram,object,arg2,link);}
 void modalSprite(uint32_t pc,std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr)noexcept{if(modalActive())modal_.sprite(*resource_,pc,ram,gpr);}
 void modalGlyph(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr)noexcept{if(modalActive())modal_.glyph(ram,gpr);}
 void modalSeal(uint32_t producer,uint32_t pc,uint32_t address)noexcept{if(modalActive())modal_.seal(producer,pc,address);}
 void unsupported()noexcept{if(own())reject();}
 bool titleLeave(uint32_t pc,uint32_t sp,uint32_t ra)noexcept{if(!own())return false;if(poisoned_||!titleActive_||pc!=0x2e4f54u||ra!=0x150848u||uint64_t(sp)+0x10!=titleSp_||!order_.complete())return reject(43);titleActive_=false;titleReturned_=true;return true;}
 // SourceCoverageVerified is independent evidence from the original known
 // family/paired capture and all-source gate. It cannot be inferred merely
 // from a successful sprite/glyph count or a previous screenshot.
 bool endOuter(uint32_t pc,uint32_t sp,uint32_t ra,std::span<const uint8_t> ram,size_t expectedSprites,size_t expectedGlyphAttempts,bool sourceCoverageVerified)noexcept{
  if(!own())return false;const uint64_t id=active_;active_=0;owner_={};NativeTitleMainClearState endClear;
  // The actual memory-card dialog is its own source callback after title action11.
  // It can own an outer frame with no title callback at all. Never retain the
  // previous title's pixels; only the same clear+semantic modal are published.
  if(!titleSeen_&&modal_.seen()&&!poisoned_&&sourceCoverageVerified&&!titleActive_&&pc==0x27f7f4u&&ra==0x2793b0u&&uint64_t(sp)+0x20==outerSp_&&readNativeTitleMainClearState(ram,NativeTitleManager,endClear)&&endClear==clear_){
   abortCollectors(id);try{std::shared_ptr<const NativeTitleModalFrame> modal;if(!modal_.finish(font_,modal)||!modal||modal->composed->draws.empty())return false;auto empty=std::make_shared<const NativeHudSceneFrame>(NativeHudSceneFrame{id,{}});auto f=std::make_shared<const NativeTitleUiFrame>(NativeTitleUiFrame{id,ram[NativeModalTitleObject+0x1c],clear_,{},std::move(empty),0,0,0,0,std::move(modal),0,true});std::lock_guard l(mutex_);if(observed_!=id)return false;pending_=std::move(f);return true;}catch(...){return false;}
  }
  if(poisoned_||titleActive_||!titleSeen_||!titleReturned_||!sourceCoverageVerified||pc!=0x27f7f4u||ra!=0x2793b0u||uint64_t(sp)+0x20!=outerSp_||!order_.complete()||expectedSprites!=order_.sprites()||expectedGlyphAttempts!=order_.glyphAttempts()||!readNativeTitleMainClearState(ram,NativeTitleManager,endClear)||endClear!=clear_){
   if(substate_<=11||substate_==NativeLogoSubstate){static std::array<bool,256> reported{};if(!reported[substate_]){reported[substate_]=true;std::fprintf(stderr,"[native-title-transition-reject] sub=%u frame=%llu poisoned=%u active=%u seen=%u returned=%u coverage=%u order=%u sprites=%zu/%zu glyphs=%zu/%zu sentinels=%zu seals=%zu pc=%x ra=%x sp=%x\n",unsigned(substate_),(unsigned long long)id,unsigned(poisoned_),unsigned(titleActive_),unsigned(titleSeen_),unsigned(titleReturned_),unsigned(sourceCoverageVerified),unsigned(order_.complete()),order_.sprites(),expectedSprites,order_.glyphAttempts(),expectedGlyphAttempts,order_.sentinels(),order_.textSeals(),pc,ra,sp);}}
   abortCollectors(id);return false;}
  try{if(!sprites_.end(id,expectedSprites)||!glyphs_.end(id,expectedSprites,true)){abortCollectors(id);return false;}
   auto base=sprites_.latest();auto g=glyphs_.latest();std::shared_ptr<const NativeHudSceneFrame> merged;if(!base||!g||size_t(std::count_if(g->glyphs.begin(),g->glyphs.end(),[](const auto& glyph){return glyph.packedIndex==-1;}))!=order_.sentinels()||!mergeNativeHudGlyphs(*base,font_,*g,merged)||merged->draws.size()!=order_.sprites()+order_.glyphAttempts()-order_.sentinels())return false;
   std::shared_ptr<const NativeTitleModalFrame> modal;if(!modal_.finish(font_,modal)){static unsigned n=0;if(n++<16)std::fprintf(stderr,"[native-title-modal] capture_reject frame=%llu sub=%u\n",(unsigned long long)id,unsigned(substate_));return false;}
   if(modal&&modal->composed->draws.empty())modal.reset();
   auto f=std::make_shared<const NativeTitleUiFrame>(NativeTitleUiFrame{id,substate_,clear_,{},std::move(merged),order_.sprites(),order_.glyphAttempts(),order_.sentinels(),order_.textSeals(),std::move(modal),order_.footerStartDraw(),false,order_.pressRow(),order_.pressMode()});
   std::lock_guard l(mutex_);if(observed_!=id)return false;pending_=std::move(f);return true;
  }catch(...){abortCollectors(id);return false;}}
 // Only an independently matched display cycle can publish staged title. A
 // wrong/late/absent clear proof cannot expose an earlier native title frame.
 bool commitMainClear(const NativeTitleMainClearProof& proof)noexcept{try{std::lock_guard l(mutex_);if(!pending_||proof.titleFrame!=observed_||pending_->frameId!=observed_)return false;if(!validNativeTitleMainClearProof(proof,pending_->frameId,pending_->clear)||proof.displayCycle<=lastDisplayCycle_||proof.descriptorVersion<lastDescriptorVersion_){pending_.reset();return false;}auto f=std::make_shared<NativeTitleUiFrame>(*pending_);f->clearProof=proof;pending_.reset();if(!coherentNativeTitleUiFrame(*f))return false;lastDisplayCycle_=proof.displayCycle;lastDescriptorVersion_=proof.descriptorVersion;latest_=std::move(f);return true;}catch(...){return false;}}
 std::shared_ptr<const NativeTitleUiFrame> latest(uint64_t current)const noexcept{try{std::lock_guard l(mutex_);return current&&current==observed_&&latest_&&latest_->frameId==current?latest_:nullptr;}catch(...){return {};}}
};
struct NativeTitlePreviewResult {bool submitted{};bool diagnostic{true};};
// Generic existing HUD renderer may be used for a diagnostic native preview.
// This helper deliberately does NOT claim exact GS blend/mask/depth parity,
// and does not switch presenter or skip legacy GS. Clear callback receives raw
// RGBA and reversed logical Z0 (=1.0); caller supplies native target.
template<class ClearNative,class DrawNativeHud>
inline NativeTitlePreviewResult presentNativeTitlePreview(const NativeTitleUiFrame& f,uint64_t current,ClearNative&& clear,DrawNativeHud&& draw){
 if(!nativeTitlePreviewEnabled()||f.frameId!=current||!coherentNativeTitleUiFrame(f))return {};
 if(!clear(f.clear.rgba(),1.0f,640,480))return {};
 return {bool(draw(*f.ordered,640,480)),true};
}
} // namespace drakengard

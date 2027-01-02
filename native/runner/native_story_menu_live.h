#pragma once
#include "hard_native_failure.h"
// Native live mission/briefing UI. CPU game draw arguments + live source ZIM
// payloads only; no GS packet, framebuffer, screenshot or captured geometry.
#include "native_hud_font.h"
#include "native_hud_glyph_guest.h"
#include "native_hud_alternate.h"
#include "native_title_clear_correlation.h"
#include "native_boot_env_target_disposition.h"
#include "native_scene_mode.h"
#include "native_quality_source.h"
#include "native_menu_solids.h"
#include "native_loading_text_direct.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace drakengard {
inline constexpr uint32_t NativeStoryObject=0x5038b8u,NativeStorySource=0x2dc71cu,NativeBriefingSource=0x2ca8b4u,NativeTitleTransferSource=0x2dc9d0u,NativeTitleCallSource=0x150364u;
inline constexpr bool nativeTitleTransferText(int32_t phase)noexcept{return phase>0&&phase<4;}
inline bool nativeStoryMenuEnabled()noexcept{static const bool on=[](){auto* v=std::getenv("DRAKENGARD_NATIVE_STORY_MENU");return !v||std::string_view(v)!="0";}();return on&&nativeRenderExclusive();}
struct NativeStoryMenuFrame{uint64_t frame{},cycle{};uint32_t producer{},state{},mode{};int32_t selected{-1},row{-1},subrow{-1};std::array<uint8_t,4> clear{};std::shared_ptr<const NativeHudSceneFrame> ordered;uint32_t sprites{},glyphs{},solids{};uint16_t mapHalf{},mapWipe{},mapPromptGlyphs{};bool mapOrdered{};std::chrono::steady_clock::time_point at;bool authoredBlank{};std::optional<NativeBootEnvCommand> bootEnv;};
class NativeStoryMenuMailbox{
 using Frame=std::shared_ptr<const NativeStoryMenuFrame>;
 std::mutex mutex_;Frame current_;uint64_t epoch_{};
 static bool sameScope(const Frame& a,const Frame& b)noexcept{return a&&b&&a->producer==b->producer&&a->state==b->state&&a->mode==b->mode;}
 static bool fresh(const Frame& f,std::chrono::steady_clock::time_point now)noexcept{return f&&now>=f->at&&now-f->at<=std::chrono::milliseconds(250);}
public:
 struct Ticket{Frame frame;uint64_t epoch{};};
 struct Admission{bool accepted{},queued{};uint64_t currentFrame{};};
 void set(Frame f)noexcept{std::lock_guard l(mutex_);
  // An absent/unmatched original display or different source ownership is
  // an actual invalidation, not a gap to conceal with an old picture.
  if(!sameScope(current_,f)||f->cycle<current_->cycle||f->frame<current_->frame)++epoch_;
  current_=std::move(f);
 }
 Ticket acquire()noexcept{std::lock_guard l(mutex_);return fresh(current_,std::chrono::steady_clock::now())?Ticket{current_,epoch_}:Ticket{};}
 // Raster owns one immutable completed submission; ordinary same-scope
 // source advancement while it is being rendered/fenced must not drop it.
 // The ticket retains the actual frame/cycle and original publication time;
 // never stamp a queued older image with a newer frame ID or cross a reset.
 Admission admit(const Ticket& t)noexcept{std::lock_guard l(mutex_);const auto now=std::chrono::steady_clock::now();
  if(!t.epoch||t.epoch!=epoch_||!fresh(t.frame,now)||!fresh(current_,now)||!sameScope(t.frame,current_)||current_->frame<t.frame->frame||current_->cycle<t.frame->cycle)return {};
  return {true,t.frame!=current_,current_->frame};
 }
};
inline NativeStoryMenuMailbox nativeStoryMenuMailbox;
// Original world-map prompt producer fn2DB9A8: states60..67 (2DBD78),
// KPS text row36 at 2DBE74 (or unlocked-area message row116 at 2DBE10),
// slot 154+5. fn2DC71C calls it *before* lower-layer map sprite producers.
// Resolve the true order from source calls, not the emitted PS2 packet stream.
inline constexpr uint32_t NativeStoryUnknownOt=UINT32_MAX;
inline bool nativeStoryMapAnimationTrace(){static const bool on=[](){auto* v=std::getenv("DRAKENGARD_NATIVE_MAP_ANIMATION_TRACE");return v&&v[0]=='1'&&!v[1];}();return on;}
// Exact fn2DB9A8 source geometry (REG_LIST XYZF2, native screen origin 1728,1808).
// Slot158 full-width center band, slot159 existing text, slot160 top/bottom reveal masks.
struct NativeStoryMapFrameRect{uint32_t slot;std::array<float,4> rect;};
inline bool nativeStoryMapFrameRects(uint32_t halfHeight,uint32_t wipe,std::array<NativeStoryMapFrameRect,3>& out)noexcept{
 if(halfHeight>32u||wipe>32u)return false;
 const float h=float(halfHeight),w=float(wipe);
 out={NativeStoryMapFrameRect{158u,{0,240-h,640,2*h}},NativeStoryMapFrameRect{160u,{0,208,640,w}},NativeStoryMapFrameRect{160u,{0,272-w,640,w}}};return true;
}
// State27 mode1: fn2D8F00 draws two background sprites, then fn2D9250
// draws two sprites per signed object+774 entry (max16 authored by 2D61E0).
// Require the original wrapper caller sequence; a missing/interleaved draw
// cannot be treated as an intentionally glyph-free transition.
inline bool nativeStoryTransition27ModeOne(std::span<const NativeHudSceneSubmission> draws,uint32_t count)noexcept{
 if(count>16||draws.size()!=2+2*count)return false;
 for(size_t i=0;i<draws.size();++i){const uint32_t caller=i==0?0x2d90c4u:i==1?0x2d9114u:(i&1)?0x2d94a0u:0x2d9444u;
  if(draws[i].sourceFunction!=0x2a931cu||draws[i].gameCaller!=caller||draws[i].ordinal!=i)return false;}
 return true;
}
inline uint32_t nativeStoryMapSpriteSlot(uint32_t pc,uint32_t caller)noexcept{
 if(pc==0x2a931cu||pc==0x2a9754u){switch(caller){
 // map background/regions, original seals 2D9240/2DA380 at slot154.
 case 0x2d90c4u:case 0x2d9114u:case 0x2da1f8u:case 0x2da268u:return 154u;
 // fn2AFB70 button sprites: original seal 2B0194 at slot161.
 case 0x2afd84u:case 0x2afdd8u:case 0x2afe38u:case 0x2afe94u:case 0x2afef0u:case 0x2aff4cu:case 0x2affe0u:case 0x2b0074u:return 161u;
 default:break;}}
 if(pc==0x2c04c8u){switch(caller){
 case 0x2da060u:case 0x2da0c0u:case 0x2da120u:case 0x2da19cu:case 0x2da650u:case 0x2db858u:return 154u; // seals 2DA380/2DA770/2DB998
 case 0x2dc568u:case 0x2dc5dcu:return 159u; // 2DC70C, appended after prompt
 default:break;}}
 return NativeStoryUnknownOt;
}
struct NativeStoryMapGlyphSlot{uint32_t slot{NativeStoryUnknownOt},wrapperCaller{};};
inline NativeStoryMapGlyphSlot nativeStoryReadMapGlyphSlot(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr)noexcept{
 // fn2A6BF4 has 0x70 frame, saves caller RA+68 and original s6+50;
 // fn2BF9C8 has 0x100 frame, saves RA+F8, receives OT slot arg+10;
 // fn2C0180 has 0x1E0 frame, saves original caller RA+1D0.
 const uint32_t sp=gpr[29];if(gpr[31]!=0x2a6c7cu||!nativeHudRange(sp,0x344u,ram.size()))return {};
 const auto textRa=nativeHudU32(ram,sp+0x68u),wrapRa=nativeHudU32(ram,sp+0x168u),slot=nativeHudU32(ram,sp+0x50u),slotArg=nativeHudU32(ram,sp+0x180u);
 if((textRa!=0x2bfd28u&&textRa!=0x2bfd70u)||wrapRa!=0x2c0278u||slot>9u||slot!=slotArg)return {};
 return {154u+slot,nativeHudU32(ram,sp+0x340u)};
}
inline bool nativeStoryOrderMapDraws(std::vector<NativeHudSceneSubmission>& draws,std::span<const uint32_t> slots){
 if(draws.size()!=slots.size()||std::any_of(slots.begin(),slots.end(),[](uint32_t slot){return slot<154u||slot>163u;}))return false;
 // Stable within an OT slot: text precedes later fn2DC37C decorations
 // in slot159, while map sprites in slot154 precede the text.
 std::vector<size_t> order(draws.size());for(size_t i=0;i<order.size();++i)order[i]=i;
 std::stable_sort(order.begin(),order.end(),[&](size_t a,size_t b){return slots[a]<slots[b];});
 std::vector<NativeHudSceneSubmission> sorted;sorted.reserve(draws.size());for(size_t i:order){draws[i].ordinal=uint32_t(sorted.size());sorted.push_back(std::move(draws[i]));}draws=std::move(sorted);return true;
}
inline NativeHudArchiveRef nativeStorySolidArchive(){static const auto a=[](){std::vector<uint8_t> b(80,0);b[16]=b[17]=b[18]=255;b[19]=128;NativeHudTexture t{0,80,0,16,16,64,1,1,4};uint64_t id{};nativeHudContentIdentity(b,t,id);return std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{0x53544f53u,std::move(b),{t},{id}});}();return a;}
// Freeze only actual source texels and CLUT. The immutable compact archive is
// deliberately independent of the legacy upload header, TBP, and packet cache.
inline NativeHudArchiveRef nativeStoryCopyTexture(std::span<const uint8_t> ram,const NativeHudTexture& src,uint64_t id){
 if(!id||!nativeHudRange(src.texelOffset,src.texelBytes,ram.size())||!nativeHudRange(src.paletteOffset,src.paletteBytes,ram.size()))return {};
 std::vector<uint8_t> b;b.reserve(size_t(src.texelBytes)+src.paletteBytes);b.insert(b.end(),ram.begin()+src.texelOffset,ram.begin()+src.texelOffset+src.texelBytes);b.insert(b.end(),ram.begin()+src.paletteOffset,ram.begin()+src.paletteOffset+src.paletteBytes);
 NativeHudTexture t{0,uint32_t(b.size()),0,src.texelBytes,src.texelBytes,src.paletteBytes,src.width,src.height,src.bitsPerTexel};uint64_t check{};if(!nativeHudContentIdentity(b,t,check)||check!=id)return {};
 return std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{0x53544f52u,std::move(b),{t},{id}});
}
class NativeStoryMenuCapture{
 NativeTitleClearCorrelation clear_;NativeHudBuiltinFont font_;bool loaded_{},tried_{};uint64_t serial_{},active_{},pendingId_{};uint32_t sp_{},ra_{},innerSp_{},producer_{},state_{},mode_{},object_{};bool inside_{},seen_{},title_{},bad_{};uint32_t sprites_{},glyphs_{},solids_{};NativeTitleClearDescriptor clearStart_{};
 std::vector<NativeHudSceneSubmission> draws_;std::vector<uint32_t> mapSlots_;uint32_t mapPromptGlyphs_{};uint16_t mapHalf_{},mapWipe_{};bool mapFrameSeen_{};uint32_t transferCalls_{},transferSeals_{},transferGlyphAttempts_{},transferPending_{};uint64_t solidFrame_{};bool titleCallEnabled_{},titleCallDirect_{};std::vector<NativeHudArchiveRef> cache_;std::shared_ptr<NativeStoryMenuFrame> pending_;uint64_t rejected_{};std::array<bool,100> reported_{};
 static std::span<const uint8_t> bytes(const uint8_t* mem)noexcept{return mem?std::span<const uint8_t>(mem,0x2000000):std::span<const uint8_t>{};}
 static uint32_t root(const uint8_t* mem)noexcept{return mem?nativeHudU32(bytes(mem),0x4f9250):0;}
 static NativeTitleClearDescriptor descriptor(const uint8_t* mem)noexcept{if(!mem)return {};auto b=bytes(mem);return {nativeHudU32(b,0x4f57d0+0xfe8),nativeHudU32(b,0x4f57d0+0x1040),nativeHudU32(b,0x4f57d0+0x1044),nativeHudU64(b,0x4f57d0+0xff8)};}
 bool preload(){if(tried_)return loaded_;tried_=true;auto path=std::getenv("DRAKENGARD_NATIVE_FIELD_BOOT_ELF");if(!path||!*path)return false;std::ifstream f(std::filesystem::path(path),std::ios::binary|std::ios::ate);const auto n=f.tellg();if(!f||n<=0||uint64_t(n)>64u*1024u*1024u)return false;std::vector<uint8_t> b(static_cast<size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);loaded_=f&&importNativeHudBuiltinFont(b,font_);return loaded_;}
 void reject(unsigned reason)noexcept{if(!bad_&&seen_&&rejected_++<24)std::fprintf(stderr,"[native-story-menu] reject producer=%x state=%u reason=%u frame=%llu sprites=%u glyphs=%u solids=%u\n",producer_,state_,reason,(unsigned long long)active_,sprites_,glyphs_,solids_);bad_=true;}
 bool mapPromptState()const noexcept{return producer_==NativeStorySource&&state_>=59u&&state_<=68u;}
 bool push(NativeHudSceneSubmission d,uint32_t slot=NativeStoryUnknownOt){if(draws_.size()>=8192){reject(1);return false;}if(mapPromptState())mapSlots_.push_back(slot);d.ordinal=uint32_t(draws_.size());draws_.push_back(std::move(d));return true;}
 NativeHudArchiveRef texture(std::span<const uint8_t> ram,const NativeHudTexture& src,uint64_t id){
  for(auto it=cache_.begin();it!=cache_.end();++it){const auto& a=*it;const auto& t=a->textures[0];if(a->identities[0]==id&&t.width==src.width&&t.height==src.height&&t.bitsPerTexel==src.bitsPerTexel&&t.texelBytes==src.texelBytes&&t.paletteBytes==src.paletteBytes&&std::equal(a->bytes.begin(),a->bytes.begin()+t.texelBytes,ram.begin()+src.texelOffset)&&std::equal(a->bytes.begin()+t.paletteOffset,a->bytes.end(),ram.begin()+src.paletteOffset)){auto match=a;std::rotate(it,it+1,cache_.end());return match;}}
  auto a=nativeStoryCopyTexture(ram,src,id);if(!a)return {};if(cache_.size()>=64)cache_.erase(cache_.begin());cache_.push_back(a);return a;
 }
public:
 void rootWrite(const uint8_t* m,uint32_t pc)noexcept{if(nativeStoryMenuEnabled())clear_.rootWrite(pc,root(m));}
 void dirty()noexcept{if(nativeStoryMenuEnabled())clear_.invalidateRebuild();}
 void rebuild(const uint8_t* m,uint64_t q,uint32_t end)noexcept{if(nativeStoryMenuEnabled())clear_.rebuild(descriptor(m),q,end);}
 void attach(const uint8_t* m)noexcept{if(nativeStoryMenuEnabled())clear_.attach(root(m),descriptor(m));}
 void displayBegin(const uint8_t* m,uint32_t sp,uint32_t ra)noexcept{if(nativeStoryMenuEnabled())clear_.displayBegin(sp,ra,root(m));}
 bool bootEnvPending(uint32_t root)const noexcept{return root&&clear_.root()==root&&(clear_.traceFlags()&1u)&&pending_&&pending_->ordered&&pendingId_&&pendingId_==clear_.pendingCandidate()&&pending_->frame==pendingId_;}
 void displayEnd(const uint8_t* m,uint32_t sp,uint32_t ra)noexcept{if(!nativeStoryMenuEnabled())return;try{const auto proof=clear_.displayEnd(sp,ra,root(m));if(proof&&pending_&&pendingId_==proof.candidate&&pending_->frame==proof.outer){auto boot=nativeBootEnvCurrentCommandForDisplayEnd(sp,ra,root(m));if(nativeBootTextJointRequested()&&nativeBootEnvDisplayClaimActive()){pending_.reset();pendingId_=0;nativeStoryMenuMailbox.set({});hardNativeMarkFatal("boot-text-joint-story-claim-conflict");return;}if((nativeBootEnvDisplayClaimActive()&&!boot)||(boot&&(!nativeBootEnvClearMatches(*boot,proof.descriptor)||pending_->clear!=boot->plan.clearRgba||!nativeBootEnvDisplayDisposition.mark(*boot,NativeBootEnvDrawable::Story)))){pending_.reset();pendingId_=0;nativeStoryMenuMailbox.set({});return;}pending_->bootEnv=boot;pending_->cycle=proof.cycle;pending_->at=std::chrono::steady_clock::now();auto f=std::shared_ptr<const NativeStoryMenuFrame>(std::move(pending_));pendingId_=0;nativeStoryMenuMailbox.set(std::move(f));}else{pending_.reset();pendingId_=0;nativeStoryMenuMailbox.set({});}}catch(...){pending_.reset();nativeStoryMenuMailbox.set({});}}
 void begin(const uint8_t* m,uint32_t sp,uint32_t ra)noexcept{if(!nativeStoryMenuEnabled())return;active_=++serial_;sp_=sp;ra_=ra;clearStart_=descriptor(m);clear_.outerBegin(active_,root(m),clearStart_);pending_.reset();pendingId_=0;inside_=seen_=title_=bad_=false;producer_=state_=mode_=object_=sprites_=glyphs_=solids_=mapPromptGlyphs_=0;draws_.clear();mapSlots_.clear();mapFrameSeen_=false;transferCalls_=transferSeals_=transferGlyphAttempts_=transferPending_=0;solidFrame_=nativeMenuSolidFrameId;titleCallEnabled_=titleCallDirect_=false;}
 bool active()const noexcept{return active_&&seen_&&!title_;}
 void title(const uint8_t* m,uint32_t object,uint32_t caller)noexcept{if(active_&&m&&object==0x504b40u&&caller==0x150848u&&m[object+0x10]==1&&m[object+0x1c]!=17){title_=true;inside_=false;}}
 void enter(const uint8_t* m,uint32_t producer,uint32_t object,uint32_t ra,uint32_t sp)noexcept{if(!active_||title_||!m||ra_!=0x2793b0u||!nativeTitleClearDescriptorValid(clearStart_))return;
  try{const auto b=bytes(m);uint32_t state=0,mode=0;if(producer==NativeStorySource){if(object!=NativeStoryObject||ra!=0x150ad0u||!nativeHudRange(object,0x77c,b.size())||!nativeHudU32(b,object+0x778))return;state=nativeHudU32(b,object+0x138);mode=nativeHudU32(b,object+0x168);if(!state||state>68)return;}
  else if(producer==NativeBriefingSource){if(ra!=0x128bdcu||object<0x10000u||!nativeHudRange(object,0x748c,b.size())||!nativeHudU32(b,object+0x7488))return;state=nativeHudU32(b,object+0x1b0);if(state>=98)return;}
  else if(producer==NativeTitleCallSource){
   // CGTitleCallTask vtable53f1d0 slot20=150364 ->150368.
   if(ra!=0x27f7c8u||object<0x10000u||!nativeHudRange(object,0x130,b.size())||nativeHudU32(b,object+0x120)!=0x53f1d0u)return;
   state=nativeHudU32(b,object+0x128);mode=0;
  }
  else if(producer==NativeTitleTransferSource){
   // fn1507e4 mode8/9 dispatches 150850 -> 2dc9d0 for title object.
   // Source branch uses signed phase at +8; only 1..3 call text.
   if(object!=0x504b40u||ra!=0x150858u||!nativeHudRange(object,0x15c,b.size()))return;
   state=nativeHudU32(b,object+8);mode=nativeTitleTransferText(int32_t(state))?nativeHudU32(b,object+4):0u;
   if(mode>128u)return;
  }
  else return;if(nativeQualityDirectory())nativeQualityNoteSource((producer==NativeTitleTransferSource||producer==NativeTitleCallSource)?1:2,state,mode,producer,active_);if(seen_||sp>sp_-0x20u||(sp&15u)){reject(2);return;}seen_=inside_=true;producer_=producer;state_=state;mode_=mode;object_=object;innerSp_=sp;if(!preload())reject(3);
  }catch(...){reject(4);}}
 void leave(uint32_t producer,uint32_t sp,uint32_t ra)noexcept{if(!active_||!inside_||producer!=producer_)return;const uint32_t size=(producer==NativeStorySource||producer==NativeTitleCallSource)?16:producer==NativeTitleTransferSource?0x30u:32u,ret=producer==NativeStorySource?0x150ad0u:producer==NativeTitleTransferSource?0x150858u:producer==NativeTitleCallSource?0x27f7c8u:0x128bdcu;if(uint64_t(sp)+size!=innerSp_||ra!=ret)reject(5);inside_=false;}
 bool sprite(const uint8_t* m,uint32_t pc,std::span<const uint32_t,32> gpr,float angle,float scale)noexcept{if(!active()||bad_||!m)return false;if(producer_==NativeTitleTransferSource||producer_==NativeTitleCallSource){reject(20);return false;}try{auto b=bytes(m);auto word=[&](uint32_t p,uint32_t& v){if(!nativeHudRange(p,4,b.size()))return false;v=nativeHudU32(b,p);return true;};NativeHudRectArgs a{};NativeHudAlternateArgs alt{};NativeHudTexture src{};const bool alternate=pc==0x2c04c8u||pc==0x2c0c28u;if(alternate){if(!captureNativeHudAlternateArgs(pc,gpr,word,angle,scale,alt)){reject(6);return false;}a=alt.rect;}else if((pc!=0x2a931cu&&pc!=0x2a9754u)||!captureNativeHudRectArgs(gpr,word,a)){reject(6);return false;} uint64_t id{};if(a.depth!=0xffffu||!readNativeHudGuestTexture(b,a.zimAddress,src)||!nativeHudContentIdentity(b,src,id)){reject(7);return false;}auto ar=texture(b,src,id);if(!ar){reject(8);return false;}NativeHudSceneSubmission d{};d.sourceFunction=pc;d.gameCaller=alternate?nativeHudAlternateOuterCaller(gpr,word):nativeHudOuterCaller(gpr,word);d.archive=std::move(ar);d.entryIndex=0;d.contentId=id;const auto& t=d.archive->textures[0];bool ok=false;if(alternate){NativeHudAlternateQuad q{};ok=decodeNativeHudAlternateQuad(alt,t,q);if(ok){d.rect=q.rect;d.alternateQuad=true;d.alternateAnchorOffset=q.anchorOffset;d.alternateScaleXY=q.scaleXY;d.alternateAngle=q.angle;d.alternateRotate=q.rotate;}}else ok=pc==0x2a931cu?decodeNativeHudRect(a,t,d.rect):decodeNativeHudTransformedRect(a,t,angle,scale,d.rect);const auto slot=mapPromptState()?nativeStoryMapSpriteSlot(pc,d.gameCaller):NativeStoryUnknownOt;if(!ok||!push(std::move(d),slot)){reject(9);return false;}++sprites_;return true;}catch(...){reject(10);return false;}}
 bool glyph(const uint8_t* m,std::span<const uint32_t,32> gpr)noexcept{if(!active()||bad_||!m)return false;try{const auto b=bytes(m);NativeHudGlyphTraceData d{};
  if(producer_==NativeTitleTransferSource){const auto owner=nativeStoryReadMapGlyphSlot(b,gpr);if(!inside_||transferCalls_!=1||owner.wrapperCaller!=0x2dca2cu||owner.slot!=156u){reject(21);return false;}++transferGlyphAttempts_;++transferPending_;}
  if(!decodeNativeHudGlyphTrace(b,gpr,d)||d.font!=NativeHudBuiltinFontVa||d.headerWord!=0x00010136u||d.fontField4!=224||d.nominal!=24||d.bitmapRel!=0x410||d.stride!=288||d.code>=256||d.depth!=0xffffu||d.metric!=font_.records[d.code].metric||d.packedIndex!=font_.records[d.code].packedIndex){reject(11);return false;}
  NativeHudSceneSubmission out;const NativeHudGlyphInput in{d.code,gpr[31],d.destinationX16,d.destinationY16,d.destinationSize,d.depth,d.r,d.g,d.b,d.alpha};const auto result=resolveNativeHudGlyph(font_,in,uint32_t(draws_.size()),out);if(result==NativeHudGlyphResolve::Skip){if(!d.sentinel)reject(12);return false;}if(result!=NativeHudGlyphResolve::Draw||!d.blockValid||!nativeHudRange(d.bitmapBlock,288,b.size())){reject(12);return false;}const auto order=mapPromptState()?nativeStoryReadMapGlyphSlot(b,gpr):NativeStoryMapGlyphSlot{};const auto& t=font_.archive->textures[out.entryIndex];if(!nativeHudRange(t.texelOffset,288,font_.archive->bytes.size())||!std::equal(b.begin()+d.bitmapBlock,b.begin()+d.bitmapBlock+288,font_.archive->bytes.begin()+t.texelOffset)||!push(std::move(out),order.slot)){reject(13);return false;}++glyphs_;if(order.slot==159u&&(order.wrapperCaller==0x2dbe7cu||order.wrapperCaller==0x2dbe18u))++mapPromptGlyphs_;return true;}catch(...){reject(14);return false;}}
 // Exact alternate title-transfer authored text call, before original
 // JAL at 2dca24; retain the game-selected KPS text and real source state.
 void transferText(const uint8_t* mem,std::span<const uint32_t,32> gpr)noexcept {
  if(!active()||producer_!=NativeTitleTransferSource||bad_)return;
  const auto b=bytes(mem);const auto sp=gpr[29];
  if(!inside_||!nativeTitleTransferText(int32_t(state_))||transferCalls_||!nativeHudRange(sp,0x20,b.size())||
     gpr[4]!=nativeHudU32(b,object_+0x158)||gpr[5]!=0x86u||gpr[6]!=12u||gpr[7]!=180u||gpr[8]!=20u||gpr[9]!=mode_||
     gpr[10]!=128u||gpr[11]!=128u||nativeHudU32(b,sp)!=128u||nativeHudU32(b,sp+8)!=0u||nativeHudU32(b,sp+0x10)!=2u){reject(22);return;}
  ++transferCalls_;
 }
 void transferSeal(uint32_t producer,uint32_t pc,uint32_t address)noexcept{
  if(!active()||producer_!=NativeTitleTransferSource||bad_)return;
  if(!inside_||producer!=0x2bf9c8u||!(pc==0x2bfdf0u||pc==0x2bfe8cu||pc==0x2bff48u)){reject(23);return;}
  // Actual wrapper slot2 => 156, final source state reset may seal163.
  if(address==0x4f94c8u){if(!transferPending_){reject(23);return;}++transferSeals_;transferPending_=0;}
  else if(address!=0x4f94e4u){reject(23);return;}
 }
 void titleCallText(const uint8_t* mem,uint32_t descriptorObject,uint32_t format,uint32_t caller)noexcept{
  if(!active()||producer_!=NativeTitleCallSource||bad_)return;
  const auto b=bytes(mem);if(!inside_||transferCalls_||caller!=0x1503b0u||descriptorObject!=0x4f90c0u||format!=0x55b720u||
    !nativeHudRange(descriptorObject,0x158,b.size())||nativeHudU32(b,descriptorObject+0x148)!=14u||nativeHudU32(b,descriptorObject+0x124)!=120u||nativeHudU32(b,descriptorObject+0x128)!=200u){reject(24);return;}
  titleCallEnabled_=nativeHudU32(b,descriptorObject+0x14c)!=0;++transferCalls_;
 }
 bool titleCallActive()const noexcept{return active()&&inside_&&!bad_&&producer_==NativeTitleCallSource&&transferCalls_==1&&titleCallEnabled_;}
 bool directTitleCall(const uint8_t* mem,uint32_t descriptorObject,uint32_t formatted,uint32_t caller,uint32_t& x,uint32_t& y)noexcept{
  if(!titleCallActive()||titleCallDirect_||caller!=0x1503b0u)return false;
  const auto b=bytes(mem);const auto plan=prepareNativeLoadingFormattedText(b,descriptorObject,formatted);if(!plan){reject(25);return false;}
  try{for(const auto& g:plan->glyphs){const auto& d=g.source;if(!matchNativeHudGlyphSource(font_,b,d.font,d.code)){reject(25);return false;}++transferGlyphAttempts_;NativeHudSceneSubmission out;const NativeHudGlyphInput in{d.code,caller,d.destinationX16,d.destinationY16,d.destinationSize,d.depth,d.r,d.g,d.b,d.alpha};const auto result=resolveNativeHudGlyph(font_,in,uint32_t(draws_.size()),out);if(result==NativeHudGlyphResolve::Skip&&d.sentinel)continue;if(result!=NativeHudGlyphResolve::Draw||!push(std::move(out))){reject(25);return false;}++glyphs_;}
  x=plan->cursorX;y=plan->cursorY;titleCallDirect_=true;static unsigned n{};if(n++<16||n%120==0)std::fprintf(stderr,"[native-title-call-direct] frame=%llu source=150364 caller=1503b0 glyphs=%u legacy_packets=0\n",(unsigned long long)active_,glyphs_);return true;}catch(...){reject(25);return false;}
 }
 bool sourceTitleTransfer()const noexcept{
  if(producer_!=NativeTitleTransferSource&&producer_!=NativeTitleCallSource)return false;
  if(sprites_||solids_||transferPending_||!solidFrame_||!nativeMenuLastSolids||!nativeMenuLastSolids->valid||nativeMenuLastSolids->frame!=solidFrame_||!nativeMenuLastSolids->solids.empty())return false;
  if(producer_==NativeTitleCallSource)return transferCalls_==1&&(titleCallEnabled_?titleCallDirect_&&draws_.size()==glyphs_:draws_.empty()&&!glyphs_);
  if(!nativeTitleTransferText(int32_t(state_)))return !transferCalls_&&!transferGlyphAttempts_&&!glyphs_&&!transferSeals_&&draws_.empty();
  return transferCalls_==1&&transferSeals_>0&&transferGlyphAttempts_>=glyphs_&&glyphs_>0&&draws_.size()==glyphs_;
 }
 // The source function is selected by original 2DC71C switch states 59..68,
 // and reads the two animation fields set by 2D61E0 (not a synthetic clock).
 void mapFrame(const uint8_t* mem,uint32_t object,uint32_t caller)noexcept{
  if(!active()||bad_||!mapPromptState()||object!=object_||caller!=0x2dc7d8u||!mem)return;
  try{const auto b=bytes(mem);if(mapFrameSeen_||!nativeHudRange(object,0x720,b.size())){reject(18);return;}
   const auto half=nativeHudU16(b,object+0x71c),wipe=nativeHudU16(b,object+0x71e);std::array<NativeStoryMapFrameRect,3> rects{};if(!nativeStoryMapFrameRects(half,wipe,rects)){reject(18);return;}
   mapFrameSeen_=true;mapHalf_=half;mapWipe_=wipe;for(const auto& q:rects){if(q.rect[3]==0.f)continue;NativeHudSceneSubmission d{};d.sourceFunction=0x2db9a8;d.gameCaller=caller;d.archive=nativeStorySolidArchive();d.contentId=d.archive->identities[0];const auto& t=d.archive->textures[0];d.rect.texture={t.texelOffset,t.paletteOffset,t.bitsPerTexel,t.width};d.rect.textureHeight=1;d.rect.depth=0xffffu;d.rect.source={0,0,1,1};d.rect.rgbaScale={0,0,0,1};d.rect.destination=q.rect;if(push(std::move(d),q.slot))++solids_;}
   static unsigned samples{};if(samples<64||samples%60==0)std::fprintf(stderr,"[native-story-map-frame] frame=%llu state=%u half=%u wipe=%u slots=158,160\n",(unsigned long long)active_,state_,unsigned(half),unsigned(wipe));++samples;
  }catch(...){reject(18);}
 }
 void mask(const uint8_t* mem,uint32_t pc,uint32_t object)noexcept{if(!active()||bad_||producer_!=NativeStorySource||object!=object_||!mem)return;try{const auto b=bytes(mem);if(!nativeHudRange(object,0x150,b.size())){reject(16);return;}const auto alpha=int16_t(nativeHudU16(b,object+0x144));const int32_t edge=int32_t(nativeHudU32(b,object+(pc==0x2db2bcu?0x148:0x14c)));if(alpha<0||alpha>128||edge<0||edge>480){reject(16);return;}if(!alpha||(pc==0x2db2bcu?edge==0:edge==480))return;NativeHudSceneSubmission d{};d.sourceFunction=pc;d.archive=nativeStorySolidArchive();d.contentId=d.archive->identities[0];const auto& t=d.archive->textures[0];d.rect.texture={t.texelOffset,t.paletteOffset,t.bitsPerTexel,t.width};d.rect.textureHeight=1;d.rect.depth=0xffffu;d.rect.source={0,0,1,1};d.rect.rgbaScale={0,0,0,float(alpha)/128};d.rect.destination=pc==0x2db2bcu?std::array<float,4>{0,0,640,float(edge)}:std::array<float,4>{0,float(edge),640,float(480-edge)};if(push(std::move(d)))++solids_;}catch(...){reject(17);}}
 void underline(uint32_t pc)noexcept{if(!active()||bad_||producer_!=NativeStorySource)return;try{NativeHudSceneSubmission d{};d.sourceFunction=pc;d.archive=nativeStorySolidArchive();d.contentId=d.archive->identities[0];const auto& t=d.archive->textures[0];d.rect.texture={t.texelOffset,t.paletteOffset,t.bitsPerTexel,t.width};d.rect.textureHeight=1;d.rect.depth=0xffffu;d.rect.source={0,0,1,1};if(pc==0x2d40c0u){d.rect.destination={443,467,197,2};d.rect.rgbaScale={30.f/255,30.f/255,30.f/255,1};}else if(pc==0x2d4214u){d.rect.destination={442,467,198,1};d.rect.rgbaScale={100.f/255,90.f/255,50.f/255,1};}else return;if(push(std::move(d)))++solids_;}catch(...){reject(15);}}
 // 2d61e0 state26 exit clears detail text flag +610 and +61c at
 // 2d70b0/2d70b8, then sets state27 at2d714c (branch +624==1).
 // The original 2dc71c state27 jump-table entry 2dc808 selects mode1
 // at 2dc818 (2D9250) or mode0 via 2d9a3c/2d3e38. The update sets mode1
 // at 2d70f4 and counts active entries into +774 at 2d7128; the old mode0
 // detail handler 2d95fc exits at2d9628 when detail flag is zero.
 bool sourceTransition27(const uint8_t* m)const noexcept{
  if(!m||producer_!=NativeStorySource||state_!=27||mode_>1||glyphs_!=0||!nativeHudRange(object_,0x778,bytes(m).size()))return false;
  const auto b=bytes(m);if(nativeHudU32(b,object_+0x138)!=27||nativeHudU32(b,object_+0x168)!=mode_||nativeHudU32(b,object_+0x610)!=0||b[object_+0x61c]!=0||nativeHudU32(b,object_+0x624)!=1)return false;
  if(mode_==0)return sprites_==8;
  return !solids_&&sprites_==draws_.size()&&nativeStoryTransition27ModeOne(draws_,b[object_+0x774]);
 }
 void end(const uint8_t* m,uint32_t sp,uint32_t ra)noexcept{if(!active_)return;const auto id=active_;active_=0;const auto desc=descriptor(m);bool matched=seen_&&!inside_&&!title_&&!bad_&&sp_==sp+0x20u&&ra_==ra&&desc==clearStart_&&(sourceTitleTransfer()||(sprites_>0&&(glyphs_>0||(producer_==NativeStorySource&&(state_==13||state_==14))||sourceTransition27(m))));try{if(matched){bool mapOrdered=false;if(mapPromptState()&&mapFrameSeen_){const bool sorted=nativeStoryOrderMapDraws(draws_,mapSlots_);mapOrdered=sorted;if(nativeStoryMapAnimationTrace())std::fprintf(stderr,"[native-story-map-frame-ready] frame=%llu state=%u half=%u wipe=%u solids=%u prompt_glyphs=%u ordered=%u\n",(unsigned long long)id,state_,unsigned(mapHalf_),unsigned(mapWipe_),solids_,mapPromptGlyphs_,unsigned(sorted));static bool reported{},failed{};if(sorted&&!reported){reported=true;std::fprintf(stderr,"[native-story-map-ot] frame=%llu prompt_glyphs=%u slot=159 ordered=1\n",(unsigned long long)id,mapPromptGlyphs_);}else if(!sorted&&!failed){failed=true;std::fprintf(stderr,"[native-story-map-ot] incomplete frame=%llu prompt_glyphs=%u draws=%zu unknown=%zu\n",(unsigned long long)id,mapPromptGlyphs_,draws_.size(),size_t(std::count(mapSlots_.begin(),mapSlots_.end(),NativeStoryUnknownOt)));}}
 auto f=std::make_shared<NativeStoryMenuFrame>();f->frame=id;f->producer=producer_;f->state=state_;f->mode=mode_;
 // Same index and 72-byte row offsets read by original fn2D95FC (2D9630,
 // 2D965C, 2D9690). Capture actual scene state, not inferred labels/counts.
 if(producer_==NativeStorySource&&m){const auto b=bytes(m);const int32_t i=int8_t(b[object_+0x5fc]);f->selected=i;if(i>=0&&0x17c+72*i<0x5fc){const uint32_t entry=object_+72*uint32_t(i);f->row=int8_t(b[entry+0x178]);f->subrow=b[entry+0x17c];}}
 f->clear={uint8_t(desc.rgbaq),uint8_t(desc.rgbaq>>8),uint8_t(desc.rgbaq>>16),uint8_t(desc.rgbaq>>24)};
 if(producer_==NativeTitleTransferSource||producer_==NativeTitleCallSource){
  const bool zeroAlpha=std::all_of(draws_.begin(),draws_.end(),[](const auto& d){return d.rect.rgbaScale[3]==0.f;});
  f->authoredBlank=zeroAlpha&&std::max({f->clear[0],f->clear[1],f->clear[2]})<=8u;
  static uint32_t oldPhase=UINT32_MAX,oldAlpha=UINT32_MAX;static unsigned n{};
  if(n++<16||state_!=oldPhase||mode_!=oldAlpha||n%120==0)std::fprintf(stderr,"[native-title-transfer-source] frame=%llu source=%x phase=%u alpha=%u text_calls=%u attempts=%u glyphs=%u seals=%u authored_blank=%u\n",(unsigned long long)id,producer_,state_,mode_,transferCalls_,transferGlyphAttempts_,glyphs_,transferSeals_,unsigned(f->authoredBlank));oldPhase=state_;oldAlpha=mode_;
 }
 f->ordered=std::make_shared<const NativeHudSceneFrame>(NativeHudSceneFrame{id,std::move(draws_)});f->sprites=sprites_;f->glyphs=glyphs_;f->solids=solids_;f->mapOrdered=mapOrdered;f->mapHalf=mapHalf_;f->mapWipe=mapWipe_;f->mapPromptGlyphs=uint16_t(mapPromptGlyphs_);pending_=std::move(f);pendingId_=id;if(state_<reported_.size()&&!reported_[state_]){reported_[state_]=true;std::fprintf(stderr,"[native-story-menu] staged producer=%x state=%u mode=%u frame=%llu sprites=%u glyphs=%u solids=%u\n",producer_,state_,mode_,(unsigned long long)id,sprites_,glyphs_,solids_);}}else if(seen_&&!bad_&&rejected_++<24)std::fprintf(stderr,"[native-story-menu] incomplete producer=%x state=%u frame=%llu sprites=%u glyphs=%u inside=%u title=%u\n",producer_,state_,(unsigned long long)id,sprites_,glyphs_,unsigned(inside_),unsigned(title_));}catch(...){matched=false;}if(!clear_.outerEnd(id,id,root(m),desc,matched)){pending_.reset();pendingId_=0;}draws_.clear();}
};
inline thread_local NativeStoryMenuCapture nativeStoryMenuCapture;
}

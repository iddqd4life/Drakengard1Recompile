#pragma once
// Opt-in source only: authenticated original assets, no GS packet/VRAM input.
#include "native_title_ui_candidate.h"
#include "native_title_clear_correlation.h"
#include "native_menu_solids.h"
#include <chrono>
#include <atomic>
#include <filesystem>
#include <fstream>
#include "verify_input.h"
namespace drakengard {
inline bool loadNativeTitlePrivateFile(const char* path,size_t exact,size_t maximum,std::vector<uint8_t>& out){if(!path||!*path)return false;std::ifstream f(std::filesystem::path(path),std::ios::binary|std::ios::ate);const auto n=f.tellg();if(!f||n<=0||uint64_t(n)>maximum||(exact&&uint64_t(n)!=exact))return false;std::vector<uint8_t> bytes(static_cast<size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(bytes.data()),n);if(!f)return false;out=std::move(bytes);return true;}
struct NativeTitleLiveFrame {NativeTitleClearCorrelationProof source;std::shared_ptr<const NativeTitleUiFrame> ui;std::chrono::steady_clock::time_point at;};
// Display-boundary mailbox; next source producer cannot tear an already
// published frame. Unknown next display return invalidates the title.
class NativeTitleLiveMailbox {
 mutable std::mutex mutex_;uint64_t cycle_{};std::shared_ptr<const NativeTitleLiveFrame> current_;
public:
 bool display(uint64_t cycle,const NativeTitleClearCorrelationProof& p,std::shared_ptr<const NativeTitleUiFrame> ui)noexcept{try{std::lock_guard l(mutex_);if(!cycle||cycle<=cycle_)return false;cycle_=cycle;current_.reset();if(!p||p.cycle!=cycle||p.outer!=p.candidate||!ui||ui->frameId!=p.outer||ui->clearProof.displayCycle!=cycle||ui->clearProof.descriptorVersion!=p.version||!coherentNativeTitleUiFrame(*ui))return false;const auto& d=p.descriptor;if(ui->clear!=NativeTitleMainClearState{d.enabled,d.width,d.height,d.rgbaq})return false;current_=std::make_shared<const NativeTitleLiveFrame>(NativeTitleLiveFrame{p,std::move(ui),std::chrono::steady_clock::now()});return true;}catch(...){return false;}}
 std::shared_ptr<const NativeTitleLiveFrame> latest()const noexcept{try{std::lock_guard l(mutex_);if(!current_||std::chrono::steady_clock::now()-current_->at>std::chrono::milliseconds(200))return {};return current_;}catch(...){return {};}}
 bool isCurrent(const std::shared_ptr<const NativeTitleLiveFrame>& p)const noexcept{return p&&latest()==p;}
};
inline NativeTitleLiveMailbox nativeTitleLiveMailbox;
inline std::atomic<uintptr_t> nativeTitleSourceOwner{};inline thread_local int nativeTitleSourceThreadMarker{};
struct NativeTitlePendingSource {uint64_t outer{},generation{},cycle{};uint32_t root{},guestPack{};};
class NativeTitleLiveCapture {
 NativeTitleUiBridge ui_;NativeTitleClearCorrelation clear_;std::thread::id owner_{};bool attemptedLoad_{},loaded_{},active_{},inside_{};uint64_t outer_{};uint32_t sprites_{},glyphs_{},prePost_{},seals_{},guestPack_{};uint8_t sub_{};uint64_t published_{},rejected_{};
 std::array<bool,256> unsupportedReported_{};
 bool sawLoad_{};
 uint64_t solidFrame_{};
 std::array<bool,256> observedState_{};bool observeState_{};
 uint64_t glyphHash_{};
 struct Observation {uint32_t pc{},caller{},ordinal{};uint64_t solidOrdinal{};char kind{};};
 std::array<Observation,512> observations_{};size_t observationCount_{};
 void observe(char kind,uint32_t pc,uint32_t caller)noexcept{if(observationCount_<observations_.size())observations_[observationCount_++]={pc,caller,uint32_t(observationCount_),nativeMenuSolidFrameId,kind};}
 static std::span<const uint8_t> ram(const uint8_t* mem)noexcept{return mem?std::span<const uint8_t>(mem,0x2000000):std::span<const uint8_t>{};}
 static uint32_t root(const uint8_t* mem)noexcept{return mem?nativeHudU32(ram(mem),0x4f9250):0;}
 static NativeTitleClearDescriptor descriptor(const uint8_t* mem)noexcept{if(!mem)return {};auto b=ram(mem);return {nativeHudU32(b,0x4f57d0+0xfe8),nativeHudU32(b,0x4f57d0+0x1040),nativeHudU32(b,0x4f57d0+0x1044),nativeHudU64(b,0x4f57d0+0xff8)};}
 bool thread()noexcept{if(!nativeTitlePreviewEnabled())return false;const auto token=reinterpret_cast<uintptr_t>(&nativeTitleSourceThreadMarker);uintptr_t expected=0;nativeTitleSourceOwner.compare_exchange_strong(expected,token);if(nativeTitleSourceOwner.load()!=token)return false;const auto t=std::this_thread::get_id();if(owner_==std::thread::id{})owner_=t;return owner_==t;}
 bool preload()noexcept{if(attemptedLoad_)return loaded_;attemptedLoad_=true;try{std::vector<uint8_t> title,elf;const auto* spec=nativeMenuSpec(NativeTitleRoot);loaded_=spec&&loadNativeTitlePrivateFile(std::getenv("DRAKENGARD_NATIVE_TITLE_PACK"),spec->decodedSize,spec->decodedSize,title)&&loadNativeTitlePrivateFile(std::getenv("DRAKENGARD_NATIVE_FIELD_BOOT_ELF"),0,64u*1024u*1024u,elf)&&ui_.preload(std::move(title),verifyBytesSha256)&&ui_.setFont(elf);}catch(...){loaded_=false;}std::fprintf(stderr,"[native-title-live] assets=%s\n",loaded_?"authenticated":"rejected");return loaded_;}
public:
 void rootWrite(const uint8_t* mem,uint32_t pc)noexcept{if(thread())clear_.rootWrite(pc,root(mem));}
 void dirty()noexcept{if(thread())clear_.invalidateRebuild();}
 void rebuild(const uint8_t* mem,uint64_t data,uint32_t end)noexcept{if(thread())clear_.rebuild(descriptor(mem),data,end);}
 void attach(const uint8_t* mem)noexcept{if(thread())clear_.attach(root(mem),descriptor(mem));}
 void displayBegin(const uint8_t* mem,uint32_t sp,uint32_t ra)noexcept{if(thread())clear_.displayBegin(sp,ra,root(mem));}
 void displayEnd(const uint8_t* mem,uint32_t sp,uint32_t ra)noexcept{if(!thread())return;const auto p=clear_.displayEnd(sp,ra,root(mem));std::shared_ptr<const NativeTitleUiFrame> frame;
  if(p&&p.outer==p.candidate){const auto& d=p.descriptor;NativeTitleMainClearProof proof{p.outer,p.cycle,p.version,NativeTitleManager,0x28ba40u,0x28c004u,true,true,{d.enabled,d.width,d.height,d.rgbaq}};if(ui_.commitMainClear(proof))frame=ui_.latest(p.outer);}
  const bool load=frame&&frame->substate==6;
  if(nativeTitleLiveMailbox.display(clear_.cycle(),p,std::move(frame))){sawLoad_|=load;const auto n=++published_;if(n<=4||n%120==0)std::fprintf(stderr,"[native-title-live] publish=%llu outer=%llu generation=%llu cycle=%llu root=%x version=%llu diagnostic=1\n",(unsigned long long)n,(unsigned long long)p.outer,(unsigned long long)p.generation,(unsigned long long)p.cycle,p.root,(unsigned long long)p.version);}
 }
 void outerBegin(const uint8_t* mem,uint32_t sp,uint32_t ra)noexcept{if(!thread())return;++outer_;solidFrame_=nativeMenuSolidFrameId;sprites_=glyphs_=prePost_=seals_=0;observationCount_=0;inside_=observeState_=false;glyphHash_=14695981039346656037ull;sub_=255;guestPack_=0;clear_.outerBegin(outer_,root(mem),descriptor(mem));active_=preload()&&ui_.beginOuter(outer_,0x27f774u,sp,ra,ram(mem));}
 bool active()const noexcept{return active_;}
 std::optional<NativeLogoDirectPlan> directLogo(const uint8_t* mem,uint32_t pc,uint32_t caller,uint32_t object)noexcept{if(!active_||!inside_||sub_!=NativeLogoSubstate||sprites_||glyphs_||prePost_||seals_){const auto d=descriptor(mem);const auto b=ram(mem);std::fprintf(stderr,"[native-logo-direct-reject] stage=live outer=%llu active=%u inside=%u sub=%u sprites=%u glyphs=%u prePost=%u seals=%u pack=%x row=%u phase=%u root=%x cursor=%x oldTail=%x clear=%u,%u,%u,%016llx\n",(unsigned long long)outer_,unsigned(active_),unsigned(inside_),unsigned(sub_),sprites_,glyphs_,prePost_,seals_,nativeHudU32(b,object+0x198),unsigned(b[object+0x16]),unsigned(b[object+0x10]),root(mem),nativeHudU32(b,0x4f9254),nativeHudU32(b,0x4f94c0),d.enabled,d.width,d.height,(unsigned long long)d.rgbaq);return {};}auto plan=ui_.directLogo(ram(mem),pc,caller,object);if(plan){sprites_=1;seals_=1;}return plan;}
 std::optional<NativeTitlePendingSource> pendingSource()const noexcept{const auto outer=clear_.pendingCandidate();if(!outer||!guestPack_||!(clear_.traceFlags()&1u))return {};return NativeTitlePendingSource{outer,clear_.generation(),clear_.cycle(),clear_.root(),guestPack_};}
 void titleEnter(const uint8_t* mem,uint32_t object,uint32_t ra,uint32_t sp)noexcept{if(!active_)return;const auto b=ram(mem);if(!nativeHudRange(object,0x1d,b.size())||object!=NativeTitleObject){ui_.unsupported();return;}sub_=b[object+0x10]==0?NativeLogoSubstate:b[object+0x1c];if(nativeHudRange(object+0x198,4,b.size()))guestPack_=nativeHudU32(b,object+0x198);observeState_=nativeMenuSolidTraceEnabled()&&(sub_==3||sub_==4||sub_==5||sub_==10||sub_==11)&&!observedState_[sub_];if(sub_!=NativeLogoSubstate&&sub_!=0&&sub_!=1&&sub_!=2&&sub_!=3&&sub_!=4&&sub_!=5&&sub_!=6&&sub_!=10&&sub_!=11){if(!unsupportedReported_[sub_]){unsupportedReported_[sub_]=true;std::fprintf(stderr,"[native-title-live] unsupported_substate=%u outer=%llu object=%x ra=%x sp=%x\n",unsigned(sub_),(unsigned long long)outer_,object,ra,sp);}ui_.unsupported();return;}inside_=ui_.titleEnter(0x2e4f00u,object,ra,sp,b);if(inside_&&nativeHudRange(object+0x198,4,b.size()))guestPack_=nativeHudU32(b,object+0x198);}
 void titleLeave(uint32_t sp,uint32_t ra)noexcept{if(active_){if(!inside_)ui_.unsupported();else ui_.titleLeave(0x2e4f54u,sp,ra);inside_=false;}}
 void cardEnter(const uint8_t* mem,uint32_t object,uint32_t sp,uint32_t ra)noexcept{if(!active_||object!=NativeModalMemoryCardObject)return;const auto b=ram(mem);if(!nativeHudRange(object,0x158,b.size()))return;
  // fn2ee190: action==5 branches at 2ee1c8 directly to register restore
  // 2eeba8, executing no graphical source calls. It is not a modal owner.
  if(nativeHudU32(b,object+0x154)==5u){static unsigned n=0;if(n++<4)std::fprintf(stderr,"[native-title-card-idle] outer=%llu phase=%u state=%u action=5\n",(unsigned long long)outer_,unsigned(b[NativeModalTitleObject+0x10]),unsigned(b[NativeModalTitleObject+0x1c]));return;}
  const bool ok=ui_.cardEnter(b,object,sp,ra);if(ok&&!guestPack_)guestPack_=nativeHudU32(b,NativeModalTitleObject+0x198);}
 void cardLeave(uint32_t sp,uint32_t ra)noexcept{if(active_&&ui_.modalActive())ui_.cardLeave(sp,ra);}
 void cardTextEnd(const uint8_t* mem,uint32_t sp)noexcept{if(active_&&ui_.modalActive())ui_.cardTextEnd(ram(mem),sp);}
 void cardDim(const uint8_t* mem,std::span<const uint32_t,32> gpr)noexcept{if(active_&&ui_.modalActive())ui_.cardDim(ram(mem),gpr);}
 void cardFooter(uint32_t address)noexcept{if(active_&&ui_.modalActive())ui_.modalSeal(0x2afb70u,0x2b00ccu,address);}
 void modalEnter(const uint8_t* mem,uint32_t object,uint32_t sp,uint32_t ra)noexcept{const auto b=ram(mem);static unsigned n=0;if(n++<16)std::fprintf(stderr,"[native-title-modal-entry] outer=%llu active=%u object=%x ra=%x sp=%x phase=%u state=%u clear=%u,%u,%u rgbaq=%llx\n",(unsigned long long)outer_,unsigned(active_),object,ra,sp,unsigned(b[NativeModalTitleObject+0x10]),unsigned(b[NativeModalTitleObject+0x1c]),descriptor(mem).enabled,descriptor(mem).width,descriptor(mem).height,(unsigned long long)descriptor(mem).rgbaq);if(!active_||!nativeModalCaller(ra))return;const bool ok=ui_.modalEnter(b,object,sp,ra);if(ok&&!guestPack_)guestPack_=nativeHudU32(b,NativeModalTitleObject+0x198); }
 void modalLeave(uint32_t sp,uint32_t ra)noexcept{if(active_&&ui_.modalActive())ui_.modalLeave(sp,ra);}
 void modalSolid(const uint8_t* mem,uint32_t object,uint32_t arg2,uint32_t link)noexcept{if(active_&&ui_.modalActive())ui_.modalSolid(ram(mem),object,arg2,link);}
 void modalFooter(uint32_t address)noexcept{if(active_&&ui_.modalActive())ui_.modalSeal(0x2dcea4u,0x2dd3fcu,address);}
 bool sprite(const uint8_t* mem,uint32_t pc,std::span<const uint32_t,32> gpr,float angle,float scale)noexcept{if(!active_)return false;if(ui_.modalActive()){ui_.modalSprite(pc,ram(mem),gpr);return false;}if(observeState_){observe('S',pc,gpr[31]);NativeHudRectArgs a{};NativeHudAlternateArgs alt{};NativeHudTexture t{};uint64_t id{};auto b=ram(mem);auto word=[&](uint32_t p,uint32_t& v){if(!nativeHudRange(p,4,b.size()))return false;v=nativeHudU32(b,p);return true;};bool ok=pc==0x2c04c8u?(captureNativeHudAlternateArgs(pc,gpr,word,angle,scale,alt)&&(a=alt.rect,true)):captureNativeHudRectArgs(gpr,word,a);ok=ok&&readNativeHudGuestTexture(b,a.zimAddress,t)&&nativeHudContentIdentity(b,t,id);std::fprintf(stderr,"[native-confirm-sprite] outer=%llu sub=%u ordinal=%u pc=%x caller=%x descriptor=%x zim=%x valid=%u identity=%llx dst=%d,%d,%d,%d src=%d,%d,%d,%d rgba=%u,%u,%u,%u depth=%x solids=%llu\n",(unsigned long long)outer_,unsigned(sub_),sprites_,pc,gpr[31],gpr[4],a.zimAddress,unsigned(ok),(unsigned long long)id,a.x,a.y,a.w,a.h,a.sx,a.sy,a.sw,a.sh,a.red,a.green,a.blue,a.alpha,a.depth,(unsigned long long)nativeMenuSolidFrameId);}if(!inside_)++prePost_;++sprites_;const bool accepted=ui_.sprite(pc,ram(mem),gpr,angle,scale);return accepted&&inside_;}
 bool glyph(const uint8_t* mem,std::span<const uint32_t,32> gpr)noexcept{if(!active_)return false;if(ui_.modalActive()){ui_.modalGlyph(ram(mem),gpr);return false;}if(observeState_){observe('G',0x2a6708,gpr[31]);NativeHudGlyphTraceData d{};bool ok=decodeNativeHudGlyphTrace(ram(mem),gpr,d);const uint32_t words[]{gpr[31],uint32_t(d.packedIndex),uint32_t(d.destinationX16),uint32_t(d.destinationY16),uint32_t(d.destinationSize),d.depth,d.code,uint32_t(d.sentinel)};for(auto w:words)glyphHash_=(glyphHash_^w)*1099511628211ull;if(glyphs_<12)std::fprintf(stderr,"[native-confirm-glyph] outer=%llu sub=%u ordinal=%u caller=%x valid=%u index=%d code=%x xy=%d,%d size=%d depth=%x sentinel=%u\n",(unsigned long long)outer_,unsigned(sub_),glyphs_,gpr[31],unsigned(ok),d.packedIndex,d.code,d.destinationX16,d.destinationY16,d.destinationSize,d.depth,unsigned(d.sentinel));}if(!inside_)++prePost_;++glyphs_;const bool accepted=ui_.glyph(ram(mem),gpr);return accepted&&inside_;}
 void seal(uint32_t producer,uint32_t pc,uint32_t address)noexcept{if(active_){if(ui_.modalActive()){ui_.modalSeal(producer,pc,address);return;}if(observeState_)observe('T',pc,producer);if(!inside_)++prePost_;++seals_;ui_.seal(producer,pc,address);}}
 void outerEnd(const uint8_t* mem,uint32_t sp,uint32_t ra)noexcept{if(!thread())return;
  const bool noTransitionSolids=solidFrame_&&nativeMenuLastSolids&&nativeMenuLastSolids->valid&&nativeMenuLastSolids->frame==solidFrame_&&nativeMenuLastSolids->solids.empty();
  const bool transition=noTransitionSolids&&sprites_==8&&((glyphs_==291&&(sub_==3||sub_==4))||(glyphs_==295&&sub_==5));
  const bool logo=active_&&!inside_&&!prePost_&&sub_==NativeLogoSubstate&&sprites_==1&&!glyphs_&&seals_==1;
  const bool modalOnly=active_&&!inside_&&!prePost_&&!ui_.titleSeen()&&ui_.modalSeen()&&!ui_.modalBad()&&!sprites_&&!glyphs_&&!seals_;
  const auto pressMode=ui_.pressMode();
  const bool load=nativeTitleOptionLayout(sub_)&&sprites_==8&&nativeTitleSupportedPressMode(sub_,pressMode)&&glyphs_==nativeTitleLoadGlyphAttempts(pressMode);
  const bool known=modalOnly||logo||(active_&&!inside_&&!prePost_&&seals_==18&&((sprites_==6&&glyphs_==291&&(sub_==0||sub_==1||sub_==2))||load||transition));
  if(observeState_&&(sprites_||glyphs_||seals_)){observedState_[sub_]=true;std::fprintf(stderr,"[native-confirm-state] outer=%llu sub=%u sprites=%u glyphs=%u seals=%u outside=%u glyph_hash=%llx events=%zu root=%x pack=%x\n",(unsigned long long)outer_,unsigned(sub_),sprites_,glyphs_,seals_,prePost_,(unsigned long long)glyphHash_,observationCount_,root(mem),guestPack_);for(size_t i=0;i<observationCount_;++i){const auto& e=observations_[i];if(e.kind!='G')std::fprintf(stderr,"[native-confirm-order] outer=%llu ordinal=%zu kind=%c pc=%x caller=%x solid_serial=%llu\n",(unsigned long long)outer_,i,e.kind,e.pc,e.caller,(unsigned long long)e.solidOrdinal);}}
  if(sawLoad_&&active_&&sub_==6&&prePost_){static unsigned samples=0;if(samples++<2){std::fprintf(stderr,"[native-confirm-observe] outer=%llu sprites=%u glyphs=%u seals=%u outside=%u events=%zu root=%x pack=%x\n",(unsigned long long)outer_,sprites_,glyphs_,seals_,prePost_,observationCount_,root(mem),guestPack_);for(size_t i=0;i<observationCount_;++i){const auto& e=observations_[i];if(e.kind!='G'||i<24)std::fprintf(stderr,"[native-confirm-observe-event] outer=%llu ordinal=%zu kind=%c pc=%x caller=%x\n",(unsigned long long)outer_,i,e.kind,e.pc,e.caller);}}}
  if(active_&&sub_==6&&!known){static unsigned samples=0;if(samples++<8)std::fprintf(stderr,"[native-title-live] load_gate_reject outer=%llu inside=%u prePost=%u seals=%u sprites=%u glyphs=%u\n",(unsigned long long)outer_,unsigned(inside_),prePost_,seals_,sprites_,glyphs_);}
  if(nativeMenuLastSolids&&nativeMenuLastSolids->valid&&!nativeMenuLastSolids->solids.empty()&&nativeMenuLastSolids->solids.front().caller==0x2ef50cu){static unsigned n=0;if(n++<16)std::fprintf(stderr,"[native-title-modal-gate] outer=%llu active=%u title=%u modal=%u bad=%u known=%u modalOnly=%u sub=%u sprites=%u glyphs=%u seals=%u outside=%u\n",(unsigned long long)outer_,unsigned(active_),unsigned(ui_.titleSeen()),unsigned(ui_.modalSeen()),unsigned(ui_.modalBad()),unsigned(known),unsigned(modalOnly),unsigned(sub_),sprites_,glyphs_,seals_,prePost_);}
  const bool staged=active_&&ui_.endOuter(0x27f7f4u,sp,ra,ram(mem),sprites_,glyphs_,known);active_=inside_=false;clear_.outerEnd(outer_,outer_,root(mem),descriptor(mem),staged);if(known&&!staged){const auto n=++rejected_;if(n<=4||n%120==0)std::fprintf(stderr,"[native-title-live] rejected_known=%llu outer=%llu sub=%u modalOnly=%u sprites=%u glyphs=%u seals=%u outside=%u\n",(unsigned long long)n,(unsigned long long)outer_,unsigned(sub_),unsigned(modalOnly),sprites_,glyphs_,seals_,prePost_);}}
};
inline thread_local NativeTitleLiveCapture nativeTitleLiveCapture;
} // namespace drakengard

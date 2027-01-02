#pragma once
#include "hard_native_failure.h"
#include "native_quality_source.h"
// Original loading producer 1a3858, source flag/counter and live glyphs.
// This native publication owns visibility during actual loading; it never
// recreates a string from memory or reuses the previous level image.
#include "native_story_menu_live.h"
#include "native_hud_glyph_live.h"
#include "native_loading_text_direct.h"
#include "native_boot_range_ledger.h"
#include <atomic>
namespace drakengard {
inline constexpr uint32_t NativeLoadingSource=0x1a3858u,NativeLoadingObject=0x570628u,NativeLoadingRefresh=0x3ad330u,NativeLoadingText=0x4f90c0u,NativeLoadingFontDescriptor=0x4f9218u;
inline bool nativeLoadingEnabled()noexcept{return nativeRenderMode()==NativeRenderMode::Exclusive;}
// Exact object 570628 is initialized/reset to zero and activated to one.
// The neighboring 570630 object receives -1 via 13ea60, not this flag.
inline bool nativeLoadingFlag(uint32_t f)noexcept{return f==1u;}
inline bool nativeLoadingOwnership(uint32_t flag,bool current,bool actualSource)noexcept{return nativeLoadingFlag(flag)&&(current||actualSource);}
inline bool nativeLoadingCaller(uint32_t r)noexcept{return r==0x141a70u||r==0x21080cu;}
inline bool nativeLoadingTextPointer(std::span<const uint8_t> ram,uint32_t ptr,bool blinking)noexcept{
 if(blinking)return ptr==0x570608u&&nativeHudRange(ptr,1,ram.size());if(!nativeHudRange(0x4110f0u,24,ram.size())||!nativeHudRange(ptr,1,ram.size()))return false;for(unsigned i=0;i<6;++i)if(nativeHudU32(ram,0x4110f0u+i*4u)==ptr)return true;return false;
}
struct NativeLoadingSourceState{uint32_t flag{},counter{},refresh{};bool visible{};uint32_t expectedTextCalls{};};
inline bool readNativeLoadingState(std::span<const uint8_t> ram,NativeLoadingSourceState& out)noexcept{
 if(!nativeHudRange(NativeLoadingObject,8,ram.size())||!nativeHudRange(NativeLoadingRefresh,4,ram.size()))return false;const uint32_t f=nativeHudU32(ram,NativeLoadingObject),c=nativeHudU32(ram,NativeLoadingObject+4),refresh=nativeHudU32(ram,NativeLoadingRefresh);if(!nativeLoadingFlag(f)||!refresh||refresh>240||c==UINT32_MAX)return false;const bool visible=uint64_t(c)+1>uint64_t(refresh)*2;out={f,c,refresh,visible,visible?1u+unsigned(((c+1)&16u)!=0):0u};return true;
}
// Owner bit and transition epoch share one atomic word: a reader never
// observes a new owner with an old epoch, or an on/off transition as unchanged.
inline std::atomic<uint64_t> nativeLoadingOwnerStamp{};
inline uint64_t nativeLoadingScopeStamp()noexcept{return nativeLoadingOwnerStamp.load(std::memory_order_acquire);}
inline bool nativeLoadingSetOwner(bool on)noexcept{
    auto old=nativeLoadingScopeStamp();
    for(;;){const bool previous=(old&1u)!=0;if(previous==on)return previous;
        const auto next=((old&~uint64_t(1))+2u)|uint64_t(on);
        if(nativeLoadingOwnerStamp.compare_exchange_weak(old,next,std::memory_order_acq_rel,std::memory_order_acquire))return previous;}
}
inline NativeStoryMenuMailbox nativeLoadingMailbox;
inline bool nativeLoadingOwnsPresent()noexcept{return nativeLoadingEnabled()&&(nativeLoadingScopeStamp()&1u);}
class NativeLoadingCapture {
 NativeTitleClearCorrelation clear_{true};NativeHudGlyphLiveBridge glyphs_;NativeHudBuiltinFont font_;bool tried_{},loaded_{};uint64_t serial_{},active_{},pendingId_{};uint32_t sp_{},ra_{},innerSp_{},innerRa_{},textCalls_{},glyphAttempts_{};bool seen_{},inside_{},returned_{},bad_{};NativeLoadingSourceState source_{};NativeTitleClearDescriptor clearStart_{};std::shared_ptr<NativeStoryMenuFrame> pending_;
 static std::span<const uint8_t> bytes(const uint8_t* mem)noexcept{return mem?std::span<const uint8_t>(mem,0x2000000):std::span<const uint8_t>{};}
 static uint32_t root(const uint8_t* mem)noexcept{return mem?nativeHudU32(bytes(mem),0x4f9250):0;}
 static NativeTitleClearDescriptor descriptor(const uint8_t* mem)noexcept{if(!mem)return {};auto b=bytes(mem);return {nativeHudU32(b,0x4f57d0+0xfe8),nativeHudU32(b,0x4f57d0+0x1040),nativeHudU32(b,0x4f57d0+0x1044),nativeHudU64(b,0x4f57d0+0xff8)};}
 bool preload(){if(tried_)return loaded_;tried_=true;const auto* path=std::getenv("DRAKENGARD_NATIVE_FIELD_BOOT_ELF");if(!path||!*path)return false;std::ifstream f(std::filesystem::path(path),std::ios::binary|std::ios::ate);const auto n=f.tellg();if(!f||n<=0||uint64_t(n)>64u*1024u*1024u)return false;std::vector<uint8_t> b(static_cast<size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);loaded_=f&&importNativeHudBuiltinFont(b,font_);return loaded_;}
 void reject(const char* stage)noexcept{if(!bad_){static unsigned reports=0;if(reports++<20)std::fprintf(stderr,"[native-loading-reject] frame=%llu stage=%s seen=%u inside=%u calls=%u glyphs=%u\n",(unsigned long long)active_,stage,unsigned(seen_),unsigned(inside_),textCalls_,glyphAttempts_);}bad_=true;}
 void updateOwner(const uint8_t* mem,bool actualSource=false)noexcept{const bool on=nativeLoadingEnabled()&&mem&&nativeLoadingOwnership(nativeHudU32(bytes(mem),NativeLoadingObject),(nativeLoadingScopeStamp()&1u)!=0,actualSource);const bool prior=nativeLoadingSetOwner(on);if(nativeQualityDirectory()){if(on){NativeLoadingSourceState q{};if(readNativeLoadingState(bytes(mem),q))nativeQualityNoteSource(3,q.flag,unsigned(q.visible),q.counter,serial_);}else if(prior)nativeQualityNoteSource(0,0,0,0);}if(prior!=on){nativeLoadingMailbox.set({});std::fprintf(stderr,"[native-loading-owner] active=%u frame=%llu flag=%x counter=%u\n",unsigned(on),(unsigned long long)serial_,mem?nativeHudU32(bytes(mem),NativeLoadingObject):0,mem?nativeHudU32(bytes(mem),NativeLoadingObject+4):0);}}
public:
 void rootWrite(const uint8_t* mem,uint32_t pc)noexcept{if(nativeLoadingEnabled())clear_.rootWrite(pc,root(mem));}
 void dirty()noexcept{if(nativeLoadingEnabled())clear_.invalidateRebuild();}
 void rebuild(const uint8_t* mem,uint64_t q,uint32_t end)noexcept{if(nativeLoadingEnabled())clear_.rebuild(descriptor(mem),q,end);}
 void attach(const uint8_t* mem)noexcept{if(nativeLoadingEnabled())clear_.attach(root(mem),descriptor(mem));}
 void displayBegin(const uint8_t* mem,uint32_t sp,uint32_t ra)noexcept{if(nativeLoadingEnabled())clear_.displayBegin(sp,ra,root(mem));}
 bool bootEnvPending(uint32_t root)const noexcept{return nativeLoadingOwnsPresent()&&root&&clear_.root()==root&&(clear_.traceFlags()&1u)&&pending_&&pending_->ordered&&pendingId_&&pendingId_==clear_.pendingCandidate()&&pending_->frame==pendingId_;}
 void displayEnd(const uint8_t* mem,uint32_t sp,uint32_t ra)noexcept{if(!nativeLoadingEnabled())return;try{updateOwner(mem);const auto proof=clear_.displayEnd(sp,ra,root(mem));if(nativeLoadingOwnsPresent()&&proof&&pending_&&pendingId_==proof.candidate&&pending_->frame==proof.outer){auto boot=nativeBootEnvCurrentCommandForDisplayEnd(sp,ra,root(mem));if(nativeBootTextJointRequested()&&nativeBootEnvDisplayClaimActive()&&(!boot||boot->drawableScope!=NativeBootTextScope::LoadingOnly)){pending_.reset();pendingId_=0;nativeLoadingMailbox.set({});hardNativeMarkFatal("boot-text-joint-loading-claim-conflict");return;}if((nativeBootEnvDisplayClaimActive()&&!boot)||(boot&&(!nativeBootEnvClearMatches(*boot,proof.descriptor)||pending_->clear!=boot->plan.clearRgba||!nativeBootEnvDisplayDisposition.mark(*boot,NativeBootEnvDrawable::Loading)))){pending_.reset();pendingId_=0;nativeLoadingMailbox.set({});if(nativeBootTextJointRequested()&&nativeBootEnvDisplayClaimActive())hardNativeMarkFatal("boot-text-joint-loading-publication-reject");return;}pending_->bootEnv=boot;pending_->cycle=proof.cycle;pending_->at=std::chrono::steady_clock::now();auto f=std::shared_ptr<const NativeStoryMenuFrame>(std::move(pending_));pendingId_=0;nativeLoadingMailbox.set(std::move(f));}else{pending_.reset();pendingId_=0;nativeLoadingMailbox.set({});}}catch(...){pending_.reset();pendingId_=0;nativeLoadingMailbox.set({});}}
 void begin(const uint8_t* mem,uint32_t sp,uint32_t ra)noexcept{if(!nativeLoadingEnabled())return;if(active_)glyphs_.abort(active_);active_=++serial_;sp_=sp;ra_=ra;clearStart_=descriptor(mem);clear_.outerBegin(active_,root(mem),clearStart_);pending_.reset();pendingId_=0;seen_=inside_=returned_=bad_=false;innerSp_=innerRa_=textCalls_=glyphAttempts_=0;source_={};updateOwner(mem);}
 bool active()const noexcept{return active_&&inside_&&!bad_;}
 void enter(const uint8_t* mem,uint32_t object,uint32_t sp,uint32_t ra)noexcept{if(!nativeLoadingEnabled()||object!=NativeLoadingObject||!nativeLoadingCaller(ra))return;updateOwner(mem,true);if(!nativeLoadingOwnsPresent())return;if(!active_||ra_!=0x2793b0u)return;const bool clearValid=nativeLoadingClearDescriptorValid(clearStart_);const bool stackValid=sp_>=0x20u&&sp<=sp_-0x20u&&!(sp&15u);const bool stateValid=readNativeLoadingState(bytes(mem),source_);if(seen_||!clearValid||!stackValid||!stateValid){static unsigned details{};if(details++<20)std::fprintf(stderr,"[native-loading-entry-detail] frame=%llu source_ra=%x outer_ra=%x outer_sp=%x source_sp=%x clear=%u,%u,%u rgbaq=%016llx refresh=%u flag=%u counter=%u clear_valid=%u stack_valid=%u state_valid=%u\n",(unsigned long long)active_,ra,ra_,sp_,sp,clearStart_.enabled,clearStart_.width,clearStart_.height,(unsigned long long)clearStart_.rgbaq,nativeHudU32(bytes(mem),NativeLoadingRefresh),nativeHudU32(bytes(mem),NativeLoadingObject),nativeHudU32(bytes(mem),NativeLoadingObject+4),unsigned(clearValid),unsigned(stackValid),unsigned(stateValid));reject("entry");return;}try{if(!preload()||!glyphs_.begin(active_)){reject("font");return;}seen_=inside_=true;innerSp_=sp;innerRa_=ra;if(nativeBootRangeLedgerEnabled())nativeBootRangeLedger().loadingEntry(mem,active_,sp,ra,source_.counter,source_.expectedTextCalls,source_.visible);}catch(...){reject("preload");}}
 void text(const uint8_t* mem,uint32_t descriptorObject,uint32_t ptr,uint32_t caller)noexcept{if(!active())return;const bool blink=caller==0x1a3950u;if(descriptorObject!=NativeLoadingText||(!blink&&caller!=0x1a3930u)||!source_.visible||textCalls_>=source_.expectedTextCalls||blink!=(textCalls_==1)||!nativeLoadingTextPointer(bytes(mem),ptr,blink)){reject("localized-source");return;}++textCalls_;}
 bool directFormatted(const uint8_t* mem,uint32_t descriptorObject,uint32_t formatted,uint32_t caller,uint32_t& x,uint32_t& y)noexcept{
  if(!active()||!textCalls_||descriptorObject!=NativeLoadingText||caller!=(textCalls_==1?0x1a3930u:0x1a3950u))return false;
  const auto plan=prepareNativeLoadingFormattedText(bytes(mem),descriptorObject,formatted);if(!plan||plan->glyphs.size()>128-glyphAttempts_){reject("direct-text-layout");return false;}
  for(const auto& g:plan->glyphs){if(!glyphs_.add(active_,0,true,g.source,0x2a6c7cu,g.blockHash)){reject("direct-text-font");return false;}++glyphAttempts_;}
  x=plan->cursorX;y=plan->cursorY;if(nativeBootRangeLedgerEnabled())nativeBootRangeLedger().loadingCut(mem,active_,caller,formatted,uint32_t(plan->glyphs.size()));static unsigned reports{};if(reports<8||(reports%120)==0)std::fprintf(stderr,"[native-loading-text-direct] frame=%llu source=2a47dc caller=%x glyphs=%zu cursor=%d,%d legacy_packets=0\n",(unsigned long long)active_,caller,plan->glyphs.size(),int32_t(x),int32_t(y));++reports;return true;
 }
 void glyph(const uint8_t* mem,std::span<const uint32_t,32> gpr)noexcept{if(!active())return;if(!textCalls_||gpr[31]!=0x2a6c7cu||gpr[4]!=NativeLoadingFontDescriptor||gpr[8]!=0xffffu||glyphAttempts_>=128||!glyphs_.capture(active_,0,bytes(mem),gpr)){reject("glyph-source");return;}++glyphAttempts_;}
 void leave(const uint8_t* mem,uint32_t sp,uint32_t ra)noexcept{if(!inside_)return;inside_=false;returned_=true;if(ra!=innerRa_||uint64_t(sp)+0x30!=innerSp_||nativeHudU32(bytes(mem),NativeLoadingObject+4)!=source_.counter+1||textCalls_!=source_.expectedTextCalls||(source_.visible?!glyphAttempts_:glyphAttempts_!=0))reject("return-coverage");if(nativeBootRangeLedgerEnabled())nativeBootRangeLedger().loadingReturn(mem,active_,sp,ra,uint32_t(glyphAttempts_),!bad_);}
 void end(const uint8_t* mem,uint32_t sp,uint32_t ra)noexcept{if(!active_)return;updateOwner(mem);const auto id=active_;active_=0;const auto desc=descriptor(mem);bool matched=seen_&&!inside_&&returned_&&!bad_&&nativeLoadingOwnsPresent()&&sp_==sp+0x20u&&ra_==ra&&desc==clearStart_;
  try{if(matched&&glyphs_.end(id,0,true)){auto g=glyphs_.latest();NativeHudSceneFrame empty{id,{}};std::shared_ptr<const NativeHudSceneFrame> ordered;if(!g||!mergeNativeHudGlyphs(empty,font_,*g,ordered)||(source_.visible&&ordered->draws.empty()))matched=false;else{auto f=std::make_shared<NativeStoryMenuFrame>();f->frame=id;f->producer=NativeLoadingSource;f->state=source_.flag;f->mode=unsigned(source_.visible);f->clear={uint8_t(desc.rgbaq),uint8_t(desc.rgbaq>>8),uint8_t(desc.rgbaq>>16),uint8_t(desc.rgbaq>>24)};f->ordered=std::move(ordered);f->glyphs=uint32_t(f->ordered->draws.size());pending_=std::move(f);pendingId_=id;}}else{matched=false;glyphs_.abort(id);}}catch(...){matched=false;glyphs_.abort(id);}const bool sourceClosed=clear_.outerEnd(id,id,root(mem),desc,matched);if(nativeBootRangeLedgerEnabled())nativeBootRangeLedger().loadingClosed(mem,id,sourceClosed&&matched);if(!sourceClosed){pending_.reset();pendingId_=0;}}
};
inline thread_local NativeLoadingCapture nativeLoadingCapture;
} // namespace drakengard

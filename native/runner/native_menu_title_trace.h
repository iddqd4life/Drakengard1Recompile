#pragma once
// Private, bounded diagnostics only. No UI publication, host rendering, or GS
// command/VRAM data ingestion. The logger can establish actual source order.
#include "native_hud_trace.h"
#include "native_title_clear_correlation.h"
#include "native_title_live_capture.h"
#include "native_story_menu_live.h"
#include "native_quality_source.h"
#include "native_pause_source.h"
#include "native_pause_menu_source.h"
#include "native_loading_live.h"
#include "native_title_source_trace.h"
#include "native_hud_glyph_guest.h"
#include "native_glyph_direct.h"
#include "native_sprite_direct.h"
#include <array>
#include <atomic>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
namespace drakengard {
inline bool nativeMenuTitleTraceEnabled()noexcept{static const bool on=[](){auto* v=std::getenv("DRAKENGARD_NATIVE_MENU_TITLE_TRACE");return v&&v[0]=='1'&&v[1]=='\0';}();return on;}
inline std::atomic<uint64_t> nativeMenuTraceSequence{};
struct NativeMenuTitleTraceState {
 uint64_t outer{},outerCount{},titleCount{},candidate{},sampled{},seqBegin{};
 uint32_t outerEntrySp{},outerEntryRa{},titlePack{},titleTable{},titleRows{},preSprites{},preGlyphs{},sprites{},glyphs{},sentinels{},seals{},foreign{},invalid{};
 bool title{},selected{};
};
inline thread_local NativeMenuTitleTraceState nativeMenuTitleState;
inline uint64_t nativeMenuSeq()noexcept{return ++nativeMenuTraceSequence;}
inline thread_local NativeTitleClearCorrelation nativeMenuClearCorrelation;
inline thread_local uint64_t nativeMenuCorrelationProbe{};
inline uint32_t nativeMenuCorrelationRoot(const uint8_t* mem)noexcept{uint32_t r{};if(mem)std::memcpy(&r,mem+0x4f9250,4);return r;}
inline NativeTitleClearDescriptor nativeMenuCorrelationDescriptor(const uint8_t* mem)noexcept{NativeTitleClearDescriptor d;if(!mem)return d;std::memcpy(&d.enabled,mem+0x4f57d0+0xfe8,4);std::memcpy(&d.width,mem+0x4f57d0+0x1040,4);std::memcpy(&d.height,mem+0x4f57d0+0x1044,4);std::memcpy(&d.rgbaq,mem+0x4f57d0+0xff8,8);return d;}
inline void traceNativeMenuCorrelationStage(const char* stage,const uint8_t* mem,uint32_t pc,uint32_t sp=0,uint32_t ra=0)noexcept{if(!nativeMenuCorrelationProbe)return;const auto& c=nativeMenuClearCorrelation;const auto d=nativeMenuCorrelationDescriptor(mem);std::fprintf(stderr,"[native-menu-clear-path] seq=%llu candidate=%llu stage=%s pc=%x generation=%llu cycle=%llu version=%llu root=%x read_root=%x flags=%x pending=%llu sp=%x ra=%x enabled=%u rgbaq=%016llx width=%u height=%u\n",(unsigned long long)nativeMenuSeq(),(unsigned long long)nativeMenuCorrelationProbe,stage,pc,(unsigned long long)c.generation(),(unsigned long long)c.cycle(),(unsigned long long)c.version(),c.root(),nativeMenuCorrelationRoot(mem),c.traceFlags(),(unsigned long long)c.pendingCandidate(),sp,ra,d.enabled,(unsigned long long)d.rgbaq,d.width,d.height);}
inline void traceNativeMenuCorrelationRoot(const uint8_t* mem,uint32_t pc)noexcept{nativePauseMenuSource.rootWrite(mem,pc);nativeLoadingCapture.rootWrite(mem,pc);nativeStoryMenuCapture.rootWrite(mem,pc);if(nativeTitlePreviewEnabled()){traceNativeTitleSourceRootWrite(mem);nativeTitleLiveCapture.rootWrite(mem,pc);}if(nativeMenuTitleTraceEnabled()){traceNativeMenuCorrelationStage("root_write_before",mem,pc);nativeMenuClearCorrelation.rootWrite(pc,nativeMenuCorrelationRoot(mem));traceNativeMenuCorrelationStage("root_write_after",mem,pc);nativeMenuCorrelationProbe=0;}}
inline void traceNativeMenuDisplayBegin(const uint8_t* mem,uint32_t sp,uint32_t ra,uint32_t object)noexcept{nativeLoadingCapture.displayBegin(mem,sp,ra);nativeStoryMenuCapture.displayBegin(mem,sp,ra);if(nativeTitlePreviewEnabled()){nativeTitleLiveCapture.displayBegin(mem,sp,ra,object);traceNativeTitleSourceDisplayBegin(mem,object,ra);}if(nativeMenuTitleTraceEnabled()){traceNativeMenuCorrelationStage("display_before",mem,0x127428,sp,ra);nativeMenuClearCorrelation.displayBegin(sp,ra,nativeMenuCorrelationRoot(mem));traceNativeMenuCorrelationStage("display_after",mem,0x127428,sp,ra);}}
inline void traceNativeMenuDisplayEnd(const uint8_t* mem,uint32_t sp,uint32_t ra)noexcept{nativeLoadingCapture.displayEnd(mem,sp,ra);nativeStoryMenuCapture.displayEnd(mem,sp,ra);if(nativeTitlePreviewEnabled()){nativeTitleLiveCapture.displayEnd(mem,sp,ra);traceNativeTitleSourceDisplayCommit();}if(!nativeMenuTitleTraceEnabled())return;traceNativeMenuCorrelationStage("return_before",mem,0x1274c0,sp,ra);const auto p=nativeMenuClearCorrelation.displayEnd(sp,ra,nativeMenuCorrelationRoot(mem));traceNativeMenuCorrelationStage("return_after",mem,0x1274c0,sp,ra);if(p)std::fprintf(stderr,"[native-menu-clear-correlation] seq=%llu candidate=%llu outer=%llu generation=%llu cycle=%llu version=%llu root=%x entry=127428 return=1274c0 ra=%x manager=4f57d0 rebuild=28ba40 attach=28c004 enabled=%u rgbaq=%016llx width=%u height=%u\n",(unsigned long long)nativeMenuSeq(),(unsigned long long)p.candidate,(unsigned long long)p.outer,(unsigned long long)p.generation,(unsigned long long)p.cycle,(unsigned long long)p.version,p.root,p.entryRa,p.descriptor.enabled,(unsigned long long)p.descriptor.rgbaq,p.descriptor.width,p.descriptor.height);}
inline void nativeMenuOuterBegin(const uint8_t* mem,uint32_t sp,uint32_t ra)noexcept{
 nativeLoadingCapture.begin(mem,sp,ra);nativeStoryMenuCapture.begin(mem,sp,ra);
 if(nativeTitlePreviewEnabled())nativeTitleLiveCapture.outerBegin(mem,sp,ra);
 if(!nativeMenuTitleTraceEnabled())return;auto& s=nativeMenuTitleState;
 if(s.outer&&s.selected)std::fprintf(stderr,"[native-menu-title] outer=%llu incomplete=1 reason=overlap\n",(unsigned long long)s.outer);
 s.outer=++s.outerCount;s.outerEntrySp=sp;s.outerEntryRa=ra;s.preSprites=s.preGlyphs=0;s.title=s.selected=false;s.candidate=0;
 traceNativeMenuCorrelationStage("outer_overlap",mem,0x27f774,sp,ra);nativeMenuCorrelationProbe=0;nativeMenuClearCorrelation.outerBegin(s.outer,nativeMenuCorrelationRoot(mem),nativeMenuCorrelationDescriptor(mem));
}
inline void nativeMenuOuterEnd(const uint8_t* mem,uint32_t sp,uint32_t ra)noexcept{
 nativeLoadingCapture.end(mem,sp,ra);nativeStoryMenuCapture.end(mem,sp,ra);
 if(nativeTitlePreviewEnabled())nativeTitleLiveCapture.outerEnd(mem,sp,ra);
 if(!nativeMenuTitleTraceEnabled())return;auto& s=nativeMenuTitleState;
 if(s.selected)std::fprintf(stderr,"[native-menu-title] seq=%llu outer_end=%llu candidate=%llu matched=%u pre_sprites=%u pre_glyphs=%u title_active=%u foreign=%u\n",(unsigned long long)nativeMenuSeq(),(unsigned long long)s.outer,(unsigned long long)s.candidate,unsigned(s.outer&&s.outerEntrySp==sp+0x20&&s.outerEntryRa==ra),s.preSprites,s.preGlyphs,unsigned(s.title),s.foreign);
 const bool sourceMatch=s.selected&&s.outer&&s.outerEntrySp==sp+0x20&&s.outerEntryRa==ra&&!s.title&&!s.preSprites&&!s.preGlyphs&&!s.foreign&&!s.invalid&&s.seals==18&&(s.sprites==6||s.sprites==8)&&s.glyphs>s.sentinels;
 const bool staged=nativeMenuClearCorrelation.outerEnd(s.outer,s.candidate,nativeMenuCorrelationRoot(mem),nativeMenuCorrelationDescriptor(mem),sourceMatch);
 if(staged)nativeMenuCorrelationProbe=s.candidate;
 if(s.selected)std::fprintf(stderr,"[native-menu-clear-pending] seq=%llu candidate=%llu outer=%llu generation=%llu root=%x staged=%u seals=%u\n",(unsigned long long)nativeMenuSeq(),(unsigned long long)s.candidate,(unsigned long long)s.outer,(unsigned long long)nativeMenuClearCorrelation.generation(),nativeMenuClearCorrelation.root(),unsigned(staged),s.seals);
 s.outer=0;s.selected=s.title=false;
}
inline uint32_t nativeMenuRead32(std::span<const uint8_t> ram,uint32_t p)noexcept{return nativeHudRange(p,4,ram.size())?nativeHudU32(ram,p):0;}
inline uint32_t nativeMenuRead8(std::span<const uint8_t> ram,uint32_t p)noexcept{return nativeHudRange(p,1,ram.size())?ram[p]:0;}
inline void nativeMenuTitleBegin(const uint8_t* mem,uint32_t object,uint32_t caller,uint32_t sp)noexcept{
 if(nativeQualityDirectory()&&mem&&object==0x504b40u&&caller==0x150848u)nativeQualityNoteSource(1,mem[object+0x1c],mem[object+0x1d],mem[object+0x10]);
 nativeStoryMenuCapture.title(mem,object,caller);
 if(nativeTitlePreviewEnabled())nativeTitleLiveCapture.titleEnter(mem,object,caller,sp);
 if(!nativeMenuTitleTraceEnabled()||!mem)return;auto& s=nativeMenuTitleState;const auto ram=std::span<const uint8_t>(mem,0x2000000);++s.titleCount;
 s.title=true;s.selected=false;if(object!=0x504b40u||caller!=0x150848u)return;
 if(!s.outer){static thread_local unsigned orphan=0;if(orphan++<8)std::fprintf(stderr,"[native-menu-title] seq=%llu orphan=1 caller=%x sp=%x object=%x phase=%u\n",(unsigned long long)nativeMenuSeq(),caller,sp,object,nativeMenuRead8(ram,object+0x10));return;}
 const auto phase=nativeMenuRead8(ram,object+0x10),sub=nativeMenuRead8(ram,object+0x1c);if(phase!=1||sub==17)return;
 // A bounded periodic sample catches real intro/steady title without per-frame
 // logs indefinitely. First 3 eligible states, then every 120 calls, cap16.
 static thread_local uint32_t eligible=0;++eligible;if(s.sampled>=16||(eligible>3&&eligible%120!=0))return;
 ++s.sampled;s.selected=true;s.candidate=s.titleCount;s.sprites=s.glyphs=s.sentinels=s.seals=s.foreign=s.invalid=0;s.seqBegin=nativeMenuSeq();
 s.titlePack=nativeMenuRead32(ram,object+0x198);s.titleTable=0;s.titleRows=0;
 if(s.titlePack&&nativeHudRange(s.titlePack,0x18,ram.size())){const auto rel=nativeMenuRead32(ram,s.titlePack+0x14);const uint64_t table=uint64_t(s.titlePack)+rel;if(table<=UINT32_MAX&&nativeHudRange(size_t(table),140*16,ram.size())){s.titleTable=uint32_t(table);s.titleRows=140;}}
 std::fprintf(stderr,"[native-menu-title] seq=%llu begin=%llu outer=%llu outer_ra=%x sp=%x caller=%x object=%x phase=%u sub=%u alpha20_bits=%08x alpha24_bits=%08x scale28_bits=%08x press2c=%u logo2e=%u logo30=%u row3e=%u logo_alpha17=%u pack=%x table=%x candidate_rows=%u pre_sprites=%u pre_glyphs=%u\n",
   (unsigned long long)s.seqBegin,(unsigned long long)s.candidate,(unsigned long long)s.outer,s.outerEntryRa,sp,caller,object,phase,sub,nativeMenuRead32(ram,object+0x20),nativeMenuRead32(ram,object+0x24),nativeMenuRead32(ram,object+0x28),nativeHudU16(ram,object+0x2c),nativeHudU16(ram,object+0x2e),nativeHudU16(ram,object+0x30),nativeHudU16(ram,object+0x3e),nativeMenuRead8(ram,object+0x17),s.titlePack,s.titleTable,s.titleRows,s.preSprites,s.preGlyphs);
}
inline void nativeMenuTitleEnd(uint32_t sp,uint32_t ra)noexcept{if(nativeTitlePreviewEnabled())nativeTitleLiveCapture.titleLeave(sp,ra);if(!nativeMenuTitleTraceEnabled())return;auto& s=nativeMenuTitleState;if(s.selected)std::fprintf(stderr,"[native-menu-title] seq=%llu end=%llu outer=%llu sprites=%u glyphs=%u sentinel=%u seals=%u invalid=%u complete_candidate=%u\n",(unsigned long long)nativeMenuSeq(),(unsigned long long)s.candidate,(unsigned long long)s.outer,s.sprites,s.glyphs,s.sentinels,s.seals,s.invalid,unsigned(!s.invalid));s.title=false;}
inline void nativeTitleCardEnter(const uint8_t* mem,uint32_t object,uint32_t sp,uint32_t ra)noexcept{if(nativeTitlePreviewEnabled())nativeTitleLiveCapture.cardEnter(mem,object,sp,ra);}
inline void nativeTitleCardLeave(uint32_t sp,uint32_t ra)noexcept{if(nativeTitlePreviewEnabled())nativeTitleLiveCapture.cardLeave(sp,ra);}
inline void nativeTitleCardTextEnd(const uint8_t* mem,uint32_t sp)noexcept{if(nativeTitlePreviewEnabled())nativeTitleLiveCapture.cardTextEnd(mem,sp);}
inline bool nativeTitleCardDimDirectEnabled()noexcept{static const bool on=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_TITLE_CARD_DIM_DIRECT");return v&&v[0]=='1'&&!v[1];}();return on&&hardNativeStrictEnabled()&&nativeRenderExclusive()&&nativeTitlePreviewEnabled();}
inline bool nativeTitleCardTextSourceActive()noexcept{return nativeTitleLiveCapture.cardTextSourceActive();}
inline bool nativeTitleCardTextSourceBegin(const uint8_t* m,std::span<const uint32_t,32> g,uint32_t call)noexcept{return nativeTitleCardDimDirectEnabled()&&!nativeLoadingCapture.active()&&!nativePauseCapture.active()&&!nativePauseMenuSource.active()&&!nativeStoryMenuCapture.active()&&nativeTitleLiveCapture.cardTextSourceBegin(m,g,call);}
inline bool nativeTitleCardTextSourceWrapperEnter(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{return nativeTitleLiveCapture.cardTextSourceWrapperEnter(m,g);}
inline bool nativeTitleCardTextSourceGlyphEnter(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{return nativeTitleLiveCapture.cardTextSourceGlyphEnter(m,g);}
inline bool nativeTitleCardTextSourceGlyphBodySkip(std::span<const uint32_t,32> g)noexcept{return nativeTitleLiveCapture.cardTextSourceGlyphBodySkip(g);}
inline bool nativeTitleCardTextSourceGlyphReturn(std::span<const uint32_t,32> g)noexcept{return nativeTitleLiveCapture.cardTextSourceGlyphReturn(g);}
inline bool nativeTitleCardTextSourceIteratorReturn(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{return nativeTitleLiveCapture.cardTextSourceIteratorReturn(m,g);}
inline bool nativeTitleCardTextSourceWrapperReturn(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{return nativeTitleLiveCapture.cardTextSourceWrapperReturn(m,g);}
inline bool nativeTitleCardTextSourceResume(const uint8_t* m,std::span<const uint32_t,32> g,uint32_t pc)noexcept{return nativeTitleLiveCapture.cardTextSourceResume(m,g,pc);}
inline void nativeTitleCardTextBankUpdateEnter(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{nativeTitleLiveCapture.cardTextBankUpdateEnter(m,g);}
inline void nativeTitleCardTextBankSize(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{nativeTitleLiveCapture.cardTextBankSize(m,g);}
inline void nativeTitleCardTextBankRequest(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{nativeTitleLiveCapture.cardTextBankRequest(m,g);}
inline void nativeTitleCardTextBankAccept(std::span<const uint32_t,32> g)noexcept{nativeTitleLiveCapture.cardTextBankAccept(g);}
inline void nativeTitleCardTextBankComplete(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{nativeTitleLiveCapture.cardTextBankComplete(m,g);}
inline void nativeTitleCardTextBankUpdateLeave(std::span<const uint32_t,32> g)noexcept{nativeTitleLiveCapture.cardTextBankUpdateLeave(g);}
inline bool nativeTitleCardFormatterSourceActive()noexcept{return nativeTitleLiveCapture.formatterSourceActive();}
inline bool nativeTitleCardFormatterRetainedActive()noexcept{return nativeTitleLiveCapture.formatterRetainedActive();}
inline bool nativeTitleCardFormatterRetainedTracking()noexcept{return nativeTitleLiveCapture.formatterRetainedTracking();}
inline bool nativeTitleCardFormatterSourceBegin(const uint8_t* m,std::span<const uint32_t,32> g,uint32_t call)noexcept{return nativeTitleCardDimDirectEnabled()&&!nativeLoadingCapture.active()&&!nativePauseCapture.active()&&!nativePauseMenuSource.active()&&!nativeStoryMenuCapture.active()&&nativeTitleLiveCapture.formatterSourceBegin(m,g,call);}
inline bool nativeTitleCardFormatterRetainedBegin(const uint8_t* m,std::span<const uint32_t,32> g,uint32_t call)noexcept{return nativeTitleCardDimDirectEnabled()&&!nativeLoadingCapture.active()&&!nativePauseCapture.active()&&!nativePauseMenuSource.active()&&!nativeStoryMenuCapture.active()&&nativeTitleLiveCapture.formatterRetainedBegin(m,g,call);}
inline bool nativeTitleCardFormatterSourceEnter(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{return nativeTitleLiveCapture.formatterSourceEnter(m,g);}
inline bool nativeTitleCardFormatterSourceSetup(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{return nativeTitleLiveCapture.formatterSourceSetup(m,g);}
inline bool nativeTitleCardFormatterSourceIteratorEnter(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{return nativeTitleLiveCapture.formatterSourceIteratorEnter(m,g);}
inline bool nativeTitleCardFormatterSourceIteratorReturn(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{return nativeTitleLiveCapture.formatterSourceIteratorReturn(m,g);}
inline bool nativeTitleCardFormatterSourceFooter(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{return nativeTitleLiveCapture.formatterSourceFooter(m,g);}
inline bool nativeTitleCardFormatterSourceMeasureEnter(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{return nativeTitleLiveCapture.formatterSourceMeasureEnter(m,g);}
inline bool nativeTitleCardFormatterSourceMeasureReturn(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{return nativeTitleLiveCapture.formatterSourceMeasureReturn(m,g);}
inline bool nativeTitleCardFormatterSourceReturn(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{return nativeTitleLiveCapture.formatterSourceReturn(m,g);}
inline bool nativeTitleCardFormatterSourceWrapperReturn(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{return nativeTitleLiveCapture.formatterSourceWrapperReturn(m,g);}
inline bool nativeTitleCardFormatterSourceResume(const uint8_t* m,std::span<const uint32_t,32> g,uint32_t pc)noexcept{return nativeTitleLiveCapture.formatterSourceResume(m,g,pc);}
inline bool nativeTitleCardFormatterRetainedResume(const uint8_t* m,std::span<const uint32_t,32> g,uint32_t pc)noexcept{return nativeTitleLiveCapture.formatterRetainedResume(m,g,pc);}
inline void nativeTitleCardFormatterAssetBinding(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{nativeTitleLiveCapture.formatterAssetBinding(m,g);}
inline bool nativeTitleCardDimTryDirect(const uint8_t* mem,std::span<const uint32_t,32> regs,uint32_t call)noexcept{
 if(nativeCardDimDiagnosticRequested()){static unsigned n=0;if(n++<128){std::fprintf(stderr,"[native-title-card-dim-diagnostic] stage=parent call=%x ra=%x sp=%x s7=%x requested=1 enabled=%u strict=%u exclusive=%u preview=%u loading=%u pause=%u pause_menu=%u story=%u\n",call,regs[31],regs[29],regs[23],unsigned(nativeTitleCardDimDirectEnabled()),unsigned(hardNativeStrictEnabled()),unsigned(nativeRenderExclusive()),unsigned(nativeTitlePreviewEnabled()),unsigned(nativeLoadingCapture.active()),unsigned(nativePauseCapture.active()),unsigned(nativePauseMenuSource.active()),unsigned(nativeStoryMenuCapture.active()));nativeTitleLiveCapture.directCardDimDiagnostic(mem,regs,call);}}
 const bool ok=nativeTitleCardDimDirectEnabled()&&!nativeLoadingCapture.active()&&!nativePauseCapture.active()&&!nativePauseMenuSource.active()&&!nativeStoryMenuCapture.active()&&nativeTitleLiveCapture.directCardDim(mem,regs,call);
 if(!ok&&(nativeTitleLiveCapture.cardTextSourceHasGroups()||nativeTitleLiveCapture.solidSourcePending())){hardNativeMarkFatal("card-source-native-zero-dim-settlement");return true;}return ok;
}
inline void nativeTitleCardDimDirectResume(const uint8_t* mem,uint32_t pc,uint32_t sp,uint32_t ra,uint32_t owner)noexcept{if(nativeTitleCardDimDirectEnabled())nativeTitleLiveCapture.directCardDimResume(mem,pc,sp,ra,owner);}
inline void nativeTitleCardDim(const uint8_t* mem,std::span<const uint32_t,32> regs)noexcept{nativePauseCapture.dim(mem,regs);if(nativeTitlePreviewEnabled())nativeTitleLiveCapture.cardDim(mem,regs);}
inline void nativeTitleCardFooter(uint32_t address)noexcept{if(nativeTitlePreviewEnabled())nativeTitleLiveCapture.cardFooter(address);}
inline void nativeTitleModalEnter(const uint8_t* mem,uint32_t object,uint32_t sp,uint32_t ra)noexcept{if(nativeTitlePreviewEnabled())nativeTitleLiveCapture.modalEnter(mem,object,sp,ra);}
inline void nativeTitleModalLeave(uint32_t sp,uint32_t ra)noexcept{if(nativeTitlePreviewEnabled())nativeTitleLiveCapture.modalLeave(sp,ra);}
inline bool nativeTitleSolidTryDirect(const uint8_t* mem,std::span<const uint32_t,32> g,uint64_t v0,uint64_t t7)noexcept{return nativeTitleModalSolidSourceRequested()&&nativeTitleCardDimDirectEnabled()&&!nativeLoadingCapture.active()&&!nativePauseCapture.active()&&!nativePauseMenuSource.active()&&!nativeStoryMenuCapture.active()&&nativeTitleLiveCapture.solidSourceClaim(mem,g,v0,t7);}
inline void nativeTitleSolidDirectResume(const uint8_t* mem,uint32_t pc,uint32_t sp,uint32_t ra,uint32_t owner,uint64_t v0,uint64_t s0,uint64_t s1)noexcept{if(nativeTitleModalSolidSourceRequested())nativeTitleLiveCapture.solidSourceResume(mem,pc,sp,ra,owner,v0,s0,s1);}
inline void nativeTitleSolidDirectContinuation(const uint8_t* mem,uint32_t pc,uint32_t sp,uint32_t owner,uint64_t v0,uint64_t a1=0,uint64_t s0=0)noexcept{if(nativeTitleModalSolidSourceRequested())nativeTitleLiveCapture.solidSourceContinuation(mem,pc,sp,owner,v0,a1,s0);}
inline void nativeTitleModalSolid(const uint8_t* mem,uint32_t object,uint32_t arg2,uint32_t link)noexcept{if(nativeTitlePreviewEnabled())nativeTitleLiveCapture.modalSolid(mem,object,arg2,link);}
inline void nativeTitleModalFooter(uint32_t address)noexcept{if(nativeTitlePreviewEnabled())nativeTitleLiveCapture.modalFooter(address);}
inline bool nativeMenuTraceDrawHookEnabled()noexcept{return nativePauseMenuSource.active()||nativePauseCapture.active()||nativeLoadingCapture.active()||nativeStoryMenuCapture.active()||(nativeMenuTitleTraceEnabled()&&nativeMenuTitleState.outer!=0)||(nativeTitlePreviewEnabled()&&nativeTitleLiveCapture.active());}
inline thread_local uint32_t nativeMenuSpriteAcceptedOwner{};
inline void traceNativeMenuTitleSprite(const uint8_t* mem,uint32_t pc,std::span<const uint32_t,32> gpr,float angle=0,float scale=1)noexcept{
 nativeMenuSpriteAcceptedOwner=0;
 if(nativePauseMenuSource.simpleActive())try{nativePauseMenuSource.simple().sprite(std::span<const uint8_t>(mem,0x2000000),pc,gpr,angle,scale);}catch(...){}
 nativePauseMenuSource.sprite(pc);nativePauseCapture.sprite(mem,pc,gpr);const bool story=nativeStoryMenuCapture.sprite(mem,pc,gpr,angle,scale);
 const bool title=nativeTitlePreviewEnabled()&&nativeTitleLiveCapture.sprite(mem,pc,gpr,angle,scale);
 if(story!=title)nativeMenuSpriteAcceptedOwner=story?1u:2u;
 if(!nativeMenuTitleTraceEnabled())return;
 if(!nativeMenuTraceDrawHookEnabled()||!mem)return;auto& s=nativeMenuTitleState;if(!s.title){if(s.selected)++s.foreign;else ++s.preSprites;return;}if(!s.selected)return;
 const unsigned ordinal=s.sprites++;if(ordinal>=512){++s.invalid;return;}
 try{const std::span<const uint8_t> ram(mem,0x2000000);auto word=[&](uint32_t p,uint32_t& v){if(!nativeHudRange(p,4,ram.size()))return false;v=nativeHudU32(ram,p);return true;};
  NativeHudRectArgs a{};NativeHudTexture t{};uint32_t outer{};char extra[80]{};uint64_t id{};
  const bool valid=captureNativeHudTraceArgs(pc,gpr,word,angle,scale,a,outer,extra)&&readNativeHudGuestTexture(ram,a.zimAddress,t)&&nativeHudContentIdentity(ram,t,id);if(!valid)++s.invalid;
  int row=-1;unsigned rowMatches=0;if(valid&&s.titleTable)for(unsigned j=0;j<s.titleRows;++j)if(nativeHudU32(ram,s.titleTable+j*16)==a.zimAddress){if(row<0)row=int(j);++rowMatches;}
  std::fprintf(stderr,"[native-menu-sprite] seq=%llu candidate=%llu ordinal=%u valid=%u pc=%x caller=%x outer=%x descriptor=%x zim=%x id=%016llx tex=%ux%u/%u dst=%d,%d,%d,%d src=%d,%d,%d,%d rgba=%u,%u,%u,%u z=%x angle=%08x scale=%08x rowCandidate=%d rowMatches=%u%s\n",(unsigned long long)nativeMenuSeq(),(unsigned long long)s.candidate,ordinal,unsigned(valid),pc,gpr[31],outer,gpr[4],a.zimAddress,(unsigned long long)id,unsigned(t.width),unsigned(t.height),unsigned(t.bitsPerTexel),a.x,a.y,a.w,a.h,a.sx,a.sy,a.sw,a.sh,a.red,a.green,a.blue,a.alpha,a.depth,std::bit_cast<uint32_t>(angle),std::bit_cast<uint32_t>(scale),row,rowMatches,extra);
 }catch(...){++s.invalid;}
}
inline thread_local uint32_t nativeMenuGlyphAcceptedOwner{};
inline void traceNativeMenuTitleGlyph(const uint8_t* mem,std::span<const uint32_t,32> gpr)noexcept{
 nativeMenuGlyphAcceptedOwner=0;
 if(nativePauseMenuSource.simpleActive())try{nativePauseMenuSource.simple().glyph(std::span<const uint8_t>(mem,0x2000000),gpr);}catch(...){}
 nativePauseMenuSource.glyph();nativePauseCapture.glyph(mem,gpr);nativeLoadingCapture.glyph(mem,gpr);const bool story=nativeStoryMenuCapture.glyph(mem,gpr);
 const bool title=nativeTitlePreviewEnabled()&&nativeTitleLiveCapture.glyph(mem,gpr);
 if(story!=title)nativeMenuGlyphAcceptedOwner=story?1u:2u;
 if(!nativeMenuTitleTraceEnabled())return;
 if(!nativeMenuTraceDrawHookEnabled()||!mem)return;auto& s=nativeMenuTitleState;if(!s.title){if(s.selected)++s.foreign;else ++s.preGlyphs;return;}if(!s.selected)return;
 const unsigned ordinal=s.glyphs++;if(ordinal>=4096){++s.invalid;return;}
 const std::span<const uint8_t> ram(mem,0x2000000);NativeHudGlyphTraceData d{};const bool valid=decodeNativeHudGlyphTrace(ram,gpr,d);uint64_t hash{};
 if(valid&&d.blockValid&&d.stride==288&&nativeHudRange(d.bitmapBlock,d.stride,ram.size())){hash=14695981039346656037ull;for(uint8_t v:ram.subspan(d.bitmapBlock,d.stride))hash=(hash^v)*1099511628211ull;}
 if(valid&&d.sentinel)++s.sentinels;else if(!valid||!hash)++s.invalid;
 std::fprintf(stderr,"[native-menu-glyph] seq=%llu candidate=%llu ordinal=%u valid=%u caller=%x index=%d sentinel=%u code=%x hash=%016llx xy16=%d,%d size=%d z=%x rgba=%u,%u,%u,%u\n",(unsigned long long)nativeMenuSeq(),(unsigned long long)s.candidate,ordinal,unsigned(valid),gpr[31],d.packedIndex,unsigned(d.sentinel),d.code,(unsigned long long)hash,d.destinationX16,d.destinationY16,d.destinationSize,d.depth,d.r,d.g,d.b,d.alpha);
}
inline void traceNativeMenuTitleSeal(uint32_t producer,uint32_t pc,uint32_t address)noexcept{
 nativeStoryMenuCapture.transferSeal(producer,pc,address);
 if(nativeTitlePreviewEnabled())nativeTitleLiveCapture.seal(producer,pc,address);
 auto& s=nativeMenuTitleState;if(!s.selected||!s.title)return;const bool valid=address>=0x4f9258u&&address<0x4f94f0u&&(address-0x4f9258u)%4==0;
 if(s.seals++>=4096){++s.invalid;return;}if(!valid)++s.invalid;
 std::fprintf(stderr,"[native-menu-seal] seq=%llu candidate=%llu producer=%x pc=%x slot=%d valid=%u sprites=%u glyphs=%u sentinel=%u\n",(unsigned long long)nativeMenuSeq(),(unsigned long long)s.candidate,producer,pc,valid?int((address-0x4f9258u)/4):-1,unsigned(valid),s.sprites,s.glyphs,s.sentinels);
}
// 28BAE4 is the 640x256 display/scanout clear. Main scene clear is
// 28B95C, generated by dirty bit8 and attached only when manager+FE8!=0.
inline void traceNativeMenuClear(const uint8_t* mem,uint32_t pc,uint32_t object,uint32_t ra)noexcept{
 if(mem&&object==0x4f57d0u&&pc==0x28b95cu){nativeLoadingCapture.dirty();nativeStoryMenuCapture.dirty();}
 if(nativeTitlePreviewEnabled()&&mem&&object==0x4f57d0u&&pc==0x28b95cu)nativeTitleLiveCapture.dirty();
 if(!nativeMenuTitleTraceEnabled()||!mem)return;const std::span<const uint8_t> ram(mem,0x2000000);if(object!=0x4f57d0u||!nativeHudRange(object,0x1048,ram.size()))return;
 if(pc==0x28b95cu){traceNativeMenuCorrelationStage("dirty_rebuild",mem,pc);nativeMenuClearCorrelation.invalidateRebuild();}
 const auto dirty=nativeMenuRead32(ram,object+0xfe0),enabled=nativeMenuRead32(ram,object+0xfe8),w=nativeMenuRead32(ram,object+0x1040),h=nativeMenuRead32(ram,object+0x1044);const auto rgba=nativeHudU64(ram,object+0xff8);
 const std::array<uint64_t,5> key{enabled,rgba,w,h,pc};static thread_local std::array<uint64_t,5> previous{};static thread_local unsigned samples=0;const unsigned n=++samples;const bool changed=key!=previous;previous=key;
 if(n>24&&!changed&&!(dirty&8)&&n%120!=0)return;if(n>6000)return;
 std::fprintf(stderr,"[native-menu-clear] seq=%llu pc=%x ra=%x manager=%x dirty=%x rgbaq=%016llx width=%u height=%u main_enabled=%u main_rgbaq=%016llx main_width=%u main_height=%u sample=%u\n",(unsigned long long)nativeMenuSeq(),pc,ra,object,dirty,(unsigned long long)nativeHudU64(ram,object+0x1000),nativeMenuRead32(ram,object+0x1020),nativeMenuRead32(ram,object+0x1024),enabled,(unsigned long long)rgba,w,h,n);
}
inline void traceNativeMenuMainClearBranch(const uint8_t* mem,uint32_t pc,uint64_t rgbaq,uint32_t endpoint16)noexcept{
 if(mem&&pc==0x28ba40u){nativeLoadingCapture.rebuild(mem,rgbaq,endpoint16);nativeStoryMenuCapture.rebuild(mem,rgbaq,endpoint16);}
 if(nativeTitlePreviewEnabled()&&mem&&pc==0x28ba40u)nativeTitleLiveCapture.rebuild(mem,rgbaq,endpoint16);
 if(nativeMenuTitleTraceEnabled()&&pc==0x28ba40u)nativeMenuClearCorrelation.rebuild(nativeMenuCorrelationDescriptor(mem),rgbaq,endpoint16);
 if(!nativeMenuTitleTraceEnabled())return;static std::atomic<unsigned> samples{};const unsigned n=++samples;if(n>64)return;
 std::fprintf(stderr,"[native-menu-main-clear-rebuild] seq=%llu pc=%x rgbaq=%016llx endpoint16=%u,%u sample=%u\n",(unsigned long long)nativeMenuSeq(),pc,(unsigned long long)rgbaq,endpoint16&65535u,endpoint16>>16,n);
}
inline void traceNativeMenuMainClearAttach(const uint8_t* mem,uint32_t object)noexcept{
 if(mem&&object==0x4f57d0u){nativeLoadingCapture.attach(mem);nativeStoryMenuCapture.attach(mem);}
 if(nativeTitlePreviewEnabled()&&mem&&object==0x4f57d0u)nativeTitleLiveCapture.attach(mem);
 if(!nativeMenuTitleTraceEnabled()||!mem)return;const auto ram=std::span<const uint8_t>(mem,0x2000000);if(object!=0x4f57d0u||!nativeHudRange(object,0x1048,ram.size()))return;
 traceNativeMenuCorrelationStage("attach_before",mem,0x28c004);nativeMenuClearCorrelation.attach(nativeMenuCorrelationRoot(mem),nativeMenuCorrelationDescriptor(mem));traceNativeMenuCorrelationStage("attach_after",mem,0x28c004);
 const auto enabled=nativeMenuRead32(ram,object+0xfe8),w=nativeMenuRead32(ram,object+0x1040),h=nativeMenuRead32(ram,object+0x1044);const auto rgba=nativeHudU64(ram,object+0xff8);const std::array<uint64_t,4> key{enabled,rgba,w,h};static thread_local std::array<uint64_t,4> previous{};static thread_local unsigned samples=0;const unsigned n=++samples;const bool changed=key!=previous;previous=key;
 if(n>8&&!changed&&n%120!=0)return;if(n>6000)return;
 std::fprintf(stderr,"[native-menu-main-clear-attach] seq=%llu pc=28c004 manager=%x enabled=%u rgbaq=%016llx width=%u height=%u sample=%u\n",(unsigned long long)nativeMenuSeq(),object,enabled,(unsigned long long)rgba,w,h,n);
}
inline void traceNativeMenuClearBranch(uint32_t pc,uint64_t rgbaq)noexcept{
 if(!nativeMenuTitleTraceEnabled())return;static std::atomic<unsigned> samples{};const unsigned n=++samples;if(n>24&&n%120!=0)return;if(n>6000)return;
 std::fprintf(stderr,"[native-menu-clear-branch] seq=%llu pc=%x rgbaq=%016llx opaque=%u sample=%u\n",(unsigned long long)nativeMenuSeq(),pc,(unsigned long long)rgbaq,unsigned(pc==0x28bb50u),n);
}
} // namespace drakengard
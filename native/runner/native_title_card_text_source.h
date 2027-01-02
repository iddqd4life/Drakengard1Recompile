#pragma once
// PRIVATE PROPOSAL, disabled. Do not copy/enable without actual strict writer + GPU owner witness.
#include "native_title_card_dim_direct.h"
#include "native_hud_font.h"
#include "native_hud_glyph_guest.h"
#include "native_title_modal_glyph_range.h"
#include <array>
#include <vector>
#include <bit>
#include <limits>

namespace drakengard {
constexpr uint32_t NativeCardTextOwner=0x50c740u, NativeCardTextState=0x50c638u;
constexpr uint32_t NativeCardTextBankBase=NativeCardTextOwner+0xb0f0u;
constexpr uint32_t NativeCardTextFontDescriptor=0x4f9218u, NativeCardTextBuilder=0x4f94f0u;
constexpr uint32_t NativeCardTextIteratorRA=0x2eae88u, NativeCardTextLeafRA=0x2a6c7cu;
// Actual strict run918 proved ONLY the mode4 text group. Other five 2EACBC callers stay legacy/unadmitted.
constexpr std::array<uint32_t,2> NativeCardTextCalls{0x2ee52cu,0x2ee56cu};
constexpr uint32_t NativeCardTextWitnessedMask=3u, NativeCardTextGroupCount=20u, NativeCardTextGlyphCount=720u;
constexpr uint32_t NativeCardTextBankAsset=1082u, NativeCardTextBankBytes=0xbf9u;
constexpr std::array<uint32_t,4> NativeCardTextLineOffsets{0xb60u,0xb8du,0xbc6u,0xbf6u};
constexpr std::array<uint32_t,4> NativeCardTextLineLengths{43u,55u,46u,0u};
inline bool nativeTitleCardTextSourceRequestedAny()noexcept{return nativeTitleModalGlyphSourceRequested();}

inline uint32_t nativeCardTextCallBit(uint32_t call) noexcept {for(size_t i=0;i<NativeCardTextCalls.size();++i) if(call==NativeCardTextCalls[i]) return 1u<<i;return 0;}
inline bool nativeTitleCardTextSourceRequested(uint32_t call)noexcept{return nativeTitleCardTextSourceRequestedAny()&&(nativeCardTextCallBit(call)&NativeCardTextWitnessedMask);}

inline bool nativeCardTextWordRange(std::span<const uint8_t> r,uint64_t p) noexcept {return p<=UINT32_MAX && nativeHudRange(size_t(p),4,r.size());}

// Original 2ED978 owner load only: size return at 2EDA5C; actual 2826E4 request AFTER delay at 2EDA7C,
// accepted return 2EDA84; owner+150==3 and original header pointer stores complete at 2EDAF4.
// This records source bounds, NOT a graphics allocation/packet. Invalidate on new request, missing receipt or teardown.
struct NativeCardTextBankReceipt {
 uint32_t asset{},size{},table{},initialText{},updateSp{},updateRA{}; uint64_t contentHash{};bool sized{},requested{},accepted{},completed{},updateActive{};
 void resetBank() noexcept {asset=size=table=initialText=0;contentHash=0;sized=requested=accepted=completed=false;}
 bool beginUpdate(std::span<const uint8_t> r,std::span<const uint32_t,32> g) noexcept {
  if(updateActive||r.size()!=0x2000000u||g[4]!=NativeCardTextOwner||g[31]!=0x27f724u||g[29]<0x10100u||(g[29]&15u)||g[29]>=r.size())return false;
  updateSp=g[29];updateRA=g[31];updateActive=true;return true;
 }
 bool updateStack(std::span<const uint8_t> r,std::span<const uint32_t,32> g) const noexcept {
  return updateActive&&r.size()==0x2000000u&&g[17]==NativeCardTextOwner&&g[29]+0x30u==updateSp&&nativeHudRange(g[29],0x30u,r.size())&&nativeHudU64(r,g[29]+0x28u)==updateRA;
 }
 bool leaveUpdate(std::span<const uint32_t,32> g) noexcept {
  if(!updateActive||g[29]+0x30u!=updateSp||g[31]!=updateRA){resetBank();updateActive=false;return false;}updateActive=false;updateSp=updateRA=0;return true;
 }
 bool sizeReturn(std::span<const uint8_t> r,std::span<const uint32_t,32> g) noexcept {
  resetBank(); if(!updateStack(r,g)||g[31]!=0x2eda5cu||g[18]!=NativeCardTextBankAsset||g[2]!=NativeCardTextBankBytes||g[2]>r.size()-NativeCardTextBankBase)return false;
  asset=g[18];size=g[2];sized=true;return true;
 }
 bool request(std::span<const uint8_t> r,std::span<const uint32_t,32> g) noexcept {
  if(!sized||!updateStack(r,g)||g[18]!=asset||g[31]!=0x2eda84u||g[4]!=0x48f1d0u||g[5]||g[6]!=asset||g[7]!=NativeCardTextBankBase||g[8]!=size||g[9]||g[10]!=NativeCardTextOwner+0x150u||g[11]||!nativeHudRange(NativeCardTextBankBase,size,r.size())){resetBank();return false;}
  requested=true;return true;
 }
 bool requestReturn(std::span<const uint32_t,32> g) noexcept {
  if(!requested||!updateActive||g[31]!=0x2eda84u||g[17]!=NativeCardTextOwner||!g[2]){resetBank();return false;}accepted=true;return true;
 }
 bool complete(std::span<const uint8_t> r,std::span<const uint32_t,32> g) noexcept {
  if(!accepted||!updateStack(r,g)||g[31]!=updateRA||nativeHudU32(r,NativeCardTextOwner+0x14cu)!=1u||size<12u||!nativeHudRange(NativeCardTextBankBase,size,r.size())||!nativeCardTextWordRange(r,NativeCardTextOwner+0x150u)||nativeHudU32(r,NativeCardTextOwner+0x150u)!=3u){resetBank();return false;}
  const auto a=nativeHudU32(r,NativeCardTextBankBase),b=nativeHudU32(r,NativeCardTextBankBase+4u);
  if(a!=8u||b!=0x1b8u||a>size-12u||b>=size){resetBank();return false;}
  table=NativeCardTextBankBase+a;initialText=NativeCardTextBankBase+b;
  if(nativeHudU32(r,NativeCardTextState+0x7cu)!=table||nativeHudU32(r,NativeCardTextState+0x24u)!=initialText){resetBank();return false;}
  contentHash=nativeHudFontHash(r.subspan(NativeCardTextBankBase,size));if(!contentHash){resetBank();return false;}completed=true;return true;
 }
 bool valid(std::span<const uint8_t> r,uint32_t source) const noexcept {
  return completed&&asset==NativeCardTextBankAsset&&size==NativeCardTextBankBytes&&contentHash&&r.size()==0x2000000u&&nativeHudRange(NativeCardTextBankBase,size,r.size())&&nativeHudU32(r,NativeCardTextState+0x7cu)==table&&nativeHudU32(r,NativeCardTextBankBase)==table-NativeCardTextBankBase&&nativeHudU32(r,NativeCardTextBankBase+4u)==initialText-NativeCardTextBankBase&&nativeHudFontHash(r.subspan(NativeCardTextBankBase,size))==contentHash&&source>=NativeCardTextBankBase+8u&&uint64_t(source)<uint64_t(NativeCardTextBankBase)+size;
 }
};
struct NativeCardTextGlyphExpected {uint32_t address{},absoluteX{},absoluteY{},result{};NativeHudGlyphTraceData trace{};uint64_t blockHash{};};
struct NativeCardTextPlan {
 uint32_t call{},groupOrdinal{},parentSp{},parentRA{},cardEntrySp{},cardEntryRA{},slot{},source{},absoluteX{},absoluteY{},size{},alpha{},r{},g{},b{},action{},mode{},root{},cursor{},endX{};
 std::array<uint8_t,0x34> builderBefore{};
 std::vector<NativeCardTextGlyphExpected> glyphs;
 bool sameArena(std::span<const uint8_t> ram) const noexcept {return nativeCardDimPristine(ram,root,cursor)&&nativeHudRange(NativeCardTextBuilder,builderBefore.size(),ram.size())&&std::memcmp(ram.data()+NativeCardTextBuilder,builderBefore.data(),builderBefore.size())==0;}
};
inline bool nativeCardTextSameTrace(const NativeHudGlyphTraceData& a,const NativeHudGlyphTraceData& b) noexcept {
 return a.descriptor==b.descriptor&&a.font==b.font&&a.headerWord==b.headerWord&&a.fontField4==b.fontField4&&a.nominal==b.nominal&&a.bitmapRel==b.bitmapRel&&a.stride==b.stride&&a.code==b.code&&a.record==b.record&&a.bitmapBlock==b.bitmapBlock&&a.metric==b.metric&&a.packedIndex==b.packedIndex&&a.destinationX16==b.destinationX16&&a.destinationY16==b.destinationY16&&a.destinationSize==b.destinationSize&&a.depth==b.depth&&a.r==b.r&&a.g==b.g&&a.b==b.b&&a.alpha==b.alpha&&a.sentinel==b.sentinel&&a.blockValid==b.blockValid;
}
// Caller mask is supplied explicitly by strict witness admission. No caller defaults to enabled.
// Do not call this before the real JAL delay slot executes. Source/game state is read only.
inline std::optional<NativeCardTextPlan> prepareNativeCardTextSource(std::span<const uint8_t> ram,std::span<const uint32_t,32> g,
 uint32_t call,uint32_t witnessedMask,uint32_t groupOrdinal,uint32_t entrySp,uint32_t entryRA,const NativeCardTextBankReceipt& bank,const NativeHudBuiltinFont& font) noexcept {
 try {
  constexpr auto state=NativeCardTextState,owner=NativeCardTextOwner;
  const uint32_t bit=nativeCardTextCallBit(call),sp=g[29];
  if(ram.size()!=0x2000000u||!bit||!(witnessedMask&NativeCardTextWitnessedMask&bit)||!groupOrdinal||groupOrdinal>NativeCardTextGroupCount||g[31]!=call+8u||g[23]!=owner||entryRA!=0x27f7c8u||sp<0x10200u||(sp&15u)||uint64_t(sp)+0x80u!=entrySp||!nativeHudRange(sp,0x80u,ram.size())||nativeHudU64(ram,sp+0x78u)!=entryRA||!bank.valid(ram,g[4]))return {};
  auto w=[&](uint32_t p){return nativeHudU32(ram,p);};
  const uint32_t action=w(owner+0x154u),mode=w(owner+0x14cu),slot=w(sp);
  const uint32_t line=(groupOrdinal-1u)/5u,phase=(groupOrdinal-1u)%5u;const bool shadow=phase<4u;
  if(action!=0u||mode!=4u||w(owner+0x174u)||w(owner+0x138u)||slot!=163u||g[7]!=20u||g[8]>128u||g[4]!=NativeCardTextBankBase+NativeCardTextLineOffsets[line]||call!=(shadow?0x2ee52cu:0x2ee56cu))return {};
  // Run918 original source state/call/loop formulas, not visual layout guess.
  if(g[16]!=state||g[17]!=g[4]||g[19]!=g[8]||g[7]!=w(state+0x98u)||slot!=w(state+0xa0u)||g[28]<0x15e8u)return {};
  const int64_t n=2-int64_t(int32_t(g[20]));if((shadow&&(n!=int64_t(phase)))||(!shadow&&g[20]!=UINT32_MAX))return {};
  const uint32_t step=shadow?phase+1u:4u;
  if(g[21]!=g[28]-0x15e8u+step||g[22]!=g[28]-0x15e0u+step)return {};
  {int64_t x=int32_t(w(state+0x28u))+int64_t(int32_t(g[18])),y=int32_t(w(state+0x2cu));
  uint32_t color=0x80u;if(shadow){if(!nativeHudRange(g[21]-1u,1,ram.size())||!nativeHudRange(g[22]-1u,1,ram.size()))return {};x+=int8_t(ram[g[21]-1u]);y+=int8_t(ram[g[22]-1u])+int64_t(int32_t(w(sp+0x2cu)));color=0x8cu;}else y+=int32_t(w(sp+0x28u));
  const uint32_t red=shadow?32u:100u,green=shadow?32u:95u,blue=shadow?32u:78u;
  if(x<INT32_MIN||x>INT32_MAX||y<INT32_MIN||y>INT32_MAX||g[5]!=uint32_t(x)||g[6]!=uint32_t(y)||g[9]!=red||g[10]!=green||g[11]!=blue||g[9]!=w(state+color)||g[10]!=w(state+color+4)||g[11]!=w(state+color+8))return {};}
  const uint32_t f=w(NativeCardTextFontDescriptor);if(f!=NativeHudBuiltinFontVa||!nativeHudRange(f,NativeHudBuiltinFontExtent,ram.size())||w(f)!=0x00010136u||nativeHudU16(ram,f+4u)!=224u||nativeHudU16(ram,f+6u)!=24u||w(f+8u)!=0x410u||w(f+12u)!=288u||!font.archive)return {};
  // Whole observed four-line bank shape before first source retirement. Original source bytes only; no vertices.
  if(groupOrdinal==1u)for(size_t i=0;i<NativeCardTextLineOffsets.size();++i){const auto off=NativeCardTextLineOffsets[i],len=NativeCardTextLineLengths[i];if(off>=bank.size||len>=bank.size-off||ram[NativeCardTextBankBase+off+len])return {};for(uint32_t j=0;j<len;++j){const auto code=ram[NativeCardTextBankBase+off+j];if(!code||font.records[code].sentinel()||!matchNativeHudGlyphSource(font,ram,f,code))return {};}}
  NativeCardTextPlan p; p.call=call;p.groupOrdinal=groupOrdinal;p.parentSp=sp;p.parentRA=call+8u;p.cardEntrySp=entrySp;p.cardEntryRA=entryRA;p.slot=slot;p.source=g[4];p.size=g[7];p.alpha=g[8];p.r=g[9];p.g=g[10];p.b=g[11];p.action=action;p.mode=mode;p.root=w(0x4f9250u);p.cursor=w(0x4f9254u);
  if(!nativeCardDimPristine(ram,p.root,p.cursor)||!nativeHudRange(NativeCardTextBuilder,p.builderBefore.size(),ram.size()))return {};
  std::memcpy(p.builderBefore.data(),ram.data()+NativeCardTextBuilder,p.builderBefore.size());
  const int64_t x=int64_t(int32_t(g[5]))*16+0x6c00,y=int64_t(int32_t(g[6]))*16+0x7100;
  if(x<INT32_MIN+0x6c00||x>INT32_MAX||y<INT32_MIN+0x7100||y>INT32_MAX)return {};
  p.absoluteX=uint32_t(x);p.absoluteY=uint32_t(y);int64_t next=x;
  const uint32_t bankEnd=NativeCardTextBankBase+bank.size;
  for(uint32_t address=p.source;address<bankEnd;++address){
   const uint8_t code=ram[address];if(!code){if(p.glyphs.size()!=NativeCardTextLineLengths[line])return {};p.endX=uint32_t(next);return p;}
   if(p.glyphs.size()>=NativeCardTextLineLengths[line]||!matchNativeHudGlyphSource(font,ram,f,code)||next<INT32_MIN+0x6c00||next>INT32_MAX)return {};
   NativeCardTextGlyphExpected item;item.address=address;item.absoluteX=uint32_t(next);item.absoluteY=p.absoluteY;
   auto& d=item.trace;d.descriptor=NativeCardTextFontDescriptor;d.font=f;d.headerWord=0x00010136u;d.fontField4=224u;d.nominal=24u;d.bitmapRel=0x410u;d.stride=288u;d.code=code;d.record=f+0x10u+4u*code;d.metric=int16_t(nativeHudU16(ram,d.record));d.packedIndex=int16_t(nativeHudU16(ram,d.record+2u));d.sentinel=d.packedIndex==-1;d.destinationX16=int32_t(next-0x6c00);d.destinationY16=int32_t(y-0x7100);d.destinationSize=int32_t(p.size);d.depth=0xffffu;d.r=p.r;d.g=p.g;d.b=p.b;d.alpha=p.alpha;
   if(d.metric<0||d.metric>24||d.packedIndex<-1||d.packedIndex>=224)return {};
   if(d.sentinel) return {}; // No sentinel in witnessed run918 source. Original sentinel branch remains untouched; future witness can broaden separately.
   else {d.bitmapBlock=f+0x410u+uint32_t(d.packedIndex/2)*288u;d.blockValid=true;if(!nativeHudRange(d.bitmapBlock,288u,ram.size()))return {};item.blockHash=nativeHudFontHash(ram.subspan(d.bitmapBlock,288u));if(!item.blockHash)return {};next+=16*(d.metric*int32_t(p.size)/24+1);}
   if(next<INT32_MIN||next>INT32_MAX)return {};item.result=uint32_t(next);p.glyphs.push_back(item);
  }
  return {}; // No NUL within the original bank receipt.
 }catch(...){return {};}
}
// Source coroutine contract. A mismatch after admission is fatal before any packet write, never a fallback.
// GPU draws and collector group are integrated separately; no synthetic guest memory writes here.
class NativeCardTextTransaction {
 std::optional<NativeCardTextPlan> p_;size_t next_{};bool leaf_{},wrapper_{},iteratorDone_{},wrapperDone_{};
public:
 bool active()const noexcept{return bool(p_);} const NativeCardTextPlan* plan()const noexcept{return p_?&*p_:nullptr;}
 bool begin(NativeCardTextPlan p) noexcept {try{if(active())return false;p_=std::move(p);next_=0;leaf_=wrapper_=iteratorDone_=wrapperDone_=false;return true;}catch(...){return false;}}
 bool wrapperEnter(std::span<const uint8_t> ram,std::span<const uint32_t,32> g) noexcept {
  if(!p_||wrapper_||g[29]!=p_->parentSp||g[31]!=p_->parentRA||g[4]!=p_->source||((g[5]<<4)+0x6c00u)!=p_->absoluteX||((g[6]<<4)+0x7100u)!=p_->absoluteY||nativeHudU32(ram,g[29])!=p_->slot||g[7]!=p_->size||g[8]!=p_->alpha||g[9]!=p_->r||g[10]!=p_->g||g[11]!=p_->b||!p_->sameArena(ram))return false;wrapper_=true;return true;
 }
 bool glyphEntry(std::span<const uint8_t> ram,std::span<const uint32_t,32> g) noexcept {
  if(!p_||!wrapper_||iteratorDone_||leaf_||next_>=p_->glyphs.size()||g[29]!=p_->parentSp-0xe0u||g[31]!=NativeCardTextLeafRA||g[4]!=NativeCardTextFontDescriptor||g[5]!=NativeCardTextBuilder||g[8]!=0xffffu||nativeHudU64(ram,g[29]+0x68u)!=NativeCardTextIteratorRA||nativeHudU64(ram,g[29]+0xd8u)!=p_->parentRA)return false;
  const auto& want=p_->glyphs[next_];NativeHudGlyphTraceData actual{};
  if(g[9]!=want.address||g[6]!=want.absoluteX||g[7]!=want.absoluteY||!decodeNativeHudGlyphTrace(ram,g,actual)||!nativeCardTextSameTrace(actual,want.trace))return false;
  if(actual.blockValid&&nativeHudFontHash(ram.subspan(actual.bitmapBlock,288u))!=want.blockHash)return false;
  leaf_=true;return true;
 }
 bool glyphBodySkip(std::span<const uint32_t,32> g) const noexcept {
  if(!p_||!leaf_||next_>=p_->glyphs.size())return false;const auto& want=p_->glyphs[next_];
  return !want.trace.sentinel&&g[29]==p_->parentSp-0x130u&&g[31]==NativeCardTextLeafRA&&g[16]==NativeCardTextBuilder&&g[17]==24u&&g[18]==want.trace.record&&g[19]==want.absoluteX&&g[20]==NativeCardTextFontDescriptor&&g[21]==want.absoluteY&&g[22]==p_->size&&g[23]==p_->alpha&&g[30]==0xffffu;
 }
 bool glyphReturn(std::span<const uint32_t,32> g) noexcept {
  if(!p_||!leaf_||next_>=p_->glyphs.size()||g[29]!=p_->parentSp-0x130u||g[31]!=NativeCardTextLeafRA||g[2]!=p_->glyphs[next_].result)return false;leaf_=false;++next_;return true;
 }
 bool iteratorReturn(std::span<const uint8_t> ram,std::span<const uint32_t,32> g) noexcept {
  if(!p_||!wrapper_||iteratorDone_||leaf_||next_!=p_->glyphs.size()||g[29]!=p_->parentSp-0x70u||g[31]!=NativeCardTextIteratorRA||g[2]!=p_->endX||!p_->sameArena(ram))return false;iteratorDone_=true;return true;
 }
 bool wrapperReturn(std::span<const uint8_t> ram,std::span<const uint32_t,32> g) noexcept {
  if(!p_||!iteratorDone_||wrapperDone_||g[29]!=p_->parentSp-0x70u||g[31]!=p_->parentRA||g[2]!=NativeCardTextBuilder||nativeHudU32(ram,g[29]+0x70u)!=p_->slot||!p_->sameArena(ram))return false;wrapperDone_=true;return true;
 }
 bool resume(std::span<const uint8_t> ram,std::span<const uint32_t,32> g,uint32_t pc) noexcept {
  if(!p_||!wrapperDone_||pc!=p_->parentRA||g[31]!=p_->parentRA||g[29]!=p_->parentSp||g[23]!=NativeCardTextOwner||g[2]!=NativeCardTextBuilder||nativeHudU32(ram,NativeCardTextOwner+0x154u)!=p_->action||nativeHudU32(ram,NativeCardTextOwner+0x14cu)!=p_->mode||!p_->sameArena(ram))return false;p_.reset();return true;
 }
};
} // namespace drakengard

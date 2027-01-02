#pragma once
// Exact run927 card formatter source contract, opt-in. Other formatter callers/IDs remain unadmitted.
#include "native_title_card_text_source.h"
#include "native_title_card_dim_zero.h"
namespace drakengard {
constexpr uint32_t NativeCardFormatterManager=0x4f9630u,NativeCardFormatterGroupCount=2u,NativeCardFormatterAttempts=17u,NativeCardFormatterSentinels=2u,NativeCardFormatterVisible=15u,NativeCardFormatterWidth=157u;
constexpr uint32_t NativeCardFormatterRowBytes=0x1647u,NativeCardFormatterTextOffset=0x659u;
constexpr uint64_t NativeCardFormatterTextHash=0x0611b40e4a00ce50ull; // actual first 16 bytes (15 source chars + delimiter1) from run927, not reconstructed text
inline bool nativeCardFormatterCall(uint32_t call)noexcept{return call==0x2ef018u||call==0x2ef040u;}
// Original 2C141C returns authored C48; 2EEC94 CVT.W.S, 2EECBC
// stores original A0+37 at 50C664, 2EECC0 S4=A0+1. Retain the
// original conversion (no host rounding); validate matching authored game
// state and bounded prior panel extent [0,240]. 2EF000/24 Y=S4+2/+1.
inline bool nativeCardFormatterAuthoredBaseY(std::span<const uint8_t> r,uint32_t baseY)noexcept{
 return r.size()==0x2000000u&&baseY>=1u&&baseY<=241u&&nativeHudU32(r,NativeCardTextState+0x2cu)==baseY+36u;
}
inline bool nativeCardFormatterAuthoredY(std::span<const uint8_t> r,uint32_t baseY,uint32_t y,uint32_t group)noexcept{
 return nativeCardFormatterAuthoredBaseY(r,baseY)&&(group==1u||group==2u)&&y==baseY+(group==1u?2u:1u);
}
inline bool nativeCardFormatterYq4Valid(int32_t y,uint32_t group)noexcept{
 return (group==1u||group==2u)&&y%16==0&&y>=int32_t((group==1u?3u:2u)*16u)&&y<=int32_t((group==1u?243u:242u)*16u);
}
inline bool nativeCardFormatterPairYq4(int32_t shadow,int32_t foreground)noexcept{return nativeCardFormatterYq4Valid(shadow,1u)&&nativeCardFormatterYq4Valid(foreground,2u)&&shadow==foreground+16;}

inline bool nativeCardFormatterBootOff()noexcept{static const bool off=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_BOOT_ENV_CUT");return !(v&&v[0]=='1'&&!v[1]);}();return off&&!nativeBootTextJointRequested();}
struct NativeCardFormatterAssetReceipt {
 uint32_t pack{},row{},base{},size{};uint64_t contentHash{};
 bool bind(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{
  *this={};if(r.size()!=0x2000000u||g[18]!=NativeCardFormatterManager||!nativeHudU32(r,NativeCardFormatterManager+0x137cu))return false;
  const uint32_t p=nativeHudU32(r,NativeCardFormatterManager+0x1364u),b=nativeHudU32(r,NativeCardFormatterManager+0x12ecu);
  if(!nativeHudRange(p,0x16e70u,r.size())||nativeHudU32(r,p)!=0x006b7066u||nativeHudU32(r,p+8u)!=7u||nativeHudU32(r,p+0x14u)!=0x80u||nativeHudU32(r,p+0x28u)!=0x100u||nativeHudU32(r,p+0x2cu)!=0x16d70u)return false;
  const uint32_t entry=p+0xa0u;if(b!=p+0x100u+0x4a60u||nativeHudU32(r,entry)!=b||nativeHudU32(r,entry+4u)!=0x4a60u||nativeHudU32(r,entry+8u)!=NativeCardFormatterRowBytes||nativeHudU32(r,entry+12u)!=0x006b7073u||!nativeHudRange(b,NativeCardFormatterRowBytes,r.size()))return false;
  if(nativeHudU32(r,b)!=0x5f53504bu||nativeHudU32(r,b+4u)!=0x33303032u||nativeHudU32(r,b+8u)!=0x2f32302fu||nativeHudU32(r,b+12u)!=0x00413331u||nativeHudU32(r,b+16u)||nativeHudU32(r,b+20u)!=0x40u||nativeHudU32(r,b+0x40u+43u*4u)!=NativeCardFormatterTextOffset)return false;
  const uint32_t text=b+NativeCardFormatterTextOffset;if(nativeHudFontHash(r.subspan(text,16u))!=NativeCardFormatterTextHash||r[text+15u]!=1u||r[text+16u]!=0x15u||r[text+17u])return false;
  contentHash=nativeHudFontHash(r.subspan(b,NativeCardFormatterRowBytes));if(!contentHash)return false;pack=p;row=entry;base=b;size=NativeCardFormatterRowBytes;return true;
 }
 bool valid(std::span<const uint8_t> r)const noexcept{return contentHash&&r.size()==0x2000000u&&size==NativeCardFormatterRowBytes&&nativeHudRange(base,size,r.size())&&nativeHudU32(r,NativeCardFormatterManager+0x1364u)==pack&&nativeHudU32(r,NativeCardFormatterManager+0x12ecu)==base&&nativeHudU32(r,NativeCardFormatterManager+0x137cu)&&nativeHudU32(r,row)==base&&nativeHudU32(r,row+4u)==0x4a60u&&nativeHudU32(r,row+8u)==size&&nativeHudU32(r,row+12u)==0x006b7073u&&nativeHudFontHash(r.subspan(base,size))==contentHash;}
};
struct NativeCardFormatterPlan {
 uint32_t call{},groupOrdinal{},parentSp{},parentRA{},source{},table{},x{},y{},baseY{},absoluteX{},absoluteY{},red{},green{},blue{},root{},cursor{},endX{},width{};bool direct{};
 std::array<uint32_t,164> tails{};std::array<uint8_t,0x34> builderBefore{};std::vector<NativeCardTextGlyphExpected> glyphs;
 bool sameDirectArena(std::span<const uint8_t> r)const noexcept{return direct&&nativeCardDimPristine(r,root,cursor)&&nativeHudRange(NativeCardTextBuilder,builderBefore.size(),r.size())&&std::memcmp(r.data()+NativeCardTextBuilder,builderBefore.data(),builderBefore.size())==0;}
 bool retainedAfter(std::span<const uint8_t> r)const noexcept{
  if(direct||r.size()!=0x2000000u||nativeHudU32(r,0x4f9250u)!=root||nativeHudU32(r,0x4f9254u)!=cursor+0x1120u)return false;
  for(uint32_t i=0;i<164u;++i)if(nativeHudU32(r,0x4f9258u+i*4u)!=(i==159u?cursor+0x1110u:tails[i]))return false;return true;
 }
};
// Bounded diagnostics only: never print actual text bytes. Distinguishes scanner/iterator termination, row identity and metric divisor failures.
inline void nativeCardFormatterPreflightDiagnostic(std::span<const uint8_t> r,const NativeCardFormatterAssetReceipt& asset,std::span<const uint32_t,32> g,uint32_t call,uint32_t ordinal)noexcept{
 if(r.size()!=0x2000000u)return;const auto pack=nativeHudU32(r,NativeCardFormatterManager+0x1364u),base=nativeHudU32(r,NativeCardFormatterManager+0x12ecu);const uint64_t address=uint64_t(base)+NativeCardFormatterTextOffset;const bool bounded=base>=0x10000u&&address<=UINT32_MAX&&nativeHudRange(size_t(address),18u,r.size());uint64_t hash=0;uint32_t marker1=0,marker15=0,nul=0,sentinels=0,width=UINT32_MAX;const auto f=nativeHudU32(r,NativeCardTextFontDescriptor),divisor=nativeHudU32(r,NativeCardTextFontDescriptor+0x24u);
 if(bounded){auto text=r.subspan(size_t(address),18u);hash=nativeHudFontHash(text.first(16u));marker1=text[15]==1u;marker15=text[16]==0x15u;nul=text[17]==0u;if(divisor&&divisor<=512u&&nativeHudRange(f,NativeHudBuiltinFontExtent,r.size())){int32_t sum=0;for(size_t i=0;i<17u;++i){const auto record=f+0x10u+4u*text[i];sum+=int16_t(nativeHudU16(r,record));sentinels+=int16_t(nativeHudU16(r,record+2u))==-1;}width=uint32_t(sum*20/int32_t(divisor)+17);}}
 std::fprintf(stderr,"[native-card-formatter-source-preflight] call=%x group=%u ra=%x sp=%x mode=%u action=%u dialog=%u source_pack=%x source_base=%x receipt=%u bytes_bounded=%u marker1_at15=%u marker15_at16=%u nul_at17=%u expected_hash=%016llx actual_hash=%016llx font=%x divisor=%u sentinels=%u measured_oracle=%u expected_width=157 authored_s4=%u authored_stored_y_plus36=%u authored_y_valid=%u xy=%d,%d size=%u alpha=%u rgb=%u,%u,%u\n",call,ordinal,g[31],g[29],nativeHudU32(r,NativeCardTextOwner+0x14cu),nativeHudU32(r,NativeCardTextOwner+0x154u),nativeHudU32(r,NativeCardTextOwner+0x15cu),pack,base,unsigned(asset.valid(r)),unsigned(bounded),marker1,marker15,nul,(unsigned long long)NativeCardFormatterTextHash,(unsigned long long)hash,f,divisor,sentinels,width,g[20],nativeHudU32(r,NativeCardTextState+0x2cu),unsigned(nativeCardFormatterAuthoredY(r,g[20],g[6],ordinal)),int32_t(g[5]),int32_t(g[6]),g[7],g[8],g[9],g[10],g[11]);
}
// Actual source grammar: 15 printable records, 0x01 and 0x15 each sentinel, then original NUL.
// This is an oracle for real original iterator/measurement returns; no host return or geometry assembly.
inline std::optional<NativeCardFormatterPlan> prepareNativeCardFormatterSource(std::span<const uint8_t> r,std::span<const uint32_t,32> g,uint32_t call,uint32_t ordinal,uint32_t cardEntrySp,uint32_t cardEntryRA,const NativeCardFormatterAssetReceipt& asset,const NativeHudBuiltinFont& font,bool direct)noexcept{
 try{
  constexpr auto owner=NativeCardTextOwner;const uint32_t sp=g[29];const bool shadow=ordinal==1u;
  if(!nativeCardFormatterCall(call)||ordinal<1u||ordinal>2u||call!=(shadow?0x2ef018u:0x2ef040u)||cardEntryRA!=0x27f7c8u||sp<0x10600u||(sp&15u)||uint64_t(sp)+0xb0u+0x80u!=cardEntrySp||!nativeHudRange(sp,0xb0u+0x80u,r.size())||nativeHudU64(r,sp+0xa8u)!=0x2eeb30u||nativeHudU64(r,sp+0xb0u+0x78u)!=cardEntryRA||g[31]!=call+8u||g[19]!=owner||g[22]!=0x500000u||g[16]!=5u||!nativeCardFormatterAuthoredY(r,g[20],g[6],ordinal)||!asset.valid(r)||!font.archive)return {};
  auto w=[&](uint32_t p){return nativeHudU32(r,p);};if(w(owner+0x14cu)!=5u||w(owner+0x154u)||w(owner+0x15cu)||w(owner+0x138u)||w(owner+0x13cu)||g[4]!=43u||g[5]!=(shadow?33u:32u)||g[7]!=20u||g[8]!=64u||g[9]!=(shadow?0u:127u)||g[10]!=(shadow?0u:100u)||g[11]||w(sp)!=5u)return {};
  NativeCardFormatterPlan p;p.call=call;p.groupOrdinal=ordinal;p.parentSp=sp;p.parentRA=call+8u;p.table=asset.base;p.source=asset.base+NativeCardFormatterTextOffset;p.x=g[5];p.y=g[6];p.baseY=g[20];p.absoluteX=g[5]*16u+0x6c00u;p.absoluteY=g[6]*16u+0x7100u;p.red=g[9];p.green=g[10];p.blue=g[11];p.root=w(0x4f9250u);p.cursor=w(0x4f9254u);p.direct=direct;
  if((direct||ordinal==1u)&&!nativeCardDimPristine(r,p.root,p.cursor))return {};
  if(!direct&&ordinal==2u){if(g[28]<0x13d28u||g[28]-0x3d28u>r.size()-8u)return {};const auto a=g[28]-0x3d28u;if(!nativeCardDimZeroAllocated(r,a,w(a),w(a+4u),p.root,p.cursor)||p.cursor!=p.root+164u*16u+0x1120u)return {};}
  for(uint32_t i=0;i<164u;++i){p.tails[i]=w(0x4f9258u+i*4u);const uint32_t expected=(!direct&&ordinal==2u&&i==159u)?p.cursor-16u:p.root+i*16u;if(p.tails[i]!=expected)return {};}
  std::memcpy(p.builderBefore.data(),r.data()+NativeCardTextBuilder,p.builderBefore.size());
  const uint32_t f=w(NativeCardTextFontDescriptor),divisor=w(NativeCardTextFontDescriptor+0x24u);if(f!=NativeHudBuiltinFontVa||!nativeHudRange(f,NativeHudBuiltinFontExtent,r.size())||w(f)!=0x00010136u||nativeHudU16(r,f+4u)!=224u||nativeHudU16(r,f+6u)!=24u||w(f+8u)!=0x410u||w(f+12u)!=288u||!divisor||divisor>512u||!nativeHudRange(p.source,18u,r.size())||nativeHudFontHash(r.subspan(p.source,16u))!=NativeCardFormatterTextHash||r[p.source+15u]!=1u||r[p.source+16u]!=0x15u||r[p.source+17u])return {};
  int64_t next=p.absoluteX,sum=0;uint32_t sentinels=0;for(uint32_t i=0;i<NativeCardFormatterAttempts;++i){const uint8_t code=r[p.source+i];if(!code||((i<15u)&&(code==1u||code==0x15u))||!matchNativeHudGlyphSource(font,r,f,code))return {};NativeCardTextGlyphExpected item;item.address=p.source+i;item.absoluteX=uint32_t(next);item.absoluteY=p.absoluteY;auto& d=item.trace;d.descriptor=NativeCardTextFontDescriptor;d.font=f;d.headerWord=0x00010136u;d.fontField4=224u;d.nominal=24u;d.bitmapRel=0x410u;d.stride=288u;d.code=code;d.record=f+0x10u+4u*code;d.metric=int16_t(nativeHudU16(r,d.record));d.packedIndex=int16_t(nativeHudU16(r,d.record+2u));d.sentinel=d.packedIndex==-1;d.destinationX16=int32_t(next-0x6c00);d.destinationY16=int32_t(p.absoluteY-0x7100u);d.destinationSize=20;d.depth=0xffffu;d.r=p.red;d.g=p.green;d.b=p.blue;d.alpha=64u;
   if(d.metric<0||d.metric>24||d.packedIndex<-1||d.packedIndex>=224||d.sentinel!=(i>=15u))return {};sum+=d.metric;if(d.sentinel){next=0;++sentinels;}else{d.bitmapBlock=f+0x410u+uint32_t(d.packedIndex/2)*288u;d.blockValid=true;if(!nativeHudRange(d.bitmapBlock,288u,r.size()))return {};item.blockHash=nativeHudFontHash(r.subspan(d.bitmapBlock,288u));if(!item.blockHash)return {};next+=16*(d.metric*20/24+1);}item.result=uint32_t(next);p.glyphs.push_back(item);}
  p.endX=uint32_t(next);p.width=uint32_t(sum*20/divisor+NativeCardFormatterAttempts);if(sentinels!=NativeCardFormatterSentinels||p.endX||p.width!=NativeCardFormatterWidth)return {};return p;
 }catch(...){return {};}
}
// Actual original wrapper/scanner/iterator/leaf/measurement coroutine. A mismatch after direct admission is fatal before any packet write.
class NativeCardFormatterTransaction {
 std::optional<NativeCardFormatterPlan> p_;size_t next_{};bool entered_{},setup_{},iterator_{},leaf_{},iterDone_{},footer_{},measure_{},measureDone_{},formatDone_{},wrapperDone_{};
 uint32_t wrapperSp()const noexcept{return p_->parentSp-0x1e0u;}uint32_t formatSp()const noexcept{return wrapperSp()-0x100u;}uint32_t iteratorSp()const noexcept{return formatSp()-0x70u;}uint32_t leafSp()const noexcept{return iteratorSp()-0x50u;}
public:
 bool active()const noexcept{return bool(p_);}const NativeCardFormatterPlan* plan()const noexcept{return p_?&*p_:nullptr;}
 bool begin(NativeCardFormatterPlan p)noexcept{try{if(active()||!p.direct)return false;p_=std::move(p);next_=0;entered_=setup_=iterator_=leaf_=iterDone_=footer_=measure_=measureDone_=formatDone_=wrapperDone_=false;return true;}catch(...){return false;}}
 bool formatterEnter(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{
  if(!p_||entered_||g[29]!=wrapperSp()||g[31]!=0x2c03b8u||nativeHudU64(r,g[29]+0x1d8u)!=p_->parentRA||g[4]!=g[29]+0x30u||g[5]!=p_->table||g[6]!=43u||g[7]!=p_->x||g[8]!=p_->y||g[9]!=20u||g[10]!=64u||g[11]!=p_->red||nativeHudU32(r,g[29])!=p_->green||nativeHudU32(r,g[29]+8u)!=p_->blue||nativeHudU32(r,g[29]+16u)!=5u||nativeHudU32(r,g[29]+24u)||nativeHudU32(r,g[29]+32u)||!p_->sameDirectArena(r))return false;entered_=true;return true;
 }
 // At real mode0 branch target 2BFAF0, before first old builder read. S0/S2/source and S1/mode came from original scanner prelude.
 bool setupReady(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{
  if(!p_||!entered_||setup_||g[29]!=formatSp()||g[31]!=0x2c03b8u||g[2]!=0x4f9250u||g[16]!=p_->source||g[17]||g[18]!=p_->source||g[20]!=p_->y||g[21]!=20u||g[22]!=5u||g[23]!=p_->red||g[30]!=64u||nativeHudU32(r,g[29]+0xa4u)!=p_->source||nativeHudU64(r,g[29]+0xf8u)!=0x2c03b8u||!p_->sameDirectArena(r))return false;setup_=true;return true;
 }
 bool iteratorEnter(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{
  if(!p_||!setup_||iterator_||iterDone_||g[29]!=formatSp()||g[31]!=0x2bfd70u||g[16]!=p_->source+16u||g[18]!=p_->source||g[19]!=NativeCardTextBuilder||g[4]!=NativeCardTextFontDescriptor||g[5]!=NativeCardTextBuilder||g[6]!=p_->absoluteX||g[7]!=p_->absoluteY||g[8]!=0xffffu||g[9]!=p_->source||g[10]!=20u||g[11]!=64u||nativeHudU32(r,g[29])!=p_->red||nativeHudU32(r,g[29]+8u)!=p_->green||nativeHudU32(r,g[29]+16u)!=p_->blue||!p_->sameDirectArena(r))return false;iterator_=true;return true;
 }
 bool glyphEntry(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{
  if(!p_||!iterator_||iterDone_||leaf_||next_>=p_->glyphs.size()||g[29]!=iteratorSp()||g[31]!=NativeCardTextLeafRA||g[4]!=NativeCardTextFontDescriptor||g[5]!=NativeCardTextBuilder||g[8]!=0xffffu||nativeHudU64(r,g[29]+0x68u)!=0x2bfd70u||nativeHudU64(r,g[29]+0x168u)!=0x2c03b8u)return false;
  const auto& want=p_->glyphs[next_];NativeHudGlyphTraceData actual{};if(g[9]!=want.address||g[6]!=want.absoluteX||g[7]!=want.absoluteY||!decodeNativeHudGlyphTrace(r,g,actual)||!nativeCardTextSameTrace(actual,want.trace))return false;if(actual.blockValid&&nativeHudFontHash(r.subspan(actual.bitmapBlock,288u))!=want.blockHash)return false;leaf_=true;return true;
 }
 bool glyphBodySkip(std::span<const uint32_t,32> g)const noexcept{
  if(!p_||!leaf_||next_>=p_->glyphs.size())return false;const auto& want=p_->glyphs[next_];return !want.trace.sentinel&&g[29]==leafSp()&&g[31]==NativeCardTextLeafRA&&g[16]==NativeCardTextBuilder&&g[17]==24u&&g[18]==want.trace.record&&g[19]==want.absoluteX&&g[20]==NativeCardTextFontDescriptor&&g[21]==want.absoluteY&&g[22]==20u&&g[23]==64u&&g[30]==0xffffu;
 }
 bool glyphReturn(std::span<const uint32_t,32> g)noexcept{if(!p_||!leaf_||next_>=p_->glyphs.size()||g[29]!=leafSp()||g[31]!=NativeCardTextLeafRA||g[2]!=p_->glyphs[next_].result)return false;leaf_=false;++next_;return true;}
 bool iteratorReturn(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{if(!p_||!iterator_||iterDone_||leaf_||next_!=p_->glyphs.size()||g[29]!=formatSp()||g[31]!=0x2bfd70u||g[2]!=p_->endX||!p_->sameDirectArena(r))return false;iterator_=false;iterDone_=true;return true;}
 // At original scanner terminator branch, after its real mode-branch delay that sets T2=0x500000.
 bool footerReady(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{if(!p_||!iterDone_||footer_||g[29]!=formatSp()||g[31]!=0x2bfd70u||g[16]!=p_->source+16u||g[17]||g[22]!=5u||g[10]!=0x500000u||r[g[16]]!=0x15u||!p_->sameDirectArena(r))return false;footer_=true;return true;}
 bool measureEnter(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{if(!p_||!footer_||measure_||g[29]!=formatSp()||g[31]!=0x2c0148u||g[4]!=NativeCardTextFontDescriptor||g[5]!=p_->source||g[6]!=20u||!p_->sameDirectArena(r))return false;measure_=true;return true;}
 bool measureReturn(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{if(!p_||!measure_||measureDone_||g[29]!=formatSp()||g[31]!=0x2c0148u||g[2]!=p_->width||!p_->sameDirectArena(r))return false;measureDone_=true;return true;}
 bool formatterReturn(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{if(!p_||!measureDone_||formatDone_||g[29]!=formatSp()||g[31]!=0x2c03b8u||g[2]!=p_->width||!p_->sameDirectArena(r))return false;formatDone_=true;return true;}
 bool wrapperReturn(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{if(!p_||!formatDone_||wrapperDone_||g[29]!=wrapperSp()||g[31]!=p_->parentRA||g[2]!=p_->width||!p_->sameDirectArena(r))return false;wrapperDone_=true;return true;}
 bool resume(std::span<const uint8_t> r,std::span<const uint32_t,32> g,uint32_t pc)noexcept{if(!p_||!wrapperDone_||pc!=p_->parentRA||g[31]!=p_->parentRA||g[29]!=p_->parentSp||g[19]!=NativeCardTextOwner||g[20]!=p_->baseY||!nativeCardFormatterAuthoredY(r,p_->baseY,p_->y,p_->groupOrdinal)||g[2]!=p_->width||nativeHudU32(r,NativeCardTextOwner+0x14cu)!=5u||nativeHudU32(r,NativeCardTextOwner+0x154u)||nativeHudU32(r,NativeCardTextOwner+0x13cu)||nativeHudU32(r,NativeCardTextOwner+0x138u)||!p_->sameDirectArena(r))return false;p_.reset();return true;}
};
// Solid-only test: authenticate retained original formatter source/measurement and exact slot159 old arena append, no draw cut.
class NativeCardFormatterRetainedReceipt {
 std::optional<NativeCardFormatterPlan> pending_;uint32_t groups_{},root_{},cursor_{},baseY_{};std::array<uint32_t,164> tails_{};
public:
 bool active()const noexcept{return bool(pending_);}uint32_t groups()const noexcept{return groups_;}const NativeCardFormatterPlan* plan()const noexcept{return pending_?&*pending_:nullptr;}
 bool begin(NativeCardFormatterPlan p)noexcept{try{if(active()||p.direct||p.groupOrdinal!=groups_+1u||groups_>=2u||(groups_&&(p.root!=root_||p.cursor!=cursor_||p.baseY!=baseY_||p.tails!=tails_)))return false;pending_=std::move(p);return true;}catch(...){return false;}}
 bool resume(std::span<const uint8_t> r,std::span<const uint32_t,32> g,uint32_t pc)noexcept{
  if(!pending_||pc!=pending_->parentRA||g[31]!=pending_->parentRA||g[29]!=pending_->parentSp||g[19]!=NativeCardTextOwner||g[20]!=pending_->baseY||!nativeCardFormatterAuthoredY(r,pending_->baseY,pending_->y,pending_->groupOrdinal)||g[2]!=pending_->width||!pending_->retainedAfter(r))return false;
  root_=pending_->root;baseY_=pending_->baseY;cursor_=nativeHudU32(r,0x4f9254u);for(uint32_t i=0;i<164u;++i)tails_[i]=nativeHudU32(r,0x4f9258u+i*4u);++groups_;pending_.reset();return true;
 }
 bool exact(std::span<const uint8_t> r)const noexcept{if(active()||groups_!=2u||!nativeCardFormatterAuthoredBaseY(r,baseY_)||nativeHudU32(r,0x4f9250u)!=root_||nativeHudU32(r,0x4f9254u)!=cursor_)return false;for(uint32_t i=0;i<164u;++i)if(nativeHudU32(r,0x4f9258u+i*4u)!=tails_[i])return false;return true;}
};
} // namespace drakengard

#pragma once
// Private source-side immutable group receipt, compatible with GPU lane shared lightweight range contract.
#include "native_title_card_text_source.h"
#include "native_title_card_formatter_source.h"
#include "native_title_modal_glyph_range.h"
#include <algorithm>
namespace drakengard {
struct NativeCardTextDirectGroupReceipt {
 uint64_t frameId{};uint32_t sourceCall{},slot{},groupOrdinal{};size_t first{},end{};
 std::vector<uint64_t> contentIds; // exact visible glyph identity sequence, no sentinels
 NativeTitleModalGlyphKind kind{NativeTitleModalGlyphKind::DirectCardText};
 int32_t sourceYq4{}; // actual formatter authored group Y; mode4 remains zero
};
// Call only after transaction.wrapperReturn verified exact real iterator/leaf returns;
// source group's collector counts are independently sampled before admission and at seal.
inline std::optional<NativeCardTextDirectGroupReceipt> makeNativeCardTextDirectGroupReceipt(
 uint64_t frame,uint32_t ordinal,size_t first,size_t end,const NativeCardTextPlan& plan,const NativeHudBuiltinFont& font,
 size_t spritesBefore,size_t spritesAfter,size_t attemptsBefore,size_t attemptsAfter,size_t sentinelsBefore,size_t sentinelsAfter) noexcept {
 try {
  if(!frame||!ordinal||!nativeCardTextCallBit(plan.call)||plan.slot!=163u||plan.groupOrdinal!=ordinal||end<first||spritesAfter!=spritesBefore||attemptsAfter<attemptsBefore||sentinelsAfter<sentinelsBefore||attemptsAfter-attemptsBefore!=plan.glyphs.size()||!font.archive||font.archive->rootIndex!=NativeHudBuiltinFontRootIndex)return {};
  NativeCardTextDirectGroupReceipt out{frame,plan.call,plan.slot,ordinal,first,end,{}};
  size_t sentinelCount=0;out.contentIds.reserve(plan.glyphs.size());
  for(const auto& g:plan.glyphs){const auto& d=g.trace;if(d.sentinel){++sentinelCount;continue;}const auto index=uint32_t(d.packedIndex);if(d.code>=256u||d.packedIndex<0||index>=font.archive->identities.size()||index>=font.archive->textures.size()||!font.archive->identities[index]||font.records[d.code].packedIndex!=d.packedIndex||font.records[d.code].metric!=d.metric)return {};out.contentIds.push_back(font.archive->identities[index]);}
  if(sentinelsAfter-sentinelsBefore!=sentinelCount||out.contentIds.size()!=end-first)return {};
  return out;
 }catch(...){return {};}
}
inline std::optional<NativeCardTextDirectGroupReceipt> makeNativeCardFormatterDirectGroupReceipt(uint64_t frame,uint32_t ordinal,size_t first,size_t end,const NativeCardFormatterPlan& plan,const NativeHudBuiltinFont& font,size_t spritesBefore,size_t spritesAfter,size_t attemptsBefore,size_t attemptsAfter,size_t sentinelsBefore,size_t sentinelsAfter) noexcept {
 try{if(!frame||ordinal<1u||ordinal>2u||ordinal!=plan.groupOrdinal||!nativeCardFormatterCall(plan.call)||end!=first+NativeCardFormatterVisible||spritesAfter!=spritesBefore||attemptsAfter-attemptsBefore!=NativeCardFormatterAttempts||sentinelsAfter-sentinelsBefore!=NativeCardFormatterSentinels||plan.glyphs.size()!=NativeCardFormatterAttempts||!font.archive||font.archive->rootIndex!=NativeHudBuiltinFontRootIndex)return {};
  NativeCardTextDirectGroupReceipt out{frame,plan.call,159u,ordinal,first,end,{}};out.kind=NativeTitleModalGlyphKind::DirectCardFormattedText;out.sourceYq4=int32_t(plan.y*16u);if(!nativeCardFormatterYq4Valid(out.sourceYq4,ordinal))return {};size_t sentinels=0;for(const auto& item:plan.glyphs){const auto& d=item.trace;if(d.destinationY16!=out.sourceYq4)return {};if(d.sentinel){++sentinels;continue;}const auto index=uint32_t(d.packedIndex);if(d.code>=256u||d.packedIndex<0||index>=font.archive->identities.size()||index>=font.archive->textures.size()||!font.archive->identities[index]||font.records[d.code].packedIndex!=d.packedIndex||font.records[d.code].metric!=d.metric)return {};out.contentIds.push_back(font.archive->identities[index]);}if(sentinels!=NativeCardFormatterSentinels||out.contentIds.size()!=NativeCardFormatterVisible)return {};return out;}catch(...){return {};}
}
inline bool nativeCardTextDirectReceiptKindValid(const NativeCardTextDirectGroupReceipt& group)noexcept{
 if(!nativeTitleModalGlyphCallForKind(group.kind,group.sourceCall))return false;
 if(group.kind==NativeTitleModalGlyphKind::DirectCardText)return group.slot==163u&&group.sourceYq4==0&&nativeCardTextCallBit(group.sourceCall);
 return group.kind==NativeTitleModalGlyphKind::DirectCardFormattedText&&group.slot==159u&&group.groupOrdinal>=1u&&group.groupOrdinal<=2u&&group.sourceCall==(group.groupOrdinal==1u?0x2ef018u:0x2ef040u)&&group.contentIds.size()==NativeCardFormatterVisible&&nativeCardFormatterYq4Valid(group.sourceYq4,group.groupOrdinal);
}
inline bool nativeCardTextDirectDrawMatches(const NativeHudSceneSubmission& draw,uint64_t id) noexcept {
 return draw.sourceFunction==0x2a6708u&&draw.gameCaller==0x2a6c7cu&&draw.archive&&draw.archive->rootIndex==NativeHudBuiltinFontRootIndex&&draw.entryIndex<draw.archive->textures.size()&&draw.entryIndex<draw.archive->identities.size()&&id&&draw.contentId==id&&draw.archive->identities[draw.entryIndex]==id&&draw.rect.depth==0xffffu&&!draw.alternateQuad;
}
inline bool nativeCardTextDirectDrawYMatches(const NativeCardTextDirectGroupReceipt& group,const NativeHudSceneSubmission& draw)noexcept {
 return group.kind==NativeTitleModalGlyphKind::DirectCardText?group.sourceYq4==0:group.kind==NativeTitleModalGlyphKind::DirectCardFormattedText&&nativeCardFormatterYq4Valid(group.sourceYq4,group.groupOrdinal)&&draw.rect.destination[1]==float(group.sourceYq4)/16.f;
}
inline bool nativeCardTextDirectReceiptMatches(const NativeCardTextDirectGroupReceipt& group,const NativeHudSceneFrame& ordered) noexcept {
 if(!group.frameId||ordered.frameId!=group.frameId||!nativeCardTextDirectReceiptKindValid(group)||!group.groupOrdinal||group.end<group.first||group.end>ordered.draws.size()||group.contentIds.size()!=group.end-group.first)return false;
 for(size_t i=group.first;i<group.end;++i)if(ordered.draws[i].ordinal!=i||!nativeCardTextDirectDrawMatches(ordered.draws[i],group.contentIds[i-group.first])||!nativeCardTextDirectDrawYMatches(group,ordered.draws[i]))return false;
 return true;
}
// Compose path tags each source Item with OPTIONAL direct-group index and its original index.
// Call after original stable slot sort and immediately before pushing each tagged final draw.
// Empty direct groups retain the receipt at source seal but produce no GPU range.
inline bool appendNativeCardTextComposedDraw(const NativeCardTextDirectGroupReceipt& group,size_t sourceIndex,
 const NativeHudSceneSubmission& finalDraw,std::vector<NativeTitleModalGlyphRange>& ranges) noexcept {
 try {
  if(sourceIndex<group.first||sourceIndex>=group.end||group.contentIds.size()!=group.end-group.first||!nativeCardTextDirectDrawMatches(finalDraw,group.contentIds[sourceIndex-group.first])||!nativeCardTextDirectDrawYMatches(group,finalDraw))return false;
  const size_t local=sourceIndex-group.first;
  if(!local){if(group.contentIds.size()>UINT32_MAX)return false;if(!ranges.empty()){const auto& prev=ranges.back();if(prev.slot>group.slot||(prev.slot==group.slot&&prev.groupOrdinal>=group.groupOrdinal)||uint64_t(prev.first)+prev.count>finalDraw.ordinal)return false;}
   for(const auto& r:ranges)if(r.groupOrdinal==group.groupOrdinal)return false;
   ranges.push_back(NativeTitleModalGlyphRange{group.frameId,finalDraw.ordinal,uint32_t(group.contentIds.size()),group.sourceCall,group.slot,group.groupOrdinal,group.kind,group.contentIds,group.sourceYq4});return true;
  }
  if(ranges.empty())return false;const auto& range=ranges.back();return range.frameId==group.frameId&&range.sourceCall==group.sourceCall&&range.slot==group.slot&&range.groupOrdinal==group.groupOrdinal&&range.kind==group.kind&&range.sourceYq4==group.sourceYq4&&range.count==group.contentIds.size()&&uint64_t(range.first)+local==finalDraw.ordinal&&range.contentIds[local]==finalDraw.contentId;
 }catch(...){return false;}
}
inline bool coherentNativeCardTextComposedRanges(uint64_t frame,const NativeHudSceneFrame& composed,
 std::span<const NativeCardTextDirectGroupReceipt> sourceReceipts,std::span<const NativeTitleModalGlyphRange> ranges) noexcept {
 if(!frame||composed.frameId!=frame)return false;
 size_t visibleGroups=0;for(size_t i=0;i<sourceReceipts.size();++i){const auto& r=sourceReceipts[i];if(r.frameId!=frame||!nativeCardTextDirectReceiptKindValid(r)||!r.groupOrdinal||r.end<r.first||r.end-r.first!=r.contentIds.size()||(i&&sourceReceipts[i-1].groupOrdinal>=r.groupOrdinal))return false;if(!r.contentIds.empty())++visibleGroups;}
 if(ranges.size()!=visibleGroups)return false;
 if(!sourceReceipts.empty()&&sourceReceipts.front().kind==NativeTitleModalGlyphKind::DirectCardFormattedText){if(sourceReceipts.size()!=2u||sourceReceipts[1].kind!=NativeTitleModalGlyphKind::DirectCardFormattedText||!nativeCardFormatterPairYq4(sourceReceipts[0].sourceYq4,sourceReceipts[1].sourceYq4))return false;}
 uint64_t previousEnd=0;uint32_t previousSlot=0,previousOrdinal=0;
 for(size_t i=0;i<ranges.size();++i){const auto& range=ranges[i];if(range.frameId!=frame||!nativeTitleModalGlyphCallForKind(range.kind,range.sourceCall)||!range.count||range.count!=range.contentIds.size()||range.first<previousEnd||uint64_t(range.first)+range.count>composed.draws.size()||(i&&(range.slot<previousSlot||(range.slot==previousSlot&&range.groupOrdinal<=previousOrdinal))))return false;
  const auto group=std::find_if(sourceReceipts.begin(),sourceReceipts.end(),[&](const auto& r){return r.groupOrdinal==range.groupOrdinal;});if(group==sourceReceipts.end()||group->sourceCall!=range.sourceCall||group->slot!=range.slot||group->kind!=range.kind||group->sourceYq4!=range.sourceYq4||group->contentIds!=range.contentIds)return false;
  for(size_t j=0;j<i;++j)if(ranges[j].groupOrdinal==range.groupOrdinal)return false;
  for(size_t j=0;j<range.count;++j){const auto& d=composed.draws[range.first+j];if(d.ordinal!=range.first+j||!nativeCardTextDirectDrawMatches(d,range.contentIds[j])||!nativeCardTextDirectDrawYMatches(*group,d))return false;}
  previousEnd=uint64_t(range.first)+range.count;previousSlot=range.slot;previousOrdinal=range.groupOrdinal;
 }
 return true;
}
} // namespace drakengard

#pragma once
#include "native_hud_ot_plan.h"
#include "native_hud_enemy_bar_order.h"
#include "native_hud_player_health.h"
#include <limits>
namespace drakengard {
// Immutable source frame remains in capture chronology; copied draw list has
// renderer ordinals only. Reverse mappings preserve exact source identity.
struct NativeHudOtSortedView {
 NativeHudSceneFrame frame;
 std::vector<size_t> sortedToMerged,mergedToSorted;
 std::vector<NativeHudEnemyBarQuad> barQuads;
 std::vector<NativeHudEnemyBarRun> barRuns;
 std::optional<NativeHudPlayerHealthPlan> health;
 struct ParticleInsertion {size_t beforeDraw{},afterBarRuns{},sourceOrdinal{};};
 std::vector<ParticleInsertion> particles;
 std::optional<size_t> blurAt,gradientAt;
};
inline bool nativeHudSameOtGroup(const NativeHudOtItem& a,const NativeHudOtItem& b)noexcept{return a.slot==b.slot&&a.commit==b.commit;}
inline bool buildNativeHudOtSortedView(const NativeHudOtPlan& order,const NativeHudSceneFrame& base,const NativeHudGlyphSnapshot& glyphs,
 const NativeHudSceneFrame& merged,const NativeHudEnemyBarSnapshot* enemy,const NativeHudPlayerHealthSnapshot* hp,bool hasBlur,bool hasGradient,NativeHudOtSortedView& output,uint32_t* rejectLine=nullptr,size_t particleCount=0) noexcept {
 if(rejectLine)*rejectLine=0;const auto fail=[&](uint32_t line)noexcept{if(rejectLine&&!*rejectLine)*rejectLine=line;return false;};
 constexpr size_t Missing=std::numeric_limits<size_t>::max();
 try{
  if(!order.frameId||order.frameId!=base.frameId||order.frameId!=glyphs.frameId||order.frameId!=merged.frameId||!glyphs.hudPublished||
     !native_hud_glyph_snapshot_detail::valid(glyphs)||glyphs.baseHudCount!=base.draws.size())return fail(__LINE__);
  NativeHudOtSortedView out;out.frame.frameId=order.frameId;out.mergedToSorted.assign(merged.draws.size(),Missing);
  std::vector<size_t> spriteToMerged(base.draws.size(),Missing),glyphToMerged(glyphs.glyphs.size(),Missing);
  size_t gi=0,mi=0;for(size_t bi=0;bi<=base.draws.size();++bi){while(gi<glyphs.glyphs.size()&&glyphs.glyphs[gi].beforeHudOrdinal==bi){
    const auto& g=glyphs.glyphs[gi];if(g.glyphOrdinal!=gi)return fail(__LINE__);if(g.packedIndex!=-1){if(mi>=merged.draws.size()||merged.draws[mi].ordinal!=mi||merged.draws[mi].sourceFunction!=0x2a6708)return fail(__LINE__);glyphToMerged[gi]=mi++;}++gi;}
   if(bi<base.draws.size()){if(mi>=merged.draws.size()||base.draws[bi].ordinal!=bi||merged.draws[mi].ordinal!=mi||base.draws[bi].contentId!=merged.draws[mi].contentId||base.draws[bi].sourceFunction!=merged.draws[mi].sourceFunction||base.draws[bi].gameCaller!=merged.draws[mi].gameCaller)return fail(__LINE__);spriteToMerged[bi]=mi++;}}
  if(mi!=merged.draws.size()||gi!=glyphs.glyphs.size())return fail(__LINE__);
  std::vector<NativeHudEnemyBarQuad> originalQuads;std::vector<NativeHudEnemyBarRun> originalRuns;
  if(enemy&&!nativeHudEnemyBarRuns(*enemy,base,glyphs,originalQuads,originalRuns))return fail(__LINE__);
  std::optional<NativeHudPlayerHealthPlan> originalHealth;if(hp&&!buildNativeHudPlayerHealthPlan(*hp,base,glyphs,merged,originalHealth))return fail(__LINE__);
  std::array<std::vector<bool>,7> seen;seen[0].resize(base.draws.size());seen[1].resize(glyphs.glyphs.size());seen[2].resize(enemy?enemy->bars.size():0);seen[3].resize(originalHealth?1:0);seen[4].resize(hasGradient?1:0);seen[5].resize(hasBlur?1:0);seen[6].resize(particleCount);
  auto seenOnce=[&](const NativeHudOtItem& p){auto k=unsigned(p.event.kind);if(k>=seen.size()||p.event.ordinal>=seen[k].size()||seen[k][p.event.ordinal])return fail(__LINE__);seen[k][p.event.ordinal]=true;return true;};
  auto appendDraw=[&](size_t original){if(original==Missing)return true;if(original>=merged.draws.size()||out.mergedToSorted[original]!=Missing)return fail(__LINE__);auto d=merged.draws[original];d.ordinal=uint32_t(out.frame.draws.size());out.mergedToSorted[original]=d.ordinal;out.sortedToMerged.push_back(original);out.frame.draws.push_back(std::move(d));return true;};
  bool splitNextBar=false;
  auto appendBar=[&](const NativeHudEnemyBarQuad& q){const size_t pos=out.frame.draws.size();if(!splitNextBar&&!out.barRuns.empty()&&out.barRuns.back().beforeMergedOrdinal==pos)++out.barRuns.back().count;else out.barRuns.push_back({pos,out.barQuads.size(),1});out.barQuads.push_back(q);splitNextBar=false;};
  for(size_t i=0;i<order.items.size();++i){const auto& item=order.items[i];if(i&&std::tie(item.slot,item.commit,item.within)<=std::tie(order.items[i-1].slot,order.items[i-1].commit,order.items[i-1].within))return fail(__LINE__);if(!seenOnce(item))return fail(__LINE__);
   switch(item.event.kind){
    case NativeHudOtKind::Sprite: {const auto mi=spriteToMerged[item.event.ordinal];const auto& source=base.draws[item.event.ordinal];if(nativeHudAerialEffectCaller(source.sourceFunction,source.gameCaller)&&nativeHudAerialEffectDirectEnabled()&&(item.slot!=143||!source.aerialPlan||source.aerialPlan->frame!=order.frameId||mi>=merged.draws.size()||merged.draws[mi].aerialPlan!=source.aerialPlan))return fail(__LINE__);if(!appendDraw(mi))return fail(__LINE__);break;}
    case NativeHudOtKind::Glyph: if(!appendDraw(glyphToMerged[item.event.ordinal]))return fail(__LINE__);break;
    case NativeHudOtKind::EnemyBar:{if(item.slot!=143||!enemy)return fail(__LINE__);const auto& rec=enemy->bars[item.event.ordinal];std::vector<NativeHudEnemyBarQuad> part;if(!appendNativeHudEnemyBarQuads(rec,part))return fail(__LINE__);
     if(rec.enemyClass>=2){if(i+1>=order.items.size())return fail(__LINE__);const auto& marker=order.items[++i];if(!nativeHudSameOtGroup(item,marker)||marker.within!=item.within+1||marker.event.kind!=NativeHudOtKind::Sprite||marker.event.ordinal!=rec.beforeHudOrdinal||!seenOnce(marker)||part.size()!=5)return fail(__LINE__);appendBar(part[0]);if(!appendDraw(spriteToMerged[marker.event.ordinal]))return fail(__LINE__);for(size_t j=1;j<part.size();++j)appendBar(part[j]);}
     else for(const auto& q:part)appendBar(q);break;}
    case NativeHudOtKind::HealthSolid:{if(item.slot!=154||!originalHealth||i+40>=order.items.size())return fail(__LINE__);out.health=NativeHudPlayerHealthPlan{order.frameId,out.frame.draws.size(),originalHealth->width};
     for(size_t k=1;k<=40;++k){const auto& pip=order.items[i+k];if(!nativeHudSameOtGroup(item,pip)||pip.within!=item.within+k||pip.event.kind!=NativeHudOtKind::Sprite||pip.event.ordinal>=spriteToMerged.size()||spriteToMerged[pip.event.ordinal]!=originalHealth->beforeMergedOrdinal+k-1)return fail(__LINE__);}break;}
    case NativeHudOtKind::Particle:if(item.slot!=143)return fail(__LINE__);out.particles.push_back({out.frame.draws.size(),out.barRuns.size(),item.event.ordinal});splitNextBar=true;break;
    case NativeHudOtKind::Gradient:if(item.slot!=152||out.gradientAt)return fail(__LINE__);out.gradientAt=out.frame.draws.size();break;
    case NativeHudOtKind::Blur:if(item.slot!=151||out.blurAt)return fail(__LINE__);out.blurAt=out.frame.draws.size();break;
   }
  }
  for(const auto& row:seen)if(std::find(row.begin(),row.end(),false)!=row.end())return fail(__LINE__);
  if(out.frame.draws.size()!=merged.draws.size()||out.barQuads.size()!=originalQuads.size()||out.health.has_value()!=originalHealth.has_value()||out.gradientAt.has_value()!=hasGradient||out.blurAt.has_value()!=hasBlur)return fail(__LINE__);
  if(out.blurAt&&out.gradientAt&&*out.blurAt>*out.gradientAt)return fail(__LINE__);
  // Existing shared-depth renderer draws bar runs on pre-effect side. No late world bars permitted.
  for(const auto& run:out.barRuns)if((out.blurAt&&run.beforeMergedOrdinal>*out.blurAt)||(out.gradientAt&&run.beforeMergedOrdinal>*out.gradientAt))return fail(__LINE__);
  if(out.health&&((out.blurAt&&out.health->beforeMergedOrdinal<*out.blurAt)||(out.gradientAt&&out.health->beforeMergedOrdinal<*out.gradientAt)))return fail(__LINE__);
  output=std::move(out);return true;
 }catch(...){return fail(__LINE__);}
}
}
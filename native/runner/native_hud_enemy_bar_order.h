#pragma once
#include "native_hud_enemy_bar.h"
#include "native_hud_glyph_snapshot.h"
#include <cmath>

namespace drakengard {
// Interleave untextured ranges around a glyph-merged textured HUD frame.
// A range with beforeMergedOrdinal=N is drawn immediately before draw N;
// N==mergedCount is after the last textured submission.
struct NativeHudEnemyBarRun {size_t beforeMergedOrdinal{},first{},count{};};
inline bool nativeHudEnemyBarRuns(const NativeHudEnemyBarSnapshot& bars,const NativeHudSceneFrame& base,
        const NativeHudGlyphSnapshot& glyphs,std::vector<NativeHudEnemyBarQuad>& quads,std::vector<NativeHudEnemyBarRun>& runs) noexcept {
    if(!validNativeHudEnemyBarSnapshot(bars)||!native_hud_glyph_snapshot_detail::valid(glyphs)||!glyphs.hudPublished||
       bars.frameId!=base.frameId||bars.frameId!=glyphs.frameId||bars.baseHudCount!=base.draws.size()||bars.baseHudCount!=glyphs.baseHudCount||
       bars.glyphCount!=glyphs.glyphs.size())return false;
    try{
        // Verify the exact original textured marker between the black backing
        // and normal bar quads. Never substitute or reorder a random sprite.
        for(const auto& d:bars.bars)if(d.enemyClass>=2){const auto& marker=base.draws[d.beforeHudOrdinal];
            if(marker.ordinal!=d.beforeHudOrdinal||marker.sourceFunction!=0x2a931c||marker.gameCaller!=0x2b12f0||!marker.archive||
               marker.archive->rootIndex!=1028||marker.entryIndex!=28||marker.rect.depth!=uint32_t(d.projectedZ16)/16||
               marker.rect.destination!=std::array<float,4>{std::floor(float(d.x16)/16.f)-54.f,std::floor(float(d.y16)/16.f)-10.f,16.f,16.f})return false;
        }
        std::vector<size_t> visible(glyphs.glyphs.size()+1);
        for(size_t i=0;i<glyphs.glyphs.size();++i)visible[i+1]=visible[i]+size_t(glyphs.glyphs[i].packedIndex!=-1);
        std::vector<NativeHudEnemyBarQuad> plan;if(!nativeHudEnemyBarQuadPlan(bars,plan))return false;
        std::vector<NativeHudEnemyBarRun> groups;
        for(size_t i=0;i<plan.size();++i){const auto& q=plan[i];
            // Prefix of glyphs occurred before this untextured command; both
            // producer counters must agree with the exact base-HUD chronology.
            if(q.beforeGlyphOrdinal&&glyphs.glyphs[q.beforeGlyphOrdinal-1].beforeHudOrdinal>q.beforeHudOrdinal)return false;
            if(q.beforeGlyphOrdinal<glyphs.glyphs.size()&&glyphs.glyphs[q.beforeGlyphOrdinal].beforeHudOrdinal<q.beforeHudOrdinal)return false;
            const size_t merged=q.beforeHudOrdinal+visible[q.beforeGlyphOrdinal];
            if(!groups.empty()&&merged<groups.back().beforeMergedOrdinal)return false;
            if(!groups.empty()&&merged==groups.back().beforeMergedOrdinal)++groups.back().count;
            else groups.push_back({merged,i,1});
        }
        quads=std::move(plan);runs=std::move(groups);return true;
    }catch(...){return false;}
}
} // namespace drakengard

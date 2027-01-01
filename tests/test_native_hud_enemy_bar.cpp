#include "native_hud_enemy_bar_order.h"
#include <cassert>
#include <cstdio>
using namespace drakengard;
int main(){
    // Numeric inputs from actual trace frame4493, no original packet payload.
    NativeHudEnemyBarTraceData d{};d.x16=5340;d.y16=1390;d.projectedZ16=29824;d.projectedW16=4441;d.maxHp=d.currentHp=20;d.totalWidth=d.filledWidth=32;d.halfWidth=16;d.colorClass=1;d.enemyClass=2;d.alpha=128;
    NativeHudEnemyBarLiveBridge bridge;assert(bridge.begin(4493)&&bridge.add(4493,0,37,true,d));
    d.listIndex=1;d.enemyClass=0;d.x16=4248;d.y16=1384;d.projectedZ16=29186;d.projectedW16=4537;assert(bridge.add(4493,1,37,true,d));
    d.listIndex=2;d.x16=4664;d.y16=1358;d.projectedZ16=26203;d.projectedW16=5045;assert(bridge.add(4493,1,37,true,d));
    d.listIndex=3;d.x16=4601;d.y16=1426;d.projectedZ16=33865;d.projectedW16=3917;assert(bridge.add(4493,1,37,true,d));
    assert(bridge.end(4493,84,37,true));auto snap=bridge.latest();assert(snap&&snap->bars.size()==4);
    std::vector<NativeHudEnemyBarQuad> quads;assert(nativeHudEnemyBarQuadPlan(*snap,quads)&&quads.size()==17);
    const std::array<int32_t,4> black{4876,1262,5660,1438},border{4892,1294,5628,1406},swatch{4924,1326,4988,1390},fill{5084,1326,5596,1390};
    const std::array<uint8_t,4> blackColor{0,0,0,128},borderColor{70,56,36,128},swatchColor{128,128,128,128},bedColor{39,25,2,128},fillColor{128,110,44,128};
    assert(quads[0].rect16==black&&quads[0].rgba==blackColor&&quads[0].beforeHudOrdinal==0&&quads[0].beforeGlyphOrdinal==37&&quads[0].depth==1864);
    assert(quads[1].rect16==border&&quads[1].rgba==borderColor&&quads[1].beforeHudOrdinal==1);
    assert(quads[2].rect16==swatch&&quads[2].rgba==swatchColor&&quads[3].rgba==bedColor&&quads[4].rect16==fill&&quads[4].rgba==fillColor);
    assert(quads[5].barOrdinal==1&&quads[5].beforeHudOrdinal==1&&quads[5].depth==1824);
    // Validate exact interleave against the actual marker slot/caller/coords
    // and 37 preceding glyph events (one synthetic non-rendering sentinel).
    NativeHudSceneFrame base{4493,std::vector<NativeHudSceneSubmission>(84)};
    auto d2d=std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{1028,{},std::vector<NativeHudTexture>(29),std::vector<uint64_t>(29)});
    auto& marker=base.draws[0];marker.sourceFunction=0x2a931c;marker.gameCaller=0x2b12f0;marker.entryIndex=28;marker.archive=d2d;marker.rect.depth=1864;marker.rect.destination={279,76,16,16};
    NativeHudGlyphSnapshot glyphs{4493,84,true,{}};for(uint32_t i=0;i<37;++i){NativeHudGlyphRecordSnapshot r{};r.glyphOrdinal=i;r.input.destinationSize=24;r.metric=8;r.packedIndex=i==0?-1:1;r.blockId=i==0?0:1;glyphs.glyphs.push_back(r);}
    std::vector<NativeHudEnemyBarRun> runs;assert(nativeHudEnemyBarRuns(*snap,base,glyphs,quads,runs)&&runs.size()==2&&runs[0].beforeMergedOrdinal==36&&runs[0].count==1&&runs[1].beforeMergedOrdinal==37&&runs[1].count==16);
    marker.gameCaller=0x1234;assert(!nativeHudEnemyBarRuns(*snap,base,glyphs,quads,runs));marker.gameCaller=0x2b12f0;
    glyphs.frameId=4492;assert(!nativeHudEnemyBarRuns(*snap,base,glyphs,quads,runs));glyphs.frameId=4493;
    std::vector<uint8_t> bytes;NativeHudEnemyBarSnapshot decoded;assert(encodeNativeHudEnemyBarSnapshot(*snap,bytes)&&decodeNativeHudEnemyBarSnapshot(bytes,decoded));assert(nativeHudEnemyBarQuadPlan(decoded,quads)&&quads.size()==17);bytes[40]^=1;assert(!decodeNativeHudEnemyBarSnapshot(bytes,decoded));
    // Half HP variant. Never silently omit a rejected class/width/ordering.
    auto half=snap->bars[1];half.currentHp=10;half.filledWidth=16;quads.clear();assert(appendNativeHudEnemyBarQuads(half,quads)&&quads.size()==4&&quads.back().rect16[2]==half.x16);
    assert(bridge.begin(4494));d.enemyClass=2;assert(bridge.add(4494,0,0,true,d)&&!bridge.add(4494,0,0,true,d)&&!bridge.end(4494,1,0,true)&&bridge.latest()==snap);
    assert(bridge.begin(4495)&&bridge.add(4495,0,0,true,d)&&!bridge.end(4495,0,0,true));
    assert(bridge.begin(4496)&&bridge.end(4496,0,0,true)&&bridge.latest()->bars.empty());
    std::puts("native enemy bar semantic quads PASS (17 actual-shape rectangles, order, colors, snapshot)");
}

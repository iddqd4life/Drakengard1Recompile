#pragma once
#include "native_hud_enemy_bar_guest.h"
#include <algorithm>
#include <array>
#include <memory>
#include <mutex>
#include <vector>

namespace drakengard {
struct NativeHudEnemyBarRecord {
    uint32_t ordinal{},beforeHudOrdinal{},beforeGlyphOrdinal{},listIndex{};
    int32_t x16{},y16{},projectedZ16{},projectedW16{};
    int32_t maxHp{},currentHp{},colorClass{},enemyClass{},totalWidth{},halfWidth{},filledWidth{};
    uint32_t alpha{};
};
struct NativeHudEnemyBarSnapshot {
    uint64_t frameId{};uint32_t baseHudCount{},glyphCount{};
    std::vector<NativeHudEnemyBarRecord> bars;
};
struct NativeHudEnemyBarQuad {
    uint32_t beforeHudOrdinal{},beforeGlyphOrdinal{},barOrdinal{},part{},depth{};
    std::array<int32_t,4> rect16{}; // x0,y0,x1,y1 in 1/16 logical canvas pixels
    std::array<uint8_t,4> rgba{}; // native game RGB bytes; alpha nominal 0..128
    // Original TEST=5008b: depth GEQUAL, alpha GREATER8, keep destination on failure.
    // Native depth equivalence is not yet proven. Do not silently disable depth.
    static constexpr uint32_t AlphaThreshold=8;
};
inline bool validNativeHudEnemyBar(const NativeHudEnemyBarRecord& d) noexcept {
    return d.listIndex<128&&d.maxHp>0&&d.currentHp>0&&d.currentHp<=d.maxHp&&d.colorClass>=0&&d.colorClass<=3&&d.enemyClass>=0&&d.enemyClass<=3&&
        (d.totalWidth==32||d.totalWidth==48)&&d.halfWidth==d.totalWidth/2&&d.filledWidth>0&&d.filledWidth<=d.totalWidth&&
        d.alpha<=128&&d.projectedZ16>=0&&d.projectedW16>=300&&d.x16>=INT32_MIN+1024&&d.x16<=INT32_MAX-1024&&d.y16>=INT32_MIN+256&&d.y16<=INT32_MAX-256;
}
inline bool appendNativeHudEnemyBarQuads(const NativeHudEnemyBarRecord& d,std::vector<NativeHudEnemyBarQuad>& out) {
    if(!validNativeHudEnemyBar(d)||d.beforeHudOrdinal==UINT32_MAX)return false;
    const int32_t half=d.halfWidth;uint32_t hud=d.beforeHudOrdinal;const uint8_t a=uint8_t(d.alpha);
    auto add=[&](uint32_t part,int32_t x0,int32_t y0,int32_t x1,int32_t y1,std::array<uint8_t,4> rgba){
        out.push_back({hud,d.beforeGlyphOrdinal,d.ordinal,part,uint32_t(d.projectedZ16)/16,{d.x16+x0*16,d.y16+y0*16,d.x16+x1*16,d.y16+y1*16},rgba});
    };
    // Class >=2 first draws black backing then original textured indicator via
    // wrapper 2A9D98, return 2B12F0. Remaining four solids follow that marker.
    if(d.enemyClass>=2){add(0,-half-13,-8,half+4,3,{0,0,0,a});++hud;}
    add(1,-half-12,-6,half+2,1,{70,56,36,a});
    constexpr std::array<std::array<uint8_t,3>,4> swatch{{{70,56,36},{128,128,128},{128,0,0},{0,0,0}}};
    const auto c=swatch[d.colorClass];add(2,-half-10,-4,-half-6,0,{c[0],c[1],c[2],d.colorClass==0?uint8_t(0):a});
    add(3,-half,-4,half,0,{39,25,2,a});
    add(4,-half,-4,d.filledWidth-half,0,{128,110,44,a});
    return true;
}
inline bool validNativeHudEnemyBarSnapshot(const NativeHudEnemyBarSnapshot& s) noexcept {
    if(!s.frameId||s.baseHudCount>8192||s.glyphCount>2048||s.bars.size()>128)return false;
    uint32_t lastHud=0,lastGlyph=0;
    for(size_t i=0;i<s.bars.size();++i){const auto& d=s.bars[i];
        if(d.ordinal!=i||d.beforeHudOrdinal<lastHud||d.beforeGlyphOrdinal<lastGlyph||d.beforeHudOrdinal>s.baseHudCount||d.beforeGlyphOrdinal>s.glyphCount||
           (d.enemyClass>=2&&d.beforeHudOrdinal==s.baseHudCount)||!validNativeHudEnemyBar(d))return false;
        lastHud=d.beforeHudOrdinal+(d.enemyClass>=2?1u:0u);lastGlyph=d.beforeGlyphOrdinal;
    }
    return true;
}
inline bool nativeHudEnemyBarQuadPlan(const NativeHudEnemyBarSnapshot& s,std::vector<NativeHudEnemyBarQuad>& out) noexcept {
    if(!validNativeHudEnemyBarSnapshot(s))return false;
    try{std::vector<NativeHudEnemyBarQuad> quads;quads.reserve(s.bars.size()*5);for(const auto& d:s.bars)if(!appendNativeHudEnemyBarQuads(d,quads))return false;out=std::move(quads);return true;}catch(...){return false;}
}
// Numeric-only immutable frame snapshot. No guest addresses or packet data.
inline bool encodeNativeHudEnemyBarSnapshot(const NativeHudEnemyBarSnapshot& s,std::vector<uint8_t>& out) noexcept {
    if(!validNativeHudEnemyBarSnapshot(s))return false;
    try{std::vector<uint8_t> b{'D','1','E','N','B','A','R','1'};auto put=[&](uint64_t x,size_t n){for(size_t i=0;i<n;++i)b.push_back(uint8_t(x>>(8*i)));};
        put(s.frameId,8);put(s.baseHudCount,4);put(s.glyphCount,4);put(s.bars.size(),4);
        for(const auto& d:s.bars)for(uint32_t x:{d.ordinal,d.beforeHudOrdinal,d.beforeGlyphOrdinal,d.listIndex,uint32_t(d.x16),uint32_t(d.y16),uint32_t(d.projectedZ16),uint32_t(d.projectedW16),uint32_t(d.maxHp),uint32_t(d.currentHp),uint32_t(d.colorClass),uint32_t(d.enemyClass),uint32_t(d.totalWidth),uint32_t(d.halfWidth),uint32_t(d.filledWidth),d.alpha})put(x,4);
        uint64_t hash=14695981039346656037ull;for(uint8_t x:b)hash=(hash^x)*1099511628211ull;put(hash,8);out=std::move(b);return true;
    }catch(...){return false;}
}
inline bool decodeNativeHudEnemyBarSnapshot(std::span<const uint8_t> b,NativeHudEnemyBarSnapshot& out) noexcept {
    constexpr std::array<uint8_t,8> magic{'D','1','E','N','B','A','R','1'};
    if(b.size()<36||b.size()>36+128*64||!std::equal(magic.begin(),magic.end(),b.begin()))return false;
    const auto count=nativeHudU32(b,24);if(count>128||b.size()!=36+count*64)return false;
    uint64_t hash=14695981039346656037ull;for(uint8_t x:b.first(b.size()-8))hash=(hash^x)*1099511628211ull;if(hash!=nativeHudU64(b,b.size()-8))return false;
    try{NativeHudEnemyBarSnapshot s{nativeHudU64(b,8),nativeHudU32(b,16),nativeHudU32(b,20),{}};s.bars.reserve(count);
        for(size_t pos=28;pos<b.size()-8;pos+=64){std::array<uint32_t,16> x{};for(size_t i=0;i<x.size();++i)x[i]=nativeHudU32(b,pos+4*i);
            s.bars.push_back({x[0],x[1],x[2],x[3],int32_t(x[4]),int32_t(x[5]),int32_t(x[6]),int32_t(x[7]),int32_t(x[8]),int32_t(x[9]),int32_t(x[10]),int32_t(x[11]),int32_t(x[12]),int32_t(x[13]),int32_t(x[14]),x[15]});}
        if(!validNativeHudEnemyBarSnapshot(s))return false;out=std::move(s);return true;
    }catch(...){return false;}
}
struct NativeHudEnemyBarStats {uint64_t frameId{};size_t attempted{},captured{},rejected{};};
class NativeHudEnemyBarLiveBridge {
    mutable std::mutex mutex_;uint64_t active_{},lastStarted_{};bool poisoned_{};
    NativeHudEnemyBarStats stats_{};std::vector<NativeHudEnemyBarRecord> pending_;
    std::shared_ptr<const NativeHudEnemyBarSnapshot> latest_;
    bool reject() noexcept{poisoned_=true;++stats_.rejected;return false;}
    void discard() noexcept{active_=0;poisoned_=false;pending_.clear();}
public:
    bool begin(uint64_t frameId) noexcept{std::lock_guard lock(mutex_);if(!frameId||active_||frameId<=lastStarted_)return false;discard();active_=lastStarted_=frameId;stats_={frameId};return true;}
    bool add(uint64_t frameId,size_t beforeHud,size_t beforeGlyph,bool valid,const NativeHudEnemyBarTraceData& d) noexcept {
        std::lock_guard lock(mutex_);if(!active_||active_!=frameId)return false;++stats_.attempted;
        if(poisoned_||!valid||pending_.size()>=128||beforeHud>8192||beforeGlyph>2048||
           (!pending_.empty()&&(beforeHud<pending_.back().beforeHudOrdinal+(pending_.back().enemyClass>=2?1u:0u)||beforeGlyph<pending_.back().beforeGlyphOrdinal)))return reject();
        NativeHudEnemyBarRecord r{uint32_t(pending_.size()),uint32_t(beforeHud),uint32_t(beforeGlyph),d.listIndex,d.x16,d.y16,d.projectedZ16,d.projectedW16,d.maxHp,d.currentHp,d.colorClass,d.enemyClass,d.totalWidth,d.halfWidth,d.filledWidth,d.alpha};
        if(!validNativeHudEnemyBar(r))return reject();try{pending_.push_back(r);++stats_.captured;return true;}catch(...){return reject();}
    }
    bool capture(uint64_t frameId,size_t beforeHud,size_t beforeGlyph,std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr) noexcept {
        NativeHudEnemyBarTraceData d{};const bool valid=decodeNativeHudEnemyBarTrace(ram,gpr,d);return add(frameId,beforeHud,beforeGlyph,valid,d);
    }
    bool end(uint64_t frameId,size_t baseHudCount,size_t glyphCount,bool otherHudPublished) noexcept {
        std::lock_guard lock(mutex_);if(!active_||active_!=frameId)return false;
        if(poisoned_||!otherHudPublished||baseHudCount>8192||glyphCount>2048){discard();return false;}
        try{NativeHudEnemyBarSnapshot s{frameId,uint32_t(baseHudCount),uint32_t(glyphCount),std::move(pending_)};
            if(!validNativeHudEnemyBarSnapshot(s)){discard();return false;}latest_=std::make_shared<const NativeHudEnemyBarSnapshot>(std::move(s));discard();return true;}catch(...){discard();return false;}
    }
    bool abort(uint64_t frameId) noexcept{std::lock_guard lock(mutex_);if(!active_||active_!=frameId)return false;discard();return true;}
    NativeHudEnemyBarStats stats()const noexcept{std::lock_guard lock(mutex_);return stats_;}
    std::shared_ptr<const NativeHudEnemyBarSnapshot> latest()const noexcept{std::lock_guard lock(mutex_);return latest_;}
};
} // namespace drakengard

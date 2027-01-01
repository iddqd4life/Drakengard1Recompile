#pragma once
#include "native_hud_glyph_guest.h"
#include "native_hud_glyph_snapshot.h"
#include <mutex>

namespace drakengard {
struct NativeHudGlyphLiveStats {uint64_t frameId{};size_t attempted{},captured{},sentinels{},rejected{};};
// One verified producer. The bridge owns only immutable numeric submissions;
// guest addresses and raw glyph blocks never survive capture. HUD sprite and
// glyph ordinals stay independent until mergeNativeHudGlyphs at frame end.
class NativeHudGlyphLiveBridge {
    mutable std::mutex mutex_;
    uint64_t active_{},lastStarted_{};
    bool poisoned_{};
    NativeHudGlyphLiveStats stats_{};
    std::vector<NativeHudGlyphRecordSnapshot> pending_;
    std::shared_ptr<const NativeHudGlyphSnapshot> latest_;
    bool reject() noexcept{poisoned_=true;++stats_.rejected;return false;}
    void discardPending() noexcept{active_=0;poisoned_=false;pending_.clear();}
    static bool validTrace(const NativeHudGlyphTraceData& d,uint64_t blockHash) noexcept {
        if(!d.descriptor||d.font!=NativeHudBuiltinFontVa||d.headerWord!=0x00010136u||d.fontField4!=224||
           d.nominal!=24||d.bitmapRel!=0x410||d.stride!=288||d.code>=256||d.record!=d.font+0x10+4*d.code||
           d.metric<0||d.metric>24||d.packedIndex<-1||d.packedIndex>=224||d.sentinel!=(d.packedIndex==-1)||
           d.destinationSize<=0||d.destinationSize>4096||d.r>255||d.g>255||d.b>255||d.alpha>255)return false;
        if(d.sentinel)return !d.blockValid&&!d.bitmapBlock&&!blockHash;
        return d.blockValid&&d.bitmapBlock==d.font+d.bitmapRel+uint32_t(d.packedIndex/2)*d.stride&&blockHash!=0;
    }
public:
    bool begin(uint64_t frameId) noexcept{
        std::lock_guard lock(mutex_);if(!frameId||active_||frameId<=lastStarted_)return false;
        discardPending();lastStarted_=active_=frameId;stats_={frameId};return true;
    }
    bool add(uint64_t frameId,size_t beforeHudOrdinal,bool valid,const NativeHudGlyphTraceData& d,uint32_t caller,uint64_t blockHash) noexcept {
        using namespace native_hud_glyph_snapshot_detail;
        std::lock_guard lock(mutex_);if(!active_||frameId!=active_)return false;
        ++stats_.attempted;
        if(poisoned_||!valid||!validTrace(d,blockHash)||pending_.size()>=MaxGlyphs||beforeHudOrdinal>MaxHud||
           (!pending_.empty()&&beforeHudOrdinal<pending_.back().beforeHudOrdinal))return reject();
        try{
            NativeHudGlyphRecordSnapshot g{};g.beforeHudOrdinal=uint32_t(beforeHudOrdinal);g.glyphOrdinal=uint32_t(pending_.size());
            g.input={d.code,caller,d.destinationX16,d.destinationY16,d.destinationSize,d.depth,d.r,d.g,d.b,d.alpha};
            g.metric=d.metric;g.packedIndex=d.packedIndex;g.blockId=blockHash;pending_.push_back(g);
            ++stats_.captured;if(d.sentinel)++stats_.sentinels;return true;
        }catch(...){return reject();}
    }
    bool capture(uint64_t frameId,size_t beforeHudOrdinal,std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr) noexcept {
        NativeHudGlyphTraceData d{};const bool valid=decodeNativeHudGlyphTrace(ram,gpr,d);
        uint64_t blockHash=0;if(valid&&d.blockValid&&d.stride==288&&nativeHudRange(d.bitmapBlock,d.stride,ram.size()))
            blockHash=nativeHudFontHash(ram.subspan(d.bitmapBlock,d.stride));
        return add(frameId,beforeHudOrdinal,valid,d,gpr[31],blockHash);
    }
    bool end(uint64_t frameId,size_t baseHudCount,bool hudPublished) noexcept {
        using namespace native_hud_glyph_snapshot_detail;
        std::lock_guard lock(mutex_);if(!active_||frameId!=active_)return false;
        if(poisoned_||!hudPublished||baseHudCount>MaxHud||pending_.size()+baseHudCount>MaxHud||
           (!pending_.empty()&&pending_.back().beforeHudOrdinal>baseHudCount)){discardPending();return false;}
        try {
            NativeHudGlyphSnapshot s{frameId,uint32_t(baseHudCount),true,std::move(pending_)};
            if(!valid(s)){discardPending();return false;}
            latest_=std::make_shared<const NativeHudGlyphSnapshot>(std::move(s));discardPending();return true;
        }catch(...){discardPending();return false;}
    }
    bool abort(uint64_t frameId) noexcept {std::lock_guard lock(mutex_);if(!active_||active_!=frameId)return false;discardPending();return true;}
    NativeHudGlyphLiveStats stats()const noexcept {std::lock_guard lock(mutex_);return stats_;}
    std::shared_ptr<const NativeHudGlyphSnapshot> latest()const noexcept {std::lock_guard lock(mutex_);return latest_;}
};
} // namespace drakengard

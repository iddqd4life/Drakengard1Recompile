#pragma once

#include "native_hud_font.h"
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace drakengard {

struct NativeHudGlyphRecordSnapshot {
    uint32_t beforeHudOrdinal{}, glyphOrdinal{};
    NativeHudGlyphInput input{};
    int32_t metric{},packedIndex{};
    uint64_t blockId{};
};
struct NativeHudGlyphSnapshot {
    uint64_t frameId{};
    uint32_t baseHudCount{};
    bool hudPublished{}; // false is diagnostic only; merge explicitly rejects
    std::vector<NativeHudGlyphRecordSnapshot> glyphs;
};

namespace native_hud_glyph_snapshot_detail {
inline constexpr std::array<uint8_t,8> Magic{'D','1','G','L','Y','P','H','1'};
inline constexpr size_t RecordBytes=64,MaxGlyphs=2048,MaxHud=8192;
inline void put(std::vector<uint8_t>& b,uint64_t x,size_t n) {
    for(size_t i=0;i<n;++i)b.push_back(uint8_t(x>>(i*8)));
}
inline bool get(std::span<const uint8_t> b,size_t& pos,uint64_t& x,size_t n) noexcept {
    if(pos>b.size()||n>b.size()-pos)return false;
    x=0;for(size_t i=0;i<n;++i)x|=uint64_t(b[pos++])<<(8*i);
    return true;
}
inline bool valid(const NativeHudGlyphSnapshot& s) noexcept {
    if(!s.frameId||s.baseHudCount>MaxHud||s.glyphs.size()>MaxGlyphs)return false;
    uint32_t previous=0;
    for(size_t i=0;i<s.glyphs.size();++i) {
        const auto& g=s.glyphs[i];const auto& a=g.input;
        if(g.glyphOrdinal!=i||g.beforeHudOrdinal<previous||g.beforeHudOrdinal>s.baseHudCount||
           a.code>=256||g.metric<0||g.metric>24||g.packedIndex<-1||g.packedIndex>=224||
           (g.packedIndex==-1?g.blockId!=0:g.blockId==0)||
           a.destinationSize<=0||a.destinationSize>4096)return false;
        previous=g.beforeHudOrdinal;
    }
    return true;
}
} // namespace native_hud_glyph_snapshot_detail

// Numeric-only private format: no original glyph payload or guest address.
inline bool encodeNativeHudGlyphSnapshot(const NativeHudGlyphSnapshot& s,std::vector<uint8_t>& output) noexcept {
    using namespace native_hud_glyph_snapshot_detail;
    if(!valid(s))return false;
    try {
        std::vector<uint8_t> b(Magic.begin(),Magic.end());
        put(b,s.frameId,8);put(b,s.baseHudCount,4);put(b,s.glyphs.size(),4);put(b,s.hudPublished?1u:0u,4);
        for(const auto& g:s.glyphs) {
            const auto& a=g.input;
            for(uint32_t x:{g.beforeHudOrdinal,g.glyphOrdinal,a.code,a.gameCaller,uint32_t(g.metric),
                    uint32_t(g.packedIndex),uint32_t(a.destinationX16),uint32_t(a.destinationY16),
                    uint32_t(a.destinationSize),a.depth,a.r,a.g,a.b,a.alpha})put(b,x,4);
            put(b,g.blockId,8);
        }
        put(b,nativeHudFontHash(b),8);output=std::move(b);return true;
    } catch(...) {return false;}
}
inline bool decodeNativeHudGlyphSnapshot(std::span<const uint8_t> b,NativeHudGlyphSnapshot& output) noexcept {
    using namespace native_hud_glyph_snapshot_detail;
    if(b.size()<36||b.size()>36+MaxGlyphs*RecordBytes||
       !std::equal(Magic.begin(),Magic.end(),b.begin()))return false;
    try {
        uint64_t checksum{},count{},base{},flags{};
        size_t pos=8,footer=b.size()-8;
        if(!get(b,footer,checksum,8)||checksum!=nativeHudFontHash(b.first(b.size()-8)))return false;
        NativeHudGlyphSnapshot s;
        if(!get(b,pos,s.frameId,8)||!get(b,pos,base,4)||!get(b,pos,count,4)||!get(b,pos,flags,4)||
           count>MaxGlyphs||base>MaxHud||flags>1||b.size()!=36+count*RecordBytes)return false;
        s.baseHudCount=uint32_t(base);s.hudPublished=flags!=0;s.glyphs.reserve(size_t(count));
        for(size_t i=0;i<count;++i) {
            std::array<uint32_t,14> x{};uint64_t v{},hash{};
            for(auto& q:x){if(!get(b,pos,v,4))return false;q=uint32_t(v);}
            if(!get(b,pos,hash,8))return false;
            NativeHudGlyphRecordSnapshot g;
            g.beforeHudOrdinal=x[0];g.glyphOrdinal=x[1];g.input.code=x[2];g.input.gameCaller=x[3];
            g.metric=int32_t(x[4]);g.packedIndex=int32_t(x[5]);g.input.destinationX16=int32_t(x[6]);
            g.input.destinationY16=int32_t(x[7]);g.input.destinationSize=int32_t(x[8]);g.input.depth=x[9];
            g.input.r=x[10];g.input.g=x[11];g.input.b=x[12];g.input.alpha=x[13];g.blockId=hash;
            s.glyphs.push_back(g);
        }
        if(pos!=b.size()-8||!valid(s))return false;
        output=std::move(s);return true;
    }catch(...){return false;}
}

// Preserve the exact interleaving from the game's producer trace. A glyph
// ordinal is separate from the HUD ordinal; sentinels generate no draw.
// No merges with another frame or with an incomplete HUD capture.
inline bool mergeNativeHudGlyphs(const NativeHudSceneFrame& baseFrame,const NativeHudBuiltinFont& font,
        const NativeHudGlyphSnapshot& glyphSnapshot,std::shared_ptr<const NativeHudSceneFrame>& output) noexcept {
    using namespace native_hud_glyph_snapshot_detail;
    if(!valid(glyphSnapshot)||!glyphSnapshot.hudPublished||!font.archive||
       baseFrame.frameId!=glyphSnapshot.frameId||baseFrame.draws.size()!=glyphSnapshot.baseHudCount||
       baseFrame.draws.size()+glyphSnapshot.glyphs.size()>MaxHud)return false;
    try {
        NativeHudSceneCollector collector;
        if(!collector.begin(baseFrame.frameId))return false;
        uint32_t ordinal=0;size_t gi=0;
        for(size_t i=0;i<=baseFrame.draws.size();++i) {
            while(gi<glyphSnapshot.glyphs.size()&&glyphSnapshot.glyphs[gi].beforeHudOrdinal==i) {
                const auto& g=glyphSnapshot.glyphs[gi++];
                const auto& record=font.records[g.input.code];
                if(record.metric!=g.metric||record.packedIndex!=g.packedIndex)return false;
                NativeHudSceneSubmission draw;
                const auto resolved=resolveNativeHudGlyph(font,g.input,ordinal,draw);
                if(resolved==NativeHudGlyphResolve::Invalid)return false;
                if(resolved==NativeHudGlyphResolve::Skip) {if(g.blockId)return false;continue;}
                const auto& t=font.archive->textures[draw.entryIndex];
                auto bytes=std::span<const uint8_t>(font.archive->bytes);
                if(!nativeHudRange(t.texelOffset,t.texelBytes,bytes.size())||
                   nativeHudFontHash(bytes.subspan(t.texelOffset,t.texelBytes))!=g.blockId||
                   !collector.add(baseFrame.frameId,std::move(draw)))return false;
                ++ordinal;
            }
            if(i<baseFrame.draws.size()) {
                auto draw=baseFrame.draws[i];
                if(draw.ordinal!=i)return false;
                draw.ordinal=ordinal++;
                if(!collector.add(baseFrame.frameId,std::move(draw)))return false;
            }
        }
        if(gi!=glyphSnapshot.glyphs.size()||!collector.end(baseFrame.frameId,ordinal))return false;
        output=collector.latest();return bool(output);
    }catch(...){return false;}
}

} // namespace drakengard


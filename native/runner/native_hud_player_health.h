#pragma once
#include "native_hud_glyph_snapshot.h"
#include "native_scene_mode.h"
#include <bit>
#include <cmath>
#include <mutex>
#include <optional>

namespace drakengard {
// Player HP glow from original fn2BAB40. Capture at 0x2BB1C0 BEFORE the
// translated SD: 0x2BB1B8 CVT.W.S and 0x2BB1BC MFC1 already placed the exact
// game-converted width in s2. No GS buffer or GIF command ingestion.
inline constexpr uint32_t NativeHudPlayerHealthPc=0x2bb1c0,NativeHudPlayerHealthPipCaller=0x2bb604;
inline constexpr uint64_t NativeHudPlayerHealthPipId=0x65e67932bffeb812ull;
struct NativeHudPlayerHealthEvent {uint32_t beforeHudOrdinal{},beforeGlyphOrdinal{},width{};bool mapCapRequired{true};};
// Original fn2BAB40 loads object+1380 at 2BAD2C and 2BAE48.
// Zero at both branches skips all five map sprites, including the cap.
// There are no calls/writes to this field between those branches and the
// exact native health-solid leaf 2BB1C0, so its live object proves the path.
inline bool nativeHudPlayerHealthMapSource(std::span<const uint8_t> ram,uint32_t object,bool& required)noexcept{
 const uint64_t p=uint64_t(object)+0x1380u;if(object<0x10000u||p>SIZE_MAX||!nativeHudRange(size_t(p),4,ram.size()))return false;
 required=nativeHudU32(ram,size_t(p))!=0;return true;
}
inline bool nativeHudPlayerHealthMapCaller(uint32_t caller)noexcept{return caller==0x2bad94u||caller==0x2bade8u||caller==0x2bae3cu||caller==0x2baee4u||caller==0x2baf40u;}
struct NativeHudPlayerHealthSnapshot {uint64_t frameId{};uint32_t baseHudCount{},glyphCount{};std::optional<NativeHudPlayerHealthEvent> event;};
struct NativeHudPlayerHealthPlan {uint64_t frameId{};size_t beforeMergedOrdinal{};uint32_t width{};};
inline bool nativeHudPlayerHealthPip(const NativeHudSceneSubmission& d) noexcept {
    if(d.sourceFunction!=0x2c0c28||d.gameCaller!=NativeHudPlayerHealthPipCaller||!d.archive||d.archive->rootIndex!=1028||d.entryIndex!=53||d.contentId!=NativeHudPlayerHealthPipId||d.entryIndex>=d.archive->textures.size()||d.entryIndex>=d.archive->identities.size()||d.archive->identities[d.entryIndex]!=d.contentId||d.rect.depth!=0xffffu)return false;
    const auto& t=d.archive->textures[d.entryIndex];return t.width==16&&t.height==10&&t.bitsPerTexel==4&&d.rect.source==std::array<float,4>{0,0,16,10}&&d.rect.rgbaScale[0]==1&&d.rect.rgbaScale[1]==1&&d.rect.rgbaScale[2]==1&&d.rect.rgbaScale[3]>=0&&d.rect.rgbaScale[3]<=0.5f;
}
inline bool decodeNativeHudPlayerHealthWidth(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr,uint32_t& width) noexcept {
    const uint64_t p=uint64_t(gpr[21])+0xd8c;const int32_t w=int32_t(gpr[18]);if(gpr[21]<0x10000||p>SIZE_MAX||!nativeHudRange(size_t(p),4,ram.size())||w<0||w>400)return false;
    const float hp=std::bit_cast<float>(nativeHudU32(ram,size_t(p)));if(!std::isfinite(hp)||hp<0||hp>400.f||int32_t(std::trunc(hp))!=w)return false;
    width=uint32_t(w);return true;
}
// All 40 pips are one original loop, no glyph interleaving within it. Any
// missing/foreign pip, unexpected width/order or extra matching caller rejects
// the solid plan; never infer width from visible pips or texture length.
inline bool buildNativeHudPlayerHealthPlan(const NativeHudPlayerHealthSnapshot& s,const NativeHudSceneFrame& base,
        const NativeHudGlyphSnapshot& glyphs,const NativeHudSceneFrame& merged,std::optional<NativeHudPlayerHealthPlan>& out) noexcept {
    const auto fail=[&](unsigned line){if(nativeCinematicProofEnabled()){static unsigned n{};if(n++<16||n%120==0)std::fprintf(stderr,"[native-health-plan-reject] frame=%llu line=%u has_event=%u width=%u before_hud=%u before_glyph=%u base=%zu glyph=%zu merged=%zu\n",(unsigned long long)s.frameId,line,unsigned(bool(s.event)),s.event?s.event->width:0,s.event?s.event->beforeHudOrdinal:0,s.event?s.event->beforeGlyphOrdinal:0,base.draws.size(),glyphs.glyphs.size(),merged.draws.size());}return false;};
    if(!s.frameId||s.frameId!=base.frameId||s.frameId!=glyphs.frameId||s.frameId!=merged.frameId||!glyphs.hudPublished||
       s.baseHudCount!=base.draws.size()||s.baseHudCount!=glyphs.baseHudCount||s.glyphCount!=glyphs.glyphs.size()||!native_hud_glyph_snapshot_detail::valid(glyphs))return fail(__LINE__);
    size_t pipCount=0,first=0;for(size_t i=0;i<base.draws.size();++i){const auto& d=base.draws[i];
        if(d.gameCaller==NativeHudPlayerHealthPipCaller){if(!nativeHudPlayerHealthPip(d)||d.ordinal!=i)return fail(__LINE__);if(!pipCount)first=i;++pipCount;}}
    if(!s.event){if(pipCount)return fail(__LINE__);out.reset();return true;}
    const auto& e=*s.event;if(e.width>400||pipCount!=40||first!=e.beforeHudOrdinal||e.beforeGlyphOrdinal>glyphs.glyphs.size()||first+40>base.draws.size())return fail(__LINE__);
    // Prior endcap is original mapA1[6] at outer2BAF40; use it to prove the
    // exact solid insertion point rather than any generic d2d[53] draw.
    if(e.mapCapRequired){
        if(!first)return fail(__LINE__);const auto& cap=base.draws[first-1];if(cap.gameCaller!=0x2baf40||cap.sourceFunction!=0x2a931c||!cap.archive)return fail(__LINE__);
        const bool knownCap=cap.archive->rootIndex==1035&&cap.entryIndex==6&&cap.contentId==0x383ecf6dbb9c88feull;
        const bool liveCap=cap.archive->rootIndex==NativeHudLiveMapCapRoot&&cap.entryIndex==0&&cap.archive->textures.size()==1&&cap.archive->identities.size()==1&&cap.contentId==cap.archive->identities[0]&&cap.archive->textures[0].width==16&&cap.archive->textures[0].height==16&&cap.archive->textures[0].bitsPerTexel==4&&cap.rect.depth==0xffffu;
        if(!knownCap&&!liveCap)return fail(__LINE__);
    }else if(std::any_of(base.draws.begin(),base.draws.end(),[](const auto& d){return nativeHudPlayerHealthMapCaller(d.gameCaller);}))return fail(__LINE__);
    size_t visible=0;for(size_t i=0;i<glyphs.glyphs.size();++i){const auto& g=glyphs.glyphs[i];
        if(i<e.beforeGlyphOrdinal){if(g.beforeHudOrdinal>first)return fail(__LINE__);visible+=size_t(g.packedIndex!=-1);}
        else if(g.beforeHudOrdinal<first+40)return fail(__LINE__);}
    const size_t mergedFirst=first+visible;if(mergedFirst+40>merged.draws.size())return fail(__LINE__);
    for(size_t i=0;i<40;++i){const auto& b=base.draws[first+i];const auto& m=merged.draws[mergedFirst+i];
        if(!nativeHudPlayerHealthPip(b)||!nativeHudPlayerHealthPip(m)||b.rect.destination[0]!=float(88+i*10)||b.rect.destination[1]!=458||m.ordinal!=mergedFirst+i||m.rect.destination!=b.rect.destination||m.rect.rgbaScale!=b.rect.rgbaScale||m.alternateScaleXY!=b.alternateScaleXY)return fail(__LINE__);}
    out=NativeHudPlayerHealthPlan{s.frameId,mergedFirst,e.width};return true;
}
inline std::array<int32_t,4> nativeHudPlayerHealthSolidRect16(uint32_t width) noexcept{return {80*16,456*16,int32_t((80+width)*16),460*16};}
// Integer reference for original ALPHA48+TEST21001 (ATE NEVER, AFAIL FB_ONLY,
// ZTE disabled), CT32 FBMSK=0: RGB additive, raw source alpha stored; depth
// unchanged. GPU dual-source blend rounds RGB to nearest vs this floor, so
// retain a diagnostic if exact byte parity is required.
inline std::array<uint8_t,4> nativeHudPlayerHealthAddReference(std::array<uint8_t,4> dst,std::array<uint8_t,4> tex,uint8_t widgetAlpha) noexcept {
    const uint32_t a=uint32_t(tex[3])*widgetAlpha/128;
    for(size_t i=0;i<3;++i)dst[i]=uint8_t(std::min(255u,uint32_t(dst[i])+uint32_t(tex[i])*a/128));dst[3]=uint8_t(a);return dst;
}
class NativeHudPlayerHealthBridge {
    uint64_t active_{},lastStarted_{};bool rejected_{};std::optional<NativeHudPlayerHealthEvent> event_;
    mutable std::mutex mutex_;std::shared_ptr<const NativeHudPlayerHealthSnapshot> latest_;
public:
    bool begin(uint64_t id) noexcept{if(active_||!id||id<=lastStarted_)return false;active_=lastStarted_=id;event_.reset();rejected_=false;return true;}
    bool capture(uint64_t id,size_t beforeHud,size_t beforeGlyph,std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr) noexcept{
        if(id!=active_||!active_)return false;uint32_t width{};if(rejected_||event_||beforeHud>8192||beforeGlyph>2048||!decodeNativeHudPlayerHealthWidth(ram,gpr,width)){if(nativeCinematicProofEnabled()){const uint64_t p=uint64_t(gpr[21])+0xd8c;const uint32_t bits=p<=SIZE_MAX&&nativeHudRange(size_t(p),4,ram.size())?nativeHudU32(ram,size_t(p)):0u;static unsigned n{};if(n++<16||n%120==0)std::fprintf(stderr,"[native-health-source-reject] frame=%llu state=%x width=%d hp_bits=%08x before_hud=%zu before_glyph=%zu duplicate=%u prior_reject=%u\n",(unsigned long long)id,gpr[21],int32_t(gpr[18]),bits,beforeHud,beforeGlyph,unsigned(bool(event_)),unsigned(rejected_));}rejected_=true;return false;}
        bool mapRequired=true;if(!nativeHudPlayerHealthMapSource(ram,gpr[21],mapRequired)){rejected_=true;return false;}
        event_=NativeHudPlayerHealthEvent{uint32_t(beforeHud),uint32_t(beforeGlyph),width,mapRequired};
        if(!mapRequired&&nativeCinematicProofEnabled()){static unsigned n{};if(n++<8||n%120==0)std::fprintf(stderr,"[native-health-map-source] frame=%llu source=2bab40 object=%x map_enabled=0 cap_required=0 width=%u before_hud=%zu\n",(unsigned long long)id,gpr[21],width,beforeHud);}
        return true;
    }
    bool end(uint64_t id,size_t baseCount,size_t glyphCount,bool otherHudPublished) noexcept{
        if(id!=active_||!active_)return false;active_=0;if(rejected_||!otherHudPublished||baseCount>8192||glyphCount>2048||(event_&&(event_->beforeHudOrdinal>baseCount||event_->beforeGlyphOrdinal>glyphCount)))return false;
        try{auto p=std::make_shared<const NativeHudPlayerHealthSnapshot>(NativeHudPlayerHealthSnapshot{id,uint32_t(baseCount),uint32_t(glyphCount),event_});std::lock_guard lock(mutex_);latest_=std::move(p);return true;}catch(...){return false;}
    }
    void abort(uint64_t id) noexcept{if(id==active_)active_=0;}
    std::shared_ptr<const NativeHudPlayerHealthSnapshot> latest(uint64_t current)const noexcept{std::lock_guard lock(mutex_);return latest_&&latest_->frameId==current?latest_:nullptr;}
};
} // namespace drakengard

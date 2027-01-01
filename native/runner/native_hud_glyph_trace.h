#pragma once
#include "native_hud_glyph_guest.h"
#include "native_game_render_trace.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <set>

namespace drakengard {
inline bool nativeHudGlyphRegularTraceEnabled() noexcept {
    static const bool enabled=[] {const char* v=std::getenv("DRAKENGARD_NATIVE_GLYPH_TRACE");return v&&v[0]=='1'&&v[1]=='\0';}();return enabled;
}
inline bool nativeHudGlyphTraceEnabled() noexcept{return nativeHudGlyphRegularTraceEnabled()||nativeGameRenderFrameCaptureId()!=0;}
inline void traceNativeHudGlyph(const uint8_t* rdram,std::span<const uint32_t,32> gpr) noexcept {
    if(!rdram||!nativeHudGlyphTraceEnabled())return;
    try {
        const uint64_t frame=nativeGameRenderFrameCaptureId();
        if(frame){nativeFieldSceneCapture.glyph(rdram,gpr);if(!nativeSceneVerboseCapture())return;}
        std::span<const uint8_t> ram(rdram,0x2000000);NativeHudGlyphTraceData d{};const bool valid=decodeNativeHudGlyphTrace(ram,gpr,d);
        static std::mutex mutex;static uint64_t active=0,ordinal=0;static unsigned ordinary=0;
        static std::set<std::array<uint32_t,4>> seen;
        static std::map<std::array<uint32_t,3>,uint64_t> blockHashes;
        std::lock_guard lock(mutex);
        if(frame&&frame!=active){active=frame;ordinal=0;blockHashes.clear();}
        uint64_t order=0;
        if(frame){order=ordinal++;if(order>=2048){if(order==2048)std::fprintf(stderr,"[native-glyph-trace] frame=%llu limit=2048 incomplete=1\n",static_cast<unsigned long long>(frame));return;}}
        else {if(ordinary>=512||!seen.insert({d.font,d.code,gpr[31],unsigned(valid)}).second)return;order=ordinary++;}
        // Bounded exact stride-span fingerprint. It is not a full font atlas
        // hash; stride is the original block spacing, and blockValid only
        // proves this one raw span fits the observed guest data. Every glyph
        // code remains a numeric private field, not a decoded string.
        uint64_t blockHash=0;if(d.blockValid){const std::array<uint32_t,3> key{d.font,d.bitmapBlock,d.stride};auto it=blockHashes.find(key);
            if(it!=blockHashes.end())blockHash=it->second;
            else if(blockHashes.size()<512){blockHash=14695981039346656037ull;for(uint8_t v:ram.subspan(d.bitmapBlock,d.stride))blockHash=(blockHash^v)*1099511628211ull;blockHashes.emplace(key,blockHash);}}
        std::fprintf(stderr,"[native-glyph-trace] frame=%llu ordinal=%llu valid=%u caller=%x descriptor=%x font=%x header=%08x field4=%u nominal=%u bitmapRel=%x stride=%u code=%02x metric=%d index=%d sentinel=%u block=%x blockValid=%u blockId=%016llx dst16=%d,%d size=%d depth=%x rgba=%u,%u,%u,%u\n",
            static_cast<unsigned long long>(frame),static_cast<unsigned long long>(order),unsigned(valid),gpr[31],d.descriptor,d.font,d.headerWord,d.fontField4,d.nominal,d.bitmapRel,d.stride,d.code,d.metric,d.packedIndex,unsigned(d.sentinel),d.bitmapBlock,unsigned(d.blockValid),static_cast<unsigned long long>(blockHash),
            d.destinationX16,d.destinationY16,d.destinationSize,d.depth,d.r,d.g,d.b,d.alpha);
    }catch(...){/* Optional diagnostic: never interrupt original draw. */}
}
} // namespace drakengard

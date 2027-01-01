#pragma once
#include "native_hud_guest.h"
#include "native_hud_alternate.h"
#include "native_game_render_trace.h"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <set>

namespace drakengard {
uint64_t nativeGameRenderFrameCaptureId() noexcept; // defined by frame trace owner
inline bool nativeHudRegularTraceEnabled() noexcept {
    static const bool enabled=[] {const char* v=std::getenv("DRAKENGARD_NATIVE_HUD_TRACE");return v&&v[0]=='1'&&v[1]=='\0';}();
    return enabled;
}
inline bool nativeHudTraceEnabled() noexcept { return nativeHudRegularTraceEnabled() || nativeGameRenderFrameCaptureId()!=0; }
inline bool nativeHudKnownDrawPc(uint32_t pc) noexcept {return pc==0x2a931c||pc==0x2a9754||pc==0x2c04c8||pc==0x2c0c28;}
template<class ReadWord>
inline bool captureNativeHudTraceArgs(uint32_t pc,std::span<const uint32_t,32> gpr,ReadWord&& readWord,float& f12,float& f13,NativeHudRectArgs& out,uint32_t& outer,char (&extra)[80]) {
    if(pc==0x2c04c8||pc==0x2c0c28){
        NativeHudAlternateArgs alt{};outer=nativeHudAlternateOuterCaller(gpr,readWord);
        if(!captureNativeHudAlternateArgs(pc,gpr,readWord,f12,f13,alt))return false;
        out=alt.rect;f12=alt.angle;f13=alt.scale;std::snprintf(extra,sizeof(extra)," align=%u scaleMode=%u",alt.alignment,alt.scaleMode);return true;
    }
    outer=nativeHudOuterCaller(gpr,readWord);return captureNativeHudRectArgs(gpr,readWord,out);
}
// Full capture selected by a game-frame marker. This deliberately does not
// use the ordinary diagnostic's deduplication, record counter or ID cache.
// Calls (including exact repeats/rejections) retain an ordinal. Exceeding the
// bound is explicit evidence that this frame is incomplete, not a success.
inline void traceNativeHudCapture(uint64_t frame,uint32_t pc,std::span<const uint32_t,32> gpr,
                                  std::span<const uint8_t> ram,float angle,float scale) noexcept {
    if (!frame)return;
    try {
        static std::mutex mutex;
        static uint64_t active=0,ordinal=0;
        static std::map<uint32_t,uint64_t> ids;
        std::lock_guard lock(mutex);
        if(active!=frame){active=frame;ordinal=0;ids.clear();}
        constexpr uint64_t cap=4096;
        const uint64_t thisOrdinal=ordinal++;
        if(thisOrdinal>=cap){if(thisOrdinal==cap)std::fprintf(stderr,"[native-hud-capture] frame=%llu limit=%llu incomplete=1\n",static_cast<unsigned long long>(frame),static_cast<unsigned long long>(cap));return;}
        auto word=[&](uint32_t p,uint32_t& v){if(!nativeHudRange(p,4,ram.size()))return false;v=nativeHudU32(ram,p);return true;};
        uint32_t outer{};char extra[80]{};
        NativeHudRectArgs a{};NativeHudTexture t{};
        bool valid=captureNativeHudTraceArgs(pc,gpr,word,angle,scale,a,outer,extra)&&readNativeHudGuestTexture(ram,a.zimAddress,t);
        uint64_t identity=0;
        if(valid){auto it=ids.find(a.zimAddress);if(it==ids.end()){valid=nativeHudContentIdentity(ram,t,identity);if(valid)ids.emplace(a.zimAddress,identity);}else identity=it->second;}
        // Metadata only; every call in this marker-selected frame is logged.
        std::fprintf(stderr,"[native-hud-capture] frame=%llu ordinal=%llu valid=%u pc=%x caller=%x outer=%x descriptor=%x zim=%x id=%016llx texture=%ux%u/%u dst=%d,%d,%d,%d src=%d,%d,%d,%d depth=%x rgba=%u,%u,%u,%u binding=%d,%u angleBits=%08x scaleBits=%08x%s\n",
            static_cast<unsigned long long>(frame),static_cast<unsigned long long>(thisOrdinal),unsigned(valid),pc,gpr[31],outer,gpr[4],a.zimAddress,
            static_cast<unsigned long long>(identity),unsigned(t.width),unsigned(t.height),unsigned(t.bitsPerTexel),a.x,a.y,a.w,a.h,a.sx,a.sy,a.sw,a.sh,a.depth,
            a.red,a.green,a.blue,a.alpha,a.bindingHint,a.updateBinding,std::bit_cast<uint32_t>(angle),std::bit_cast<uint32_t>(scale),extra);
    } catch(...) { std::fprintf(stderr,"[native-hud-capture] frame=%llu incomplete=1 reason=exception\n",static_cast<unsigned long long>(frame)); }
}
inline void traceNativeHudDraw(const uint8_t* rdram,uint32_t pc,std::span<const uint32_t,32> gpr,float angle=0,float scale=1) noexcept {
    if (!nativeHudTraceEnabled()||!rdram||!nativeHudKnownDrawPc(pc))return;
    try {
        std::span<const uint8_t> ram(rdram,0x2000000);
        const uint64_t capture=nativeGameRenderFrameCaptureId();
        if(capture){nativeFieldSceneCapture.hud(rdram,pc,gpr,angle,scale);if(nativeSceneVerboseCapture())traceNativeHudCapture(capture,pc,gpr,ram,angle,scale);return;}
        if(!nativeHudRegularTraceEnabled())return;
        auto word=[&](uint32_t p,uint32_t& v){if(!nativeHudRange(p,4,ram.size()))return false;v=nativeHudU32(ram,p);return true;};
        NativeHudRectArgs a{};NativeHudTexture t{};
        static std::mutex mutex;
        static std::set<std::array<uint32_t,4>> rejected;
        static std::map<std::array<uint32_t,8>,std::set<std::array<uint32_t,8>>> examples;
        static std::map<std::array<uint32_t,6>,uint64_t> identities;
        static unsigned emitted=0;
        std::lock_guard lock(mutex);
        constexpr unsigned maximum=1024,maximumResources=512,maximumRejections=32;
        if(emitted>=maximum)return;
        uint32_t outer{};char extra[80]{};const bool ok=captureNativeHudTraceArgs(pc,gpr,word,angle,scale,a,outer,extra)&&readNativeHudGuestTexture(ram,a.zimAddress,t);
        if(!ok){if(rejected.size()<maximumRejections&&rejected.insert({pc,gpr[31],gpr[4],a.zimAddress}).second)
            std::fprintf(stderr,"[native-hud-trace] rejected frame=%llu pc=%x caller=%x descriptor=%x zim=%x\n",static_cast<unsigned long long>(nativeGameRenderFrameId()),pc,gpr[31],gpr[4],a.zimAddress);return;}
        // Use small payload sentinels in the address cache to reduce accidental
        // reuse after a level reload. The full digest itself is computed only
        // once per observed key, never every frame. Entirely identical assets
        // intentionally have identical content identity across FPKs.
        const std::array<uint32_t,6> idKey={a.zimAddress,uint32_t(t.width)|(uint32_t(t.height)<<16),t.texelBytes,t.paletteOffset,
            nativeHudU32(ram,t.texelOffset),nativeHudU32(ram,t.paletteOffset+t.paletteBytes-4)};
        auto it=identities.find(idKey);
        if(it==identities.end()){
            if(identities.size()>=maximumResources)return;
            uint64_t identity{};if(!nativeHudContentIdentity(ram,t,identity))return;
            it=identities.emplace(idKey,identity).first;
        }
        const uint64_t identity=it->second;
        const std::array<uint32_t,8> key={pc,outer,uint32_t(identity),uint32_t(identity>>32),uint32_t(a.w),uint32_t(a.h),uint32_t(a.sw),uint32_t(a.sh)};
        // One observation per static call-site/content/size combination, with
        // at most four source-rect/position examples for animation/atlas use.
        auto n=examples.find(key);
        if(n==examples.end())n=examples.emplace(key,std::set<std::array<uint32_t,8>>{}).first;
        if(n->second.size()>=4)return;
        const std::array<uint32_t,8> sample={uint32_t(a.x),uint32_t(a.y),uint32_t(a.sx),uint32_t(a.sy),
            (a.red&255u)|((a.green&255u)<<8)|((a.blue&255u)<<16)|((a.alpha&255u)<<24),a.depth,
            std::bit_cast<uint32_t>(angle),std::bit_cast<uint32_t>(scale)};
        if(!n->second.insert(sample).second)return;
        ++emitted;
        std::fprintf(stderr,"[native-hud-trace] frame=%llu pc=%x caller=%x zim=%x id=%016llx texture=%ux%u/%u dst=%d,%d,%d,%d src=%d,%d,%d,%d depth=%x rgba=%u,%u,%u,%u binding=%d,%u angleBits=%08x scaleBits=%08x%s\n",
            static_cast<unsigned long long>(nativeGameRenderFrameId()),pc,gpr[31],a.zimAddress,static_cast<unsigned long long>(identity),unsigned(t.width),unsigned(t.height),unsigned(t.bitsPerTexel),
            a.x,a.y,a.w,a.h,a.sx,a.sy,a.sw,a.sh,a.depth,a.red,a.green,a.blue,a.alpha,a.bindingHint,a.updateBinding,
            std::bit_cast<uint32_t>(angle),std::bit_cast<uint32_t>(scale),extra);
        if(emitted==maximum)std::fprintf(stderr,"[native-hud-trace] record limit reached\n");
    } catch(...) { /* Optional metadata observation must not break game logic. */ }
}
} // namespace drakengard

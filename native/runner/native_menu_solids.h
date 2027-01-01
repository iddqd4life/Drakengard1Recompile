#pragma once
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include <cstring>
#include <optional>
#include <span>
#include <vector>

namespace drakengard {
// Original fn2C1624 arguments and descriptor values, captured before packet
// generation. Packet geometry is not inferred from these values.
struct NativeMenuSolidReceipt {
    uint32_t caller{},object{},mode{},rgbaqLow{},rgbaqHigh{},ordinal{};
    std::array<int16_t,8> colors{};
    std::array<uint32_t,4> projectionWords{};
};
struct NativeMenuSolidFrame {
    uint64_t frame{};
    std::vector<NativeMenuSolidReceipt> solids;
    bool valid{};
};
class NativeMenuSolidCollector {
    NativeMenuSolidFrame f_{};
public:
    void begin(uint64_t frame) { f_={}; f_.frame=frame; f_.valid=frame!=0; }
    bool capture(uint64_t frame,std::span<const uint8_t> ram,uint32_t caller,
                 uint32_t object,uint32_t mode,uint32_t rgbaqLow,uint32_t rgbaqHigh) {
        if(!frame||frame!=f_.frame||!f_.valid)return false;
        if(!object||object>ram.size()||ram.size()-object<0xc68||f_.solids.size()>=256) {f_.valid=false;return false;}
        NativeMenuSolidReceipt r{};r.caller=caller;r.object=object;r.mode=mode;
        r.rgbaqLow=rgbaqLow;r.rgbaqHigh=rgbaqHigh;r.ordinal=uint32_t(f_.solids.size());
        std::memcpy(r.colors.data(),ram.data()+object+0xc58,16);
        // Original projection and extent words used by the packet builder.
        std::memcpy(r.projectionWords.data(),ram.data()+object+0xc44,16);
        f_.solids.push_back(r);return true;
    }
    std::optional<NativeMenuSolidFrame> end(uint64_t frame) {
        if(!frame||frame!=f_.frame||!f_.valid){f_={};return {};}
        auto out=std::move(f_);f_={};return out;
    }
};
inline thread_local NativeMenuSolidCollector nativeMenuSolids;
inline thread_local uint64_t nativeMenuSolidSerial{},nativeMenuSolidFrameId{};
inline thread_local uint32_t nativeMenuSolidSp{},nativeMenuSolidRa{};
inline thread_local std::optional<NativeMenuSolidFrame> nativeMenuLastSolids;
inline bool nativeMenuSolidTraceEnabled() noexcept {
    static const bool enabled=[] {const char* v=std::getenv("DRAKENGARD_NATIVE_MENU_SOLIDS");return v&&v[0]=='1'&&v[1]=='\0';}();
    return enabled;
}
inline bool nativeMenuSolidCaptureEnabled() noexcept {
    static const bool enabled=[] {const char* v=std::getenv("DRAKENGARD_NATIVE_TITLE_PREVIEW");return nativeMenuSolidTraceEnabled() || (v&&v[0]=='1'&&v[1]=='\0');}();
    return enabled;
}
inline void nativeMenuSolidOuterBegin(uint32_t sp,uint32_t ra) noexcept {
    if(!nativeMenuSolidCaptureEnabled())return;
    nativeMenuSolidSp=sp;nativeMenuSolidRa=ra;nativeMenuSolidFrameId=++nativeMenuSolidSerial;
    nativeMenuLastSolids.reset();nativeMenuSolids.begin(nativeMenuSolidFrameId);
}
inline void nativeMenuSolidOuterEnd(uint32_t sp,uint32_t ra) noexcept {
    if(!nativeMenuSolidCaptureEnabled()||!nativeMenuSolidFrameId)return;
    const auto id=nativeMenuSolidFrameId;nativeMenuSolidFrameId=0;
    try {
        auto result=nativeMenuSolids.end(nativeMenuSolidSp==sp+0x20&&nativeMenuSolidRa==ra?id:0);
        if(result) {
            static thread_local unsigned reports=0, confirmationReports=0;
            bool confirmation=false;
            for(const auto& r:result->solids) if((r.colors[0]==40 && r.colors[1]==30 && r.colors[2]==20) || (r.colors[0]==170 && r.colors[1]==108 && r.colors[2]==70)) confirmation=true;
            if(nativeMenuSolidTraceEnabled() && !result->solids.empty() && (reports<64 || (confirmation && confirmationReports<256))) {
                if(reports<64) ++reports; else ++confirmationReports;
                std::fprintf(stderr,"[native-menu-solids] frame=%llu count=%zu\n",(unsigned long long)id,result->solids.size());
                for(const auto& r:result->solids)std::fprintf(stderr,
                    "[native-menu-solid] frame=%llu ordinal=%u caller=%x descriptor=%x mode=%x arg2=%08x:%08x colors=%d,%d,%d/%d,%d,%d\n",
                    (unsigned long long)id,r.ordinal,r.caller,r.object,r.mode,r.rgbaqHigh,r.rgbaqLow,
                    r.colors[0],r.colors[1],r.colors[2],r.colors[3],r.colors[4],r.colors[5]);
            }
            nativeMenuLastSolids=std::move(result);
        }
    }catch(...){nativeMenuLastSolids.reset();}
}
inline void traceNativeMenuSolid(const uint8_t* mem,uint32_t caller,uint32_t object,uint32_t mode,
                                 uint32_t rgbaqLow,uint32_t rgbaqHigh) noexcept {
    if(!nativeMenuSolidCaptureEnabled()||!nativeMenuSolidFrameId||!mem)return;
    try {nativeMenuSolids.capture(nativeMenuSolidFrameId,{mem,0x2000000},caller,object,mode,rgbaqLow,rgbaqHigh);}
    catch(...){nativeMenuSolidFrameId=0;nativeMenuLastSolids.reset();}
}
}

#pragma once
#include <algorithm>
#include "native_field_gradient.h"
#include "gradient_engine_bridge/engine_state_extraction.h"
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace drakengard {
struct NativeFieldGradientSceneFrame {
    uint64_t frameId{};
    bool enabled{};
    NativeFieldGradientInput input{}; // actual semantic words, no guest pointers
};
// Keep the capture domain identical to buildNativeFieldGradient without
// generating its 40 quads or performing any graphics preparation on the CPU.
inline bool validNativeFieldGradientInput(const NativeFieldGradientInput& input) noexcept {
    if(input.yBegin < -1024 || input.yBegin > 1024 ||
       input.yEnd < -1024 || input.yEnd > 1024 ||
       input.yEnd <= input.yBegin ||
       int64_t(input.yEnd)-int64_t(input.yBegin) < 4)return false;
    for(size_t i=0;i<input.upper.size();++i)
        if(input.upper[i] < -4096 || input.upper[i] > 4096 ||
           input.lower[i] < -4096 || input.lower[i] > 4096)return false;
    return true;
}
inline bool validNativeFieldGradientSceneFrame(const NativeFieldGradientSceneFrame& frame) noexcept {
    if(!frame.frameId)return false;
    if(!frame.enabled)return frame.input.upper==std::array<int32_t,4>{}&&frame.input.lower==std::array<int32_t,4>{}&&
                             !frame.input.yBegin&&!frame.input.yEnd;
    return validNativeFieldGradientInput(frame.input);
}
struct NativeFieldGradientSceneStats {uint32_t gates{},attempted{},captured{},rejected{},foreign{};bool enabled{},published{};};
class NativeFieldGradientSceneCollector {
    mutable std::mutex mutex_;
    uint64_t active_{},lastStarted_{};
    std::thread::id owner_{};
    NativeFieldGradientInput pending_{};
    NativeFieldGradientSceneStats stats_{};
    std::shared_ptr<const NativeFieldGradientSceneFrame> latest_;
    void forget()noexcept{active_=0;owner_={};pending_={};}
    bool reject()noexcept{++stats_.rejected;return false;}
    bool owned(uint64_t frame)noexcept{
        if(owner_!=std::this_thread::get_id()){++stats_.foreign;return reject();}
        return frame==active_?true:reject();
    }
public:
    bool begin(uint64_t frame)noexcept{
        try{std::lock_guard lock(mutex_);if(active_)return reject();if(!frame||frame<=lastStarted_)return false;
            active_=lastStarted_=frame;owner_=std::this_thread::get_id();stats_={};pending_={};return true;}catch(...){return false;}
    }
    bool gate(uint64_t frame,uint32_t pc,uint32_t condition)noexcept {
        try{std::lock_guard lock(mutex_);if(!active_)return false;++stats_.gates;
            if(!owned(frame))return false;
            if(stats_.rejected||stats_.gates!=1||pc!=0x19ffd0u||(condition!=0u&&condition!=4u))return reject();
            stats_.enabled=condition==4;return true;}catch(...){return false;}
    }
    bool capture(uint64_t frame,std::span<const uint8_t> ram,uint32_t pc,uint32_t object,uint32_t enabled,
                 uint32_t runtimeGp,uint32_t caller)noexcept {
        try{std::lock_guard lock(mutex_);if(!active_)return false;++stats_.attempted;
            if(!owned(frame))return false;
            // Actual caller's conditional branch and original PAL .reginfo.
            // Revalidate the live flag, not the static ELF initializer.
            if(stats_.rejected||stats_.gates!=1||!stats_.enabled||stats_.attempted!=1||enabled!=1||
               runtimeGp!=0x572c70u||caller!=0x19ffe4u||ram.size()<0x570554u||!(ram[0x570550]&4u))return reject();
            render_commands::GradientCommand extracted{};
            if(gradient_engine_state::extractGradient(
                   {ram,pc,caller,object,enabled,runtimeGp},extracted)!=
                   gradient_engine_state::ExtractionError::none)return reject();
            const NativeFieldGradientInput input{
                extracted.upperColor,extracted.lowerColor,extracted.yBegin,extracted.yEnd};
            if(!validNativeFieldGradientSceneFrame({frame,true,input}))return reject();
            pending_=input;++stats_.captured;return true;
        }catch(...){return false;}
    }
    bool end(uint64_t frame,bool matched)noexcept{
        try{std::lock_guard lock(mutex_);if(!active_||!owned(frame))return false;
            const bool complete=matched&&!stats_.rejected&&stats_.gates==1&&stats_.attempted==unsigned(stats_.enabled)&&
                                stats_.captured==unsigned(stats_.enabled);
            NativeFieldGradientSceneFrame publication{frame,stats_.enabled,pending_};forget();
            if(!complete||!validNativeFieldGradientSceneFrame(publication))return false;
            latest_=std::make_shared<const NativeFieldGradientSceneFrame>(publication);stats_.published=true;return true;
        }catch(...){return false;}
    }
    bool abort(uint64_t frame)noexcept{
        try{std::lock_guard lock(mutex_);if(!active_||!owned(frame))return false;forget();return true;}catch(...){return false;}
    }
    std::shared_ptr<const NativeFieldGradientSceneFrame> latest()const noexcept{
        try{std::lock_guard lock(mutex_);return latest_;}catch(...){return {};}
    }
    NativeFieldGradientSceneStats stats()const noexcept{
        try{std::lock_guard lock(mutex_);return stats_;}catch(...){return {};}
    }
};
inline NativeFieldGradientSceneCollector nativeFieldGradientSceneCollector;

// Private compact little-endian semantic sidecar. Magic, frameId, enabled,
// 10 signed input words, FNV64 checksum. No pixels, packets or game pointers.
namespace native_field_gradient_snapshot_detail {
inline constexpr std::array<uint8_t,8> Magic{'D','1','G','R','A','D','0','1'};
inline constexpr size_t Size=68;
inline uint64_t hash(std::span<const uint8_t> bytes)noexcept{uint64_t h=14695981039346656037ull;for(uint8_t b:bytes)h=(h^b)*1099511628211ull;return h;}
inline void put(std::vector<uint8_t>& b,uint64_t v,size_t n){for(size_t i=0;i<n;++i)b.push_back(uint8_t(v>>(i*8)));}
inline uint64_t get(std::span<const uint8_t> b,size_t& pos,size_t n)noexcept{uint64_t v=0;for(size_t i=0;i<n;++i)v|=uint64_t(b[pos++])<<(i*8);return v;}
}
inline bool encodeNativeFieldGradientSnapshot(const NativeFieldGradientSceneFrame& frame,std::vector<uint8_t>& output)noexcept {
    using namespace native_field_gradient_snapshot_detail;
    if(!validNativeFieldGradientSceneFrame(frame))return false;
    try{std::vector<uint8_t> b(Magic.begin(),Magic.end());b.reserve(Size);put(b,frame.frameId,8);put(b,frame.enabled,4);
        auto word=[&](int32_t x){put(b,std::bit_cast<uint32_t>(x),4);};
        for(auto x:frame.input.upper)word(x);for(auto x:frame.input.lower)word(x);word(frame.input.yBegin);word(frame.input.yEnd);
        put(b,hash(b),8);if(b.size()!=Size)return false;output=std::move(b);return true;}catch(...){return false;}
}
inline bool decodeNativeFieldGradientSnapshot(std::span<const uint8_t> b,NativeFieldGradientSceneFrame& output)noexcept {
    using namespace native_field_gradient_snapshot_detail;
    if(b.size()!=Size||!std::equal(Magic.begin(),Magic.end(),b.begin()))return false;
    size_t footer=Size-8;if(get(b,footer,8)!=hash(b.first(Size-8)))return false;
    size_t pos=8;NativeFieldGradientSceneFrame frame;frame.frameId=get(b,pos,8);const auto enabled=get(b,pos,4);
    if(enabled>1)return false;frame.enabled=enabled!=0;
    auto word=[&]{return std::bit_cast<int32_t>(uint32_t(get(b,pos,4)));};
    for(auto& x:frame.input.upper)x=word();for(auto& x:frame.input.lower)x=word();frame.input.yBegin=word();frame.input.yEnd=word();
    if(!validNativeFieldGradientSceneFrame(frame))return false;output=frame;return true;
}
} // namespace drakengard

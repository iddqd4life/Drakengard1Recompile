#pragma once
#include "native_sky_assets.h"
#include "native_scene_mode.h"
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <limits>
#include <span>
#include <memory>
#include <mutex>
#include <thread>
// Generated game TU has the actual PS2 runtime include path. Standalone
///offline tools intentionally do not need any runtime or global scratch state.
#if __has_include("runtime/ps2_memory.h")
#include "runtime/ps2_memory.h"
#define DRAKENGARD_SKY_RUNTIME_SCRATCH_ACCESSOR 1
#endif

namespace drakengard {
// Original sky renderer semantic input, captured before packet creation at 22ce9c.
// This does not read or interpret an emitted GIF/VIF packet or a GS framebuffer.
// The two isolated generated entries are 22ce98 (single lui) and 22ce9c (body).
// Hook the body only, once per invocation. All addresses below are EE virtual RAM.
struct NativeSkyInput {
    uint32_t camera{}, caller{}, alpha{};
    float angleStep{};
    std::array<float,16> columns{}; // guest sky camera object +0x40, column major
    std::array<float,4> clip{};     // +0xd0, clipping vector
    std::array<float,128> ring{};   // +0xe0, 32 original world vec4 vertices
};
// Immutable marker-frame publication. A sky call is valid only on the owning
// EE thread, exactly once within its explicitly armed primary game frame.
// A failed, duplicate or wrong-frame call poisons that frame; previous complete
// publications remain available for readers who verify their frameId.
struct NativeSkySceneFrame { uint64_t frameId{}; NativeSkyInput input{}; std::shared_ptr<const NativeSkyAsset> asset; };
struct NativeSkySceneStats { uint64_t attempted{},captured{},rejected{},foreign{}; bool published{}; };
class NativeSkySceneCollector {
    mutable std::mutex mutex_;
    uint64_t active_{};
    std::thread::id owner_{};
    NativeSkyInput pending_{};std::shared_ptr<const NativeSkyAsset> pendingAsset_;
    NativeSkySceneStats stats_{};
    bool invalid_{};
    std::shared_ptr<const NativeSkySceneFrame> latest_;
    static bool valid(const NativeSkyInput& s) noexcept {
        if(s.alpha>128||!std::isfinite(s.angleStep)||!(s.clip[2]>0.f)||!(s.clip[3]>0.f))return false;
        for(float v:s.columns)if(!std::isfinite(v))return false;
        for(float v:s.clip)if(!std::isfinite(v))return false;
        for(float v:s.ring)if(!std::isfinite(v))return false;
        return true;
    }
    bool attemptLocked(uint64_t frame,const NativeSkyInput* input) noexcept {
        if(!active_)return false;
        ++stats_.attempted;
        const bool foreign=owner_!=std::this_thread::get_id();if(foreign)++stats_.foreign;
        if(foreign||frame!=active_||invalid_||stats_.attempted!=1||!input||!valid(*input)){
            invalid_=true;++stats_.rejected;return false;
        }
        pending_=*input;pending_.camera=0;pending_.caller=0; // original debug addresses never published
        ++stats_.captured;return true;
    }
public:
    NativeSkySceneCollector()=default;NativeSkySceneCollector(const NativeSkySceneCollector&)=delete;NativeSkySceneCollector& operator=(const NativeSkySceneCollector&)=delete;
    bool begin(uint64_t frame) noexcept {
        if(!frame)return false;
        try{std::lock_guard lock(mutex_);if(active_){invalid_=true;++stats_.rejected;return false;}
            if(latest_&&frame<=latest_->frameId)return false;
            active_=frame;owner_=std::this_thread::get_id();pending_={};pendingAsset_.reset();stats_={};invalid_=false;return true;
        }catch(...){return false;}
    }
    bool capture(uint64_t frame,const NativeSkyInput& input,std::shared_ptr<const NativeSkyAsset> asset={}) noexcept {
        try{std::lock_guard lock(mutex_);if(!attemptLocked(frame,&input))return false;pendingAsset_=std::move(asset);return true;}catch(...){return false;}
    }
    bool reject(uint64_t frame) noexcept {
        try{std::lock_guard lock(mutex_);return attemptLocked(frame,nullptr);}catch(...){return false;}
    }
    bool end(uint64_t frame,bool matched) noexcept {
        try{std::lock_guard lock(mutex_);if(!active_)return false;
            if(frame!=active_){invalid_=true;++stats_.rejected;return false;}
            const bool foreign=owner_!=std::this_thread::get_id();if(foreign){++stats_.foreign;++stats_.rejected;}
            const bool complete=matched&&!foreign&&!invalid_&&stats_.attempted==1&&stats_.captured==1&&!stats_.rejected;
            active_=0;owner_={};invalid_=false;
            if(!complete){pending_={};pendingAsset_.reset();return false;}
            latest_=std::make_shared<const NativeSkySceneFrame>(NativeSkySceneFrame{frame,pending_,std::move(pendingAsset_)});pending_={};stats_.published=true;return true;
        }catch(...){return false;}
    }
    std::shared_ptr<const NativeSkySceneFrame> latest() const noexcept {
        try{std::lock_guard lock(mutex_);return latest_;}catch(...){return {};}
    }
    NativeSkySceneStats stats() const noexcept {
        try{std::lock_guard lock(mutex_);return stats_;}catch(...){return {};}
    }
};
inline NativeSkySceneCollector nativeSkySceneCollector;
inline bool captureNativeSkyInput(std::span<const uint8_t> ram,std::span<const uint8_t> scratchpad,
    std::span<const uint32_t,32> gpr, NativeSkyInput& result) noexcept {
    const uint32_t camera=gpr[5],gp=gpr[28]; // a1, original small data pointer
    constexpr uint32_t angleOffset=0x4770, scratchBase=0x70000000u,scratchSize=0x4000u;
    // Runtime has a distinct 16-KiB PS2Memory::getScratchpad() allocation.
    // Marker frame4512 proved the sky camera resides at scratchBase.
    // Never mask this alias to main RAM; require actual scratchpad ownership.
    if(gp<angleOffset||!nativeHudRange(gp-angleOffset,4,ram.size()))return false;
    auto source=ram;size_t offset=camera;
    const uint32_t lower=camera&0x7fffffffu;
    if(lower>=scratchBase&&lower<scratchBase+scratchSize){
        if(scratchpad.size()!=scratchSize)return false;
        source=scratchpad;offset=lower-scratchBase;
    }else if(camera<0x10000)return false;
    if(!nativeHudRange(offset,0x2e0,source.size()))return false;
    NativeSkyInput v;v.camera=camera;v.caller=gpr[31];v.alpha=gpr[7]&0xffu;
    auto f=[&](size_t p){return std::bit_cast<float>(nativeHudU32(source,p));};
    v.angleStep=std::bit_cast<float>(nativeHudU32(ram,gp-angleOffset));
    if(!std::isfinite(v.angleStep))return false;
    for(size_t i=0;i<v.columns.size();++i){v.columns[i]=f(offset+0x40+i*4);if(!std::isfinite(v.columns[i]))return false;}
    for(size_t i=0;i<v.clip.size();++i){v.clip[i]=f(offset+0xd0+i*4);if(!std::isfinite(v.clip[i]))return false;}
    for(size_t i=0;i<v.ring.size();++i){v.ring[i]=f(offset+0xe0+i*4);if(!std::isfinite(v.ring[i]))return false;}
    result=v;return true;
}
inline bool captureNativeSkyInput(std::span<const uint8_t> ram,
    std::span<const uint32_t,32> gpr,NativeSkyInput& result) noexcept {
    return captureNativeSkyInput(ram,{},gpr,result);
}
// Caller supplies the primary game's marker-selected frame ID. Bound output to
// four invocations per frame; later calls report incompleteness, never success.
inline void traceNativeSkyCapture(uint64_t frame,uint32_t pc,const uint8_t* rdram,
    std::span<const uint32_t,32> gpr,const uint8_t* scratchpad=nullptr) noexcept {
    if(!frame||pc!=0x22ce9cu)return;
    if(!rdram){nativeSkySceneCollector.reject(frame);return;}
    static thread_local uint64_t previous=0;
    static thread_local unsigned ordinal=0;
    if(previous!=frame){previous=frame;ordinal=0;}
    const unsigned i=ordinal++;
    if(i>=4){nativeSkySceneCollector.reject(frame);if(i==4&&nativeSceneVerboseCapture())std::fprintf(stderr,"[native-sky-capture] frame=%llu limit=4 incomplete=1\n",(unsigned long long)frame);return;}
    NativeSkyInput input;
    #if defined(DRAKENGARD_SKY_RUNTIME_SCRATCH_ACCESSOR)
    // PS2Memory::initialize allocates and registers this exact backing, and
    // clears it in construction/destruction. Read only on original EE thread.
    if(!scratchpad)scratchpad=ps2GetScratchpadHostPtr();
#endif
    const auto scratch=scratchpad?std::span<const uint8_t>(scratchpad,0x4000u):std::span<const uint8_t>{};
    if(!captureNativeSkyInput(std::span<const uint8_t>(rdram,0x2000000),scratch,gpr,input)){
        nativeSkySceneCollector.reject(frame);
        if(nativeSceneVerboseCapture())std::fprintf(stderr,"[native-sky-capture] frame=%llu ordinal=%u valid=0 pc=%x camera=%x gp=%x caller=%x\n",(unsigned long long)frame,i,pc,gpr[5],gpr[28],gpr[31]);return;
    }
    std::shared_ptr<const NativeSkyAsset> asset;
    if(nativeSkyRuntimeAssetsEnabled()){if(gpr[31]!=0x22d370u||!(asset=nativeSkyLiveSlot.selected(std::span<const uint8_t>(rdram,0x2000000)))){nativeSkySceneCollector.reject(frame);static unsigned n=0;if(n++<16)std::fprintf(stderr,"[native-sky-source-reject] frame=%llu caller=%x\n",(unsigned long long)frame,gpr[31]);return;}}
    nativeSkySceneCollector.capture(frame,input,std::move(asset));
    if(!nativeSceneVerboseCapture())return;
    std::fprintf(stderr,"[native-sky-capture] frame=%llu ordinal=%u valid=1 pc=%x camera=%x caller=%x alpha=%u angleBits=%08x columns=",(unsigned long long)frame,i,pc,input.camera,input.caller,input.alpha,std::bit_cast<uint32_t>(input.angleStep));
    auto words=[](const auto& a){for(float x:a)std::fprintf(stderr,"%08x,",std::bit_cast<uint32_t>(x));};
    words(input.columns);std::fprintf(stderr," clip=");words(input.clip);std::fprintf(stderr," ring=");words(input.ring);std::fprintf(stderr,"\n");
}
} // namespace drakengard
#if defined(DRAKENGARD_SKY_RUNTIME_SCRATCH_ACCESSOR)
#undef DRAKENGARD_SKY_RUNTIME_SCRATCH_ACCESSOR
#endif

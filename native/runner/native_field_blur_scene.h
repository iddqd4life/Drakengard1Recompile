#pragma once
// Opt-in level-zero framebuffer blur, original semantic
// input captured in the same EE field transaction as native actors/terrain.
// This is NOT a GS omission authorization; OT token still must traverse DMA.
#include <bit>
#include <cmath>
#include <cstdint>
#include <span>
#include <thread>
#include <mutex>
#include <memory>
#include <cstdio>
#include <cstdlib>
#include <tuple>
#include <algorithm>
#include "gs_capture_trace_meta.h"
#include "native_scene_mode.h"
#include "native_glare_ordered_contract.h"
namespace drakengard {
struct NativeFieldBlurInput {
    uint32_t width{},height{},rgbaFirst{},rgbaSecond{};
    uint64_t frameWord{},scissorWord{};
    uint32_t level{};
};
struct NativeFieldBlurProvenance {
    uint64_t frameId{},packetHash{};
    uint32_t otRoot{},packetStart{},slotTailBefore{},slotTailAfter{},packetQwc{};
};
struct NativeFieldBlurOperation {
    uint64_t frameId{};
    bool enabled{};
    NativeFieldBlurInput input{};
    NativeFieldBlurProvenance provenance{}; // private audit only, not GPU ABI
    bool colorOverlay{};
    bool directOverlay{}; // actual authored call admitted with no original packet
    bool directBlur{};    // same contract, for the authored level-zero blur
    uint32_t directReservationStart{},directReservationEnd{};
};
struct NativeFieldBlurSceneFrame : NativeFieldBlurOperation {
    std::vector<native_glare_contract::Effect> glare;
    // The independently authored 12d688 neutral blur appended after the primary effect.
    std::optional<NativeFieldBlurOperation> following;
};
inline constexpr uint32_t NativeType2Reservation=16+689*16+32;
inline constexpr uint32_t NativeType3Reservation=16+154*16+32;
// 232078 and 232218, level1: each 2QW header + two source
// surfaces * (2QW setup + two destinations * (3QW setup + 8 strips * 2QW)).
inline constexpr uint32_t NativeType3LevelOneExtraQwc=2*(2+2*(2+2*(3+8*2)));
inline constexpr uint32_t nativeType3PacketQwc(uint32_t level)noexcept{return level==1?154+NativeType3LevelOneExtraQwc:154;}
inline constexpr uint32_t nativeType3Reservation(uint32_t level)noexcept{return 16+nativeType3PacketQwc(level)*16+32;}
static_assert(nativeType3PacketQwc(1)==318&&nativeType3Reservation(1)==5136);
inline bool nativeBlurDirectEnabled()noexcept {
    static const bool requested=[] {const char* v=std::getenv("DRAKENGARD_NATIVE_BLUR_DIRECT");return v&&v[0]=='1'&&v[1]=='\0';}();
    return requested&&nativeRenderExclusive()&&!gsOtGenerationTraceEnabled()&&!gsOrderedGeometryEnabled()&&!gsBlurSourceTraceEnabled()&&!gsWaterPhysicalTraceEnabled()&&!gsExperimentalBlurSkipEnabled();
}
// Authoring math from fn232DF4 / fn283C6C. On the observed finite [0,1]
// domain, CVT.W.S truncates positive products (exact powers of two); signed
// multiply/shift of the unpacked channels rounds down, then saturates.
inline bool nativeLevelZeroBlurColors(float strength,uint32_t target,uint32_t& first,uint32_t& second)noexcept {
    first=second=0;
    if(!std::isfinite(strength)||strength<=0.f||strength>1.f)return false;
    const int k=static_cast<int>(strength*4096.0f);
    uint32_t color=0;constexpr uint32_t base=0x00808080u;
    for(unsigned n=0;n<4;++n){const int a=int((base>>(n*8u))&255u),b=int((target>>(n*8u))&255u);
        const int product=(b-a)*k,delta=product>=0?product/4096:-((-product+4095)/4096);
        color|=uint32_t(std::clamp(a+delta,0,255))<<(n*8u);}
    const uint32_t alpha2=static_cast<uint32_t>(strength*64.0f),alpha1=alpha2*128u/(128u-alpha2);
    first=color|(alpha1<<24);second=color|(alpha2<<24);return true;
}
inline bool nativeOverlayProofEnabled()noexcept {
    static const bool enabled=[] {const char* v=std::getenv("DRAKENGARD_NATIVE_OVERLAY_PROOF");return v&&v[0]=='1'&&v[1]=='\0';}();
    return enabled;
}
inline bool nativeOverlayDirectEnabled()noexcept {
    static const bool requested=[] {const char* v=std::getenv("DRAKENGARD_NATIVE_OVERLAY_DIRECT");return v&&v[0]=='1'&&v[1]=='\0';}();
    // Raw legacy packet receipt/capture/skip modes require actual packet bytes.
    return requested&&nativeRenderExclusive()&&!gsOtGenerationTraceEnabled()&&!gsOrderedGeometryEnabled()&&!gsBlurSourceTraceEnabled()&&!gsWaterPhysicalTraceEnabled()&&!gsExperimentalBlurSkipEnabled();
}
inline bool nativeGlareDirectEnabled()noexcept {
    static const bool requested=[] {const char* q=std::getenv("DRAKENGARD_NATIVE_GLARE_DIRECT");const char* ot=std::getenv("DRAKENGARD_NATIVE_HUD_OT");return q&&q[0]=='1'&&!q[1]&&ot&&ot[0]=='1'&&!ot[1];}();
    return requested&&nativeOverlayDirectEnabled()&&nativeBlurDirectEnabled();
}
inline bool validGlareFeedback(const NativeFieldBlurSceneFrame& f)noexcept {
    uint32_t end=0,root=0;
    if(f.glare.size()>64)return false;
    for(const auto& e:f.glare){if(e.frame!=f.frameId||e.source!=native_glare_contract::Entry||!e.root||!e.start||e.start<end||e.oldTail!=uint64_t(e.root)+151u*16u||e.guestV0!=e.end-16u||e.end!=uint64_t(e.start)+NativeType2Reservation||e.first>>24>128u||e.second>>24!=128u||(root&&root!=e.root))return false;end=e.end;root=e.root;
        if(f.enabled&&(!f.directOverlay&&!f.directBlur||e.root!=f.provenance.otRoot||!(e.end<=f.directReservationStart||e.start>=f.directReservationEnd)))return false;}
    return true;
}
inline bool validNativeFieldBlurInput(const NativeFieldBlurInput& i) noexcept {
    uint32_t a=i.rgbaFirst>>24,b=i.rgbaSecond>>24;
    return i.width==640&&i.height==480&&i.frameWord==0xa0050u&&i.scissorWord==0x01df0000027f0000ull&&
        i.level<=1&&a<=128&&b<=64&&(i.rgbaFirst&0xffffff)==(i.rgbaSecond&0xffffff)&&a==(b*128u)/(128u-b);
}
inline bool nativeFieldBlurEnabled()noexcept{static const bool on=[](){auto* v=std::getenv("DRAKENGARD_NATIVE_FIELD_BLUR");return v&&v[0]=='1'&&v[1]=='\0';}();return on;}
inline bool validNativeFieldBlurOperation(const NativeFieldBlurOperation& f)noexcept{
    if(!f.frameId)return false;const auto& i=f.input;const auto& p=f.provenance;
    if(!f.enabled)return !f.colorOverlay&&!f.directOverlay&&!f.directBlur&&!f.directReservationStart&&!f.directReservationEnd&&!i.width&&!i.height&&!i.rgbaFirst&&!i.rgbaSecond&&!i.frameWord&&!i.scissorWord&&!i.level&&!p.frameId&&!p.packetHash&&!p.otRoot&&!p.packetStart&&!p.slotTailBefore&&!p.slotTailAfter&&!p.packetQwc;
    const bool inputOk=f.colorOverlay ?
        !i.level&&i.width==640&&i.height==480&&i.frameWord==0xa0050u&&i.scissorWord==0x01df0000027f0000ull&&
        (i.rgbaFirst>>24)==128&&(i.rgbaSecond>>24)==128 : validNativeFieldBlurInput(i);
    if(f.directOverlay||f.directBlur)return inputOk&&(f.directOverlay!=f.directBlur)&&f.colorOverlay==f.directOverlay&&p.frameId==f.frameId&&p.otRoot&&!(15u&p.otRoot)&&
        !p.packetHash&&!p.packetQwc&&!p.packetStart&&p.slotTailBefore==uint64_t(p.otRoot)+151u*16u&&p.slotTailAfter==p.slotTailBefore&&
        f.directReservationStart&&!(15u&f.directReservationStart)&&f.directReservationStart>=uint64_t(p.otRoot)+164u*16u&&
        f.directReservationEnd==uint64_t(f.directReservationStart)+(f.directOverlay?NativeType2Reservation:nativeType3Reservation(i.level));
    if(f.directReservationStart||f.directReservationEnd)return false;
    return inputOk&&p.frameId==f.frameId&&p.packetHash&&p.packetQwc==(f.colorOverlay?689u:nativeType3PacketQwc(i.level))&&p.otRoot&&p.packetStart&&p.slotTailBefore&&p.slotTailAfter&&
        !(15u&(p.otRoot|p.packetStart|p.slotTailBefore|p.slotTailAfter))&&p.slotTailAfter==uint64_t(p.packetStart)+16+p.packetQwc*16+16;
}
inline uint32_t nativeFeedbackStart(const NativeFieldBlurOperation& f)noexcept{return (f.directBlur||f.directOverlay)?f.directReservationStart:f.provenance.packetStart;}
inline uint64_t nativeFeedbackEnd(const NativeFieldBlurOperation& f)noexcept{return (f.directBlur||f.directOverlay)?f.directReservationEnd:uint64_t(f.provenance.slotTailAfter)+16u;}
inline bool validNativeFieldBlurSceneFrame(const NativeFieldBlurSceneFrame& f)noexcept {
    if(!validNativeFieldBlurOperation(f)||!validGlareFeedback(f))return false;
    if(!f.following)return true;
    const auto& q=*f.following;const bool direct=f.directBlur||f.directOverlay;
    if(!f.enabled||!q.enabled||q.colorOverlay||q.directOverlay||q.input.level||
       (q.input.rgbaFirst&0xffffff)!=0x808080u||!validNativeFieldBlurOperation(q)||
       q.frameId!=f.frameId||q.provenance.otRoot!=f.provenance.otRoot||q.directBlur!=direct||
       nativeFeedbackStart(q)<nativeFeedbackEnd(f)||q.provenance.slotTailBefore!=f.provenance.slotTailAfter)return false;
    for(const auto& e:f.glare)if(e.root!=q.provenance.otRoot||!(e.end<=nativeFeedbackStart(q)||e.start>=nativeFeedbackEnd(q)))return false;
    return true;
}
class NativeFieldBlurCollector {
    enum class State { Idle, Begin, Disabled, ExpectWrapper, ExpectComposite, ExpectSeal, Complete, Invalid, ExpectOverlay, OverlayCalled, ExpectOverlayComposite, ExpectOverlayReceipt };
    std::mutex mutex_;
    State state_{State::Idle};
    unsigned rejectReason_{};
    uint64_t active_{},lastStarted_{};
    std::thread::id owner_{};
    NativeFieldBlurSceneFrame pending_{};
    uint32_t level_{},target_{},callerRa_{},primaryRa_{}; bool alternateSeen_{},receiptSeen_{},followingNoDraw_{};
    std::optional<NativeFieldBlurOperation> first_;
    float strength_{};
    bool overlayProbe_{};
    uint32_t overlayFirst_{},overlaySecond_{},overlayStart_{};
    std::optional<native_glare_contract::Source> glareSource_;
    std::optional<native_glare_contract::Effect> glareOpen_;
    native_glare_contract::OrderedFeedback glareOrder_;
    static constexpr uint32_t Root=0x4f9250, Scratch=0x4f9254, Tail=0x4f9258+151*4;
    static constexpr uint32_t Dimensions=0x4f6810, Frame=0x4f6ba0, Scissor=0x4f6bc0;
    static constexpr uint32_t StateBlock=0x410e28, PacketQwc=154;
    using Bytes=std::span<const uint8_t>;
    static bool has(Bytes ram,uint32_t p,uint64_t n) noexcept{return p<=ram.size()&&n<=ram.size()-p;}
    static uint64_t read(Bytes ram,uint32_t p,unsigned n=4) noexcept{
        uint64_t v=0;if(!has(ram,p,n))return v;for(unsigned i=0;i<n;++i)v|=uint64_t(ram[p+i])<<(i*8);return v;
    }
    static bool alignedGuest(Bytes ram,uint32_t p,uint32_t n=16)noexcept{return p&&!(p&15)&&has(ram,p,n);}
    bool reject(unsigned reason)noexcept{
        if(!rejectReason_){rejectReason_=reason;if(overlayProbe_){
            static unsigned previous=0;
            if(previous!=reason){std::fprintf(stderr,"[native-field-overlay-reject] frame=%llu line=%u state=%u caller=%x start=%x\n",(unsigned long long)active_,reason,unsigned(state_),callerRa_,overlayStart_);previous=reason;}
        }}state_=State::Invalid;return false;
    }
    bool own(uint64_t f)noexcept{return f&&f==active_&&owner_==std::this_thread::get_id();}
public:
    // EE-thread-only lifecycle. Parent field publication must copy end() result
    // to its immutable transaction; reader never sees this mutable object.
    bool begin(uint64_t f){std::lock_guard lock(mutex_);
        if(state_!=State::Idle||!f||f<=lastStarted_)return false;
        active_=lastStarted_=f;owner_=std::this_thread::get_id();pending_={};pending_.frameId=f;
        level_=target_=callerRa_=primaryRa_=0;alternateSeen_=receiptSeen_=followingNoDraw_=false;first_.reset();strength_=0;rejectReason_=0;overlayProbe_=false;
        overlayFirst_=overlaySecond_=overlayStart_=0;state_=State::Begin;
        glareSource_.reset();glareOpen_.reset();if(!glareOrder_.begin(f))return reject(__LINE__);return true;
    }
    bool glareEnter(uint64_t f,Bytes ram,uint32_t pc,uint32_t object,uint32_t sp,uint32_t ra){std::lock_guard lock(mutex_);
        if(!own(f)||glareSource_||glareOpen_)return reject(__LINE__);
        glareSource_=native_glare_contract::enter(ram,f,pc,object,sp,ra);return bool(glareSource_);}
    bool glarePrepare(uint64_t f,Bytes ram,uint32_t pc,uint32_t ra,uint32_t sp,uint32_t slot,uint32_t first,uint32_t second,uint32_t cvt,uint32_t& next,uint32_t& v0){std::lock_guard lock(mutex_);next=v0=0;
        if(!own(f)||!glareSource_||glareOpen_||read(ram,Dimensions)!=640||read(ram,Dimensions+4)!=480||read(ram,Frame,8)!=0xa0050u||read(ram,Scissor,8)!=0x01df0000027f0000ull)return reject(__LINE__);
        glareOpen_=native_glare_contract::prepare(ram,*glareSource_,f,pc,ra,sp,slot,first,second,cvt);if(!glareOpen_)return reject(__LINE__);next=glareOpen_->end;v0=glareOpen_->guestV0;return true;}
    bool glareReceipt(uint64_t f,Bytes ram,uint32_t pc,uint32_t sp,uint32_t v0){std::lock_guard lock(mutex_);
        if(!own(f)||!glareSource_||!glareOpen_||!native_glare_contract::confirm(ram,*glareSource_,*glareOpen_,pc,sp,v0)||!glareOrder_.append(*glareOpen_))return reject(__LINE__);
        const auto& e=*glareOpen_;std::fprintf(stderr,"[native-glare-direct] frame=%llu source=219274 caller=2192cc slot=151 first=%08x second=%08x reserved=%u legacy_packets=0\n",(unsigned long long)f,e.first,e.second,NativeType2Reservation);glareSource_.reset();glareOpen_.reset();return true;}
    // fn1A09E4 entry (RA141440). Source guard: pointer+4 zero or duration
    // float +/-0 disables all variants. Only type3 level-zero is verified.
    bool gate(uint64_t f,Bytes ram,uint32_t pc,uint32_t ra){std::lock_guard lock(mutex_);
        if(!own(f)||state_!=State::Begin||pc!=0x1a09e4||ra!=0x141440||!has(ram,StateBlock,20))return reject(__LINE__);
        auto ptr=uint32_t(read(ram,StateBlock+4));
        auto duration=std::bit_cast<float>(uint32_t(read(ram,StateBlock)));
        if(!ptr||duration==0){state_=State::Disabled;return true;}
        // Type 0 and unsigned types above 4 clear StateBlock without drawing.
        // Types 1, 2 and 4 use separate effects.
        if(std::isfinite(duration)&&has(ram,ptr,4)&&(read(ram,ptr)==0||read(ram,ptr)>4)) {
            state_=State::Disabled;return true;
        }
        if(std::isfinite(duration)&&has(ram,ptr,0x18)&&read(ram,ptr)==2) {
            overlayProbe_=true;state_=State::ExpectOverlay;return true;
        }
        if(!std::isfinite(duration)||!has(ram,ptr,0x1c)||read(ram,ptr)!=3) {
            // Types 0/1/2 take different visible postprocess paths in
            // fn_001A09E4. Do not treat them as disabled blur.
            static std::tuple<uint32_t,uint32_t,uint32_t> previous{};
            static bool seen=false;
            const auto signature=std::tuple{ptr,has(ram,ptr,4)?uint32_t(read(ram,ptr)):UINT32_MAX,
                uint32_t(read(ram,StateBlock))};
            if(!seen||signature!=previous) {
                std::fprintf(stderr,"[native-field-blur-gate-reject] frame=%llu ptr=0x%x type=%u duration=%g unsupported postprocess\n",
                    (unsigned long long)f,ptr,std::get<1>(signature),double(duration));
                previous=signature;seen=true;
            }
            return reject(__LINE__);
        }
        level_=uint32_t(read(ram,ptr+0x10));target_=uint32_t(read(ram,ptr+0x14));
        if(level_>1){static uint32_t previous=UINT32_MAX;if(previous!=level_){std::fprintf(stderr,"[native-field-blur-gate-reject] frame=%llu type=3 level=%u target=0x%08x duration=%g\n",(unsigned long long)f,level_,target_,double(duration));previous=level_;}return reject(__LINE__);}state_=State::ExpectWrapper;return true;
    }
    // Actual fn232C40(slot, first, second) at callsite 1a0b40. The
    // original descendant graphics helpers write only packet/stack, and
    // caller does not read their result before overwriting v0 in branch delay.
    // Keep a reservation for remaining mixed allocator users, but no tag,
    // renderer packet or slot tail link is emitted. No fake packet receipt.
    bool directOverlay(uint64_t f,Bytes ram,uint32_t pc,uint32_t ra,uint32_t slot,uint32_t first,uint32_t second,uint32_t& nextCursor){
        std::lock_guard lock(mutex_);nextCursor=0;
        if(!own(f)||!overlayProbe_||state_!=State::ExpectOverlay||pc!=0x232c40u||ra!=0x1a0b48u||slot!=151u||
           (first>>24)!=128u||(second>>24)!=128u||!has(ram,Root,8)||!has(ram,Tail,4)||!has(ram,Dimensions,8)||!has(ram,Frame,8)||!has(ram,Scissor,8))return reject(__LINE__);
        const auto root=uint32_t(read(ram,Root)),start=uint32_t(read(ram,Scratch)),tail=uint32_t(read(ram,Tail));
        const uint64_t end=uint64_t(start)+NativeType2Reservation;
        if(!alignedGuest(ram,root,164u*16u)||!alignedGuest(ram,start,NativeType2Reservation)||
           start<uint64_t(root)+164u*16u||end>UINT32_MAX||tail!=uint64_t(root)+151u*16u)return reject(__LINE__);
        // Renderer arena cannot overwrite the original table/state globals.
        if(root<0x4f9500u&&end>0x4f6800u)return reject(__LINE__);
        auto& i=pending_.input;i={uint32_t(read(ram,Dimensions)),uint32_t(read(ram,Dimensions+4)),first,second,read(ram,Frame,8),read(ram,Scissor,8)};
        auto& p=pending_.provenance;p={};p.frameId=f;p.otRoot=root;p.slotTailBefore=p.slotTailAfter=tail;
        pending_.colorOverlay=pending_.directOverlay=pending_.enabled=true;
        pending_.directReservationStart=start;pending_.directReservationEnd=uint32_t(end);
        if(!validNativeFieldBlurSceneFrame(pending_))return reject(__LINE__);
        nextCursor=uint32_t(end);state_=State::Complete;callerRa_=ra;
        static unsigned samples{};if(nativeOverlayProofEnabled()||samples<4u||samples%60u==0u)std::fprintf(stderr,"[native-overlay-direct] frame=%llu source=232c40 caller=1a0b40 slot=151 first=%08x second=%08x reserved=%u legacy_packets=0\n",(unsigned long long)f,first,second,NativeType2Reservation);++samples;
        if(nativeOverlayProofEnabled()&&read(ram,StateBlock+4)==0x410f00&&read(ram,StateBlock+8)==1)
            std::fprintf(stderr,"[native-magic-combo-source] frame=%llu preset=4 mode=1 duration=%08x elapsed=%08x delta=%08x flags=%08x first=%08x second=%08x\n",
                (unsigned long long)f,unsigned(read(ram,StateBlock)),unsigned(read(ram,StateBlock+12)),unsigned(read(ram,StateBlock+16)),unsigned(read(ram,0x3b4c9c)),first,second);
        return true;
    }
    void overlayArguments(uint64_t f,Bytes ram,uint32_t pc,uint32_t ra,uint32_t slot,uint32_t first,uint32_t second) {
        std::lock_guard lock(mutex_);
        if(!own(f)||!overlayProbe_||state_!=State::OverlayCalled||pc!=0x2328a4||ra!=0x232c78||slot!=151||
           !has(ram,Scratch,4)||(first>>24)!=128||(second>>24)!=128) {
            std::fprintf(stderr,"[native-field-overlay-arguments-unexpected] frame=%llu pc=%x ra=%x slot=%u first=%08x second=%08x\n",
                (unsigned long long)f,pc,ra,slot,first,second);
            reject(__LINE__);return;
        }
        overlayFirst_=first;overlaySecond_=second;overlayStart_=uint32_t(read(ram,Scratch));
        if(!has(ram,Root,8)||!has(ram,Tail,4)||!has(ram,Dimensions,8)||!has(ram,Frame,8)||!has(ram,Scissor,8)){reject(__LINE__);return;}
        auto& p=pending_.provenance;p.frameId=f;p.otRoot=uint32_t(read(ram,Root));p.packetStart=overlayStart_;p.slotTailBefore=uint32_t(read(ram,Tail));
        auto& i=pending_.input;i.width=uint32_t(read(ram,Dimensions));i.height=uint32_t(read(ram,Dimensions+4));
        i.frameWord=read(ram,Frame,8);i.scissorWord=read(ram,Scissor,8);i.rgbaFirst=first;i.rgbaSecond=second;
        state_=State::ExpectOverlayComposite;
    }
    void overlayReceipt(uint64_t f,Bytes ram,uint32_t pc) {
        std::lock_guard lock(mutex_);
        if(own(f)&&state_==State::Complete&&pending_.directOverlay&&pc==0x1a0b48u){
            // Confirm the semantic call completed with exactly the reservation,
            // and the physical legacy slot still has no new renderer entry.
            if(read(ram,Root)!=pending_.provenance.otRoot||read(ram,Scratch)!=pending_.directReservationEnd||
               read(ram,Tail)!=pending_.provenance.slotTailBefore)reject(__LINE__);
            else receiptSeen_=true;
            return;
        }
        if(!own(f)||!overlayProbe_||state_!=State::ExpectOverlayReceipt||pc!=0x1a0b48||!overlayStart_||!has(ram,overlayStart_,32)){reject(__LINE__);return;}
        const uint32_t tag=uint32_t(read(ram,overlayStart_));
        const uint32_t qwc=tag&0xffffu;
        auto& p=pending_.provenance;const auto& i=pending_.input;
        p.packetQwc=qwc;p.slotTailAfter=overlayStart_+16+qwc*16+16;
        const uint32_t g=overlayStart_+16;
        if(tag!=0x100002b1u||!alignedGuest(ram,p.otRoot)||!alignedGuest(ram,p.slotTailBefore)||
           !alignedGuest(ram,overlayStart_,16+689*16+32)||!has(ram,p.slotTailAfter,16)||
           read(ram,Root)!=p.otRoot||read(ram,Scratch)!=p.slotTailAfter+16||read(ram,Tail)!=p.slotTailAfter||
           read(ram,p.slotTailBefore,8)!=((uint64_t(p.packetStart&0x0fffffffu)<<32)|0x20000000u)||
           read(ram,p.slotTailAfter-16,8)!=((uint64_t(0x4f6b80)<<32)|0x50000000u)||
           read(ram,g,8)!=0x1000000000000007ull||read(ram,g+8,8)!=0xe||
           read(ram,g+0x18,8)!=0x3f||read(ram,g+0x28,8)!=0x4f||
           i.width!=640||i.height!=480||i.frameWord!=0xa0050u||i.scissorWord!=0x01df0000027f0000ull) {
            reject(__LINE__);return;
        }
        bool foundFirst=false,foundSecond=false;
        for(uint32_t n=0;n<qwc*16;n+=4) {
            const auto word=uint32_t(read(ram,g+n));
            foundFirst|=word==overlayFirst_;foundSecond|=word==overlaySecond_;
        }
        if(!foundFirst||!foundSecond){reject(__LINE__);return;}
        uint64_t hash=14695981039346656037ull;
        for(uint32_t n=0;n<qwc*16;++n)hash=(hash^ram[g+n])*1099511628211ull;
        p.packetHash=hash;pending_.enabled=true;pending_.colorOverlay=true;state_=State::Complete;
        callerRa_=pc;receiptSeen_=true;
        return;
    }
    // fn233178 entry (RA1A0B74): precise original slot, level, target and
    // interpolated F12, not recomputed on host. F12<=0 original early return.
    bool wrapper(uint64_t f,Bytes ram,uint32_t pc,uint32_t ra,uint32_t slot,uint32_t level,uint32_t target,float strength){std::lock_guard lock(mutex_);
        const bool primary=ra==0x1a0b74,alternate=ra==0x12d76c||ra==0x1a378c;
        // Source 12d688 independently appends its neutral blur after the primary
        // 1a09e4 producer returned. Admit exactly one such call only after the
        // immutable first draw was sealed, not any arbitrary Complete state.
        const bool following=ra==0x12d76cu&&state_==State::Complete&&receiptSeen_&&!alternateSeen_&&!first_&&
            (callerRa_==0x1a0b74u||callerRa_==0x1a0b48u)&&pending_.enabled&&validNativeFieldBlurOperation(pending_);
        const State expectedState=following?State::Complete:(alternate?State::Disabled:State::ExpectWrapper);
        const uint32_t expectedLevel=alternate?0u:level_,expectedTarget=alternate?0x00808080u:target_;
        const unsigned mismatch=(!own(f)?1u:0u)|(state_!=expectedState?2u:0u)|(pc!=0x233178?4u:0u)|(!primary&&!alternate?8u:0u)|(slot!=151?16u:0u)|(level!=expectedLevel?32u:0u)|(target!=expectedTarget?64u:0u)|(!std::isfinite(strength)?128u:0u)|(alternate&&alternateSeen_?256u:0u);
        if(mismatch){
            static std::tuple<unsigned,unsigned,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t> previous{};static bool seen=false;
            const auto sig=std::tuple{mismatch,unsigned(state_),pc,ra,slot,level,expectedLevel,target,expectedTarget};
            if(!seen||sig!=previous){std::fprintf(stderr,"[native-field-blur-wrapper-reject] frame=%llu active=%llu mismatch=0x%x state=%u expected_state=%u owner=%u pc=0x%x ra=0x%x slot=%u expected_slot=151 level=%u expected_level=%u target=0x%08x expected_target=0x%08x strength=%g\n",(unsigned long long)f,(unsigned long long)active_,mismatch,unsigned(state_),unsigned(expectedState),unsigned(own(f)),pc,ra,slot,level,expectedLevel,target,expectedTarget,double(strength));previous=sig;seen=true;}
            return reject(__LINE__);
        }
        if(alternate)alternateSeen_=true;
        if(following){
            primaryRa_=callerRa_;
            if(strength<=0){callerRa_=ra;followingNoDraw_=true;return true;}
            if(strength>1||read(ram,Root)!=pending_.provenance.otRoot||read(ram,Tail)!=pending_.provenance.slotTailAfter||
               read(ram,Scratch)<nativeFeedbackEnd(pending_))return reject(__LINE__);
            first_=static_cast<const NativeFieldBlurOperation&>(pending_);pending_={};pending_.frameId=f;
            // Legacy physical primary and direct following cannot share root
            // tail semantics. Same transport only; both are verified at seal.
        }
        callerRa_=ra;receiptSeen_=false;
        if(strength<=0){state_=State::Disabled;return true;}if(strength>1)return reject(__LINE__);strength_=strength;
        if(!has(ram,Root,8)||!has(ram,Tail,4)||!has(ram,Dimensions,8)||!has(ram,Frame,8)||!has(ram,Scissor,8))return reject(__LINE__);
        auto& p=pending_.provenance;p.frameId=f;p.otRoot=uint32_t(read(ram,Root));p.packetStart=uint32_t(read(ram,Scratch));p.slotTailBefore=uint32_t(read(ram,Tail));
        if(!alignedGuest(ram,p.otRoot)||!alignedGuest(ram,p.packetStart,nativeType3Reservation(level))||!alignedGuest(ram,p.slotTailBefore))return reject(__LINE__);
        auto& i=pending_.input;i.width=uint32_t(read(ram,Dimensions));i.height=uint32_t(read(ram,Dimensions+4));i.frameWord=read(ram,Frame,8);i.scissorWord=read(ram,Scissor,8);i.level=level;
        if(i.width!=640||i.height!=480||i.frameWord!=0xa0050u||i.scissorWord!=0x01df0000027f0000ull)return reject(__LINE__);
        state_=State::ExpectComposite;return true;
    }
    // Actual fn233178(slot151, level0/1, target, strength)
    // after its existing authored wrapper validation. No renderer generator.
    bool directLevelZero(uint64_t f,Bytes ram,uint32_t target,uint32_t& nextCursor){std::lock_guard lock(mutex_);nextCursor=0;
        if(!own(f)||state_!=State::ExpectComposite||!callerRa_||(callerRa_!=0x1a0b74u&&callerRa_!=0x12d76cu&&callerRa_!=0x1a378cu))return reject(__LINE__);
        auto& i=pending_.input;auto& p=pending_.provenance;
        if(!nativeLevelZeroBlurColors(strength_,target,i.rgbaFirst,i.rgbaSecond)||!validNativeFieldBlurInput(i))return reject(__LINE__);
        const auto start=p.packetStart,root=p.otRoot,tail=p.slotTailBefore;const uint32_t reservation=nativeType3Reservation(i.level);const uint64_t end=uint64_t(start)+reservation;
        if(!alignedGuest(ram,root,164u*16u)||!alignedGuest(ram,start,reservation)||start<uint64_t(root)+164u*16u||end>UINT32_MAX||
           tail!=uint64_t(root)+151u*16u||(root<0x4f9500u&&end>0x4f6800u))return reject(__LINE__);
        p.packetStart=0;p.slotTailAfter=tail;pending_.directBlur=pending_.enabled=true;
        pending_.directReservationStart=start;pending_.directReservationEnd=uint32_t(end);
        if(!validNativeFieldBlurSceneFrame(pending_))return reject(__LINE__);
        nextCursor=uint32_t(end);state_=State::Complete;
        static unsigned samples{};if(samples<4u||samples%60u==0u)std::fprintf(stderr,"[native-blur-direct] frame=%llu source=233178 caller=%x slot=151 first=%08x second=%08x reserved=%u legacy_packets=0\n",(unsigned long long)f,callerRa_,i.rgbaFirst,i.rgbaSecond,reservation);++samples;if(i.level==1){static unsigned l1{};if(nativeCinematicProofEnabled()||l1++<8||l1%60==0)std::fprintf(stderr,"[native-blur-level1-direct] frame=%llu source=233178 caller=%x slot=151 reserved=%u legacy_packets=0\n",(unsigned long long)f,callerRa_,reservation);}return true;
    }
    // fn231EF8 entry, specifically RA233124: both packed original colors
    // have been computed by original MIPS instructions, including rounding.
    bool composite(uint64_t f,uint32_t pc,uint32_t ra,uint64_t scissor,uint32_t texTable,uint64_t frame,uint32_t widthQ4,uint32_t heightQ4,uint64_t first,uint64_t second){std::lock_guard lock(mutex_);
        // Type 2 shares the final compositor, with fixed half-strength colors.
        if(own(f)&&overlayProbe_&&state_==State::ExpectOverlayComposite&&ra==0x232be8) {
            const auto& i=pending_.input;
            if(pc!=0x231ef8||scissor!=i.scissorWord||texTable!=0x466f50||
               frame!=i.frameWord||widthQ4!=i.width*16||heightQ4!=i.height*16||
               first!=0x40808080u||second!=0x40808080u)return reject(__LINE__);
            state_=State::ExpectOverlayReceipt;return true;
        }
        if(!own(f)||state_!=State::ExpectComposite||pc!=0x231ef8||ra!=0x233124||texTable!=0x466f50||first>UINT32_MAX||second>UINT32_MAX)return reject(__LINE__);
        auto& i=pending_.input;if(frame!=i.frameWord||scissor!=i.scissorWord||widthQ4!=i.width*16||heightQ4!=i.height*16)return reject(__LINE__);
        i.rgbaFirst=uint32_t(first);i.rgbaSecond=uint32_t(second);if(!validNativeFieldBlurInput(i))return reject(__LINE__);
        pending_.enabled=true;state_=State::ExpectSeal;return true;
    }
    // Caller resume PC1A0B74. Slot151 old tail now points at this exact
    // CNT packet, followed by one REF register restore and new empty tail.
    // Captured packet hash is identity evidence, not native replay data.
    bool seal(uint64_t f,Bytes ram,uint32_t pc){std::lock_guard lock(mutex_);
        if(!own(f)||!callerRa_||pc!=callerRa_)return reject(__LINE__);if(state_==State::Disabled)return true;
        if(followingNoDraw_){if(pc!=0x12d76cu||state_!=State::Complete||!receiptSeen_)return reject(__LINE__);followingNoDraw_=false;callerRa_=primaryRa_;return true;}
        if(state_==State::Complete&&pending_.directBlur){
            if(read(ram,Root)!=pending_.provenance.otRoot||read(ram,Scratch)!=pending_.directReservationEnd||
               read(ram,Tail)!=pending_.provenance.slotTailBefore)return reject(__LINE__);
            receiptSeen_=true;return true;
        }
        if(state_!=State::ExpectSeal)return reject(__LINE__);auto& p=pending_.provenance;
        const uint32_t packetQwc=nativeType3PacketQwc(pending_.input.level);p.packetQwc=packetQwc;p.slotTailAfter=p.packetStart+16+16*packetQwc+16;
        if(!has(ram,p.packetStart,16+packetQwc*16+32)||!has(ram,p.slotTailBefore,16)||
           read(ram,Root)!=p.otRoot||read(ram,Scratch)!=p.slotTailAfter+16||read(ram,Tail)!=p.slotTailAfter||
           read(ram,p.slotTailBefore,8)!=(uint64_t(p.packetStart&0x0fffffffu)<<32|0x20000000u)||
           read(ram,p.packetStart)!= (0x10000000u|packetQwc)||read(ram,p.packetStart+12)!=(0x50000000u|packetQwc)||
           read(ram,p.slotTailAfter-16,8)!=(uint64_t(0x4f6b80)<<32|0x50000000u))return reject(__LINE__);
        // Header, actual source TEX0, both intermediate FRAME words, exact
        // final state/colors and texture words from geometry6040. Hash remains
        // useful to correlate exact ordered DMA content; guard remains separate.
        uint32_t g=p.packetStart+16; auto q=[&](uint32_t offset,uint64_t lo,uint64_t hi){return read(ram,g+offset,8)==lo&&read(ram,g+offset+8,8)==hi;};
        const auto& i=pending_.input;const uint32_t downShift=i.level?82u*16u:0u,finalShift=i.level?164u*16u:0u;
        if(!q(0,0x1000000000000007ull,0xe)||!q(0xa0,0x118b400000000001ull,0xe)||
           read(ram,g+0xd0,8)!=0x2a8028a00ull||!q(0xf0,0xff00000000040140ull,0x4d)||
           !q(0x3a0,0xff00000000040160ull,0x4d)||!q(0x650+downShift,0x44,0x43)||
           !q(0x690+finalShift,i.frameWord,0x4d)||!q(0x6b0+finalShift,i.rgbaFirst,0x220112800ull)||
           !q(0x820+finalShift,i.rgbaSecond,0x220112c00ull))return reject(__LINE__);
        uint64_t h=14695981039346656037ull;for(uint32_t n=0;n<packetQwc*16;++n)h=(h^ram[g+n])*1099511628211ull;
        p.packetHash=h;gsBlurTraceOffer(f,h,p.otRoot,p.packetStart,ram.subspan(g,packetQwc*16));state_=State::Complete;receiptSeen_=true;return true;
    }
    // Any other postprocess wrapper, or unexpected same helper caller, must
    // invalidate this field, not quietly reuse prior effect settings.
    void unsupported(uint64_t f){std::lock_guard lock(mutex_);if(f&&active_==f){
        if(state_==State::ExpectOverlay){state_=State::OverlayCalled;return;}reject(__LINE__);}}
    bool end(uint64_t f,bool matched,NativeFieldBlurSceneFrame& output){std::lock_guard lock(mutex_);
        if(!own(f))return false;bool ok=matched&&(state_==State::Complete||state_==State::Disabled)&&!followingNoDraw_;
        if(first_){
            if(!ok||state_!=State::Complete||!receiptSeen_||callerRa_!=0x12d76cu)ok=false;
            else {auto second=static_cast<const NativeFieldBlurOperation&>(pending_);static_cast<NativeFieldBlurOperation&>(pending_)=*first_;pending_.following=second;}
        }
        auto gl=glareOrder_.end(f,matched&&!glareSource_&&!glareOpen_);glareSource_.reset();glareOpen_.reset();
        if(!gl)ok=false;else pending_.glare=std::move(*gl);
        if(ok&&!validNativeFieldBlurSceneFrame(pending_))ok=false;
        if(ok&&pending_.following){const auto& q=*pending_.following;std::fprintf(stderr,"[native-blur-ordered-pair] frame=%llu primary=%x following=12d76c slot=151 root=%x first=%08x,%08x second=%08x,%08x start=%x,%x direct=%u,%u\n",(unsigned long long)f,primaryRa_,q.provenance.otRoot,pending_.input.rgbaFirst,pending_.input.rgbaSecond,q.input.rgbaFirst,q.input.rgbaSecond,nativeFeedbackStart(pending_),nativeFeedbackStart(q),unsigned(pending_.directBlur||pending_.directOverlay),unsigned(q.directBlur));}
        if(ok)output=pending_;else if(!rejectReason_)rejectReason_=0x10000u+unsigned(state_);state_=State::Idle;active_=0;owner_={};pending_={};first_.reset();return ok;
    }
    unsigned reason(){std::lock_guard lock(mutex_);return rejectReason_;}
    uint32_t caller(){std::lock_guard lock(mutex_);return callerRa_;}
};
inline NativeFieldBlurCollector nativeFieldBlurCollector;
inline std::shared_ptr<const NativeFieldBlurSceneFrame> finishNativeFieldBlurCapture(uint64_t f,bool matched,bool marker)noexcept {
    if(!nativeFieldBlurEnabled())return {};
    try{NativeFieldBlurSceneFrame out;const bool ok=nativeFieldBlurCollector.end(f,matched,out)&&validNativeFieldBlurSceneFrame(out);
        static std::tuple<bool,bool,uint32_t,uint32_t,uint32_t,unsigned,uint32_t> previous{};static bool seen=false;
        const auto reason=ok?0u:nativeFieldBlurCollector.reason();const auto caller=nativeFieldBlurCollector.caller();auto state=std::tuple{ok,out.enabled,out.input.rgbaFirst,out.input.rgbaSecond,out.input.level,reason,caller};
        if(marker||!seen||state!=previous){std::fprintf(stderr,"[native-field-blur] frame=%llu published=%u enabled=%u level=%u rgba_first=0x%08x rgba_second=0x%08x packet_qwc=%u ot_root=0x%x packet=0x%x hash=0x%llx reject_reason=%u caller=0x%x\n",(unsigned long long)f,unsigned(ok),unsigned(out.enabled),out.input.level,out.input.rgbaFirst,out.input.rgbaSecond,out.provenance.packetQwc,out.provenance.otRoot,out.provenance.packetStart,(unsigned long long)out.provenance.packetHash,reason,caller);previous=state;seen=true;}
        return ok?std::make_shared<const NativeFieldBlurSceneFrame>(out):nullptr;
    }catch(...){return {};}
}
}

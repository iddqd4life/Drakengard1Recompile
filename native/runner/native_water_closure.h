#pragma once
// Native water producer/consumer diagnostic proof. No authorization to omit GS.
#include "native_water_assets.h"
#include <algorithm>
#include <cstdint>
#include <mutex>
#include <span>
#include <thread>
namespace drakengard {
struct NativeWaterRoot {uint64_t generation{};uint32_t root{};bool operator==(const NativeWaterRoot&)const=default;};
enum class NativeWaterClosure : uint8_t { Rejected,Absent,ProducerOnly,Closed };
// Two original loader mutations, both checked against this exact asset:
// fn2A78AC@2A78F0 sets init flag+0x1c=1, calls fn2A7904; at2A7954
// relocates (textures*3+palettes) eight DMA ref address words using the
// live wZIM base, table from header+0x18. fn2A8228@2A8348/2A874C then
// changes only two texture records' TBP/CBP. No blanket masks or ignored
// bytes: each mutable word is validated, all source pixels/CLUT exact.
enum class NativeWaterSourceMode:uint8_t { Rejected,Original,Relocated,InitializedOriginal };
struct NativeWaterEntryEvidence {
    const char* reason{"not_called"};
    uint32_t ra{},gp{},object{},cursor{},tbp{},wrapper{},data{},mismatch{UINT32_MAX};
    uint32_t initFlag{},expectedWord{},liveWord{};bool metadataWordValid{};
    uint64_t tex0[2]{};
    NativeWaterSourceMode sourceMode{NativeWaterSourceMode::Rejected};
};
inline uint64_t nativeWaterSourceQword(std::span<const uint8_t> v,size_t at) noexcept {
    return uint64_t(native_terrain::read32(v,at))|(uint64_t(native_terrain::read32(v,at+4))<<32);
}
inline NativeWaterSourceMode nativeWaterLiveSourceIdentity(std::span<const uint8_t> live,
    std::span<const uint8_t> original,NativeWaterEntryEvidence& e,uint32_t liveBase=0) noexcept {
    e.mismatch=UINT32_MAX;e.sourceMode=NativeWaterSourceMode::Rejected;e.metadataWordValid=false;
    if(live.size()!=nativeWaterZimSize||original.size()!=nativeWaterZimSize)return e.sourceMode;
    const auto mismatch=[&](size_t offset,uint32_t expected){e.mismatch=uint32_t(offset);e.expectedWord=expected;
        // Metadata diagnostics only. Never log any source pixel/CLUT bytes.
        if(offset<0x140&&!(offset&3)){e.liveWord=native_terrain::read32(live,offset);e.metadataWordValid=true;}
        return e.sourceMode;};
    constexpr std::array<size_t,2> offsets{56,96};
    constexpr std::array<uint64_t,2> relocated{0x20057c059930ab60ull,0x20057c859930aba0ull};
    constexpr std::array<uint32_t,8> refs{0x140,0x22c0,0x1200,0x2780,0x140,0x1200,0x22c0,0x2780};
    // Exact data layout already revision-pinned by the caller. Check again
    // here before doing semantic pointer arithmetic.
    if(native_terrain::read32(original,0x1c)!=0||native_terrain::read32(original,8)!=2||
       native_terrain::read32(original,12)!=2||native_terrain::read32(original,0x18)!=0xc0)return e.sourceMode;
    e.initFlag=native_terrain::read32(live,0x1c);
    if(e.initFlag>1)return mismatch(0x1c,1);
    const bool initialized=e.initFlag==1;
    if(initialized&&(!liveBase||(liveBase&15)||liveBase>0x2000000u-nativeWaterZimSize))return mismatch(0x1c,0);
    for(size_t i=0;i<8;++i){const size_t at=0xc4+i*16;
        if(native_terrain::read32(original,at)!=refs[i])return e.sourceMode;
        const uint32_t expect=refs[i]+(initialized?liveBase:0);
        if(native_terrain::read32(live,at)!=expect)return mismatch(at,expect);
    }
    bool originals=true,relocations=true;
    for(size_t i=0;i<2;++i){e.tex0[i]=nativeWaterSourceQword(live,offsets[i]);
        originals&=e.tex0[i]==nativeWaterSourceQword(original,offsets[i]);relocations&=e.tex0[i]==relocated[i];}
    for(size_t i=0;i<live.size();++i){
        if(i==0x1c){i+=3;continue;}
        if(i==offsets[0]||i==offsets[1]){i+=7;continue;}
        if(i>=0xc4&&i<=0x134&&(i-0xc4)%16==0){i+=3;continue;}
        if(live[i]!=original[i]){e.mismatch=uint32_t(i);if(i<0x140){const size_t word=i&~size_t(3);e.expectedWord=native_terrain::read32(original,word);e.liveWord=native_terrain::read32(live,word);e.metadataWordValid=true;}return e.sourceMode;}
    }
    if(originals)e.sourceMode=initialized?NativeWaterSourceMode::InitializedOriginal:NativeWaterSourceMode::Original;
    else if(initialized&&relocations)e.sourceMode=NativeWaterSourceMode::Relocated;
    else {e.mismatch=uint32_t(offsets[0]);if(e.tex0[0]==nativeWaterSourceQword(original,offsets[0])||(initialized&&e.tex0[0]==relocated[0]))e.mismatch=uint32_t(offsets[1]);}
    return e.sourceMode;
}
struct NativeWaterClosureReceipt {
    NativeWaterClosure status{NativeWaterClosure::Rejected};
    uint64_t frame{},assetDigest{};
    NativeWaterRoot root{};
    native_terrain::WaterAnimation animation{};
    uint32_t consumers{};
    // These are diagnostic source-chain boundaries, never graphics inputs.
    uint32_t packetBegin{},packetEnd{},slotBegin{},slotTail{};
    bool samplerVerified{}; // inherited TEX1 intentionally unknown
    NativeWaterEntryEvidence entry;
};
class NativeWaterClosureCollector {
    std::mutex mutex_;
    uint64_t active_{},lastStarted_{};NativeWaterRoot root_{};
    std::thread::id owner_{};bool bad_{},entered_{},returned_{},committed_{};
    uint32_t start_{},end_{},slotStart_{},slotTail_{},consumers_{};
    native_terrain::WaterAnimation animation_{};NativeWaterEntryEvidence entry_{};
    static bool fits(std::span<const uint8_t> ram,uint32_t a,size_t n) noexcept{return a<=ram.size()&&n<=ram.size()-a;}
    static uint32_t get(std::span<const uint8_t> ram,uint32_t a) noexcept{return native_terrain::read32(ram,a);}
    bool matches(uint64_t f,NativeWaterRoot r) const noexcept{return active_&&f==active_&&r==root_;}
    bool allowed(uint64_t f,NativeWaterRoot r) noexcept {
        if(!matches(f,r))return false; // stale root cannot invalidate newer transaction
        if(std::this_thread::get_id()!=owner_){bad_=true;return false;}
        return !bad_;
    }
    bool fail() noexcept{bad_=true;return false;}
    bool failEntry(const char* reason)noexcept{entry_.reason=reason;return fail();}
public:
    bool begin(uint64_t f,NativeWaterRoot r) {
        std::lock_guard lock(mutex_);
        if(active_||!f||f<=lastStarted_||!r.generation||!r.root||(r.root&15u))return false;
        active_=lastStarted_=f;root_=r;owner_=std::this_thread::get_id();bad_=entered_=returned_=committed_=false;
        start_=end_=slotStart_=slotTail_=consumers_=0;animation_={};entry_={};return true;
    }
    // fn22B5A4 ENTRY (only true entry, not lifted continuation). Caller
    // fn2519F8@252128 RA252130, this=global466cb0, dynamic base2760.
    // GP-219c points to wrapper; wrapper+0 is relative-offset raw wZIM.
    // Verify actual RAM bytes against the already revision-pinned local asset.
    bool producerEntry(uint64_t f,NativeWaterRoot r,std::span<const uint8_t> ram,
        uint32_t ra,uint32_t gp,uint32_t object,uint32_t packetBegin,uint32_t tbp,
        const NativeWaterAsset& source) {
        std::lock_guard lock(mutex_);if(!allowed(f,r))return false;
        entry_.ra=ra;entry_.gp=gp;entry_.object=object;entry_.cursor=packetBegin;entry_.tbp=tbp;
        if(entered_)return failEntry("duplicate_entry");
        if(ra!=0x252130)return failEntry("caller_ra");
        if(gp!=0x572c70)return failEntry("global_pointer");
        if(object!=0x466cb0)return failEntry("water_object");
        if(tbp!=0x2760)return failEntry("dynamic_target");
        if(!packetBegin||(packetBegin&15)||!fits(ram,packetBegin,16))return failEntry("packet_cursor");
        if(source.zim.size()!=nativeWaterZimSize||nativeWaterDigest(source.zim)!=nativeWaterZimDigest)return failEntry("local_source_revision");
        if(!fits(ram,0x4f9250,4)||get(ram,0x4f9250)!=r.root)return failEntry("live_root");
        if(!fits(ram,0x570ad4,4))return failEntry("wrapper_global_bounds");
        const auto wrapper=get(ram,0x570ad4);entry_.wrapper=wrapper;
        if(!wrapper||(wrapper&3)||!fits(ram,wrapper,4))return failEntry("wrapper_pointer");
        const auto data=get(ram,wrapper);entry_.data=data;
        if(!data||(data&3)||!fits(ram,data,source.zim.size()))return failEntry("source_pointer");
        const auto live=ram.subspan(data,source.zim.size());
        if(nativeWaterLiveSourceIdentity(live,source.zim,entry_,data)==NativeWaterSourceMode::Rejected)return failEntry("source_identity");
        if(!native_terrain::waterAnimationFromRam(ram,animation_))return failEntry("animation_object_or_callback");
        entered_=true;start_=packetBegin;entry_.reason="ok";return true;
    }
    // fn22B5A4@22B6E8 immediately before actual JR return: V0 returned
    // packet cursor, RA already restored. No packet bytes read or retained.
    bool producerReturn(uint64_t f,NativeWaterRoot r,std::span<const uint8_t> ram,uint32_t ra,uint32_t packetEnd){
        std::lock_guard lock(mutex_);if(!allowed(f,r))return false;
        if(!entered_||returned_||ra!=0x252130||packetEnd<=start_||(packetEnd&15)||!fits(ram,packetEnd,16))return fail();
        returned_=true;end_=packetEnd;return true;
    }
    // fn24E14C@24E204 after slot5 tail store at24E200 (only pass=1).
    // live v0=4f926c, s4=new tail. RAM[4f9254] initial setup packet start.
    // This verifies the completed producer lives inside the actual queued
    // slot5 setup range; actual ordered original raster observation remains
    // a separate development-only proof, not a native rendering input.
    bool commitSlot5(uint64_t f,NativeWaterRoot r,std::span<const uint8_t> ram,uint32_t pass,uint32_t tailPointer,uint32_t tail){
        std::lock_guard lock(mutex_);if(!allowed(f,r))return false;
        if(!entered_)return true; // ordinary pass1 setup with no water callback
        if(!returned_||committed_||pass!=1||tailPointer!=0x4f926c||!fits(ram,0x4f9250,8)||get(ram,0x4f9250)!=r.root||
           !fits(ram,tailPointer,4)||get(ram,tailPointer)!=tail||tail<end_||(tail&15)||!fits(ram,tail,16))return fail();
        const auto b=get(ram,0x4f9254);if(!b||(b&15)||b>start_||!fits(ram,b,16))return fail();
        committed_=true;slotStart_=b;slotTail_=tail;return true;
    }
    // Call only for the existing verified KVM reserved WaterPair::Original
    // selection; original semantic resource validation remains in the bridge.
    bool consume(uint64_t f,NativeWaterRoot r,uint32_t slot,bool exactPair,const native_terrain::WaterAnimation& animation){
        std::lock_guard lock(mutex_);if(!allowed(f,r))return false;
        if(!committed_||slot!=5||!exactPair||animation.uv!=animation_.uv||consumers_==4096)return fail();
        ++consumers_;return true;
    }
    NativeWaterClosureReceipt finish(uint64_t f,NativeWaterRoot r,size_t expected,bool coherent){
        std::lock_guard lock(mutex_);NativeWaterClosureReceipt out;
        if(!matches(f,r))return out;
        const bool ok=allowed(f,r)&&coherent&&consumers_==expected;
        out.frame=f;out.root=r;out.animation=animation_;out.consumers=consumers_;out.entry=entry_;
        if(ok&&!entered_&&!returned_&&!committed_&&!expected)out.status=NativeWaterClosure::Absent;
        else if(ok&&entered_&&returned_&&committed_){out.status=expected?NativeWaterClosure::Closed:NativeWaterClosure::ProducerOnly;out.assetDigest=nativeWaterZimDigest;
            out.packetBegin=start_;out.packetEnd=end_;out.slotBegin=slotStart_;out.slotTail=slotTail_;}
        active_=0;return out;
    }
};
} // namespace drakengard



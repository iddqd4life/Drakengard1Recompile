#pragma once
// Opt-in diagnostics only. No state mutation, no producer bypass. One serialized VU1 owner.
#include <array>
#include <bit>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <tuple>
#include <type_traits>
namespace drakengard {
inline bool vuProducerEnabled() noexcept { static const bool e=[] { auto p=std::getenv("DRAKENGARD_VU1_PRODUCER_PROFILE"); return p&&std::strcmp(p,"1")==0; }(); return e; }
inline uint64_t vuProducerHash(const uint8_t* b,size_t n) noexcept { uint64_t h=14695981039346656037ull; for(size_t i=0;i<n;++i){h^=b[i];h*=1099511628211ull;} return h; }
struct VuProducerCommand { uint64_t streamHash{}; uint32_t streamBytes{},offset{},word{}; bool known{}; };
inline thread_local VuProducerCommand vuProducerCommand{};
struct VuProducerPacketScope {
    VuProducerCommand previous{}; bool enabled{};
    VuProducerPacketScope(const uint8_t* data,uint32_t bytes) noexcept : enabled(vuProducerEnabled()) {
        if(enabled){previous=vuProducerCommand;vuProducerCommand={data?vuProducerHash(data,bytes):0,bytes,0,0,data!=nullptr&&bytes!=0};}
    }
    ~VuProducerPacketScope(){if(enabled)vuProducerCommand=previous;}
};
struct VuProducerCommandScope {
    VuProducerCommand previous{};bool enabled{};
    VuProducerCommandScope(uint32_t offset,uint32_t word) noexcept : enabled(vuProducerEnabled()) {
        if(enabled){previous=vuProducerCommand;vuProducerCommand.offset=offset;vuProducerCommand.word=word;vuProducerCommand.known &= offset<=vuProducerCommand.streamBytes && vuProducerCommand.streamBytes-offset>=4;}
    }
    ~VuProducerCommandScope(){if(enabled)vuProducerCommand=previous;}
};
struct VuProducerPacketCounts { uint64_t packets{},bytes{}; };
inline thread_local VuProducerPacketCounts* vuProducerActiveKick{};
inline void vuProducerObserveKick(uint32_t bytes) noexcept { if(auto* p=vuProducerActiveKick){++p->packets;p->bytes+=bytes;} }
// Revision-specific *diagnostic* fingerprint, not byte equality or provenance.
// Generated from actual PAL boot ELF, complete concatenated MPG ranges.
inline uint32_t vuProducerTerrainCandidate(const uint8_t* code) noexcept {
    // Distinct common programs selected by fn251028 according to descriptor type bit.
    // Static ELF MPG ranges, not runtime ownership proof; the paired 553400+559c00
    // bytes were also directly compared against actual selected V1VD records.
    struct Known{uint32_t pairCount,elfTag;uint64_t fnv;};
    const auto match=[&](const auto& known) noexcept {
        uint32_t found=0;for(auto k:known)if(vuProducerHash(code+512*8,k.pairCount*8)==k.fnv){if(found)return 0u;found=k.elfTag;}return found;
    };
    if(vuProducerHash(code,136*8)==0x513b4d4a44be8c92ull){
        constexpr Known known[]={{288,0x550c00,0xd471c9213bdf2ed5ull},{310,0x551600,0x52d1b7cb028267a1ull},
                                 {95,0x552d00,0xe6f1757075669554ull}};
        return match(known);
    }
    if(vuProducerHash(code,66*8)==0x99228f53a6abe507ull){
        // Type100 only: fn253148 common base + fn253a80 exact overlay range.
        constexpr Known known[]={{85,0x553100,0x1e84471d383ca21aull}};
        return match(known);
    }
    if(vuProducerHash(code,453*8)==0xec902e4c7cd085acull){
        // Type400 and type20000 share this late base; no inference from the
        // common 0x740 completion PC alone. Confirm exact overlay range too.
        constexpr Known known[]={{237,0x557a00,0xfebdb0233bdc9e7eull},{268,0x558200,0x9ab7bf4344a56c4cull},
                                 {106,0x559800,0xc2ef1d5a6d6dfdcaull},{112,0x559c00,0x1de6fd17b2406bb2ull}};
        return match(known);
    }
    return 0;
}
struct VuProducerProfile {
    using Clock=std::chrono::steady_clock;
    using Key=std::tuple<uint64_t,uint32_t,bool>;
    struct Bin{uint64_t firstGeneration{},lastGeneration{},runs{},ns{},cycles{},packets{},bytes{},sampled{},changedQwords{},changedRegs{},stoppedD{},stoppedT{},branchPending{},ebit{};uint32_t terrainCandidate{};};
    std::map<Key,Bin> bins;
    uint64_t generation{},codeHash{},sampleRows{},dropped{}; uint32_t terrainCandidate{}; bool haveCode{};
    std::array<uint8_t,16384> code{};
    Clock::time_point last=Clock::now();
    uint64_t identify(uint64_t g,const uint8_t* p) noexcept{
        if(!p)return 0;
        if(!haveCode||g!=generation){std::memcpy(code.data(),p,code.size());generation=g;codeHash=vuProducerHash(code.data(),code.size());terrainCandidate=vuProducerTerrainCandidate(code.data());haveCode=true;}
        return codeHash;
    }
    void print() noexcept{
        for(const auto& [key,v]:bins){auto [hash,pc,resume]=key;
            std::fprintf(stderr,"[vu-producer-profile] generation_first=%llu generation_last=%llu code_fnv=%016llx entry=%x resume=%u terrain_candidate=%x runs=%llu ns=%llu cycles=%llu packets=%llu bytes=%llu sampled=%llu changed_qwords=%llu changed_regs=%llu stopped_d=%llu stopped_t=%llu branch_pending=%llu ebit=%llu\n",
                (unsigned long long)v.firstGeneration,(unsigned long long)v.lastGeneration,(unsigned long long)hash,pc,unsigned(resume),v.terrainCandidate,(unsigned long long)v.runs,(unsigned long long)v.ns,(unsigned long long)v.cycles,(unsigned long long)v.packets,(unsigned long long)v.bytes,(unsigned long long)v.sampled,(unsigned long long)v.changedQwords,(unsigned long long)v.changedRegs,(unsigned long long)v.stoppedD,(unsigned long long)v.stoppedT,(unsigned long long)v.branchPending,(unsigned long long)v.ebit);}
        std::fprintf(stderr,"[vu-producer-summary] bins=%zu dropped=%llu provenance=packet_offset_only ot_known=0 descriptor_known=0\n",bins.size(),(unsigned long long)dropped);
        bins.clear();last=Clock::now();
    }
};
// LLVM-MinGW thin-LTO static archives can discard the initializer of an
// external inline TLS object. A local TLS pointer has constant initialization;
// allocate only for the opted-in, serialized owner and keep no destructor ABI.
inline VuProducerProfile& vuProducerProfileForThread() {
    static thread_local VuProducerProfile* profile=nullptr;
    if(!profile)profile=new VuProducerProfile;
    return *profile;
}
template<class State> uint64_t vuProducerChangedRegs(const State& a,const State& b) noexcept{
    uint64_t n=0;for(size_t i=0;i<32;++i)n+=std::memcmp(a.vf[i],b.vf[i],16)!=0;
    for(size_t i=0;i<16;++i)n+=a.vi[i]!=b.vi[i];
    n+=std::memcmp(a.acc,b.acc,16)!=0;
    n+=std::bit_cast<uint32_t>(a.q)!=std::bit_cast<uint32_t>(b.q);n+=std::bit_cast<uint32_t>(a.p)!=std::bit_cast<uint32_t>(b.p);n+=std::bit_cast<uint32_t>(a.i)!=std::bit_cast<uint32_t>(b.i);
    n+=a.r!=b.r;n+=a.mac!=b.mac;n+=a.clip!=b.clip;n+=a.status!=b.status;
    return n;
}
// Inside the serialized VIF/execute thread. Disable MTVU for this diagnostic: thread-local command origin otherwise cannot follow the separate worker.
template<class Vu,class Memory,class Body> void vuProducerRun(Vu& vu,Memory& memory,bool resume,uint32_t startPC,uint32_t top,uint32_t itop,Body&& body){
    if(!vuProducerEnabled()){body();return;}
    auto& p=vuProducerProfileForThread();uint64_t gen=memory.getVU1CodeGeneration();uint64_t hash=p.identify(gen,memory.getVU1Code());
    const uint32_t entry=resume?vu.state().pc:startPC;
    const auto key=VuProducerProfile::Key{hash,entry,resume};
    // Timing measurement excludes input copies and comparison. Full memory differential only once per 128 executions in each bin.
    if(!p.bins.contains(key)&&p.bins.size()>=2048){++p.dropped;body();return;}
    auto& bin=p.bins[key];if(!bin.runs)bin.firstGeneration=gen;bin.lastGeneration=gen;bin.terrainCandidate=p.terrainCandidate;auto before=vu.state();const auto cycle=before.cycles;
    const bool sample=(bin.runs%128)==0&&memory.getVU1Data()!=nullptr;std::array<uint8_t,16384> data;
    if(sample)std::memcpy(data.data(),memory.getVU1Data(),data.size());
    VuProducerPacketCounts counts;struct Scope{VuProducerPacketCounts* old;~Scope(){vuProducerActiveKick=old;}} scope{vuProducerActiveKick};vuProducerActiveKick=&counts;
    const auto t=VuProducerProfile::Clock::now();body();const auto end=VuProducerProfile::Clock::now();
    const auto& after=vu.state();++bin.runs;bin.ns+=std::chrono::duration_cast<std::chrono::nanoseconds>(end-t).count();if(after.cycles>=cycle)bin.cycles+=after.cycles-cycle;
    bin.packets+=counts.packets;bin.bytes+=counts.bytes;bin.stoppedD+=after.stoppedByD;bin.stoppedT+=after.stoppedByT;bin.branchPending+=after.branchPending;bin.ebit+=after.ebit;
    if(sample){++bin.sampled;bin.changedRegs+=vuProducerChangedRegs(before,after);for(size_t i=0;i<data.size();i+=16)bin.changedQwords+=std::memcmp(data.data()+i,memory.getVU1Data()+i,16)!=0;
        if(p.sampleRows++<2048)std::fprintf(stderr,"[vu-producer-sample] generation=%llu code_fnv=%016llx entry=%x resume=%u top=%x itop=%x packet_fnv=%016llx packet_bytes=%u command_offset=%u command=%08x packet_known=%u ot_known=0 descriptor_known=0 postpc=%x postmac=%x postclip=%x poststatus=%x stopped_d=%u stopped_t=%u\n",(unsigned long long)gen,(unsigned long long)hash,entry,unsigned(resume),top,itop,(unsigned long long)vuProducerCommand.streamHash,vuProducerCommand.streamBytes,vuProducerCommand.offset,vuProducerCommand.word,unsigned(vuProducerCommand.known),after.pc,after.mac,after.clip,after.status,unsigned(after.stoppedByD),unsigned(after.stoppedByT));
    }
    if(end-p.last>=std::chrono::seconds(2))p.print();
}
} // namespace drakengard


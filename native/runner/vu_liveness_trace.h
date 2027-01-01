#pragma once
// Private diagnostics. Serialized VU1/VIF1/EE owner only; never authorize omission.
#include "vu_producer_profile.h"
#include "vu1_record_code_filter.h"
#include "type400_tail_context.h"
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
namespace drakengard {
#pragma pack(push,1)
struct VuLiveState {
    uint32_t vf[32][4],vi[16],acc[4],q,p,i,r,pc,mac,clip,status;
    uint64_t cycles;
    uint32_t flags,top,itop,branchTarget,branchDelay;
};
struct VuLiveRun {uint64_t id,generation,codeHash,cycles;uint32_t entry,top,itop,resume;};
struct VuLivePair {
    uint64_t id,cycle;
    uint32_t pc,lower,upper;
    uint8_t vfRead[32],vfWrite[32];
    uint16_t viRead,viWrite;
    uint8_t accRead,accWrite;
    uint16_t scalarRead,scalarIssueWrite;
    uint16_t qword;
    uint8_t memRead,memWrite,uncertain;
};
struct VuLiveMemory {uint64_t id,cycle;uint32_t address,bytes;uint8_t readMask,writeMask,kind,uncertain;};
#pragma pack(pop)
static_assert(sizeof(VuLivePair)==107);
// bit constants: Q,P,I,R,MAC,STATUS,CLIP,TOP,ITOP; delayed scalar writes are ISSUE only, not committed/dead.
enum : uint16_t { LiveQ=1,LiveP=2,LiveI=4,LiveR=8,LiveMAC=16,LiveSTATUS=32,LiveCLIP=64,LiveTOP=128,LiveITOP=256 };
enum : uint8_t {LiveKick=1,LiveVif=2,LiveEeRead=3,LiveEeWrite=4,LiveDmaAttempt=5,LiveVifUnknown=6,LiveCodeUpload=7};
struct VuLiveTrace {
    using Clock=std::chrono::steady_clock;
    FILE* file{};bool inRun{},finished{},failed{};uint64_t run{},bytes{},events{},triggerHash{};uint32_t limit=64,triggerPc=0x1000;double startAt{};bool triggerFiltered{};Vu1RecordCodeFilter triggerFilter;Clock::time_point started=Clock::now();
    static constexpr uint64_t MaxBytes=64ull*1024*1024;
    bool active()const noexcept{return file&&!finished&&!failed;}
    void close(bool complete)noexcept {if(!file)return;uint64_t tail[3]={run,events,uint64_t(complete&&!failed)};uint32_t h[2]={6,sizeof(tail)};if(bytes+sizeof(h)+sizeof(tail)<=MaxBytes){std::fwrite(h,1,sizeof(h),file);std::fwrite(tail,1,sizeof(tail),file);}std::fclose(file);file=nullptr;finished=true;std::fprintf(stderr,"[vu-liveness] complete=%u runs=%llu events=%llu bytes=%llu\n",unsigned(complete&&!failed),(unsigned long long)run,(unsigned long long)events,(unsigned long long)bytes);}
    ~VuLiveTrace(){close(false);}
    void write(uint32_t type,const void* ptr,uint32_t size)noexcept {if(!active())return;if(bytes+8+size+32>MaxBytes){failed=true;close(false);return;}uint32_t h[2]={type,size};if(std::fwrite(h,1,8,file)!=8||std::fwrite(ptr,1,size,file)!=size){failed=true;close(false);return;}bytes+=8+size;++events;}
    static bool enabled()noexcept{static bool e=[] {auto p=std::getenv("DRAKENGARD_VU1_LIVENESS_TRACE");return p&&*p;}();return e;}
    VuLiveTrace(){if(!enabled())return;if(auto p=std::getenv("DRAKENGARD_VU1_LIVENESS_COUNT")){char* e=nullptr;auto n=std::strtoul(p,&e,10);if(!e||*e||n<1||n>128)failed=true;else limit=uint32_t(n);}if(auto p=std::getenv("DRAKENGARD_VU1_LIVENESS_AT")){char* e=nullptr;startAt=std::strtod(p,&e);if(!e||*e||startAt<0)failed=true;}if(auto p=std::getenv("DRAKENGARD_VU1_LIVENESS_TRIGGER_HASH")){if(!triggerFilter.configure(p))failed=true;else {triggerFiltered=true;triggerHash=triggerFilter.target();}}}
    template<class S> static VuLiveState state(const S& s)noexcept{
        VuLiveState a{};std::memcpy(a.vf,s.vf,sizeof(a.vf));std::memcpy(a.vi,s.vi,sizeof(a.vi));std::memcpy(a.acc,s.acc,sizeof(a.acc));a.q=std::bit_cast<uint32_t>(s.q);a.p=std::bit_cast<uint32_t>(s.p);a.i=std::bit_cast<uint32_t>(s.i);a.r=s.r;a.pc=s.pc;a.mac=s.mac;a.clip=s.clip;a.status=s.status;a.cycles=s.cycles;a.flags=(s.ebit?1u:0)|(s.haltAfterDelaySlot?2u:0)|(s.dBitEnabled?4u:0)|(s.tBitEnabled?8u:0)|(s.stoppedByD?16u:0)|(s.stoppedByT?32u:0)|(s.branchPending?64u:0);a.top=s.top;a.itop=s.itop;a.branchTarget=s.branchTarget;a.branchDelay=s.branchDelay;return a;}
    template<class S> bool begin(const S& s,const uint8_t* code,const uint8_t* data,uint64_t generation,uint32_t entry,uint32_t top,uint32_t itop,bool resume)noexcept {
        if(!enabled()||failed||finished||!code||!data||inRun)return false;
        if(!active()){
            if(type400TailEnabled()&&!type400TailArm())return false;
            if(std::chrono::duration<double>(Clock::now()-started).count()<startAt)return false;
            if(triggerFiltered&&(resume||entry!=triggerPc||!triggerFilter.accepts(generation,code)))return false;
            file=std::fopen(std::getenv("DRAKENGARD_VU1_LIVENESS_TRACE"),"wbx");if(!file){failed=true;return false;}const char magic[8]={'D','1','V','U','L','I','V','1'};if(std::fwrite(magic,1,8,file)!=8){failed=true;close(false);return false;}bytes=8;
        }
        inRun=true;++run;VuLiveRun h{run,generation,vuProducerHash(code,16384),s.cycles,entry,top,itop,unsigned(resume)};if(type400TailEnabled()){const auto&t=type400TailContext;std::fprintf(stderr,"[native-type400-domain-tail] archived run=%llu frame=%llu root_gen=%llu queue=%llu known=%u resource=%llu draw=%u cluster=%u descriptor=%u pass=%u lod=%u command=%u entry=%x bank=%016llx target=%u strips=%u\n",(unsigned long long)run,(unsigned long long)t.frame,(unsigned long long)t.generation,(unsigned long long)t.queue,unsigned(t.known),(unsigned long long)t.resource,t.ordinal,t.cluster,t.descriptor,t.pass,t.lod,t.command,entry,(unsigned long long)h.codeHash,unsigned(t.target()),t.stripCount);}write(1,&h,sizeof(h));auto a=state(s);write(7,&a,sizeof(a));write(8,data,16384);write(9,code,16384);return true;
    }
    template<class S> void end(const S& s,const uint8_t* data)noexcept{if(!inRun)return;auto a=state(s);write(10,&a,sizeof(a));write(11,data,16384);inRun=false;if(run>=limit)close(true);}
    template<class Usage> static void registers(VuLivePair& e,const Usage& u,bool suppressWrite)noexcept{for(uint8_t j=0;j<u.vfReadCount&&j<u.vfRead.size();++j){auto a=u.vfRead[j];if(a.reg)e.vfRead[a.reg]|=a.lanes;}if(!suppressWrite&&u.vfWrite.reg)e.vfWrite[u.vfWrite.reg]|=u.vfWrite.lanes;e.viRead|=u.viRead;e.viWrite|=u.viWrite;e.accRead|=u.accRead;e.accWrite|=u.accWrite;if(u.waitQ)e.scalarRead|=LiveQ;if(u.waitP)e.scalarRead|=LiveP;if(u.readsClip)e.scalarRead|=LiveCLIP;if(u.writesClip)e.scalarIssueWrite|=LiveCLIP;if(u.reserved)e.uncertain=1;}
    template<class S,class D> void pair(const S& state,const D& d,uint64_t cycle)noexcept{
        if(!active()||!inRun)return;VuLivePair e{};e.id=run;e.cycle=cycle;e.pc=state.pc;e.lower=d.lower;e.upper=d.upper;e.qword=0xffff;
        registers(e,d.upperUsage,false);registers(e,d.lowerUsage,d.suppressedLowerVf!=0); // simultaneous reads precede writes, conservative on shared-register shadows
        scalar(e,d.iBit);if(!d.iBit)memory(e,state.vi);write(2,&e,sizeof(e));
    }
    static void scalar(VuLivePair& e,bool ibit)noexcept {
        const uint32_t u=e.upper&0x3f;const uint32_t op=u>=0x3c?((e.upper&3)|((e.upper>>4)&0x7c)):u;
        if(op==0x1c||op==0x20||op==0x21||op==0x24||op==0x25)e.scalarRead|=LiveQ;
        if(op==0x1e||op==0x22||op==0x23||op==0x26||op==0x27||(u<0x3c&&(op==0x1d||op==0x1f)))e.scalarRead|=LiveI;
        if(u>=0x3c&&op==0x1f)e.scalarRead|=LiveCLIP;
        // Fmac flags/sticky and delayed scalar writes are deliberately conservative.
        if((e.upper&0x7ff)!=0x2ff){e.scalarRead|=LiveSTATUS|LiveMAC;e.scalarIssueWrite|=LiveSTATUS|LiveMAC;}
        if(ibit){e.scalarIssueWrite|=LiveI;return;}
        uint32_t l=e.lower;if(l==0||l==0x8000033c)return;uint32_t hi=l>>25,fun=l&63,sp=(l&3)|((l>>4)&0x7c);
        if(hi==0x10||hi==0x12||hi==0x13||hi==0x1c)e.scalarRead|=LiveCLIP;else if(hi==0x11)e.scalarIssueWrite|=LiveCLIP;
        if(hi==0x14||hi==0x16||hi==0x17)e.scalarRead|=LiveSTATUS;else if(hi==0x15)e.scalarIssueWrite|=LiveSTATUS;
        if(hi==0x18||hi==0x1a||hi==0x1b)e.scalarRead|=LiveMAC;
        if(hi==0x40&&fun>=0x3c){if(sp>=0x38&&sp<=0x3a)e.scalarIssueWrite|=LiveQ|LiveSTATUS;else if(sp==0x3b)e.scalarRead|=LiveQ;else if(sp>=0x40&&sp<=0x43){e.scalarRead|=LiveR;e.scalarIssueWrite|=LiveR;}else if(sp==0x64)e.scalarRead|=LiveP;else if(sp==0x68)e.scalarRead|=LiveTOP;else if(sp==0x69)e.scalarRead|=LiveITOP;else if(sp>=0x70){e.scalarRead|=LiveP;e.scalarIssueWrite|=LiveP;e.uncertain=1;}}
    }
    static void memory(VuLivePair& e,const int32_t* vi)noexcept {
        const uint32_t l=e.lower;if(l==0||l==0x8000033c)return;const uint32_t hi=l>>25,fun=l&63,sp=(l&3)|((l>>4)&0x7c),is=(l>>11)&15,it=(l>>16)&15;const uint8_t mask=(l>>21)&15;const uint8_t one=mask&8?8:mask&4?4:mask&2?2:1;
        int32_t imm=int32_t(l<<21)>>21;int32_t q=0;
        if(hi==0){q=vi[is]+imm;e.memRead=mask;}else if(hi==1){q=vi[it]+imm;e.memWrite=mask;}else if(hi==4){q=vi[is]+imm;e.memRead=one;}else if(hi==5){q=vi[is]+imm;e.memWrite=mask;}
        else if(hi==0x40&&fun>=0x3c){switch(sp){case 0x34:q=vi[is];e.memRead=mask;break;case 0x35:q=vi[it];e.memWrite=mask;break;case 0x36:q=vi[is]-(is!=0);e.memRead=mask;break;case 0x37:q=vi[it]-(it!=0);e.memWrite=mask;break;case 0x3e:q=vi[is];e.memRead=one;break;case 0x3f:q=vi[is];e.memWrite=mask;break;default:break;}}
        if(e.memRead||e.memWrite)e.qword=uint16_t(uint32_t(q)&1023u);
    }
    void access(uint8_t kind,uint32_t address,uint32_t bytes,uint8_t read,uint8_t writeMask,uint64_t cycle=0,bool unknown=false)noexcept {if(!active())return;VuLiveMemory e{run,cycle,address,bytes,read,writeMask,kind,uint8_t(unknown)};write(3,&e,sizeof(e));}
};
inline VuLiveTrace& vuLiveTrace(){static VuLiveTrace trace;return trace;}
inline bool vuLiveEnabled()noexcept{return VuLiveTrace::enabled();}
template<class Vu,class Mem,class Body> void vuLiveRun(Vu& vu,Mem& memory,bool resume,uint32_t pc,uint32_t top,uint32_t itop,Body&& body){if(!vuLiveEnabled()){body();return;}auto& trace=vuLiveTrace();bool active=trace.begin(vu.state(),memory.getVU1Code(),memory.getVU1Data(),memory.getVU1CodeGeneration(),resume?vu.state().pc:pc,top,itop,resume);body();if(active)trace.end(vu.state(),memory.getVU1Data());}
}


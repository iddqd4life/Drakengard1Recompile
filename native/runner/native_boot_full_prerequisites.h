#pragma once
// Read-only boot no-draw transport prerequisite witness. This verifies authored
// structural bytes; no packet replay, source credit, synthetic IRQ or omission.
#include "native_display_transaction_completion.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include <optional>
#include <cstdint>
namespace drakengard {
inline bool nativeBootFullWitnessEnabled()noexcept{static const bool on=[](){const auto* p=std::getenv("DRAKENGARD_NATIVE_BOOT_FULL_WITNESS");return p&&p[0]=='1'&&!p[1];}();return on;}
inline constexpr uint32_t NativeBootWitnessBaseBytes=164u*16u,NativeBootWitnessBytes=NativeBootWitnessBaseBytes+0x40u;
inline uint32_t nativeBootWitnessU32(std::span<const uint8_t> b,uint32_t a)noexcept{uint32_t v{};if(a<=b.size()&&b.size()-a>=4)std::memcpy(&v,b.data()+a,4);return v;}
inline uint64_t nativeBootWitnessU64(std::span<const uint8_t> b,uint32_t a)noexcept{uint64_t v{};if(a<=b.size()&&b.size()-a>=8)std::memcpy(&v,b.data()+a,8);return v;}
struct NativeBootPhysicalWitness{uint32_t root{},cursor{},badAddress{},badLo{},badHi{};uint64_t badUpper{};const char* reason{};std::array<uint8_t,NativeBootWitnessBytes> bytes{};explicit operator bool()const noexcept{return root&&cursor&&!reason;}};
inline NativeBootPhysicalWitness nativeBootInspectPhysical(std::span<const uint8_t> b,uint32_t root)noexcept{
 NativeBootPhysicalWitness w{};w.root=root;auto bad=[&](uint32_t a,const char* s){w.badAddress=a;w.badLo=nativeBootWitnessU32(b,a);w.badHi=a<=0xfffffff0u?nativeBootWitnessU32(b,a+4u):0;w.badUpper=a<=0xfffffff0u?nativeBootWitnessU64(b,a+8u):0;w.reason=s;return w;};
 if(b.size()!=0x2000000u||root<0x10000u||(root&15u)||root>0x2000000u-NativeBootWitnessBytes)return bad(root,"bank");
 const uint32_t start=root+NativeBootWitnessBaseBytes,tail=start+0x30u;w.cursor=start+0x40u;
 auto word=[&](uint32_t a){return nativeBootWitnessU32(b,a);};auto quadHi=[&](uint32_t a){return nativeBootWitnessU64(b,a+8u);};auto end=[&](uint32_t a,uint32_t cursor){return (word(a)&~0x03ff0000u)==0x70000000u&&word(a+4u)==cursor&&!quadHi(a);};
 // Actual source fn2A7634 emits NEXT0 tags with exact next slot and zero upper
 // words. The terminal END0 preserves ONLY allocator bits16..25 (1273 source
 // proof documents these non-QWC bits), writes cursor and zero upper words.
 for(const auto& r:nativeDisplayRanges){for(uint32_t slot=r.first;slot<=r.last;++slot){const uint32_t a=root+slot*16u;const bool last=slot==r.last&&slot!=11u;const uint32_t next=slot==11u?start:a+16u;
   if(last?!end(a,r.first<10u?start:w.cursor):!(word(a)==0x20000000u&&word(a+4u)==next&&!quadHi(a)))return bad(a,last?"range-end":"range-next");}}
 // FINISH construction 127230..1273e8: CNT2 + VIF DIRECT2, one packed A+D
 // GIF loop, register FINISH=0x61. Its DATA word and CNT ADDR are explicitly
 // ignored by their source semantics; all other reachable words exact.
 if((word(start)&~0x03ff0000u)!=0x10000002u||word(start+8u)||word(start+12u)!=0x50000002u||nativeBootWitnessU64(b,start+16u)!=0x1000000000008001ull||nativeBootWitnessU64(b,start+24u)!=0xeull||nativeBootWitnessU64(b,start+40u)!=0x61ull)return bad(start,"finish-payload");
 if(!end(tail,w.cursor))return bad(tail,"finish-end");
 std::memcpy(w.bytes.data(),b.data()+root,w.bytes.size());return w;
}
inline constexpr uint64_t NativeBootGsIrqTag=0x4753495200000000ull;
struct NativeBootGsWitness{bool executor{},knownLine{},pendingLine{};uint32_t previousAsserted{},enabled{},registered{},foreign{},pending{},active{},id{},handler{},argument{},gp{},count{};};
// Function pointer and opaque scheduler owner live only on the actual executor.
// A non-capturing lambda inside EeScheduler::run reads the actual private
// registration and every pending/active invocation; no scheduler header edit.
struct NativeBootGsWitnessBinding{void* owner{};NativeBootGsWitness(*probe)(void*,uint32_t,uint32_t)noexcept{};bool knownLine{},pendingLine{};uint32_t previousAsserted{};};
inline NativeBootGsWitnessBinding& nativeBootGsWitnessBinding()noexcept{static thread_local NativeBootGsWitnessBinding b;return b;}
inline void nativeBootGsWitnessLine(uint32_t previous,bool pending)noexcept{if(!nativeBootFullWitnessEnabled())return;auto& b=nativeBootGsWitnessBinding();b.knownLine=true;b.previousAsserted=previous;b.pendingLine=pending;}
inline NativeBootGsWitness nativeBootGsWitnessSnapshot(void* owner,uint32_t gp,uint32_t id)noexcept{const auto& b=nativeBootGsWitnessBinding();if(!b.owner||owner!=b.owner||!b.probe)return {};auto q=b.probe(owner,gp,id);q.knownLine=b.knownLine;q.pendingLine=b.pendingLine;q.previousAsserted=b.previousAsserted;return q;}
struct NativeBootGsRegistration{uint32_t object{},id{};};
inline NativeBootGsRegistration& nativeBootGsRegistration()noexcept{static thread_local NativeBootGsRegistration r;return r;}
inline void nativeBootFullRegister(uint32_t pc,uint32_t object,uint32_t id)noexcept{if(!nativeBootFullWitnessEnabled())return;auto& r=nativeBootGsRegistration();if(pc==0x127568u)r={object,0};else if(pc==0x127588u&&r.object==object)r.id=id;}
// Raw current CSR state is distinct from an older undelivered GS line edge,
// pending/live handler invocation and hardware INTC latch. Do not equate any
// one of these with an idle graphics interrupt transport.
inline bool nativeBootGsWitnessStrictIdle(const NativeBootGsWitness& q,uint32_t id,uint32_t gp,uint64_t csr,uint64_t imr,uint32_t intc,bool intcKnown)noexcept{return q.executor&&q.knownLine&&!q.pendingLine&&!q.previousAsserted&&q.enabled==1&&q.registered==1&&!q.foreign&&!q.pending&&!q.active&&q.count==1&&q.id==id&&id&&q.handler==0x27f590u&&q.argument==0xau&&q.gp==gp&&!(uint32_t(csr)&~uint32_t(imr>>8)&31u)&&intcKnown&&!(intc&1u);}
// Read-only observation of direct/dynamic guest CSR, INTC_STAT and DSTAT accesses.
inline bool nativeBootGsCsrAddress(uint32_t vaddr,uint32_t width)noexcept{const uint32_t a=vaddr&0x1fffffffu;return a<0x12001008u&&uint64_t(a)+width>0x12001000u;}
inline bool nativeBootGsIntcAddress(uint32_t vaddr,uint32_t width)noexcept{const uint32_t a=vaddr&0x1fffffffu;return a<0x1000f004u&&uint64_t(a)+width>0x1000f000u;}
inline bool nativeBootDstatAddress(uint32_t vaddr,uint32_t width)noexcept{const uint32_t a=vaddr&0x1fffffffu;return a<0x1000e014u&&uint64_t(a)+width>0x1000e010u;}
inline bool nativeBootGsStatusAddress(uint32_t a,uint32_t w)noexcept{return nativeBootGsCsrAddress(a,w)||nativeBootGsIntcAddress(a,w)||nativeBootDstatAddress(a,w);}
inline void nativeBootGsStatusAccess(bool write,uint32_t pc,uint32_t ra,uint32_t address,uint32_t width,uint64_t value)noexcept{if(!nativeBootGsStatusAddress(address,width)||!nativeBootFullWitnessEnabled())return;struct Row{uint32_t pc{},ra{},address{},width{};uint64_t count{};bool write{};};static thread_local std::array<Row,128> result;static thread_local bool overflow{};for(auto& r:result){if((r.count&&r.pc==pc&&r.ra==ra&&r.address==address&&r.width==width&&r.write==write)||!r.count){if(!r.count)r={pc,ra,address,width,0,write};const auto n=++r.count;if(n<=4||n==16||n%4096==0)std::fprintf(stderr,"[boot-full-status-access] register=%s op=%s pc=%x ra=%x address=%x width=%u value=%016llx occurrence=%llu no_credit=1\n",nativeBootGsCsrAddress(address,width)?"CSR":nativeBootGsIntcAddress(address,width)?"INTC_STAT":"DSTAT",write?"write":"read",pc,ra,address,width,(unsigned long long)value,(unsigned long long)n);return;}}if(!overflow){overflow=true;std::fprintf(stderr,"[boot-full-status-access-overflow] no_credit=1\n");}}
}

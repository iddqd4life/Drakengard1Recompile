#pragma once
#include "native_empty_slot12.h"
namespace drakengard {
// This is an exact source-record validation for the one static 29DC28
// state-only block, not a graphics packet interpreter. Old source generation
// stays intact until a separate earlier producer cutover can be proven.
struct NativeActorSlot79Link {uint32_t oldTail{},start{},tail{};};
struct NativeActorSlot79Proof {NativeDisplayKey key{};uint32_t cursor{},endLo{},parents{},groups{},retained{};std::array<NativeActorSlot79Link,16> links{};bool prepared{},closed{};};
inline bool nativeActorSlot79Address(uint32_t p)noexcept{return p>=0x10000u&&!(p&15u)&&p<=0x2000000u-16;}
inline bool nativeActorSlot79Fits(std::span<const uint8_t>b,uint64_t p,size_t n)noexcept{return p<=b.size()&&n<=b.size()-size_t(p);}
// Original 29DD58/70 stores the initial cursor in SP+D0. SP+D8 is
// initially the same value (29DD78), but S3=SP+D0 (29DDFC) and 29E02C
// overwrites S3+8 with final tail. At 29E054 the source builder's four
// exact fields are start, cursor=tail+16, tail, closed=-1. D8 is not start.
inline uint32_t nativeActorSlot79BuilderStart(std::span<const uint8_t>b,uint32_t sp,uint32_t tail)noexcept{
 if(!nativeActorSlot79Fits(b,uint64_t(sp)+0xd0u,16u)||!nativeActorSlot79Address(tail)||tail>0x2000000u-16u)return 0u;
 const auto start=nativeEmpty12Read(b,sp+0xd0u);if(!nativeActorSlot79Address(start)||uint64_t(start)+0x50u!=tail||nativeEmpty12Read(b,sp+0xd4u)!=tail+16u||nativeEmpty12Read(b,sp+0xd8u)!=tail||nativeEmpty12Read(b,sp+0xdcu)!=UINT32_MAX)return 0u;return start;
}
inline uint64_t nativeActorSlot79Qword(std::span<const uint8_t>b,uint32_t p)noexcept{uint64_t q{};if(nativeActorSlot79Fits(b,p,8))std::memcpy(&q,b.data()+p,8);return q;}
inline bool nativeActorSlot79Next(std::span<const uint8_t>b,uint32_t from,uint32_t to,bool cleared)noexcept{return nativeActorSlot79Address(from)&&nativeActorSlot79Address(to)&&nativeEmpty12Read(b,from)==0x20000000u&&nativeEmpty12Read(b,from+4u)==to&&(!cleared||nativeActorSlot79Qword(b,from+8u)==0);}
inline bool nativeActorSlot79State(std::span<const uint8_t>b,const NativeActorSlot79Link& l)noexcept{
 if(!nativeActorSlot79Address(l.start)||!nativeActorSlot79Address(l.tail)||uint64_t(l.start)+0x50u!=l.tail||!nativeActorSlot79Fits(b,l.start,0x50u)||!nativeActorSlot79Next(b,l.oldTail,l.start,false))return false;
 // Exact authored 29DD4C..29E058 only: DMA CNT4, packed tag EOP/NREG1 A+D,
 // then TEX1_2, CLAMP_2, TEST_2 in fixed order; no image/primitives/FINISH.
 const auto at=l.start;return (nativeEmpty12Read(b,at)&0xfc00ffffu)==0x10000004u&&nativeEmpty12Read(b,at+8u)==0u&&nativeEmpty12Read(b,at+12u)==0x50000004u&&
 nativeActorSlot79Qword(b,at+0x10u)==0x1000000000008003ull&&nativeActorSlot79Qword(b,at+0x18u)==0xeu&&nativeActorSlot79Qword(b,at+0x20u)==0x61u&&nativeActorSlot79Qword(b,at+0x28u)==0x15u&&nativeActorSlot79Qword(b,at+0x30u)==0x40000400000ull&&nativeActorSlot79Qword(b,at+0x38u)==9u&&nativeActorSlot79Qword(b,at+0x40u)==0x5006bu&&nativeActorSlot79Qword(b,at+0x48u)==0x48u;
}
// Bounded diagnostics at the exact source proof only. Never reinterpret an
// arbitrary payload or use these values to broaden admission.
inline void nativeActorSlot79WireReject(const NativeActorSlot79Proof&p,std::span<const uint8_t>b)noexcept{
 static uint64_t n{};if(++n>8&&n%120)return;
 for(uint32_t i=0;i<p.retained&&i<p.links.size();i++){const auto& l=p.links[i];if(nativeActorSlot79State(b,l))continue;
  const auto a=l.start;if(!nativeActorSlot79Address(a)||!nativeActorSlot79Address(l.oldTail)||!nativeActorSlot79Fits(b,a,0x50u)||uint64_t(a)+0x50u!=l.tail){std::fprintf(stderr,"[native-actor-slot79-wire-reject] frame=%llu root_gen=%llu parent=%u old=%x start=%x tail=%x reason=source-extent\n",(unsigned long long)p.key.frame,(unsigned long long)p.key.generation,i,l.oldTail,a,l.tail);return;}std::fprintf(stderr,"[native-actor-slot79-wire-reject] frame=%llu root_gen=%llu parent=%u old=%x start=%x tail=%x old_tag=%08x,%08x dma=%08x,%08x,%08x,%08x gif=%016llx,%016llx tex1=%016llx,%016llx clamp=%016llx,%016llx test=%016llx,%016llx\n",(unsigned long long)p.key.frame,(unsigned long long)p.key.generation,i,l.oldTail,a,l.tail,nativeEmpty12Read(b,l.oldTail),nativeEmpty12Read(b,l.oldTail+4u),nativeEmpty12Read(b,a),nativeEmpty12Read(b,a+4u),nativeEmpty12Read(b,a+8u),nativeEmpty12Read(b,a+12u),(unsigned long long)nativeActorSlot79Qword(b,a+0x10),(unsigned long long)nativeActorSlot79Qword(b,a+0x18),(unsigned long long)nativeActorSlot79Qword(b,a+0x20),(unsigned long long)nativeActorSlot79Qword(b,a+0x28),(unsigned long long)nativeActorSlot79Qword(b,a+0x30),(unsigned long long)nativeActorSlot79Qword(b,a+0x38),(unsigned long long)nativeActorSlot79Qword(b,a+0x40),(unsigned long long)nativeActorSlot79Qword(b,a+0x48));return;
 }
 std::fprintf(stderr,"[native-actor-slot79-wire-reject] frame=%llu root_gen=%llu parent=none count=%u groups=%u root=%x\n",(unsigned long long)p.key.frame,(unsigned long long)p.key.generation,p.parents,p.groups,p.key.root);
}
inline bool nativeActorSlot79Chain(const NativeActorSlot79Proof&p,std::span<const uint8_t>b)noexcept{
 if(!p.key||b.size()!=0x2000000u||!p.parents||p.parents>p.links.size()||p.retained>p.parents||!p.groups)return false;
 uint32_t previous=p.key.root+0x80u;for(uint32_t i=0;i<p.retained;i++){const auto& l=p.links[i];if(l.oldTail!=previous||!nativeActorSlot79State(b,l))return false;previous=l.tail;}return true;
}
// If every source parent retired its own prelude, slot8 is genuinely
// untouched. Only the original structural endpoint exists; no synthetic tag.
inline uint32_t nativeActorSlot79FinalTail(const NativeActorSlot79Proof&p)noexcept{return p.retained&&p.retained<=p.links.size()?p.links[p.retained-1].tail:p.key.root+0x80u;}
inline bool nativeActorSlot79Tags(const NativeActorSlot79Proof&p,std::span<const uint8_t>b,bool close)noexcept{
 if(!nativeActorSlot79Chain(p,b)||!nativeActorSlot79Next(b,p.key.root+0x70u,p.key.root+0x80u,true)||!nativeActorSlot79Next(b,nativeActorSlot79FinalTail(p),p.key.root+0x90u,true))return false;
 const auto last=p.key.root+0x90u,lo=nativeEmpty12Read(b,last);return(close?(lo&0xfc00ffffu)==0x70000000u:lo==p.endLo)&&nativeEmpty12Read(b,last+4u)==(p.cursor&0x0fffffffu)&&nativeActorSlot79Qword(b,last+8u)==0u;
}
inline bool nativeActorSlot79Close(NativeActorSlot79Proof&p,std::span<const uint8_t>b,uint32_t object,uint32_t returnedRoot)noexcept{
 if(!p.prepared||p.closed||object!=p.key.object||returnedRoot!=p.key.root+0x70u||nativeEmpty12Read(b,0x4f9250u)!=p.key.root||nativeEmpty12Read(b,0x4f9254u)!=p.cursor||nativeEmpty12Read(b,0x4f9274u)!=p.key.root+0x70u||nativeEmpty12Read(b,0x4f9278u)!=nativeActorSlot79FinalTail(p)||nativeEmpty12Read(b,0x4f927cu)!=p.key.root+0x90u||!nativeActorSlot79Tags(p,b,true))return false;
 p.endLo=nativeEmpty12Read(b,p.key.root+0x90u);p.closed=true;return true;
}
inline bool nativeActorSlot79Current(const NativeActorSlot79Proof&p,std::span<const uint8_t>b,uint32_t object,uint32_t root)noexcept{
 if(!p.closed||p.key.object!=object||p.key.root!=root||!nativeActorSlot79Tags(p,b,false))return false;
 auto snap=readNativeDisplayObjectSnapshot(b,object);if(!snap||snap->stage!=1u||snap->done||nativeEmpty12Read(b,object+0x158u)!=0x1000a000u||nativeEmpty12Read(b,object+0x15cu)!=0x10009000u)return false;
 for(size_t i=0;i<nativeDisplayRanges.size();i++)if(snap->activeRoots[i]!=root+nativeDisplayRanges[i].first*16u)return false;return true;
}
}

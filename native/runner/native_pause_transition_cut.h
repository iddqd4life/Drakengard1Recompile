#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace drakengard {
// Original transition 26D40C..26D430 has closed tint and reserved the genuine
// structural next tail. No panel allocator or packet body has been produced.
inline constexpr uint32_t NativePauseTransitionRoot=0x4f9250u;
inline constexpr uint32_t NativePauseTransitionAllocator=0x4f9254u;
inline constexpr uint32_t NativePauseTransitionSlot154=0x4f94c0u;
inline constexpr uint32_t NativePauseTransitionBuilder=0x4f94f0u;
struct NativePauseTransitionPlan {
 uint32_t root{},branch{},parentSp{},oldTail{},oldAllocator{},tail{},allocator{};
};
inline bool nativePauseTransitionRange(std::span<const uint8_t>b,uint64_t p,size_t n)noexcept{
 return p<=b.size()&&n<=b.size()-size_t(p);
}
inline uint32_t nativePauseTransitionWord(std::span<const uint8_t>b,uint32_t p)noexcept{
 if(!nativePauseTransitionRange(b,p,4))return 0;
 return uint32_t(b[p])|(uint32_t(b[p+1])<<8)|(uint32_t(b[p+2])<<16)|(uint32_t(b[p+3])<<24);
}
inline bool nativePauseTransitionNext(std::span<const uint8_t>b,uint32_t p,uint32_t next)noexcept{
 return nativePauseTransitionRange(b,p,16)&&nativePauseTransitionWord(b,p)==0x20000000u&&nativePauseTransitionWord(b,p+4)==(next&0x0fffffffu)&&nativePauseTransitionWord(b,p+8)==0&&nativePauseTransitionWord(b,p+12)==0;
}
inline std::optional<NativePauseTransitionPlan> nativePauseTransitionPrepare(std::span<const uint8_t>b,uint32_t root,uint32_t branch,std::span<const uint32_t,32>g)noexcept{
 constexpr auto B=NativePauseTransitionBuilder;
 auto w=[&](uint32_t a){return nativePauseTransitionWord(b,a);};
 if(!root||(branch!=3u&&branch!=8u)||!nativePauseTransitionRange(b,NativePauseTransitionRoot,0x2d0)||w(NativePauseTransitionRoot)!=root||g[31]!=0x26d32cu||!nativePauseTransitionRange(b,g[29],0xf0)||g[3]!=B||g[5]!=B+4||g[6]!=w(B+8)||g[2]!=w(B+4)||w(B+0xc)!=UINT32_MAX||w(B+0x20)||w(B+0x28)||w(B+0x2c)||w(B+0x30))return {};
 const uint32_t oldTail=w(NativePauseTransitionSlot154),oldAllocator=w(NativePauseTransitionAllocator),tail=w(B+8),allocator=w(B+4);
 if(!oldTail||!oldAllocator||!tail||!allocator||(oldTail|oldAllocator|tail|allocator)&15u||oldTail==tail||oldAllocator>=tail||uint64_t(tail)+16u!=allocator||!nativePauseTransitionRange(b,tail,16)||!nativePauseTransitionRange(b,allocator,16)||!nativePauseTransitionNext(b,oldTail,oldAllocator))return {};
 return NativePauseTransitionPlan{root,branch,g[29],oldTail,oldAllocator,tail,allocator};
}
inline bool nativePauseTransitionUnchanged(std::span<const uint8_t>b,const NativePauseTransitionPlan&p)noexcept{
 constexpr auto B=NativePauseTransitionBuilder;
 return nativePauseTransitionWord(b,NativePauseTransitionRoot)==p.root&&nativePauseTransitionWord(b,NativePauseTransitionSlot154)==p.tail&&nativePauseTransitionWord(b,NativePauseTransitionAllocator)==p.allocator&&nativePauseTransitionWord(b,B+8)==p.tail&&nativePauseTransitionWord(b,B+4)==p.allocator&&nativePauseTransitionWord(b,B+0xc)==UINT32_MAX&&nativePauseTransitionNext(b,p.oldTail,p.oldAllocator);
}
inline bool nativePauseTransitionSourceAttached(std::span<const uint8_t>b,const NativePauseTransitionPlan&p)noexcept{
 // At original option producer 271814, after real NEXT store at 271810.
 return nativePauseTransitionWord(b,NativePauseTransitionRoot)==p.root&&nativePauseTransitionWord(b,NativePauseTransitionSlot154)==p.tail&&nativePauseTransitionWord(b,NativePauseTransitionAllocator)==p.allocator&&nativePauseTransitionWord(b,p.tail)==0x20000000u&&nativePauseTransitionWord(b,p.tail+4)==(p.allocator&0x0fffffffu)&&nativePauseTransitionNext(b,p.oldTail,p.oldAllocator);
}
}

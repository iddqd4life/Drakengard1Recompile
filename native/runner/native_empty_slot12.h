#pragma once
#include "native_display_transaction_completion.h"
#include <cstdio>
#include <cstdlib>
namespace drakengard {
// Source-empty GIF range12: only the original 1271D4 single-slot builder,
// never packet parsing/replay. Original 2A7634 finalizes the exact untouched
// initial source OT tail, which must carry no qwords or IRQ. Slot13 submission
// still uses the original 127070 stage6 cache flush and DMA source.
inline bool nativeEmptySlot12Enabled()noexcept{static bool enabled=[](){auto*v=std::getenv("DRAKENGARD_NATIVE_EMPTY_SLOT12_DIRECT");return v&&v[0]=='1'&&!v[1];}();return enabled;}
struct NativeEmptySlot12Proof {NativeDisplayKey key{};uint32_t tail{},cursor{},endLo{};bool prepared{},closed{};};
inline uint32_t nativeEmpty12Read(std::span<const uint8_t>b,uint32_t a)noexcept{uint32_t v{};if(uint64_t(a)+4<=b.size())std::memcpy(&v,b.data()+a,4);return v;}
inline bool nativeEmpty12Prepare(NativeEmptySlot12Proof& p,std::span<const uint8_t>b,NativeDisplayKey k,uint32_t object,uint32_t table,uint32_t first,uint32_t last)noexcept{
 p={};if(!k||b.size()!=0x2000000u||object!=k.object||table!=0x4f9250u||first!=12||last!=12||nativeEmpty12Read(b,table)!=k.root||nativeEmpty12Read(b,object+0x120)!=0x53e148u)return false;
 const auto initial=k.root+0xc0u,tail=nativeEmpty12Read(b,table+8+12*4),cursor=nativeEmpty12Read(b,table+4);
 // No source producer may have linked a chain into slot12. The original
 // initial tail itself must remain and must not carry a payload length.
 if(tail!=initial||!cursor||(cursor&15u)||cursor<k.root+164*16u||cursor>=0x2000000u||(nativeEmpty12Read(b,tail)&0xffffu))return false;
 p={k,tail,cursor,0,true,false};return true;
}
inline bool nativeEmpty12Close(NativeEmptySlot12Proof& p,std::span<const uint8_t>b,uint32_t object,uint32_t returnedRoot)noexcept{
 if(!p.prepared||p.closed||b.size()!=0x2000000u||object!=p.key.object||returnedRoot!=p.tail||nativeEmpty12Read(b,0x4f9250u)!=p.key.root||nativeEmpty12Read(b,0x4f9254u)!=p.cursor||nativeEmpty12Read(b,0x4f9288u)!=p.tail)return false;
 const uint32_t lo=nativeEmpty12Read(b,p.tail);if((lo&0xfc00ffffu)!=0x70000000u||nativeEmpty12Read(b,p.tail+4)!=(p.cursor&0x0fffffffu)||nativeEmpty12Read(b,p.tail+8)||nativeEmpty12Read(b,p.tail+12))return false;
 p.endLo=lo;p.closed=true;return true;
}
inline bool nativeEmpty12Current(const NativeEmptySlot12Proof&p,std::span<const uint8_t>b,uint32_t object,uint32_t root)noexcept{
 if(!p.closed||!p.key||p.key.object!=object||p.key.root!=root||b.size()!=0x2000000u||p.tail!=root+0xc0u||nativeEmpty12Read(b,object+0x120)!=0x53e148u||nativeEmpty12Read(b,object+0x19c)!=3||nativeEmpty12Read(b,object+0x124)||nativeEmpty12Read(b,object+0x158)!=0x1000a000u||nativeEmpty12Read(b,object+0x17c)!=root+0xa0u||nativeEmpty12Read(b,object+0x178)!=p.tail||nativeEmpty12Read(b,object+0x180)!=root+0xd0u)return false;
 // Old active source roots remain valid after the next global root is set.
 return nativeEmpty12Read(b,p.tail)==p.endLo&&nativeEmpty12Read(b,p.tail+4)==(p.cursor&0x0fffffffu)&&!nativeEmpty12Read(b,p.tail+8)&&!nativeEmpty12Read(b,p.tail+12);
}
}

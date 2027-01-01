#pragma once
#include "native_empty_slot12.h"
namespace drakengard {
// Three originally untouched source OT slots. No payload reads or IRQ.
inline bool nativeEmptyRange02Enabled()noexcept{static bool enabled=[](){auto*v=std::getenv("DRAKENGARD_NATIVE_EMPTY_RANGE02_DIRECT");return v&&v[0]=='1'&&!v[1];}();return enabled;}
struct NativeEmptyRange02Proof{NativeDisplayKey key{};uint32_t cursor{},endLo{};bool prepared{},closed{};};
inline bool nativeEmpty02Prepare(NativeEmptyRange02Proof& p,std::span<const uint8_t>b,NativeDisplayKey k,uint32_t object,uint32_t table,uint32_t first,uint32_t last)noexcept{
 p={};if(!k||b.size()!=0x2000000u||object!=k.object||table!=0x4f9250u||first||last!=2||nativeEmpty12Read(b,table)!=k.root||nativeEmpty12Read(b,object+0x120u)!=0x53e148u)return false;
 const auto cursor=nativeEmpty12Read(b,table+4);if(!cursor||(cursor&15u)||cursor<k.root+164*16u||cursor>=0x2000000u)return false;
 for(uint32_t slot=0;slot<3;slot++){const auto tail=k.root+16*slot;if(nativeEmpty12Read(b,table+8+4*slot)!=tail||(nativeEmpty12Read(b,tail)&0xffffu))return false;}
 p={k,cursor,0,true,false};return true;
}
inline bool nativeEmpty02Tags(const NativeEmptyRange02Proof&p,std::span<const uint8_t>b,bool close)noexcept{
 if(b.size()!=0x2000000u||!p.key)return false;
 for(uint32_t slot=0;slot<2;slot++){const auto tag=p.key.root+16*slot;if(nativeEmpty12Read(b,tag)!=0x20000000u||nativeEmpty12Read(b,tag+4)!=tag+16u||nativeEmpty12Read(b,tag+8)||nativeEmpty12Read(b,tag+12))return false;}
 const auto tag=p.key.root+32u,lo=nativeEmpty12Read(b,tag);return (close?(lo&0xfc00ffffu)==0x70000000u:lo==p.endLo)&&nativeEmpty12Read(b,tag+4)==(p.cursor&0x0fffffffu)&&!nativeEmpty12Read(b,tag+8)&&!nativeEmpty12Read(b,tag+12);
}
inline bool nativeEmpty02Close(NativeEmptyRange02Proof&p,std::span<const uint8_t>b,uint32_t object,uint32_t returnedRoot)noexcept{
 if(!p.prepared||p.closed||object!=p.key.object||returnedRoot!=p.key.root||nativeEmpty12Read(b,0x4f9250u)!=p.key.root||nativeEmpty12Read(b,0x4f9254u)!=p.cursor)return false;
 for(uint32_t slot=0;slot<3;slot++)if(nativeEmpty12Read(b,0x4f9258u+4*slot)!=p.key.root+16*slot)return false;
 if(!nativeEmpty02Tags(p,b,true))return false;p.endLo=nativeEmpty12Read(b,p.key.root+32u);p.closed=true;return true;
}
inline bool nativeEmpty02Current(const NativeEmptyRange02Proof&p,std::span<const uint8_t>b,uint32_t object,uint32_t root)noexcept{
 if(!p.closed||!p.key||p.key.object!=object||p.key.root!=root||!nativeEmpty02Tags(p,b,false))return false;
 auto snap=readNativeDisplayObjectSnapshot(b,object);if(!snap||snap->stage||snap->done||nativeEmpty12Read(b,object+0x158u)!=0x1000a000u||nativeEmpty12Read(b,object+0x15cu)!=0x10009000u)return false;
 for(size_t i=0;i<nativeDisplayRanges.size();i++)if(snap->activeRoots[i]!=root+nativeDisplayRanges[i].first*16u)return false;return true;
}
}

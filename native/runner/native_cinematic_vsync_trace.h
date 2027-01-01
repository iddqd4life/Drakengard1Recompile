#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace drakengard {
inline bool cinematicVsyncTraceEnabled() {static bool yes=[] {auto p=std::getenv("DRAKENGARD_NATIVE_CINEMATIC_VSYNC_TRACE");return p&&std::strcmp(p,"1")==0;}();return yes;}
inline bool cinematicVsyncTraceActive=false; // EE executor only
inline uint32_t cinematicVsyncWord(const uint8_t* ram,uint32_t a){uint32_t x{};if(ram&&a<=0x1fffffcu)std::memcpy(&x,ram+a,4);return x;}
inline void cinematicVsyncMode(const uint8_t* ram,uint32_t object){if(cinematicVsyncTraceEnabled())cinematicVsyncTraceActive=object&&cinematicVsyncWord(ram,object+4)==3;}
inline void cinematicVsyncTrace(const char* stage,const uint8_t* ram,uint32_t target,uint32_t object,uint32_t result,uint32_t kind){if(!cinematicVsyncTraceActive)return;static uint64_t counts[4]{};static uint32_t targets[4]{},flags[4]{},results[4]{};auto n=++counts[kind];uint32_t f=cinematicVsyncWord(ram,0x48eec0);if(n<=8||!(n&(n-1))||(kind>=2&&n%120==0)||targets[kind]!=target||flags[kind]!=f||results[kind]!=result){std::fprintf(stderr,"[native-cinematic-vsync] stage=%s n=%llu target=%x object=%x result=%x flag=%u tick=%u threshold=%u count=%u next=%u\n",stage,(unsigned long long)n,target,object,result,f,cinematicVsyncWord(ram,0x48eec4),cinematicVsyncWord(ram,0x48eedc),cinematicVsyncWord(ram,0x48eee0),cinematicVsyncWord(ram,0x48eee4));targets[kind]=target;flags[kind]=f;results[kind]=result;}}
inline void cinematicVsyncIrq(uint32_t mask,unsigned handlers,bool matched){if(!cinematicVsyncTraceActive)return;static unsigned n[2]{},oldMask[2]{},oldHandlers[2]{};auto i=matched?1:0;auto k=++n[i];if(k<=8||k%120==0||mask!=oldMask[i]||handlers!=oldHandlers[i]){std::fprintf(stderr,"[native-cinematic-vsync-irq] stage=%s n=%u cause=2 mask=%x handlers=%u\n",matched?"matched":"dispatch",k,mask,handlers);oldMask[i]=mask;oldHandlers[i]=handlers;}}
}

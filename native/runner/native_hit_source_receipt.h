#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <array>
namespace drakengard {
inline bool nativeHitSourceTraceEnabled(){static const bool on=[](){auto* v=std::getenv("DRAKENGARD_NATIVE_HIT_SOURCE_TRACE");return v&&v[0]=='1'&&!v[1];}();return on;}
struct NativeHitBinding{uint64_t serial{};uint32_t id{},part{},object{},atlas{};};
inline thread_local std::array<NativeHitBinding,64> nativeHitBindings{};
inline NativeHitBinding nativeHitBinding(uint32_t object,uint32_t atlas){if(!nativeHitSourceTraceEnabled())return {};for(const auto& x:nativeHitBindings)if(x.serial&&x.object==object&&x.atlas==atlas)return x;return {};}
inline void nativeHitAuthoredCall(uint32_t pc,uint32_t caller,uint32_t id,uint32_t source,uint32_t direction){
 if(!nativeHitSourceTraceEnabled())return;static unsigned n=0;if(n>=128)return;
 if(!((pc==0x1a0154u&&((caller==0x186bccu&&id==0x115u)||(caller==0x186c08u&&id==0x116u)))||(pc==0x1f51a0u&&caller==0x1c5f70u&&id==0x137u)))return;
 ++n;std::fprintf(stderr,"[native-hit-authored-call] id=%x source=%x caller=%x basis=%x direction=%x\n",id,pc,caller,source,direction);
}
// Actual mc_effs descriptor switch fn2473EC and constructor receipt, no graphics packet data.
inline void nativeHitSourceReceipt(const uint8_t* ram,uint32_t manager,uint32_t instance,uint32_t def,uint32_t slot,uint32_t part){
    static unsigned emitted=0;static thread_local uint64_t serial=0;
    if(!nativeHitSourceTraceEnabled()||!ram||slot>=64||part>=8)return;
    nativeHitBindings[slot]={}; // original slot recreated: never retain attribution from prior instance.
    constexpr uint32_t limit=0x2000000;
    const auto valid=[](uint64_t a,uint32_t n){return a&&a+n<=limit;};
    const auto rd=[&](uint64_t a){uint32_t v=0;if(valid(a,4))std::memcpy(&v,ram+a,4);return v;};
    if(rd(manager)!=0x54ad68||!valid(instance,0x48))return;
    auto id=rd(instance+0x40);const bool knownInjury=id==0x107||id==0x108||id==0x124||id==0x115||id==0x116||id==0x137;
    // Exact 246B28 resource mapping: group=id/1000, remainder=id%1000, stride 514.
    if(id/1000>=2||id%1000>=512||rd(0x46f588+4*((id/1000)*514+id%1000))!=def)return;
    uint64_t descriptor=uint64_t(def)+4+part*504, block=uint64_t(manager)+0x40+slot*2048;
    if(!valid(descriptor,504)||!valid(block,0x144))return;
    auto type=rd(descriptor+440);if(type>=7)return;
    auto object=rd(block+0x140), vtable=rd(uint64_t(object)+0x18), draw=rd(uint64_t(vtable)+108);
    constexpr uint32_t expected[]={0x54a6c8,0x54a5d8,0x54a978,0x54a4f8,0x54ac18,0x54aac8,0x54ab38};
    if(!object||vtable!=expected[type])return;
    const uint32_t atlas=type==1?rd(uint64_t(object)+0x2c):UINT32_MAX;
    // Actual manual v10 particle receipts: 68/69/70. Their semantic ID must
    // be established from the original mc_effs descriptor, not color guesses.
    if(!knownInjury&&(atlas<68||atlas>70))return;
    const auto token=++serial;if(type==1)nativeHitBindings[slot]={token,id,part,object,atlas};
    if(emitted>=128)return;++emitted;
    std::fprintf(stderr,"[native-hit-source] id=%x part=%u slot=%u type=%u atlas=%u object=%x vtable=%x draw=%x descriptor=%llx serial=%llu params=",id,part,slot,type,atlas,object,vtable,draw,(unsigned long long)descriptor,(unsigned long long)token);
    for(unsigned i=0;i<504;i+=4)std::fprintf(stderr,"%08x",rd(descriptor+i));
    std::fprintf(stderr,"\n");
}
}


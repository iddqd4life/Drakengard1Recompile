#pragma once
#include "native_actor_impostor_plan.h"
#include <array>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <span>
namespace drakengard {
// This is an observation-only source contract. It never writes guest RAM,
// changes collector admission, skips original code, or generates packets.
inline bool nativeImpostorEarlyAuditEnabled() noexcept {
    static const bool enabled=[](){const char* v=std::getenv("DRAKENGARD_NATIVE_IMPOSTOR_EARLY_AUDIT");return v&&v[0]=='1'&&!v[1];}();return enabled;
}
struct NativeImpostorEarlyAuditValue {
    uint64_t frame{},tex{};
    uint32_t caller{},sp{},width{},root{},cursor{},tail{};
    NativeActorImpostorArgs args{};
    std::array<uint32_t,13> builder{};
};
template<class T> inline bool nativeImpostorEarlyAuditRead(std::span<const uint8_t> ram,uint32_t addr,T& value) noexcept {
    if(addr>ram.size()||sizeof(T)>ram.size()-addr)return false;
    std::memcpy(&value,ram.data()+addr,sizeof(T));return true;
}
inline bool nativeImpostorEarlyAuditCaller(uint32_t caller)noexcept{return caller==0x19ea84u||caller==0x19e4b0u||caller==0x19e69cu;}
inline bool nativeImpostorEarlyAuditTex(uint32_t caller,uint64_t tex,uint32_t width)noexcept{return caller==0x19ea84u?width==128&&tex==nativeActorImpostorTexture:nativeImpostorEarlyAuditCaller(caller)&&width==256&&tex==nativeActorImpostorTexture256;}
inline bool nativeImpostorEarlyAuditTupleEqual(const NativeActorImpostorArgs& a,const NativeActorImpostorArgs& b)noexcept {
    return a.centerX==b.centerX&&a.centerY==b.centerY&&a.width==b.width&&a.height==b.height&&a.tileWidth==b.tileWidth&&a.textureHeight==b.textureHeight&&a.tiles==b.tiles&&a.depth==b.depth&&a.fog==b.fog&&a.r==b.r&&a.g==b.g&&a.b==b.b&&a.a==b.a&&a.queueSlot==b.queueSlot;
}
inline std::optional<NativeImpostorEarlyAuditValue> deriveNativeImpostorEarlyAudit(uint64_t frame,std::span<const uint8_t> ram,std::span<const uint32_t,32> g)noexcept {
    const uint32_t sp=g[29],caller=g[31],width=g[12];
    if(!frame||!nativeImpostorEarlyAuditCaller(caller)||sp>UINT32_MAX-0x90u||width!=g[23]||(width!=128&&width!=256))return {};
    NativeImpostorEarlyAuditValue v{};v.frame=frame;v.sp=sp;v.caller=caller;v.width=width;
    std::array<uint32_t,5> w{};uint32_t slot{};
    if(!nativeImpostorEarlyAuditRead(ram,g[14],v.tex)||!nativeImpostorEarlyAuditTex(caller,v.tex,width)||!nativeImpostorEarlyAuditRead(ram,sp+0x10,w)||!nativeImpostorEarlyAuditRead(ram,sp+0x88,slot)||slot<17||slot>=142||!(slot&1))return {};
    // 290354 sra t6,t4,6; 29035c div s1,t6; 2903a0 mflo s2.
    const int32_t tiles=int32_t(width)>>6;
    v.args={int32_t(g[30]),int32_t(g[22]),int32_t(g[17]),int32_t(g[21]),int32_t(g[17])/tiles,int32_t(g[23]),tiles,w[4],g[19],w[0],w[1],w[2],g[15],slot};
    // The full validated native expansion is a separate admission column;
    // compare even unsupported tuples against late original source.
    if(!nativeImpostorEarlyAuditRead(ram,0x4f9250u,v.root)||!nativeImpostorEarlyAuditRead(ram,0x4f9254u,v.cursor)||!nativeImpostorEarlyAuditRead(ram,0x4f9258u+slot*4,v.tail))return {};
    if(!nativeImpostorEarlyAuditRead(ram,0x4f94f0u,v.builder))return {};
    return v;
}
struct NativeImpostorEarlyAuditState {std::optional<NativeImpostorEarlyAuditValue> pending;uint64_t lateTex{};bool sawTex{},sawLate{},matched{};};
inline thread_local NativeImpostorEarlyAuditState nativeImpostorEarlyAuditState;
inline void nativeImpostorEarlyAuditFailure(uint64_t frame,uint32_t caller,const char* why)noexcept{std::fprintf(stderr,"[native-impostor-early-reject] frame=%llu caller=%x reason=%s\n",(unsigned long long)frame,caller,why);}
inline void nativeImpostorEarlyAuditBegin(uint64_t id,const uint8_t* ram,size_t bytes,std::span<const uint32_t,32> g)noexcept {
    if(!nativeImpostorEarlyAuditEnabled()||!nativeImpostorEarlyAuditCaller(g[31]))return;
    auto& s=nativeImpostorEarlyAuditState;
    if(s.pending)nativeImpostorEarlyAuditFailure(s.pending->frame,s.pending->caller,"incomplete_previous");s={};
    s.pending=deriveNativeImpostorEarlyAudit(id,std::span<const uint8_t>(ram,bytes),g);
    if(!s.pending)nativeImpostorEarlyAuditFailure(id,g[31],"early_input");
}
inline void nativeImpostorEarlyAuditTexture(uint64_t id,uint32_t caller,uint64_t tex)noexcept{
    if(!nativeImpostorEarlyAuditEnabled()||!nativeImpostorEarlyAuditCaller(caller))return;
    auto& s=nativeImpostorEarlyAuditState;
    if(!s.pending||s.pending->frame!=id||s.pending->caller!=caller||s.sawTex){nativeImpostorEarlyAuditFailure(id,caller,"texture_pair");return;}
    s.sawTex=true;s.lateTex=tex;
}
inline void nativeImpostorEarlyAuditLate(uint64_t id,uint32_t caller,uint32_t sp,const NativeActorImpostorArgs& args)noexcept{
    if(!nativeImpostorEarlyAuditEnabled()||!nativeImpostorEarlyAuditCaller(caller))return;
    auto& s=nativeImpostorEarlyAuditState;
    if(!s.pending||s.pending->frame!=id||s.pending->caller!=caller||s.pending->sp!=sp||s.sawLate){nativeImpostorEarlyAuditFailure(id,caller,"late_pair");return;}
    const auto& v=*s.pending;s.sawLate=true;
    s.matched=s.sawTex&&s.lateTex==v.tex&&nativeImpostorEarlyAuditTupleEqual(v.args,args);
    std::array<NativeActorImpostorSprite,2> pair{};std::array<NativeActorImpostorSprite,4> quad{};
    const bool admissible=v.width==128?expandNativeActorImpostorTiles(v.args,pair):expandNativeActorImpostorTiles(v.args,quad);
    std::fprintf(stderr,"[native-impostor-early-reference] frame=%llu caller=%x slot=%u size=%u alpha=%u match=%u admissible=%u tex=%llx early=%d,%d,%d,%d,%d,%d,%d,%u,%u,%u,%u,%u,%u late=%d,%d,%d,%d,%d,%d,%d,%u,%u,%u,%u,%u,%u\n",(unsigned long long)id,caller,args.queueSlot,v.width,args.a,unsigned(s.matched),unsigned(admissible),(unsigned long long)v.tex,v.args.centerX,v.args.centerY,v.args.width,v.args.height,v.args.tileWidth,v.args.textureHeight,v.args.tiles,v.args.depth,v.args.fog,v.args.r,v.args.g,v.args.b,v.args.a,args.centerX,args.centerY,args.width,args.height,args.tileWidth,args.textureHeight,args.tiles,args.depth,args.fog,args.r,args.g,args.b,args.a);
}
inline void nativeImpostorEarlyAuditEnd(uint64_t id,const uint8_t* ram,size_t bytes,uint32_t caller,uint32_t sp)noexcept {
    if(!nativeImpostorEarlyAuditEnabled()||!nativeImpostorEarlyAuditCaller(caller))return;
    auto& s=nativeImpostorEarlyAuditState;if(!s.pending)return;const auto v=*s.pending;s.pending.reset();
    if(v.frame!=id||v.caller!=caller||v.sp!=sp||!s.sawLate||!s.matched){nativeImpostorEarlyAuditFailure(id,caller,"return_pair");return;}
    uint32_t root{},cursor{},tail{};const auto r=std::span<const uint8_t>(ram,bytes);
    if(!nativeImpostorEarlyAuditRead(r,0x4f9250u,root)||!nativeImpostorEarlyAuditRead(r,0x4f9254u,cursor)||!nativeImpostorEarlyAuditRead(r,0x4f9258u+v.args.queueSlot*4,tail)){nativeImpostorEarlyAuditFailure(id,caller,"return_queue");return;}
    // Observe the exact transient builder words. This is not a packet parser;
    // only shared cursor/liveness metadata at fixed graphics builder address.
    std::array<uint32_t,13> after{};
    if(!nativeImpostorEarlyAuditRead(r,0x4f94f0u,after)){nativeImpostorEarlyAuditFailure(id,caller,"return_builder");return;}
    std::fprintf(stderr,"[native-impostor-early-builder] frame=%llu caller=%x slot=%u size=%u before=%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x after=%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x\n",(unsigned long long)id,caller,v.args.queueSlot,v.width,v.builder[0],v.builder[1],v.builder[2],v.builder[3],v.builder[4],v.builder[5],v.builder[6],v.builder[7],v.builder[8],v.builder[9],v.builder[10],v.builder[11],v.builder[12],after[0],after[1],after[2],after[3],after[4],after[5],after[6],after[7],after[8],after[9],after[10],after[11],after[12]);
    // Observes real allocator and terminal changes independently; no packet traversal.
    std::fprintf(stderr,"[native-impostor-early-queue] frame=%llu caller=%x slot=%u size=%u root=%x,%x cursor=%x,%x tail=%x,%x\n",(unsigned long long)id,caller,v.args.queueSlot,v.width,v.root,root,v.cursor,cursor,v.tail,tail);
}
}

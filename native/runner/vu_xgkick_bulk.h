#pragma once
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace drakengard {
struct VuKickBulkPlan {uint32_t bankOffset{},bytes{};uint64_t cycles{};explicit operator bool()const noexcept{return bytes!=0;}};
inline bool vuKickBulkEnabled()noexcept{static const bool on=[](){const char* s=std::getenv("DRAKENGARD_VU_XGKICK_BULK");return s&&s[0]=='1'&&s[1]=='\0';}();return on;}
// Caller proves no microinstruction executes in the interval, no pending pipeline work,
// and bank/output are disjoint. Only already-decoded GIF payload qwords; leave the last
// qword, next tag, EOP, malformed paths and arbitration to exact reference.
inline VuKickBulkPlan planVuKickBulk(uint64_t available,uint32_t source,uint32_t copied,uint32_t tagEnd,uint32_t credit,uint32_t bankSize,uint32_t capacity,bool idlePipelines)noexcept{
    if(!idlePipelines||bankSize!=16u*1024u||source>=bankSize||(source|copied|tagEnd)&15u||credit>1u||copied>=tagEnd||tagEnd>capacity||available<3u)return {};
    const uint32_t left=(tagEnd-copied)/16u;if(left<=2u)return {};
    const uint32_t bankOffset=uint32_t((uint64_t(source)+copied)&(bankSize-1u));
    const uint32_t contiguous=(bankSize-bankOffset)/16u;
    // available may be UINT64_MAX in flush; cap before adding credit.
    const uint64_t capped=std::min<uint64_t>(available,2ull*(left-1u));
    const uint32_t n=uint32_t(std::min<uint64_t>({(capped+credit)/2u,left-1u,contiguous}));
    if(n<2u)return {};
    const uint64_t cycles=2ull*n-credit;
    if(cycles>available)return {};
    return {bankOffset,n*16u,cycles};
}
struct VuKickBulkStats {uint64_t blocks{},qwords{},cycles{};};
inline std::atomic<uint64_t> vuKickBulkBlocks{},vuKickBulkQwords{},vuKickBulkCycles{};
inline VuKickBulkStats vuKickBulkSnapshot()noexcept{return {vuKickBulkBlocks.load(std::memory_order_relaxed),vuKickBulkQwords.load(std::memory_order_relaxed),vuKickBulkCycles.load(std::memory_order_relaxed)};}
inline void recordVuKickBulk(VuKickBulkPlan p)noexcept{
    static const bool profile=[](){const char* s=std::getenv("DRAKENGARD_VU_XGKICK_BULK_PROFILE");return s&&s[0]=='1'&&s[1]=='\0';}();if(!profile)return;
    vuKickBulkQwords.fetch_add(p.bytes/16u,std::memory_order_relaxed);vuKickBulkCycles.fetch_add(p.cycles,std::memory_order_relaxed);
    const auto blocks=vuKickBulkBlocks.fetch_add(1,std::memory_order_relaxed)+1;
    if(blocks==1||blocks%256u==0){const auto s=vuKickBulkSnapshot();std::fprintf(stderr,"[vu-xgkick-bulk] blocks=%llu qwords=%llu guest_cycles_batched=%llu\n",(unsigned long long)s.blocks,(unsigned long long)s.qwords,(unsigned long long)s.cycles);}
}
}

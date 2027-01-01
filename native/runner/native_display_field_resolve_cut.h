#pragma once
// Original PAL display resolve: fn28AA28 only filters 640x480 into a 640x256
// field. Native hard renderer presents its complete full-height host frame.
// This retires the two textured strip producers, not shared env/clear/fence DMA.
#include "native_scene_mode.h"
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace drakengard {
inline constexpr uint32_t nativeFieldResolveManager=0x4f57d0u;
inline bool nativeFieldResolveCutEnabled() noexcept {
#if defined(DRAKENGARD_HARD_NATIVE_GRAPHICS) && DRAKENGARD_HARD_NATIVE_GRAPHICS
 static const bool enabled=[](){const char* v=std::getenv("DRAKENGARD_NATIVE_FIELD_RESOLVE_CUT");return v&&v[0]=='1'&&!v[1];}();
 return enabled&&nativeRenderExclusive();
#else
 return false;
#endif
}
template<class T> inline T nativeFieldResolveRead(const uint8_t* mem,uint32_t a)noexcept{T v{};std::memcpy(&v,mem+a,sizeof(v));return v;}
inline bool nativeFieldResolveDescriptor(const uint8_t* mem,uint32_t m)noexcept{
 if(!mem||m!=nativeFieldResolveManager)return false;
 auto rd=[&](uint32_t off){return nativeFieldResolveRead<uint32_t>(mem,m+off);};
 return rd(0xff4)==0x28aa28u&&rd(0x101c)==0&&rd(0x1020)==640&&rd(0x1024)==256&&
        rd(0x103c)==0&&rd(0x1040)==640&&rd(0x1044)==480&&
        nativeFieldResolveRead<uint64_t>(mem,m+0x1008)==0x3f80000080808080ull;
}
struct NativeFieldResolveCutState {std::array<bool,2> retired{};uint64_t build{},submit{};};
inline thread_local NativeFieldResolveCutState nativeFieldResolveCutState;
inline bool nativeFieldResolveSource(const uint8_t* mem,uint32_t m,uint32_t phase,uint32_t caller,uint32_t target,uint32_t tag,uint32_t output,uint32_t a1,uint32_t a2,uint64_t rgbaq)noexcept{
 if(!nativeFieldResolveCutEnabled()||m!=nativeFieldResolveManager||phase>1)return false;
 auto& s=nativeFieldResolveCutState;s.retired[phase]=false;
 const uint32_t expectedTag=m+0x80+phase*0x480;
 if(caller!=(phase?0x28bf08u:0x28bed8u)||target!=0x28aa28u||tag!=expectedTag||output!=tag+0x140||a1!=m+0x1018||a2!=m+0x1038||rgbaq!=0x3f80000080808080ull||!nativeFieldResolveDescriptor(mem,m))return false;
 // 28B2D4 prefix is 0x130 bytes. 28AA28 returns end after two strip
 // groups (0x50+320)+(0x60+320)=0x330 bytes. Returning the already
 // authored env endpoint keeps 28BB6C's ordinary QWC/chain closure.
 s.retired[phase]=true;
 std::fprintf(stderr,"[native-display-resolve-source] build=%llu source=28aa28 caller=%x phase=%u root=%x prefix=304 omitted_bytes=816 omitted_sprites=20 native_full_height=480 legacy_resolve_packets=0\n",(unsigned long long)++s.build,caller,phase,m);
 return true;
}
inline void nativeFieldResolveSubmit(const uint8_t* mem,uint32_t m,uint32_t phase,uint64_t frame)noexcept{
 if(!nativeFieldResolveCutEnabled()||!nativeFieldResolveDescriptor(mem,m))return;
 auto& s=nativeFieldResolveCutState;phase&=1u;
 if(!s.retired[phase])return;
 // Diagnostic source-queue witness only: existing original suffix and
 // callback remain. This is not a GL present or fence completion receipt.
 const auto tag=m+0x80+phase*0x480;
 if(nativeFieldResolveRead<uint64_t>(mem,tag)!=0x60000013ull||nativeFieldResolveRead<uint32_t>(mem,tag+12)!=0x50000013u)return;
 const auto serial=++s.submit;
 if(serial<=32||!(serial%256))std::fprintf(stderr,"[native-display-resolve-submit] submit=%llu game_frame=%llu source=28c0a0 root=%x phase=%u env_qwc=19 legacy_resolve_packets=0 original_queue_retained=1\n",(unsigned long long)serial,(unsigned long long)frame,m,phase);
}
}

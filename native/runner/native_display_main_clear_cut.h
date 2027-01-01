#pragma once
#include "native_scene_mode.h"
#include "native_title_clear_correlation.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace drakengard {
inline constexpr uint32_t nativeMainClearManager=0x4f57d0u;
inline bool nativeMainClearCutEnabled()noexcept{
#if defined(DRAKENGARD_HARD_NATIVE_GRAPHICS) && DRAKENGARD_HARD_NATIVE_GRAPHICS
 static const bool on=[](){const char* q=std::getenv("DRAKENGARD_NATIVE_DISPLAY_CLEAR_CUT");return q&&q[0]=='1'&&!q[1];}();return on&&nativeRenderExclusive();
#else
 return false;
#endif
}
template<class T> inline T nativeMainClearRead(const uint8_t* mem,uint32_t a)noexcept{T v{};std::memcpy(&v,mem+a,sizeof(v));return v;}
inline NativeTitleClearDescriptor nativeMainClearDescriptor(const uint8_t* mem)noexcept{if(!mem)return {};const auto m=nativeMainClearManager;return {nativeMainClearRead<uint32_t>(mem,m+0xfe8),nativeMainClearRead<uint32_t>(mem,m+0x1040),nativeMainClearRead<uint32_t>(mem,m+0x1044),nativeMainClearRead<uint64_t>(mem,m+0xff8)};}
struct NativeMainClearState {NativeTitleClearDescriptor cached{};uint64_t build{},attach{};bool retired{};};inline thread_local NativeMainClearState nativeMainClearState;
// Exact authored source clear inside the 28B95C cached main clear environment.
// This does not substitute a new clear: the existing title/story/loading/field
// source publication already owns the same RGBA and full viewport and depth.
// Preserve all 28B95C prior and restore environment, source correlation, phase,
// dirty tags and original queue/interrupt. Only the 64-byte 1245DC clear draw
// is not produced. Hard-native old raster never reads these old pixels.
inline bool nativeMainClearSource(const uint8_t* mem,uint32_t sp,uint32_t savedRa,uint32_t regsSource,uint32_t output,uint32_t mode,uint32_t tuple,uint64_t rgbaq)noexcept{
 if(!nativeMainClearCutEnabled())return false;auto& state=nativeMainClearState;state.retired=false;
 if(!mem||!sp||sp>0x2000000u-0x40||(sp&15u)||savedRa!=0x28bcd4u||regsSource!=nativeMainClearManager+0x11c8u||output!=nativeMainClearManager+0xe00u||mode||tuple!=sp)return false;
 const auto desc=nativeMainClearDescriptor(mem);if(!nativeLoadingClearDescriptorValid(desc)||rgbaq!=desc.rgbaq||nativeMainClearRead<uint64_t>(mem,sp)!=0||nativeMainClearRead<uint64_t>(mem,sp+8)!=((uint64_t(desc.height*16)<<16)|desc.width*16))return false;
 state.cached=desc;state.retired=true;std::fprintf(stderr,"[native-display-clear-source] build=%llu source=28ba40 target=1245dc caller=28bcd4 manager=4f57d0 extent=640x480 rgbaq=%016llx omitted_bytes=64 legacy_clear_packets=0\n",(unsigned long long)++state.build,(unsigned long long)rgbaq);return true;
}
inline void nativeMainClearAttach(const uint8_t* mem,uint32_t m,uint64_t frame)noexcept{
 if(!nativeMainClearCutEnabled()||!mem||m!=nativeMainClearManager)return;auto& s=nativeMainClearState;if(!s.retired||s.cached!=nativeMainClearDescriptor(mem))return;
 // Exact source attach of cached main clear, not a graphics completion claim.
 // Old 28BCB8 tag now traverses just two 0x70-byte environment blocks.
 const uint32_t tag=m+0xd80u;if(nativeMainClearRead<uint64_t>(mem,tag)!=0x6000000eull||nativeMainClearRead<uint32_t>(mem,tag+12)!=0x5000000eu)return;
 const uint64_t n=++s.attach;if(n<=32||!(n%256))std::fprintf(stderr,"[native-display-clear-attach] attach=%llu game_frame=%llu source=28c004 manager=4f57d0 env_qwc=14 rgbaq=%016llx legacy_clear_packets=0 original_queue_retained=1\n",(unsigned long long)n,(unsigned long long)frame,(unsigned long long)s.cached.rgbaq);
}
}

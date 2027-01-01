#pragma once
// Diagnostic only. EE owner generation captured at actual physical DMA tag
// read; immutable value travels with copied payload span. No waits or skip.
#include "gs_capture_trace_mode.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <span>
namespace drakengard {
struct NativeOtSourceToken {
 uint64_t generation{},frame{},hash{};
 uint32_t root{},tag{},tadr{};
 explicit operator bool()const noexcept{return generation&&frame&&hash&&root&&tag&&tadr;}
 bool operator==(const NativeOtSourceToken&)const=default;
};
class NativeOtGenerationTrace {
 static constexpr size_t RamSize=0x2000000,PayloadSize=154*16;
 uint64_t generation_{},frame_{},hash_{};
 uint32_t root_{},tag_{};
 bool active_{},committed_{};
 std::array<uint8_t,PayloadSize> payload_{};
 static uint32_t read32(const uint8_t* p)noexcept{uint32_t x{};if(p)std::memcpy(&x,p,4);return x;}
 static bool validRoot(uint32_t x)noexcept{return x>=0x10000&&!(x&15u)&&x<=RamSize-164*16;}
 bool sameRoot(const uint8_t* ram)const noexcept{return ram&&generation_&&validRoot(root_)&&read32(ram+0x4f9250)==root_;}
 static uint64_t digest(const uint8_t* b)noexcept{uint64_t h=14695981039346656037ull;for(size_t i=0;i<PayloadSize;++i)h=(h^b[i])*1099511628211ull;return h;}
public:
 void rootWrite(const uint8_t* ram,uint32_t pc,uint64_t serial)noexcept{
  generation_=0;frame_=hash_=0;root_=tag_=0;active_=committed_=false;
  if(!ram||!serial||(pc!=0x27f4f8&&pc!=0x284df4))return;
  const uint32_t r=read32(ram+0x4f9250);if(validRoot(r)){generation_=serial;root_=r;}
 }
 bool begin(const uint8_t* ram,uint64_t frame)noexcept{
  if(active_||!sameRoot(ram)||!frame||frame_){committed_=false;return false;}
  frame_=frame;active_=true;return true;
 }
 bool commit(const uint8_t* ram,uint64_t frame,uint32_t root,uint32_t tag,uint64_t hash,bool coherent)noexcept{
  const bool match=active_&&frame_==frame&&root_==root&&sameRoot(ram)&&coherent;
  active_=false;committed_=false;
  if(!match||!hash||!tag||(tag&15u)||tag>RamSize-16-PayloadSize||digest(ram+tag+16)!=hash)return false;
  std::memcpy(payload_.data(),ram+tag+16,PayloadSize);tag_=tag;hash_=hash;committed_=true;return true;
 }
 NativeOtSourceToken committedIdentity()const noexcept{return committed_?NativeOtSourceToken{generation_,frame_,hash_,root_,tag_,root_+0xd0}:NativeOtSourceToken{};} NativeOtSourceToken stamp(const uint8_t* ram,uint32_t physicalTag,uint32_t id,uint32_t qwc,bool scratch,uint32_t tadr)noexcept{
  if(!committed_||physicalTag!=tag_)return {}; committed_=false; // first actual read consumes the generation even on mismatch
  if(active_||!sameRoot(ram)||scratch||id!=1||qwc!=154||tadr!=root_+0xd0||
     std::memcmp(payload_.data(),ram+tag_+16,PayloadSize)!=0)return {};
  committed_=false; // one actual read of this exact generation/tag
  return {generation_,frame_,hash_,root_,tag_,tadr};
 }
};
inline thread_local NativeOtGenerationTrace nativeOtGenerationTrace;
inline std::atomic<uint64_t> nativeOtGenerationSerial{};
inline void traceNativeOtRootWrite(const uint8_t* ram,uint32_t pc)noexcept{
 if(gsOtGenerationTraceEnabled())nativeOtGenerationTrace.rootWrite(ram,pc,nativeOtGenerationSerial.fetch_add(1,std::memory_order_relaxed)+1);
}
inline void traceNativeOtFrameBegin(const uint8_t* ram,uint64_t id)noexcept{
 if(gsOtGenerationTraceEnabled())nativeOtGenerationTrace.begin(ram,id);
}
inline NativeOtSourceToken traceNativeOtDmaCnt(const uint8_t* ram,uint32_t physicalTag,uint32_t id,uint32_t qwc,bool scratch,uint32_t tadr)noexcept {
 return gsOtGenerationTraceEnabled()?nativeOtGenerationTrace.stamp(ram,physicalTag,id,qwc,scratch,tadr):NativeOtSourceToken{};
}
}

#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <cstdlib>
#include "native_scene_mode.h"
namespace drakengard {
// This is an ownership cut of the physical slot143 chain, not a claim that
// the existing guest scratch packet writer has already been removed. Keep
// allocator/callback/FPU semantics and prohibit the three actual link writes.
inline bool nativeAerialTransportRetireEnabled() noexcept {
 static const bool enabled=[] {const char* q=std::getenv("DRAKENGARD_NATIVE_AERIAL_TRANSPORT_RETIRE");return q&&q[0]=='1'&&q[1]=='\0';}();
 return enabled&&nativeRenderExclusive();
}
class NativeAerialTransportRetirement {
 static constexpr uint32_t Slot=0x4f9494u,Root=0x4f9250u,Cursor=0x4f9254u;
 uint64_t frame_{};uint32_t sp_{},root_{},cursor_{},oldTail_{};bool skippedSecond_{};std::array<uint8_t,16> originalTail_{};
 static bool range(std::span<const uint8_t> b,uint64_t p,size_t n){return p<=b.size()&&n<=b.size()-size_t(p);}
 static uint32_t word(std::span<const uint8_t> b,uint32_t p){uint32_t v{};std::memcpy(&v,b.data()+p,4);return v;}
 bool unchanged(std::span<const uint8_t> b)const{return range(b,oldTail_,16)&&!std::memcmp(b.data()+oldTail_,originalTail_.data(),16);}
public:
 bool begin(std::span<const uint8_t> b,uint64_t frame,uint32_t sp,uint32_t a3,uint32_t tail,uint64_t link)noexcept{
  if(frame_||!frame||a3!=Slot||!range(b,Root,8)||!range(b,Slot,4)||!range(b,sp,0x170)||word(b,sp+0x158)!=0x2115ecu)return false;
  const uint32_t root=word(b,Root),cursor=word(b,Cursor);
  if(root<0x10000u||(root&15u)||(cursor&15u)||(tail&15u)||uint64_t(root)+164u*16u>cursor||cursor>uint64_t(root)+0x23000u||tail<root||uint64_t(tail)+16u>cursor||!range(b,tail,16)||word(b,Slot)!=tail||link!=(uint64_t(cursor&0x0fffffffu)<<32|0x20000000u))return false;
  frame_=frame;sp_=sp;root_=root;cursor_=cursor;oldTail_=tail;skippedSecond_=false;std::memcpy(originalTail_.data(),b.data()+tail,16);return true;
 }
 bool second(std::span<const uint8_t> b,uint64_t frame,uint32_t sp,uint32_t tail)noexcept{
  if(!frame_||frame!=frame_||sp!=sp_||tail!=oldTail_||!range(b,Slot,4)||word(b,Slot)!=oldTail_||!unchanged(b)||skippedSecond_)return false;skippedSecond_=true;return true;
 }
 bool finish(std::span<const uint8_t> b,uint64_t frame,uint32_t sp,uint32_t base,uint32_t sentinel,uint32_t next,bool nativeSourceAccepted)noexcept{
  if(!frame_||frame!=frame_||sp!=sp_||base!=0x4f94f0u||!nativeSourceAccepted||!skippedSecond_||!range(b,Root,8)||!range(b,Slot,4)||word(b,Slot)!=oldTail_||word(b,Root)!=root_||word(b,Cursor)!=cursor_||!unchanged(b)||sentinel<cursor_||sentinel&15u||uint64_t(sentinel)+16u!=next||next>uint64_t(root_)+0x23000u||!range(b,sentinel,16))return false;
  frame_=0;return true;
 }
};
inline thread_local NativeAerialTransportRetirement nativeAerialTransportRetirement;
}

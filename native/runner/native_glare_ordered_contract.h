#pragma once
#include <bit>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>
#include <optional>
#include <algorithm>
namespace drakengard::native_glare_contract {
// Source-specific admission, never an arbitrary fn232c40 call.
inline constexpr uint32_t Entry=0x219274, Call=0x2192cc, Return=0x2192d4, Leaf=0x232c40;
inline constexpr uint32_t Slot=151, Root=0x4f9250, Cursor=0x4f9254, Tail=0x4f9258+Slot*4, Bytes=16+689*16+32;
using Ram=std::span<const uint8_t>;
inline bool fits(Ram ram,uint64_t p,uint64_t n){return p<=ram.size()&&n<=ram.size()-p;}
inline uint32_t read(Ram ram,uint32_t p){if(!fits(ram,p,4))return 0;uint32_t x{};for(unsigned i=0;i<4;++i)x|=uint32_t(ram[p+i])<<(i*8);return x;}
struct Source {uint64_t frame{};uint32_t object{},entrySp{},entryRa{},r{},g{},b{},a{},strengthBits{};};
inline std::optional<Source> enter(Ram ram,uint64_t frame,uint32_t pc,uint32_t object,uint32_t sp,uint32_t ra){
 if(!frame||pc!=Entry||!object||!sp||!ra||!fits(ram,object,0x40))return {};
 Source s{frame,object,sp,ra,read(ram,object+0x30),read(ram,object+0x34),read(ram,object+0x38),read(ram,object+0x3c),read(ram,object+0x1c)};
 const float intensity=std::bit_cast<float>(s.strengthBits);
 // Restrict only the proven normal 8-bit source domain. Preserve guest CVT result at JAL.
 if(s.r>255||s.g>255||s.b>255||s.a>128||!std::isfinite(intensity)||intensity<0||intensity>255)return {};
 return s;
}
struct Effect {uint64_t frame{};uint32_t source{},first{},second{},root{},start{},end{},oldTail{},guestV0{};};
inline std::optional<Effect> prepare(Ram ram,const Source& s,uint64_t frame,uint32_t pc,uint32_t ra,uint32_t sp,uint32_t slot,uint32_t first,uint32_t second,uint32_t actualConverted){
 if(frame!=s.frame||pc!=Leaf||ra!=Return||uint64_t(sp)+16!=s.entrySp||slot!=Slot||actualConverted>255)return {};
 // Exact generated operations in 219298..2192d0, including source OR, not a guessed color.
 const float intensity=std::bit_cast<float>(s.strengthBits);
 if(std::fabs(float(actualConverted)-intensity)>=1.f)return {};
 if(first!=(s.r|(s.g<<8)|(s.b<<16)|(s.a<<24))||second!=(actualConverted|(actualConverted<<8)|(actualConverted<<16)|0x80000000u))return {};
 const uint32_t root=read(ram,Root),start=read(ram,Cursor),tail=read(ram,Tail);const uint64_t end=uint64_t(start)+Bytes;
 if(!root||!start||((root|start|tail)&15)||!fits(ram,root,164*16)||!fits(ram,start,Bytes)||start<uint64_t(root)+164*16||end>UINT32_MAX||tail!=uint64_t(root)+Slot*16)return {};
 if(root<0x4f9500u&&end>0x4f6800u)return {};
 return Effect{frame,Entry,first,second,root,start,uint32_t(end),tail,uint32_t(end)-16};
}
inline bool confirm(Ram ram,const Source& s,const Effect& e,uint32_t pc,uint32_t sp,uint32_t guestV0){
 return e.frame==s.frame&&pc==Return&&uint64_t(sp)+16==s.entrySp&&guestV0==e.guestV0&&read(ram,Root)==e.root&&read(ram,Cursor)==e.end&&read(ram,Tail)==e.oldTail;
}
// All admitted direct 151 effects append at their actual source commit, not end-of-frame.
// This collection is intentionally fail-closed for any open or unrecorded slot151 op.
class OrderedFeedback {
 uint64_t frame_{}; bool failed_{}; std::vector<Effect> effects_;
public:
 bool begin(uint64_t f){if(!f||frame_)return false;frame_=f;failed_=false;effects_.clear();return true;}
 bool append(const Effect& e){if(failed_||!frame_||e.frame!=frame_||!e.source||!e.root||e.oldTail!=uint64_t(e.root)+Slot*16||e.end<=e.start||e.guestV0!=e.end-16||effects_.size()>=64||(effects_.size()&&(effects_.back().root!=e.root||effects_.back().end>e.start))){failed_=true;return false;}effects_.push_back(e);return true;}
 void reject(){failed_=true;}
 std::optional<std::vector<Effect>> end(uint64_t frame,bool sourceComplete){if(frame!=frame_||!frame_)return {};frame_=0;if(failed_||!sourceComplete){effects_.clear();return {};}return std::move(effects_);}
};
} // namespace

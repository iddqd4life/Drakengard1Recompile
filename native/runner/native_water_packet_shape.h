#pragma once
#include "native_water_backend_receipt.h"
namespace drakengard::water_packet_shape {
inline constexpr std::array<uint64_t,70> ProducerTemplate{{
    0x1000000000000007ull,0x000000000000000eull,0x0000000000000000ull,0x000000000000003full,0x000000000004013bull,
    0x000000000000004cull,0x00ff000000ff0000ull,0x0000000000000040ull,0x000000013a000000ull,0x000000000000004eull,
    0x0000000000030000ull,0x0000000000000047ull,0x0000000000000000ull,0x0000000000000018ull,0x0000000000000044ull,
    0x0000000000000042ull,0x1000000000000001ull,0x000000000000000eull,0x0000000000000088ull,0x0000000000000042ull,
    0x2400000000000001ull,0x0000000000000080ull,0x0000000000000156ull,0x0000000000000000ull,0x6400000000000001ull,
    0x0000000000535316ull,0x20057c859930aba0ull,0x0000000080808080ull,0x0000000000000000ull,0x0000000000000000ull,
    0x0000000000000000ull,0x0000000010001000ull,0x10ab400000000001ull,0x000000000000000eull,0x0000000000000041ull,
    0x0000000000000042ull,0x6400000000000002ull,0x0000000000535316ull,0x20057c059930ab60ull,0x0000000080808080ull,
    0x0000000000000000ull,0x0000000000000000ull,0x0000000000000000ull,0x0000000010001000ull,0x20057c059930ab60ull,
    0x0000000080808080ull,0x0000000000000000ull,0x0000000000000000ull,0x0000000000000000ull,0x0000000010001000ull,
    0x1000000000000002ull,0x000000000000000eull,0x00ffffff0004013bull,0x000000000000004cull,0x0000000000000000ull,
    0x0000000000000018ull,0x2400000000000001ull,0x0000000000000010ull,0x0000000000000006ull,0x0000000030000000ull,
    0x2400000000000004ull,0x000000000000005dull,0x0000000000000000ull,0x0000000010000400ull,0x0000000000000400ull,
    0x0000000010000800ull,0x0000000000000800ull,0x0000000010000c00ull,0x0000000000000c00ull,0x0000000010001000ull,
}};
inline bool producerShapeExact(std::span<const uint8_t> bytes,const ::native_terrain::WaterAnimation& a)noexcept {
 if(bytes.size()!=WaterCntBytes)return false;
 auto expected=ProducerTemplate;
 constexpr std::array<uint32_t,3> offsets{0xe0,0x140,0x170};
 for(unsigned n=0;n<3;++n){const auto& uv=a.uv[n];if(uv[0]>1023||uv[1]>1023)return false;const uint32_t delta=1024u<<n;
  expected[offsets[n]/8]=uint64_t(uv[0])|(uint64_t(uv[1])<<16);
  expected[(offsets[n]+16)/8]=uint64_t(uv[0]+delta)|(uint64_t(uv[1]+delta)<<16);}
 for(size_t n=0;n<expected.size();++n){
  // TEXFLUSH value is ignored by actual GS frontend register dispatch;
  // retain the command and compare all sealed copied bytes elsewhere.
  if(n==0x10/8)continue;
  if(nativeWaterSourceQword(bytes,n*8)!=expected[n])return false;
 }
 return true;
}
inline bool restoreShapeExact(std::span<const uint8_t> b)noexcept {
 if(b.size()!=WaterRestoreBytes||nativeWaterSourceQword(b,0)!=0x1000000000008008ull||nativeWaterSourceQword(b,8)!=0xe)return false;
 for(size_t n=0;n<WaterRestoreAd.size();++n)if(nativeWaterSourceQword(b,16+n*16)!=WaterRestoreAd[n][0]||nativeWaterSourceQword(b,24+n*16)!=WaterRestoreAd[n][1])return false;
 return true;
}
}

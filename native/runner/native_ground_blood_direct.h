#pragma once
#include "native_ground_blood_source.h"
#include <optional>
namespace drakengard {
// Source-only candidate: isolated last manager at 22DC50. No GS, VU, DMA,
// packet scratch or fake queue row is consumed. Unsupported records stay explicit.
inline bool nativeGroundBloodDirectProofEnabled(){static const bool on=[](){auto* q=std::getenv("DRAKENGARD_NATIVE_GROUND_BLOOD_DIRECT_PROOF");return q&&q[0]=='1'&&!q[1];}();return on&&nativeGroundBloodProofEnabled();}
inline bool nativeGroundBloodDirectRequested(){static const bool on=[](){auto* q=std::getenv("DRAKENGARD_NATIVE_GROUND_BLOOD_DIRECT");return q&&q[0]=='1'&&!q[1];}();return on&&nativeGroundBloodProofEnabled();}
inline std::optional<NativeGroundBloodBatch> nativeGroundBloodDirectCandidate(std::span<const uint8_t> ram,uint32_t queue,uint32_t camera,uint32_t manager,float sortKey){
 // This is the final producer into this local queue. A nonempty prior legacy queue
 // requires a complete native ordering transaction, outside this isolated domain.
 if(!queue||!camera||!manager||!std::isfinite(sortKey)||!particleAtlasRange(ram,queue,16)||!particleAtlasRange(ram,camera,0x110)||!particleAtlasRange(ram,manager,0x3020))return {};
 if(particleAtlasRead64(ram,queue)!=0||particleAtlasRead16(ram,queue+8)!=0||particleAtlasRead16(ram,queue+10)==0||particleAtlasRead32(ram,queue+12)==0)return {};
 std::array<float,16> matrix{};std::memcpy(matrix.data(),ram.data()+camera+0x20,64);for(float v:matrix)if(!std::isfinite(v))return {};
 auto cf=[&](uint32_t off){return std::bit_cast<float>(particleAtlasRead32(ram,camera+off));};const float cx=cf(0x100),cy=cf(0x104);
 const int sx=int16_t(particleAtlasRead16(ram,camera+0xe4)),sy=int16_t(particleAtlasRead16(ram,camera+0xe6));
 if(!std::isfinite(cx)||!std::isfinite(cy)||cx<0||cx>4096||cy<0||cy>4096||sx<=0||sy<=0||sx>4096||sy>4096)return {};
 const int minX=(int(cx)-(sx>>1))*16,minY=(int(cy)-(sy>>1))*16,maxX=minX+sx*16,maxY=minY+sy*16;
 NativeGroundBloodBatch out;out.queue=queue;out.queueOrdinal=0;out.slot=144;
 for(unsigned group=0;group<3;group++){
  const uint64_t active=particleAtlasRead64(ram,manager+group*8);for(unsigned slot=0;slot<64;slot++)if(active&(1ull<<slot)){
   const uint32_t rec=manager+group*0x1000+0x20+slot*64;const float age=std::bit_cast<float>(particleAtlasRead32(ram,rec));
   if(!std::isfinite(age))return {};if(age<0.f)continue;const auto type=particleAtlasRead16(ram,rec+12);if(type>1)return {};
   const float life=std::bit_cast<float>(particleAtlasRead32(ram,rec+4));if(!std::isfinite(life)||age>=life)return {};
   const uint32_t color=particleAtlasRead32(ram,rec+0x1c);const float fade=std::min((life-age)*1.25f,1.f);
   // fn283C6C fixed-point lerp starts at same RGB, zero alpha: original
   // eeFpuConvertWord truncates fade*4096; product is shifted by 12.
   const uint32_t alpha=((color>>24)*uint32_t(fade*4096.f))>>12;const uint32_t rgba=(color&0xffffffu)|(alpha<<24);
   NativeBillboardParticleBatch b;if(!nativeGroundBloodRead(ram,rec,rgba,0x2006c505dd40ae60ull+type*32,matrix,b))return {};
   // Original 234864 rejects a common outside viewport side (four corner AND).
   // Any non-finite/out-of-GS-range projection remains conservative unsupported above.
   const auto& c=b.acceptedQuads.front().corners;unsigned all=15;for(unsigned i=0;i<4;i++){const float x=c[4*i],y=c[4*i+1];const unsigned sides=(x<minX?1u:0u)|(y<minY?2u:0u)|(x>maxX?4u:0u)|(y>maxY?8u:0u);all&=sides;}if(all)continue;
   b.queue=queue;out.quads.push_back(std::move(b));
  }
 }
 if(out.quads.empty())return {};return out;
}
}

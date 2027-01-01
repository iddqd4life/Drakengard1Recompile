#pragma once
// Original source semantics only: no VIF/VU execution, packet omission or guessed state.
#include "native_terrain_scene_bridge.h"
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <vector>
namespace drakengard {
struct NativeTerrainType2StripState {uint32_t slot{},offset{::native_terrain::noOffset};std::array<uint32_t,4> words{};bool authored{},finite{};};
inline std::optional<NativeTerrainType2StripState> nativeTerrainType2StripState(const ::native_terrain::VariantMesh& v,std::span<const uint8_t> bytes,size_t i)noexcept{
 if(i>=v.strips.size())return {};const auto& s=v.strips[i];if(s.type!=2||s.batchIndex>=v.batches.size())return {};const auto& b=v.batches[s.batchIndex];
 if(b.type!=2||b.descriptor!=s.descriptor||i<b.firstStrip||i-b.firstStrip>=b.stripCount||b.stripCount>12)return {};
 // Original type2 geometry PC1090 loads VF1 from TOP+0xd+strip index;
 // immutable KVM optional state slots are indexed from 0xc00c.
 const uint32_t slot=uint32_t(i-b.firstStrip)+1,off=b.stateSlotOffsets[slot];NativeTerrainType2StripState out{slot,off};
 if(off==::native_terrain::noOffset)return out; // inherited/unknown, NEVER substitute zero
 if(off<4||!::native_terrain::fits(off,16,bytes.size())||::native_terrain::read32(bytes,off-4)!=(0x6c010000u|(0xc00cu+slot)))return {};
 out.authored=true;out.finite=true;for(size_t j=0;j<4;++j){out.words[j]=::native_terrain::read32(bytes,off+j*4);if(j<3&&!std::isfinite(std::bit_cast<float>(out.words[j])))out.finite=false;}return out;
}
struct NativeTerrainSetupSource {uint32_t root{},packet{},source{},oldTail{},tail{},slot{};std::array<uint32_t,4> multiplier{};std::array<uint32_t,16> matrix{};bool vectorSeen{},matrixSeen{},payloadSeen{},linked{};};
inline bool nativeTerrainSetupNeutral(const NativeTerrainSetupSource& s)noexcept{return s.linked&&s.multiplier==std::array<uint32_t,4>{0,0,0,0x3f800000};}
inline bool nativeTerrainSetupRead(std::span<const uint8_t> b,uint32_t p,std::span<uint32_t> words)noexcept{if(!::native_terrain::fits(p,words.size()*4,b.size()))return false;for(size_t i=0;i<words.size();++i)words[i]=::native_terrain::read32(b,p+uint32_t(i*4));return true;}
inline bool nativeTerrainSetupPayload(const NativeTerrainSetupSource& s,std::span<const uint8_t> b)noexcept{
 if(!s.vectorSeen||!s.matrixSeen||!::native_terrain::fits(s.packet,0x210,b.size()))return false;
 const auto rd=[&](uint32_t a){return ::native_terrain::read32(b,a);};
 // Source 25af0c writes a 16-byte command header, then the payload follows.
 if(rd(s.packet+0x1ac)!=0x6c0403cbu||rd(s.packet+0x1fc)!=0x6c01038bu)return false;
 for(size_t i=0;i<s.matrix.size();++i)if(rd(s.packet+0x1b0+uint32_t(i*4))!=s.matrix[i])return false;
 for(size_t i=0;i<s.multiplier.size();++i)if(rd(s.packet+0x200+uint32_t(i*4))!=s.multiplier[i])return false;
 return true;
}
inline bool nativeTerrainSetupLink(NativeTerrainSetupSource& s,std::span<const uint8_t> b,uint32_t root,uint32_t table,uint32_t oldTail,uint32_t tail)noexcept{
 if(!s.payloadSeen||s.linked||root!=s.root||table<0x4f9258u||table>=0x4f94f0u||(table&3)||oldTail==tail||(oldTail&15)||(tail&15)||tail<=s.packet+0x210||!::native_terrain::fits(oldTail,16,b.size())||!::native_terrain::fits(tail,16,b.size())||!::native_terrain::fits(table,4,b.size()))return false;
 const auto rd=[&](uint32_t a){return ::native_terrain::read32(b,a);};
 if(rd(table)!=tail||rd(oldTail)!=0x20000000u||rd(oldTail+4)!=(s.packet&0x0fffffffu)||rd(oldTail+8)||rd(oldTail+12))return false;
 s.oldTail=oldTail;s.tail=tail;s.slot=(table-0x4f9258u)/4;s.linked=true;return true;
}
inline bool nativeTerrainSetupSourceEnabled()noexcept{static bool e=[] {const char* p=std::getenv("DRAKENGARD_NATIVE_TERRAIN_SETUP_SOURCE");return p&&p[0]=='1'&&!p[1];}();return e;}
struct NativeTerrainSetupSourceLedger {uint32_t root{};uint64_t gen{};NativeTerrainSetupSource pending{};std::vector<NativeTerrainSetupSource> sources;bool bad{};};
inline thread_local NativeTerrainSetupSourceLedger nativeTerrainSetupSourceLedger;
inline std::span<const uint8_t> nativeTerrainSetupRam(const uint8_t* mem){return mem?std::span<const uint8_t>(mem,0x2000000u):std::span<const uint8_t>{};}
inline void nativeTerrainSetupRoot(const uint8_t* mem)noexcept{if(!nativeTerrainSetupSourceEnabled()||!mem)return;auto& l=nativeTerrainSetupSourceLedger;const auto gen=l.gen+1;l={};l.gen=gen;l.root=::native_terrain::read32(nativeTerrainSetupRam(mem),0x4f9250);nativeTerrainFacingRoot(l.root,l.gen);}
inline void nativeTerrainSetupReadMatrix(const uint8_t* mem,uint32_t object,uint32_t result,uint32_t packet)noexcept{
 if(!nativeTerrainSetupSourceEnabled())return;auto& l=nativeTerrainSetupSourceLedger;if(!l.root)return;auto b=nativeTerrainSetupRam(mem);if(l.pending.matrixSeen||object!=0x484cc0u||result!=object+0x200u||!::native_terrain::fits(packet,0x210,b.size())||(packet&15)||!nativeTerrainSetupRead(b,result,l.pending.matrix)){l.bad=true;return;}l.pending.root=l.root;l.pending.packet=packet;l.pending.source=object;l.pending.matrixSeen=true;
}
inline void nativeTerrainSetupReadVector(const uint8_t* mem,uint32_t object,uint32_t result,uint32_t packet)noexcept{
 if(!nativeTerrainSetupSourceEnabled())return;auto& l=nativeTerrainSetupSourceLedger;if(!l.root)return;auto& s=l.pending;auto b=nativeTerrainSetupRam(mem);
 // fn264bf0 returns its exact input, the original terrain camera/state object.
 if(!s.matrixSeen||s.vectorSeen||object!=s.source||result!=object||packet!=s.packet||!nativeTerrainSetupRead(b,result,std::span<uint32_t>(s.multiplier).first(3))){l.bad=true;return;}s.multiplier[3]=0x3f800000u;s.vectorSeen=true;
}
inline void nativeTerrainSetupPayloadEnd(const uint8_t* mem,uint32_t packet)noexcept{if(!nativeTerrainSetupSourceEnabled())return;auto& l=nativeTerrainSetupSourceLedger;if(!l.root)return;auto& s=l.pending;if(s.packet!=packet||s.payloadSeen||!nativeTerrainSetupPayload(s,nativeTerrainSetupRam(mem))){l.bad=true;return;}s.payloadSeen=true;}
inline void nativeTerrainSetupLinkEnd(const uint8_t* mem,uint32_t table,uint32_t oldTail,uint32_t tail)noexcept{
 if(!nativeTerrainSetupSourceEnabled())return;auto& l=nativeTerrainSetupSourceLedger;if(!l.root)return;auto b=nativeTerrainSetupRam(mem);if(l.sources.size()>=16||!nativeTerrainSetupLink(l.pending,b,::native_terrain::read32(b,0x4f9250),table,oldTail,tail)){l.bad=true;return;}try{l.sources.push_back(l.pending);nativeTerrainFacingSource(l.root,l.gen,l.pending.slot,l.pending.multiplier);l.pending={};}catch(...){l.bad=true;}
}
inline void nativeTerrainSetupSeal(const uint8_t* mem,uint64_t frame,const NativeTerrainSceneFrame* scene)noexcept{
 if(!nativeTerrainSetupSourceEnabled()||!scene||scene->frameId!=frame)return;auto& l=nativeTerrainSetupSourceLedger;auto b=nativeTerrainSetupRam(mem);if(!l.root||::native_terrain::read32(b,0x4f9250)!=l.root)return;
 size_t neutral=0,exact=0,types2=0,strips=0,authored=0,finite=0,inherited=0;bool bad=l.bad||l.pending.matrixSeen;
 for(const auto& s:l.sources){if(!s.linked||!nativeTerrainSetupPayload(s,b)||::native_terrain::read32(b,s.oldTail)!=0x20000000u||::native_terrain::read32(b,s.oldTail+4)!=(s.packet&0x0fffffffu)){bad=true;continue;}++exact;neutral+=nativeTerrainSetupNeutral(s);}
 for(const auto& d:scene->draws){if(!d.resource||d.descriptor>=d.resource->mesh.descriptors.size()){bad=true;continue;}if(d.resource->mesh.descriptors[d.descriptor].type!=2)continue;++types2;const auto& v=d.resource->variants;for(size_t i=0;i<v.strips.size();++i){if(v.strips[i].descriptor!=d.descriptor)continue;++strips;auto s=nativeTerrainType2StripState(v,d.resource->bytes,i);if(!s){bad=true;continue;}if(s->authored){++authored;finite+=s->finite;}else ++inherited;}}
 static unsigned n{};static bool previousBad{};const bool changed=bad!=previousBad;previousBad=bad;if(scene->draws.size()&&((++n<=8)||n%120==0||changed)){
  std::fprintf(stderr,"[native-terrain-setup-source] frame=%llu root_gen=%llu root=%x draws=%zu type2=%zu strips=%zu authored=%zu finite=%zu inherited_unknown=%zu setup=%zu exact=%zu neutral=%zu bad=%u omission=0\n",(unsigned long long)frame,(unsigned long long)l.gen,l.root,scene->draws.size(),types2,strips,authored,finite,inherited,l.sources.size(),exact,neutral,unsigned(bad));
  for(const auto& s:l.sources)std::fprintf(stderr,"[native-terrain-setup-receipt] frame=%llu slot=%u packet=%x tail=%x source=%x multiplier=%08x,%08x,%08x,%08x linked=%u\n",(unsigned long long)frame,s.slot,s.packet,s.tail,s.source,s.multiplier[0],s.multiplier[1],s.multiplier[2],s.multiplier[3],unsigned(s.linked));}
}
}

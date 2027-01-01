#pragma once
// Native source-facing planes for original terrain strip admission, not VU execution.
#include "native_terrain_variants.h"
#include "native_scene_mode.h"
#include <array>
#include <bit>
#include <cmath>
#include <limits>
#include <optional>
namespace drakengard {
inline bool nativeTerrainFacingDynamicEnabled()noexcept{static const bool e=[](){const auto* a=std::getenv("DRAKENGARD_NATIVE_TERRAIN_PAIRED_DYNAMIC");const auto* b=std::getenv("DRAKENGARD_NATIVE_TERRAIN_PAIRED_DIRECT");return a&&a[0]=='1'&&!a[1]&&b&&b[0]=='1'&&!b[1];}();return e&&nativeRenderExclusive();}
using NativeTerrainFacingWords=std::array<uint32_t,4>;
struct NativeTerrainFacingPlane {NativeTerrainFacingWords words{};bool bypass{},valid{};};
inline bool nativeTerrainFacingFinite(const NativeTerrainFacingWords& w)noexcept{for(auto v:w)if(!std::isfinite(std::bit_cast<float>(v)))return false;return true;}
inline NativeTerrainFacingPlane nativeTerrainFacingPlane(std::span<const uint8_t> b,uint32_t flags,uint32_t off,uint32_t expectedCode)noexcept{
 if(flags==4096u)return {{},true,true};if(flags!=0u||off<4u||off==::native_terrain::noOffset||!::native_terrain::fits(off,16,b.size())||::native_terrain::read32(b,off-4)!=expectedCode)return {};
 NativeTerrainFacingPlane p;for(unsigned i=0;i<4;++i)p.words[i]=::native_terrain::read32(b,off+i*4);p.valid=nativeTerrainFacingFinite(p.words);return p;
}
inline NativeTerrainFacingPlane nativeTerrainFacingVariant(const ::native_terrain::VariantMesh& v,std::span<const uint8_t> b,size_t i)noexcept{
 if(i>=v.strips.size())return {};const auto& s=v.strips[i];if(s.tagFlags==4096u)return {{},true,true};
 if(s.type==0x20000u)return nativeTerrainFacingPlane(b,s.tagFlags,s.stateOffset,0x6c018001u);
 if((s.type!=2u&&s.type!=0x100u)||s.batchIndex>=v.batches.size())return {};const auto& a=v.batches[s.batchIndex];if(a.type!=s.type||a.descriptor!=s.descriptor||i<a.firstStrip||i-a.firstStrip>=a.stripCount)return {};
 const auto j=uint32_t(i-a.firstStrip)+(s.type==2u?1u:0u);if(j>=a.stateSlotOffsets.size())return {};return nativeTerrainFacingPlane(b,s.tagFlags,a.stateSlotOffsets[j],0x6c010000u|(0xc00cu+j));
}
inline NativeTerrainFacingPlane nativeTerrainFacingOrdinary(const ::native_terrain::Strip& s,std::span<const uint8_t> b)noexcept{return nativeTerrainFacingPlane(b,s.tagFlags,s.stateOffset,0x6c018001u);}
// Source arithmetic: each product rounded/normalized, then plane.w + zero,
// add z, y, x separately. Last exact sign (including a negative zero/underflow)
// is original MAC W sign bit0x10; no approximate dot/FMA or epsilon.
inline float nativeTerrainFacingRound(long double x)noexcept{
 const auto a=std::fabs(x);if(a==0||a<std::numeric_limits<float>::min())return std::copysign(0.0f,float(x));if(a>std::numeric_limits<float>::max())return std::copysign(std::numeric_limits<float>::max(),float(x));return float(x);
}
inline float nativeTerrainFacingInput(uint32_t w)noexcept{if((w&0x7f800000u)==0)w&=0x80000000u;return std::bit_cast<float>(w);}
inline std::optional<bool> nativeTerrainFacingVisible(const NativeTerrainFacingPlane& p,const NativeTerrainFacingWords& camera)noexcept{
 if(!p.valid)return {};if(p.bypass)return true;if(!nativeTerrainFacingFinite(camera)||camera[3]!=0x3f800000u)return {};
 std::array<float,3> product{};for(unsigned i=0;i<3;++i)product[i]=nativeTerrainFacingRound((long double)nativeTerrainFacingInput(p.words[i])*nativeTerrainFacingInput(camera[i]));
 float a=nativeTerrainFacingRound((long double)nativeTerrainFacingInput(p.words[3])+0.0L);
 a=nativeTerrainFacingRound((long double)a+product[2]);a=nativeTerrainFacingRound((long double)a+product[1]);const long double exact=(long double)a+product[0];return !std::signbit(exact);
}
struct NativeTerrainFacingAlias {uint32_t id{};NativeTerrainFacingPlane plane;};
struct NativeTerrainFacingLedger {uint32_t root{};uint64_t generation{};std::array<std::optional<NativeTerrainFacingWords>,3> camera;bool bad{};};
inline thread_local NativeTerrainFacingLedger nativeTerrainFacingLedger;
inline void nativeTerrainFacingRoot(uint32_t root,uint64_t generation)noexcept{if(!nativeTerrainFacingDynamicEnabled())return;nativeTerrainFacingLedger={};nativeTerrainFacingLedger.root=root;nativeTerrainFacingLedger.generation=generation;}
inline void nativeTerrainFacingSource(uint32_t root,uint64_t generation,uint32_t slot,const NativeTerrainFacingWords& w)noexcept{
 if(!nativeTerrainFacingDynamicEnabled())return;auto& l=nativeTerrainFacingLedger;const unsigned pass=slot==3?0u:slot==5?1u:slot==10?2u:3u;
 if(!root||root!=l.root||generation!=l.generation||pass>=3||l.camera[pass]||!nativeTerrainFacingFinite(w)||w[3]!=0x3f800000u){l.bad=true;return;}l.camera[pass]=w;
}
inline std::optional<NativeTerrainFacingWords> nativeTerrainFacingCamera(std::span<const uint8_t> ram,unsigned pass)noexcept{
 const auto& l=nativeTerrainFacingLedger;if(!nativeTerrainFacingDynamicEnabled()||l.bad||!l.generation||pass>=3||!::native_terrain::fits(0x4f9250u,4,ram.size())||::native_terrain::read32(ram,0x4f9250u)!=l.root)return {};return l.camera[pass];
}
}

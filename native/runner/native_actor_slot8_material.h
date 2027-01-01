#pragma once
#include "native_material.h"
namespace drakengard {
// Source-file ZIM descriptor validation, not live GIF decoding. Actual
// upload dimensions, pixel format and CT32 CLUT geometry must agree with
// selected native material, TEX0 and source sampler; generic parse is not proof.
inline bool nativeActorSlot8TextureExact(std::span<const uint8_t>b,const NativeMaterialTexture&t,bool knownH1Rect=false)noexcept {
 if(!t.width||!t.height||t.width>4096||t.height>4096||!t.csm1||(t.bitsPerTexel!=4&&t.bitsPerTexel!=8)||t.texelOffset<NativeMaterialTexelOffset)return false;
 const size_t entry=size_t(t.texelOffset)-NativeMaterialTexelOffset;
 if(!nativeMaterialRangeFits(entry,t.entrySize,b.size())||t.entrySize<0x160u)return false;
 const auto z=b.subspan(entry,t.entrySize);if(nativeMaterialU32(z,0)!=0x4d495a77u)return false;
 const auto tex0=nativeMaterialU64(z,0x38);const auto psm=uint32_t((tex0>>20)&63u);const uint32_t pal=nativeMaterialU32(z,0x48),expectedPsm=t.bitsPerTexel==4?NativeMaterialPsmT4:NativeMaterialPsmT8;
 const uint32_t logicalW=1u<<((tex0>>26)&15u),logicalH=1u<<((tex0>>30)&15u);const uint64_t expectedTexels=(uint64_t(t.width)*t.height*t.bitsPerTexel+7u)/8u;const uint32_t expectedPalette=t.bitsPerTexel==4?64u:1024u;
 if(psm!=expectedPsm||((tex0>>51)&15u)||((tex0>>55)&1u)||((tex0>>56)&31u)||((tex0>>34)&7u)!=1u||nativeMaterialU16(z,0x2c)!=t.width||nativeMaterialU16(z,0x2e)!=t.height||nativeMaterialU32(z,0x34)!=t.texelSize||nativeMaterialU32(z,0x4c)!=t.paletteSize||expectedTexels!=t.texelSize||t.texelSize%16u||expectedPalette!=t.paletteSize)return false;
 const bool pot=(t.width&(t.width-1u))==0u&&(t.height&(t.height-1u))==0u&&logicalW==t.width&&logicalH==t.height;
 const bool rect=knownH1Rect&&t.bitsPerTexel==8u&&t.width==384u&&t.height==256u&&logicalW==512u&&logicalH==256u&&((tex0>>14)&63u)==6u;
 if(!pot&&!rect)return false;
 if(!nativeMaterialRangeFits(NativeMaterialTexelOffset,t.texelSize,z.size())||uint64_t(pal)!=0x180ull+t.texelSize||!nativeMaterialRangeFits(pal,size_t(0xa0u)+t.paletteSize,z.size())||uint64_t(entry)+pal+0xa0u!=t.paletteOffset)return false;
 // Exact authored ZIM upload register fields (the same source ABI used by
 // native HUD/menu asset validation), not dimensions inferred from byte size.
 if(nativeMaterialU32(z,0x120)!=t.width||nativeMaterialU32(z,0x124)!=t.height||((nativeMaterialU64(z,0xe0)>>56)&63u)!=psm||nativeMaterialU32(z,pal+0x60)!=(t.bitsPerTexel==4?8u:16u)||nativeMaterialU32(z,pal+0x64)!=(t.bitsPerTexel==4?2u:16u)||((nativeMaterialU64(z,pal+0x20)>>56)&63u)!=0u)return false;
 return (nativeMaterialU32(z,0x140)&0xffffu)==t.texelSize/16u+1u&&nativeMaterialU64(z,0x150)==(0x0800000000008000ull|t.texelSize/16u)&&(nativeMaterialU32(z,pal+0x80)&0xffffu)==t.paletteSize/16u+1u&&nativeMaterialU64(z,pal+0x90)==(0x0800000000008000ull|t.paletteSize/16u);
}
}

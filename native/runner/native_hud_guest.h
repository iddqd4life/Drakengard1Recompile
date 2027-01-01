#pragma once
#include "native_hud_rect.h"

namespace drakengard {
// Numeric identity suitable for matching a relocated wZIM to an original
// independently parsed FPK entry. Never hash mutable guest upload headers.
// This is an optional diagnostic content fingerprint, not asset extraction.
inline bool nativeHudContentIdentity(std::span<const uint8_t> bytes,const NativeHudTexture& t,uint64_t& identity) noexcept {
    if (!nativeHudRange(t.texelOffset,t.texelBytes,bytes.size()) || !nativeHudRange(t.paletteOffset,t.paletteBytes,bytes.size()) ||
        !t.texelBytes || t.texelBytes>1024*1024 || !t.paletteBytes || t.paletteBytes>1024) return false;
    uint64_t hash=14695981039346656037ull;
    auto add=[&](uint8_t v){hash=(hash^v)*1099511628211ull;};
    add(uint8_t(t.width));add(uint8_t(t.width>>8));add(uint8_t(t.height));add(uint8_t(t.height>>8));add(t.bitsPerTexel);
    for(auto b:bytes.subspan(t.texelOffset,t.texelBytes))add(b);
    for(auto b:bytes.subspan(t.paletteOffset,t.paletteBytes))add(b);
    identity=hash;return true;
}
// Guest descriptor validation is intentionally independent of packet headers:
// fn_2a7904 relocates some upload addresses; source payload offsets/dimensions
// still describe the file. Restrict to indexed single-image wZIM layouts that
// match the already verified disk parser; reject unknown variants noisily but
// only a bounded number of times in the opt-in diagnostic.
inline bool readNativeHudGuestTexture(std::span<const uint8_t> ram,uint32_t address,NativeHudTexture& out) noexcept {
    if (address<0x10000 || !nativeHudRange(address,0x160,ram.size()))return false;
    const auto z=ram.subspan(address);
    if(nativeHudU32(z,0)!=0x4d495a77)return false;
    const auto width=nativeHudU16(z,0x2c),height=nativeHudU16(z,0x2e);
    const auto pixels=nativeHudU32(z,0x34),palette=nativeHudU32(z,0x48),palBytes=nativeHudU32(z,0x4c);
    const auto tex0=nativeHudU64(z,0x38);const auto psm=(tex0>>20)&63;
    if ((psm!=19&&psm!=20)||((tex0>>51)&15)||((tex0>>55)&1)||((tex0>>56)&31)||!width||!height||width>4096||height>4096)return false;
    const uint8_t bits=psm==20?4:8;const auto expected=(uint64_t(width)*height*bits+7)/8;
    if(pixels!=((expected+15)&~uint64_t(15))||pixels>1024*1024||palBytes!=(bits==4?64u:1024u)||
       palette<uint64_t(0x160)+pixels||!nativeHudRange(palette,0xa0+palBytes,z.size())||!nativeHudRange(0x160,pixels,z.size()))return false;
    out={address,uint32_t(uint64_t(palette)+0xa0+palBytes),address+0x160,pixels,address+palette+0xa0,palBytes,width,height,bits};return true;
}
// Known wrappers all save their caller return address at stack+0xa0 before
// calling the lower-level rectangle builder with exactly the same SP.
template<class ReadWord>
inline uint32_t nativeHudOuterCaller(std::span<const uint32_t,32> gpr,ReadWord&& readWord) noexcept {
    const uint32_t caller=gpr[31];uint32_t outer=0;
    if ((caller==0x2a9e60 || caller==0x2aa184 || caller==0x2a9f6c || caller==0x2aa28c) &&
        gpr[29]<=UINT32_MAX-0xa0 && readWord(gpr[29]+0xa0,outer)) return outer;
    return caller;
}
}

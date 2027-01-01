#pragma once

#include "native_material.h"
#include <vector>

namespace drakengard {

struct NativeActorMaterialFailure {uint32_t code{},row{UINT32_MAX},psm{},width{},height{},texelSize{},paletteSize{};};
struct NativeActorMaterialArchive {
    uint32_t tableOffset{}, dataOffset{}, extent{};
    std::vector<NativeMaterialTexture> textures;
};

// Input starts at the real FPK header, not its name string at +0x40.
// When guestBase is nonzero, validate each relocated address before ignoring it.
// All GPU byte offsets are relative to the beginning of this FPK.
inline bool parseNativeActorMaterials(std::span<const uint8_t> fpk, uint32_t guestBase,
                                      NativeActorMaterialArchive& result,NativeActorMaterialFailure* failure=nullptr) {
    NativeActorMaterialFailure info{};if(failure)*failure={};const auto fail=[&](uint32_t code){info.code=code;if(failure)*failure=info;return false;};
    constexpr uint32_t MaxCount = 256;
    if (fpk.size() < 0x49 || nativeMaterialU32(fpk,0) != 0x006b7066u ||
        std::string_view(reinterpret_cast<const char*>(fpk.data()+0x40),9) != "alltx.bin") return fail(1);
    const uint32_t count = nativeMaterialU32(fpk,8), table = nativeMaterialU32(fpk,0x14),
                   data = nativeMaterialU32(fpk,0x28), payload = nativeMaterialU32(fpk,0x2c);
    if (!count || count > MaxCount || table < 0x49 || table > data ||
        uint64_t(count)*16 > data-table || !payload ||
        !nativeMaterialRangeFits(data,payload,fpk.size()) ||
        uint64_t(data)+payload > UINT32_MAX) return fail(2);
    NativeActorMaterialArchive parsed{table,data,data+payload,{}};
    parsed.textures.reserve(count);
    for (uint32_t i=0; i<count; ++i) {
        info={};info.row=i;const size_t record = size_t(table)+i*16;
        const uint32_t relocated = nativeMaterialU32(fpk,record), rel = nativeMaterialU32(fpk,record+4),
                       bytes = nativeMaterialU32(fpk,record+8);
        if (nativeMaterialU32(fpk,record+12) != 0x007a696du || bytes < 0x50 ||
            !nativeMaterialRangeFits(rel,bytes,payload)) return fail(3);
        const size_t entry = size_t(data)+rel;
        if (relocated && (!guestBase || uint64_t(guestBase)+entry != relocated)) return fail(4);
        if (nativeMaterialU32(fpk,entry) != 0x4d495a77u) return fail(5);
        const uint16_t width = nativeMaterialU16(fpk,entry+0x2c),
                       height = nativeMaterialU16(fpk,entry+0x2e);
        const uint32_t texelSize = nativeMaterialU32(fpk,entry+0x34),
                       paletteRel = nativeMaterialU32(fpk,entry+0x48),
                       paletteSize = nativeMaterialU32(fpk,entry+0x4c);
        const uint64_t tex0 = nativeMaterialU64(fpk,entry+0x38);
        const uint32_t psm=uint32_t((tex0>>20)&63u);const bool indexed4=psm==NativeMaterialPsmT4;
        const uint32_t expectedPalette=indexed4?64u:NativeMaterialPaletteBytes;
        const uint64_t sourcePixels=uint64_t(width)*height,expectedTexels=indexed4?(sourcePixels+1)/2:sourcePixels;
        info.psm=psm;info.width=width;info.height=height;info.texelSize=texelSize;info.paletteSize=paletteSize;
        // Actual Aerial alltx indexed4 resources use tightly packed nibbles,
        // CSM1 32-bit 8x2 CLUT and exact POT dimensions. Keep existing indexed8
        // H1 rectangular support and reject unknown indexed4 addressing.
        if (!width || !height || expectedTexels != texelSize || texelSize%16 ||
            uint64_t(paletteRel) != 0x180ull+texelSize || paletteSize != expectedPalette ||
            (psm!=NativeMaterialPsmT8&&!indexed4) || ((tex0>>55)&1u) ||
            (indexed4&&(((tex0>>51)&15u)||((tex0>>56)&31u)||(1u<<((tex0>>26)&15u))!=width||(1u<<((tex0>>30)&15u))!=height)) ||
            uint64_t(NativeMaterialTexelPacketOffset)+0x18 > bytes ||
            uint64_t(paletteRel)+NativeMaterialPaletteImageOffset+0x18 > bytes ||
            uint64_t(NativeMaterialTexelOffset)+texelSize > bytes ||
            uint64_t(paletteRel)+NativeMaterialPaletteDataOffset+paletteSize > bytes) return fail(6);
        const size_t texPacket = entry+NativeMaterialTexelPacketOffset;
        const size_t palPacket = entry+paletteRel+NativeMaterialPaletteImageOffset;
        if ((nativeMaterialU32(fpk,texPacket)&0xffffu) != texelSize/16+1 ||
            nativeMaterialU64(fpk,texPacket+0x10) != (0x0800000000008000ull | (texelSize/16)) ||
            (nativeMaterialU32(fpk,palPacket)&0xffffu) != expectedPalette/16+1 ||
            nativeMaterialU64(fpk,palPacket+0x10) != (0x0800000000008000ull | (expectedPalette/16)) ||
            (indexed4&&(nativeMaterialU32(fpk,entry+paletteRel+0x60)!=8||nativeMaterialU32(fpk,entry+paletteRel+0x64)!=2))) return fail(7);
        parsed.textures.push_back({rel,bytes,uint32_t(entry+NativeMaterialTexelOffset),texelSize,
            uint32_t(entry+paletteRel+NativeMaterialPaletteDataOffset),paletteSize,width,height,true,uint8_t(indexed4?4:8)});
    }
    result = std::move(parsed);
    return true;
}

} // namespace drakengard


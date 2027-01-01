#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <vector>

namespace drakengard {

// A disk FPK containing indexed wZIM sprites, as used by d2d.bin and map_a*.bin.
// All byte offsets refer to the unchanged, owned pack bytes. The CPU validates
// metadata/ranges; the GPU resolves indices, CLUT, layout and composition.
struct NativeHudTexture {
    uint32_t entryOffset{}, entrySize{}, texelOffset{}, texelBytes{}, paletteOffset{}, paletteBytes{};
    uint16_t width{}, height{};
    uint8_t bitsPerTexel{};
};

inline bool nativeHudRange(size_t of, size_t count, size_t size) noexcept {
    return of <= size && count <= size - of;
}
inline uint16_t nativeHudU16(std::span<const uint8_t> b, size_t p) noexcept {
    return uint16_t(b[p]) | (uint16_t(b[p+1]) << 8u);
}
inline uint32_t nativeHudU32(std::span<const uint8_t> b, size_t p) noexcept {
    return uint32_t(nativeHudU16(b,p)) | (uint32_t(nativeHudU16(b,p+2)) << 16u);
}
inline uint64_t nativeHudU64(std::span<const uint8_t> b, size_t p) noexcept {
    return uint64_t(nativeHudU32(b,p)) | (uint64_t(nativeHudU32(b,p+4)) << 32u);
}

inline bool parseNativeHudPack(std::span<const uint8_t> pack,
                               std::vector<NativeHudTexture>& result) {
    constexpr uint32_t FpkMagic=0x006b7066, ZimMagic=0x4d495a77, ZimType=0x007a696d;
    constexpr uint32_t Texels=0x160, PaletteHeader=0xa0;
    if (pack.size() < 0x80 || pack.size() > UINT32_MAX ||
        nativeHudU32(pack,0)!=FpkMagic || nativeHudU32(pack,0xc)!=16) return false;
    const auto count=nativeHudU32(pack,8), table=nativeHudU32(pack,0x10),
               data=nativeHudU32(pack,0x28);
    if (!count || count > 4096 || table < 0x80 || data < table ||
        uint64_t(count)*16 > data-table || data > pack.size()) return false;
    std::vector<NativeHudTexture> parsed;
    parsed.reserve(count);
    size_t previousEnd=data;
    for (uint32_t i=0; i<count; ++i) {
        const size_t row=table+size_t(i)*16;
        const auto relative=nativeHudU32(pack,row+4), size=nativeHudU32(pack,row+8);
        if (nativeHudU32(pack,row)!=0 || nativeHudU32(pack,row+12)!=ZimType ||
            relative > pack.size()-data || size<Texels) return false;
        const size_t entry=size_t(data)+relative;
        if (entry<previousEnd || !nativeHudRange(entry,size,pack.size())) return false;
        previousEnd=entry+size;
        const auto z=pack.subspan(entry,size);
        if (nativeHudU32(z,0)!=ZimMagic) return false;
        const uint16_t width=nativeHudU16(z,0x2c), height=nativeHudU16(z,0x2e);
        const uint32_t texelBytes=nativeHudU32(z,0x34), pal=nativeHudU32(z,0x48),
                       paletteBytes=nativeHudU32(z,0x4c);
        const auto tex0=nativeHudU64(z,0x38);
        const auto psm=(tex0>>20)&63;
        if ((psm!=19 && psm!=20) || ((tex0>>51)&15)!=0 ||
            ((tex0>>55)&1)!=0 || ((tex0>>56)&31)!=0 || !width || !height ||
            width>4096 || height>4096) return false;
        const uint8_t bits=psm==20 ? 4 : 8;
        const uint64_t pixels=uint64_t(width)*height;
        const uint64_t exact=(pixels*bits+7)/8;
        if (texelBytes!=((exact+15)&~uint64_t(15)) ||
            paletteBytes!=(bits==4 ? 64u : 1024u) ||
            !nativeHudRange(Texels,texelBytes,size) ||
            pal < uint64_t(Texels)+texelBytes ||
            !nativeHudRange(pal,PaletteHeader+paletteBytes,size))
            return false;
        // These are static asset-file upload descriptors, not live GIF replay.
        // Confirm that both payload ranges match the recorded transfer dimensions
        // and byte counts, including the final qword's possible padding.
        if (nativeHudU32(z,0x120)!=width || nativeHudU32(z,0x124)!=height ||
            ((nativeHudU64(z,0xe0)>>56)&0x3f)!=psm ||
            (nativeHudU32(z,pal+0x60)!=(bits==4 ? 8u : 16u)) ||
            (nativeHudU32(z,pal+0x64)!=(bits==4 ? 2u : 16u)) ||
            ((nativeHudU64(z,pal+0x20)>>56)&0x3f)!=0 ||
            (nativeHudU32(z,0x140)&0xffff)!=texelBytes/16+1 ||
            nativeHudU64(z,0x150)!=(0x0800000000008000ull | (texelBytes/16)) ||
            (nativeHudU32(z,pal+0x80)&0xffff)!=paletteBytes/16+1 ||
            nativeHudU64(z,pal+0x90)!=(0x0800000000008000ull | (paletteBytes/16)))
            return false;
        parsed.push_back({uint32_t(entry),size,uint32_t(entry+Texels),texelBytes,
                          uint32_t(entry+size_t(pal)+PaletteHeader),paletteBytes,
                          width,height,bits});
    }
    result=std::move(parsed);
    return true;
}

// Standalone native HUD shader input: raw archive bytes uploaded once as a
// uint-word SSBO, zero padded to a word if necessary. Sprite metadata is uniform
// or instance data. Sample returns *raw* RGBA bytes; caller must select original
// modulation, alpha-test/blend equation and filtering from the UI draw input.
//
// PSMT4 payload rows transfer 8x2 CLUT: entries are linear in the payload.
// PSMT8 CLUT transfer is 16x16 and CSM1 swaps index bits 3 and 4.
// Pixel color equivalence still requires an in-game comparison.
inline constexpr std::string_view nativeHudSampleGlsl=R"GLSL(
layout(std430,binding=0) readonly buffer NativeHudBytes { uint nativeHudWords[]; };
uint nativeHudByte(uint offset) {
    return (nativeHudWords[offset >> 2u] >> ((offset & 3u) * 8u)) & 255u;
}
uvec4 sampleNativeHudRaw(uint texelOffset, uint paletteOffset,
                        uint bits, uint width, uvec2 xy) {
    uint linearTexel = xy.y * width + xy.x;
    uint index;
    if (bits == 4u) {
        index = (nativeHudByte(texelOffset + (linearTexel >> 1u)) >>
                ((linearTexel & 1u) * 4u)) & 15u;
    } else {
        index = nativeHudByte(texelOffset + linearTexel);
        index = (index & 0xe7u) | ((index & 8u) << 1u) | ((index & 16u) >> 1u);
    }
    uint c = paletteOffset + index * 4u;
    return uvec4(nativeHudByte(c),nativeHudByte(c+1u),
                 nativeHudByte(c+2u),nativeHudByte(c+3u));
}
)GLSL";
} // namespace drakengard


#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

namespace drakengard {

inline constexpr std::size_t NativeMaterialTextureCount = 7;

struct NativeMaterialTexture {
    uint32_t entryOffset{};
    uint32_t entrySize{};
    uint32_t texelOffset{};
    uint32_t texelSize{};
    uint32_t paletteOffset{};
    uint32_t paletteSize{};
    uint16_t width{};
    uint16_t height{};
    bool csm1{};uint8_t bitsPerTexel{8};
};

using NativeMaterialTable = std::array<NativeMaterialTexture, NativeMaterialTextureCount>;

inline constexpr uint32_t NativeMaterialTableOffset = 0x40;
inline constexpr uint32_t NativeMaterialDataOffset = 0xc0;
inline constexpr uint32_t NativeMaterialTexelPacketOffset = 0x140;
inline constexpr uint32_t NativeMaterialTexelOffset = 0x160;
inline constexpr uint32_t NativeMaterialPaletteImageOffset = 0x80;
inline constexpr uint32_t NativeMaterialPaletteDataOffset = 0xa0;
inline constexpr uint32_t NativeMaterialPaletteBytes = 0x400;
inline constexpr uint32_t NativeMaterialPsmT8 = 19, NativeMaterialPsmT4 = 20;

inline uint16_t nativeMaterialU16(std::span<const uint8_t> bytes, std::size_t offset) noexcept {
    return uint16_t(bytes[offset]) | uint16_t(bytes[offset + 1]) << 8;
}

inline uint32_t nativeMaterialU32(std::span<const uint8_t> bytes, std::size_t offset) noexcept {
    return uint32_t(bytes[offset]) | uint32_t(bytes[offset + 1]) << 8 |
           uint32_t(bytes[offset + 2]) << 16 | uint32_t(bytes[offset + 3]) << 24;
}

inline uint64_t nativeMaterialU64(std::span<const uint8_t> bytes, std::size_t offset) noexcept {
    return uint64_t(nativeMaterialU32(bytes, offset)) |
           uint64_t(nativeMaterialU32(bytes, offset + 4)) << 32;
}

inline bool nativeMaterialRangeFits(std::size_t offset, std::size_t size,
                                    std::size_t limit) noexcept {
    return offset <= limit && size <= limit - offset;
}

// Offsets in the table are relative to the payload at alltx+0xc0.
inline bool parseNativeMaterial(std::span<const uint8_t> alltx,
                                NativeMaterialTable& result) noexcept {
    if (!nativeMaterialRangeFits(NativeMaterialTableOffset,
                                 NativeMaterialTextureCount * 16, alltx.size()) ||
        alltx.size() < NativeMaterialDataOffset) return false;

    NativeMaterialTable parsed{};
    for (std::size_t i = 0; i < parsed.size(); ++i) {
        const std::size_t table = NativeMaterialTableOffset + i * 16;
        const uint32_t reserved = nativeMaterialU32(alltx, table);
        const uint32_t relative = nativeMaterialU32(alltx, table + 4);
        const uint32_t entrySize = nativeMaterialU32(alltx, table + 8);
        const uint32_t tag = nativeMaterialU32(alltx, table + 12);
        if (reserved != 0 || tag != 0x007a696du || !entrySize) return false;

        if (relative > alltx.size() - NativeMaterialDataOffset) return false;
        const std::size_t entry = std::size_t(NativeMaterialDataOffset) + relative;
        if (!nativeMaterialRangeFits(entry, entrySize, alltx.size()) ||
            !nativeMaterialRangeFits(entry, 0x50, alltx.size()) ||
            nativeMaterialU32(alltx, entry) != 0x4d495a77u) return false;

        const uint16_t width = nativeMaterialU16(alltx, entry + 0x2c);
        const uint16_t height = nativeMaterialU16(alltx, entry + 0x2e);
        const uint32_t texelSize = nativeMaterialU32(alltx, entry + 0x34);
        const uint32_t paletteRelative = nativeMaterialU32(alltx, entry + 0x48);
        const uint32_t paletteSize = nativeMaterialU32(alltx, entry + 0x4c);
        const uint64_t tex0 = nativeMaterialU64(alltx, entry + 0x38);
        const uint64_t pixelCount = uint64_t(width) * height;
        if (!width || !height || pixelCount != texelSize || texelSize % 16 != 0 ||
            uint64_t(paletteRelative) != 0x180ull + texelSize ||
            paletteSize != NativeMaterialPaletteBytes) return false;
        if (uint64_t(NativeMaterialTexelPacketOffset) + 0x18 > entrySize ||
            uint64_t(paletteRelative) + NativeMaterialPaletteImageOffset + 0x18 > entrySize ||
            uint64_t(NativeMaterialTexelOffset) + texelSize > entrySize ||
            uint64_t(paletteRelative) + NativeMaterialPaletteDataOffset + paletteSize > entrySize)
            return false;

        const bool csm1 = ((tex0 >> 55) & 1u) == 0;
        if (((tex0 >> 20) & 0x3fu) != NativeMaterialPsmT8 || !csm1) return false;
        const uint64_t texelGif = nativeMaterialU64(alltx, entry + NativeMaterialTexelPacketOffset + 0x10);
        const uint64_t paletteGif = nativeMaterialU64(
            alltx, entry + paletteRelative + NativeMaterialPaletteImageOffset + 0x10);
        const uint32_t texelQwc = nativeMaterialU32(alltx, entry + NativeMaterialTexelPacketOffset) & 0xffffu;
        const uint32_t paletteQwc = nativeMaterialU32(
            alltx, entry + paletteRelative + NativeMaterialPaletteImageOffset) & 0xffffu;
        if (texelQwc != texelSize / 16 + 1 ||
            texelGif != (0x0800000000008000ull | (texelSize / 16)) ||
            paletteQwc != NativeMaterialPaletteBytes / 16 + 1 ||
            paletteGif != 0x0800000000008040ull) return false;

        const std::size_t texel = entry + NativeMaterialTexelOffset;
        const std::size_t palette = entry + paletteRelative + NativeMaterialPaletteDataOffset;
        if (texel > std::numeric_limits<uint32_t>::max() ||
            palette > std::numeric_limits<uint32_t>::max()) return false;

        parsed[i] = {relative, entrySize, static_cast<uint32_t>(texel), texelSize,
                     static_cast<uint32_t>(palette), paletteSize, width, height, csm1};
    }

    result = parsed;
    return true;
}

// Concatenate into a GPU shader that binds the original alltx bytes as uint words at binding 5.
inline constexpr std::string_view nativeMaterialGlsl = R"GLSL(
layout(std430,binding=5) readonly buffer NativeMaterialBytes { uint nativeMaterialWords[]; };
uint nativeMaterialByte(uint offset) {
    return (nativeMaterialWords[offset >> 2u] >> ((offset & 3u) * 8u)) & 255u;
}
vec4 sampleNativeMaterial(uint texelByteOffset, uint paletteByteOffset, uint linearTexel,uint bits) {
    uint index;
    if(bits==4u)index=(nativeMaterialByte(texelByteOffset+(linearTexel>>1u))>>((linearTexel&1u)*4u))&15u;
    else {index=nativeMaterialByte(texelByteOffset+linearTexel);
        // PSMT8 CSM1 swaps CLUT address bits 3 and 4; indexed4 8x2 CLUT is linear.
        index=(index&0xe7u)|((index&8u)<<1u)|((index&16u)>>1u);}

    uint color = paletteByteOffset + index * 4u;
    return vec4(nativeMaterialByte(color), nativeMaterialByte(color + 1u),
                nativeMaterialByte(color + 2u), nativeMaterialByte(color + 3u)) / 255.0;
}
vec4 sampleNativeMaterial(uint texelByteOffset,uint paletteByteOffset,uint linearTexel){return sampleNativeMaterial(texelByteOffset,paletteByteOffset,linearTexel,8u);}
)GLSL";

} // namespace drakengard

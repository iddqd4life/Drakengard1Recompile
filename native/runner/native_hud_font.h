#pragma once

#include "native_hud_scene.h"
#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace drakengard {

// Original PAL RU built-in font from the user's boot ELF. This synthetic
// archive ID is deliberately outside the disc FPK root-index namespace.
inline constexpr uint32_t NativeHudBuiltinFontRootIndex=0xfffffff0u;
inline constexpr uint32_t NativeHudBuiltinFontVa=0x411380u;
inline constexpr uint32_t NativeHudBuiltinFontExtent=0x8210u;
inline constexpr uint64_t NativeHudBuiltinFontHash=0x4042153a0b7df579ull;
struct NativeHudGlyphRecord {
    int16_t metric{}, packedIndex{};
    bool sentinel() const noexcept {return packedIndex==-1;}
};
struct NativeHudBuiltinFont {
    NativeHudArchiveRef archive;
    std::array<NativeHudGlyphRecord,256> records{};
};
struct NativeHudGlyphInput {
    uint32_t code{}, gameCaller{};
    int32_t destinationX16{},destinationY16{},destinationSize{};
    uint32_t depth{},r{},g{},b{},alpha{};
};
enum class NativeHudGlyphResolve : uint8_t { Draw, Skip, Invalid };

inline uint64_t nativeHudFontHash(std::span<const uint8_t> bytes) noexcept {
    uint64_t h=14695981039346656037ull;
    for(uint8_t b:bytes)h=(h^b)*1099511628211ull;
    return h;
}

// Original fn2a57b4: low two bits for even packedIndex, high two bits
// for odd; each palette entry white RGB and GS nominal alpha 0..128.
// ELF GP-relative constant 0x422aaaaa, EE CVT.W.S truncates toward zero.
inline constexpr std::array<uint8_t,4> NativeHudFontAlpha{0,42,85,127};
inline uint8_t nativeHudFontCoverage(uint8_t nibble,bool odd) noexcept {
    return NativeHudFontAlpha[(nibble>>(odd?2u:0u))&3u];
}

inline bool parseNativeHudBuiltinFont(std::span<const uint8_t> source,NativeHudBuiltinFont& output) {
    constexpr uint32_t glyphCount=224, nominal=24, bitmapRel=0x410, stride=288;
    if(source.size()!=NativeHudBuiltinFontExtent || nativeHudFontHash(source)!=NativeHudBuiltinFontHash ||
       nativeHudU32(source,0)!=0x00010136u || nativeHudU16(source,4)!=glyphCount ||
       nativeHudU16(source,6)!=nominal || nativeHudU32(source,8)!=bitmapRel ||
       nativeHudU32(source,12)!=stride)return false;
    try {
        NativeHudBuiltinFont font;
        for(size_t i=0;i<font.records.size();++i) {
            const size_t p=0x10+i*4;
            const int16_t metric=int16_t(nativeHudU16(source,p)),index=int16_t(nativeHudU16(source,p+2));
            if(metric<0 || metric>int32_t(nominal) || index<-1 || index>=int32_t(glyphCount))return false;
            font.records[i]={metric,index};
        }
        // Own the exact imported bitmap bytes, plus only the two palettes
        // generated from the original routine. Each entry shares its bitmap
        // pair block and points at the matching parity's 8x2 linear CLUT.
        std::vector<uint8_t> bytes(source.begin(),source.end());
        for(unsigned parity=0;parity<2;++parity)for(unsigned i=0;i<16;++i) {
            bytes.push_back(255);bytes.push_back(255);bytes.push_back(255);
            bytes.push_back(nativeHudFontCoverage(uint8_t(i),parity!=0));
        }
        std::vector<NativeHudTexture> textures;
        std::vector<uint64_t> ids;
        textures.reserve(glyphCount);ids.reserve(glyphCount);
        for(uint32_t index=0;index<glyphCount;++index) {
            const uint32_t block=bitmapRel+(index/2)*stride;
            NativeHudTexture t{block,stride,block,stride,NativeHudBuiltinFontExtent+(index&1u)*64u,
                               64,nominal,nominal,4};
            uint64_t id{};
            if(!nativeHudContentIdentity(bytes,t,id))return false;
            textures.push_back(t);ids.push_back(id);
        }
        font.archive=std::make_shared<const NativeHudSceneArchive>(
            NativeHudSceneArchive{NativeHudBuiltinFontRootIndex,std::move(bytes),std::move(textures),std::move(ids)});
        output=std::move(font);return true;
    } catch(...) {return false;}
}

// No hardcoded file path. Map the verified font VA through the ELF32 little
// endian program headers, not through an assumed segment file offset.
inline bool importNativeHudBuiltinFont(std::span<const uint8_t> elf,NativeHudBuiltinFont& output) {
    if(elf.size()<52 || nativeHudU32(elf,0)!=0x464c457fu || elf[4]!=1 || elf[5]!=1 ||
       nativeHudU16(elf,18)!=8)return false; // MIPS ELF32 LE
    const uint32_t phoff=nativeHudU32(elf,28);
    const uint16_t phSize=nativeHudU16(elf,42),phCount=nativeHudU16(elf,44);
    if(phSize!=32 || !phCount || phCount>64 ||
       !nativeHudRange(phoff,size_t(phSize)*phCount,elf.size()))return false;
    std::span<const uint8_t> resource;
    for(size_t i=0;i<phCount;++i) {
        const size_t p=phoff+i*phSize;
        if(nativeHudU32(elf,p)!=1)continue; // PT_LOAD
        const uint32_t off=nativeHudU32(elf,p+4),va=nativeHudU32(elf,p+8),filesz=nativeHudU32(elf,p+16);
        if(NativeHudBuiltinFontVa<va)continue;
        const uint64_t delta=uint64_t(NativeHudBuiltinFontVa)-va;
        if(delta>filesz || NativeHudBuiltinFontExtent>filesz-delta)continue;
        if(!nativeHudRange(off,filesz,elf.size()) || !resource.empty())return false;
        resource=elf.subspan(size_t(off+delta),NativeHudBuiltinFontExtent);
    }
    return !resource.empty() && parseNativeHudBuiltinFont(resource,output);
}

// Source identity check at the guest hook, independently of the packed
// command buffer or GS state. Do not retain guest addresses in submissions.
inline bool matchNativeHudGlyphSource(const NativeHudBuiltinFont& font,
        std::span<const uint8_t> ram,uint32_t guestFont,uint32_t code) noexcept {
    if(!font.archive || code>=256 || !nativeHudRange(guestFont,NativeHudBuiltinFontExtent,ram.size()))return false;
    const auto src=ram.subspan(guestFont,NativeHudBuiltinFontExtent);
    const auto ref=std::span<const uint8_t>(font.archive->bytes);
    if(!std::equal(src.begin(),src.begin()+16,ref.begin()))return false;
    const size_t record=0x10+4*code;
    if(!std::equal(src.begin()+record,src.begin()+record+4,ref.begin()+record))return false;
    const auto& g=font.records[code];
    if(g.sentinel())return true;
    if(g.packedIndex<0 || size_t(g.packedIndex)>=font.archive->textures.size())return false;
    const auto& t=font.archive->textures[g.packedIndex];
    return std::equal(src.begin()+t.texelOffset,src.begin()+t.texelOffset+t.texelBytes,ref.begin()+t.texelOffset);
}

inline NativeHudGlyphResolve resolveNativeHudGlyph(const NativeHudBuiltinFont& font,
        const NativeHudGlyphInput& in,uint32_t ordinal,NativeHudSceneSubmission& output) noexcept {
    if(!font.archive || in.code>=256)return NativeHudGlyphResolve::Invalid;
    const auto& record=font.records[in.code];
    // fn2a6708 compares signed packedIndex against -1, NOT nominal size.
    if(record.sentinel())return NativeHudGlyphResolve::Skip;
    if(record.packedIndex<0 || size_t(record.packedIndex)>=font.archive->textures.size() ||
       in.destinationSize<=0 || in.destinationSize>4096)return NativeHudGlyphResolve::Invalid;
    const size_t index=size_t(record.packedIndex);
    const auto& t=font.archive->textures[index];
    NativeHudSceneSubmission draw;
    draw.ordinal=ordinal;draw.sourceFunction=0x2a6708u;draw.gameCaller=in.gameCaller;
    draw.entryIndex=uint32_t(index);draw.contentId=font.archive->identities[index];draw.archive=font.archive;
    draw.rect.destination={float(in.destinationX16)/16.0f,float(in.destinationY16)/16.0f,
                           float(in.destinationSize),float(in.destinationSize)};
    // Existing native rect vertex shader supplies actual 0.5..23.5 endpoints.
    draw.rect.source={0,0,float(t.width),float(t.height)};
    draw.rect.rgbaScale={float(in.r&255u)/128,float(in.g&255u)/128,float(in.b&255u)/128,float(in.alpha&255u)/128};
    draw.rect.texture={t.texelOffset,t.paletteOffset,t.bitsPerTexel,t.width};
    draw.rect.textureHeight=t.height;draw.rect.depth=in.depth;
    output=std::move(draw);return NativeHudGlyphResolve::Draw;
}

} // namespace drakengard



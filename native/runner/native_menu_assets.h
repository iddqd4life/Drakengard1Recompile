#pragma once
// PRIVATE PROPOSAL: mixed native menu FPK metadata. Do not distribute original
// game bytes; import from the owner's revision-validated local disk only.
// Factor parseMenuTextureEntry into the shared HUD parser when integrating;
// strict battlefield HUD semantics remain unchanged.
#include "native_hud_guest.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <vector>

namespace drakengard {
enum class NativeMenuEntryKind : uint8_t { Empty, NonTexture, IndexedTexture };
struct NativeMenuEntry {
    uint32_t index{},typeWord{},tagWord{},offset{},size{};
    NativeMenuEntryKind kind{NativeMenuEntryKind::Empty};
    std::optional<NativeHudTexture> texture;
    uint64_t contentId{};
};
struct NativeMenuPack {
    uint32_t rootIndex{};
    std::vector<uint8_t> bytes;
    std::vector<NativeMenuEntry> entries; // vector position is the original FPK row
};
struct NativeMenuArchiveSpec {
    uint32_t rootIndex{},relativeOffset{},storedSize{},decodedSize{},rowCount{},indexedCount{};
    std::string_view decodedSha256;
};
inline constexpr std::array<NativeMenuArchiveSpec,4> nativeMenuArchiveSpecs{{
    {1075,931211264,2688642,6119904,140,135,"63f7c95b942af70f39850f6860be3b7b005f50a0b711ee55a3dfe675c34212b7"},
    {1024,920238080,4874055,6877408,234,209,"26fee4f8677323626653f1e3240ebfd995238d5511b02ff18d7845f5c5a17e00"},
    {1000,913156096,6581662,12744384,690,357,"d5ea08530cb311d8fec8929c88b83f2470ea6f2b2fd5d54bfb31b9426b337bbb"},
    // d2d is uncompressed; existing revision FNV64 from native_hud_private_import.
    {1028,925315072,312832,312832,80,80,{}}
}};
inline const NativeMenuArchiveSpec* nativeMenuSpec(uint32_t rootIndex) noexcept {
    for(const auto& s:nativeMenuArchiveSpecs)if(s.rootIndex==rootIndex)return &s;
    return nullptr;
}

inline bool parseMenuTextureEntry(std::span<const uint8_t> bytes,size_t entry,size_t size,
                                  NativeHudTexture& out,uint64_t& identity) noexcept {
    constexpr uint32_t Texels=0x160,PaletteHeader=0xa0;
    if(size<Texels||!nativeHudRange(entry,size,bytes.size())||entry>UINT32_MAX||size>UINT32_MAX)return false;
    const auto z=bytes.subspan(entry,size);
    if(nativeHudU32(z,0)!=0x4d495a77)return false;
    const auto width=nativeHudU16(z,0x2c),height=nativeHudU16(z,0x2e);
    const auto texelBytes=nativeHudU32(z,0x34),pal=nativeHudU32(z,0x48),paletteBytes=nativeHudU32(z,0x4c);
    const auto tex0=nativeHudU64(z,0x38);const auto psm=(tex0>>20)&63;
    if((psm!=19&&psm!=20)||((tex0>>51)&15)||((tex0>>55)&1)||((tex0>>56)&31)||
       !width||!height||width>4096||height>4096)return false;
    const uint8_t bits=psm==20?4:8;
    const uint64_t expected=(uint64_t(width)*height*bits+7)/8;
    if(texelBytes!=((expected+15)&~uint64_t(15))||paletteBytes!=(bits==4?64u:1024u)||
       !nativeHudRange(Texels,texelBytes,size)||pal<uint64_t(Texels)+texelBytes||
       !nativeHudRange(pal,PaletteHeader+paletteBytes,size))return false;
    // Same exact frozen upload metadata checks as parseNativeHudPack.
    if(nativeHudU32(z,0x120)!=width||nativeHudU32(z,0x124)!=height||
       ((nativeHudU64(z,0xe0)>>56)&0x3f)!=psm||
       nativeHudU32(z,pal+0x60)!=(bits==4?8u:16u)||nativeHudU32(z,pal+0x64)!=(bits==4?2u:16u)||
       ((nativeHudU64(z,pal+0x20)>>56)&0x3f)!=0||
       (nativeHudU32(z,0x140)&0xffff)!=texelBytes/16+1||
       nativeHudU64(z,0x150)!=(0x0800000000008000ull|(texelBytes/16))||
       (nativeHudU32(z,pal+0x80)&0xffff)!=paletteBytes/16+1||
       nativeHudU64(z,pal+0x90)!=(0x0800000000008000ull|(paletteBytes/16)))return false;
    NativeHudTexture t{uint32_t(entry),uint32_t(size),uint32_t(entry+Texels),texelBytes,
                       uint32_t(entry+pal+PaletteHeader),paletteBytes,width,height,bits};
    uint64_t hash=0;
    if(!nativeHudContentIdentity(bytes,t,hash))return false;
    out=t;identity=hash;return true;
}

// Generic structural parse. Unknown nontexture rows are explicit and never
// sampled, even if a future archive contains similar-looking bytes. A malformed
// row claiming indexed wZIM is a validation failure, not a fallback texture.
inline bool parseNativeMenuPack(std::span<const uint8_t> bytes,std::vector<NativeMenuEntry>& out) {
    constexpr uint32_t FpkMagic=0x006b7066, ZimType=0x007a696d;
    if(bytes.size()<0x80||bytes.size()>UINT32_MAX||nativeHudU32(bytes,0)!=FpkMagic||nativeHudU32(bytes,0xc)!=16)return false;
    const auto count=nativeHudU32(bytes,8),table=nativeHudU32(bytes,0x10),data=nativeHudU32(bytes,0x28);
    if(!count||count>4096||table<0x80||data<table||uint64_t(count)*16>data-table||data>bytes.size())return false;
    std::vector<NativeMenuEntry> rows;rows.reserve(count);
    std::vector<std::tuple<size_t,size_t,uint32_t,uint32_t>> ranges;ranges.reserve(count);
    for(uint32_t i=0;i<count;++i){
        size_t row=table+size_t(i)*16;
        uint32_t tag=nativeHudU32(bytes,row),relative=nativeHudU32(bytes,row+4),
            size=nativeHudU32(bytes,row+8),type=nativeHudU32(bytes,row+12);
        if(relative>bytes.size()-data)return false;
        size_t entry=size_t(data)+relative;
        if(!nativeHudRange(entry,size,bytes.size()))return false;
        NativeMenuEntry r{i,type,tag,uint32_t(entry),size};
        if(size){
            ranges.emplace_back(entry,entry+size,type,tag);
            if(type==ZimType){
                NativeHudTexture tex;uint64_t identity{};
                if(tag||!parseMenuTextureEntry(bytes,entry,size,tex,identity))return false;
                r.kind=NativeMenuEntryKind::IndexedTexture;r.texture=tex;r.contentId=identity;
            }else r.kind=NativeMenuEntryKind::NonTexture;
        }
        rows.push_back(std::move(r));
    }
    // Duplicate exact ranges may represent aliases; retain both table indices.
    // Reject partial overlap or conflicting type/tag metadata.
    std::sort(ranges.begin(),ranges.end());
    for(size_t i=1;i<ranges.size();++i)
        if(std::get<0>(ranges[i])<std::get<1>(ranges[i-1])&&ranges[i]!=ranges[i-1])return false;
    out=std::move(rows);return true;
}

struct NativeMenuKnownTexture {uint32_t root,index;uint64_t identity;};
// Exact content IDs independently matched to historical frame=0 menu traces.
inline constexpr std::array<NativeMenuKnownTexture,12> nativeMenuKnownTextures{{
    {1075,0,0x29fb4263fa27f4d0ull},{1075,36,0x2f25aaa8236ea958ull},
    {1075,113,0x2bd8c3d7807227edull},{1075,118,0xd433455745265282ull},
    {1075,119,0x1bbc7d1e6f577b4bull},
    {1024,6,0xdeda737381453da9ull},{1024,7,0x11f7ed7e4bf47149ull},
    {1024,198,0xd788947af6db6341ull},
    {1000,336,0x8e02edaaad5a9ef1ull},{1000,339,0xd788947af6db6341ull},
    {1028,8,0xf4922dfdbf27d46aull},{1028,54,0x75522bf86a6a8770ull}
}};
inline bool validateNativeMenuKnownMetadata(uint32_t root,std::span<const uint8_t> bytes,
                                           std::span<const NativeMenuEntry> rows) noexcept {
    const auto* spec=nativeMenuSpec(root);
    if(!spec||bytes.size()!=spec->decodedSize||rows.size()!=spec->rowCount)return false;
    size_t indexed=0;for(size_t i=0;i<rows.size();++i){
        const auto& r=rows[i];if(r.index!=i)return false;
        if(r.kind==NativeMenuEntryKind::IndexedTexture){if(!r.texture)return false;++indexed;}
        else if(r.texture||r.contentId)return false;
    }
    if(indexed!=spec->indexedCount)return false;
    for(const auto& k:nativeMenuKnownTextures)if(k.root==root)
        if(k.index>=rows.size()||rows[k.index].kind!=NativeMenuEntryKind::IndexedTexture||rows[k.index].contentId!=k.identity)return false;
    return true;
}
inline uint64_t nativeMenuFNV(std::span<const uint8_t> bytes) noexcept {
    uint64_t h=14695981039346656037ull;for(uint8_t b:bytes)h=(h^b)*1099511628211ull;return h;
}
// Runtime integration must supply an actual SHA-256 verifier over this exact
// decoded byte span (not a caller-provided digest string). The private script
// below already validates SHA in its owner-local test path. Do not use the
// metadata validator alone as proof of revision.
template<class VerifySha256>
inline bool importNativeMenuArchive(uint32_t root,std::vector<uint8_t> bytes,
                                    VerifySha256&& verify,NativeMenuPack& out){
    const auto* spec=nativeMenuSpec(root);
    if(!spec||bytes.size()!=spec->decodedSize)return false;
    if(root==1028){if(nativeMenuFNV(bytes)!=0xd0acc9650151eb8cull)return false;}
    else if(spec->decodedSha256.empty()||!verify(std::span<const uint8_t>(bytes),spec->decodedSha256))return false;
    std::vector<NativeMenuEntry> rows;
    if(!parseNativeMenuPack(bytes,rows)||!validateNativeMenuKnownMetadata(root,bytes,rows))return false;
    out={root,std::move(bytes),std::move(rows)};return true;
}

// A known caller-authored row index is authoritative only after matching the
// guest image+CLUT byte-for-byte, in addition to the FNV content fingerprint.
// Duplicate textures at distinct indices are not collapsed or guessed.
inline bool matchNativeMenuTexture(const NativeMenuPack& archive,size_t index,
                                   std::span<const uint8_t> guest,const NativeHudTexture& t,
                                   uint64_t guestId) noexcept {
    if(index>=archive.entries.size())return false;
    const auto& e=archive.entries[index];
    if(e.kind!=NativeMenuEntryKind::IndexedTexture||!e.texture||e.contentId!=guestId)return false;
    const auto& a=*e.texture;
    if(a.width!=t.width||a.height!=t.height||a.bitsPerTexel!=t.bitsPerTexel||
       a.texelBytes!=t.texelBytes||a.paletteBytes!=t.paletteBytes||
       !nativeHudRange(a.texelOffset,a.texelBytes,archive.bytes.size())||
       !nativeHudRange(a.paletteOffset,a.paletteBytes,archive.bytes.size())||
       !nativeHudRange(t.texelOffset,t.texelBytes,guest.size())||
       !nativeHudRange(t.paletteOffset,t.paletteBytes,guest.size()))return false;
    return std::equal(archive.bytes.begin()+a.texelOffset,archive.bytes.begin()+a.texelOffset+a.texelBytes,guest.begin()+t.texelOffset)&&
           std::equal(archive.bytes.begin()+a.paletteOffset,archive.bytes.begin()+a.paletteOffset+a.paletteBytes,guest.begin()+t.paletteOffset);
}
enum class NativeMenuMatchKind:uint8_t {None,Unique,Ambiguous};
struct NativeMenuMatch {NativeMenuMatchKind kind{NativeMenuMatchKind::None};uint32_t index{};};
inline NativeMenuMatch findNativeMenuTexture(const NativeMenuPack& archive,
                                            std::span<const uint8_t> guest,const NativeHudTexture& t) noexcept {
    uint64_t id{};if(!nativeHudContentIdentity(guest,t,id))return {};
    NativeMenuMatch result;
    for(size_t i=0;i<archive.entries.size();++i)if(matchNativeMenuTexture(archive,i,guest,t,id)){
        if(result.kind==NativeMenuMatchKind::Unique)return {NativeMenuMatchKind::Ambiguous,0};
        result={NativeMenuMatchKind::Unique,uint32_t(i)};
    }
    return result;
}
} // namespace drakengard

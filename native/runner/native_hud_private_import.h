#pragma once
#include "native_hud_scene.h"
#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace drakengard {
// This importer reads the selected private PAL RU game ISO in-place, or two
// already extracted private FPK files. No output files are produced. These
// offsets and digests describe the specifically verified revision, not a
// generic Drakengard ISO format. Different editions must be verified first.
struct NativeHudPrivateResourceSpec {
    uint32_t rootIndex{},size{},relativeOffset{},textureCount{};
    uint64_t digest{};
};
inline constexpr std::array<NativeHudPrivateResourceSpec,2> nativeHudFieldResources{{
    {1028,312832,925315072,80,0xd0acc9650151eb8cull}, // d2d.bin
    {1035,125568,926257152,21,0x287ccb401a2f08baull}, // map_a1.bin: byte-identical [1036,1037,1039,1040]
}};
inline uint64_t nativeHudPrivateDigest(std::span<const uint8_t> bytes) noexcept {
    uint64_t h=14695981039346656037ull;for(uint8_t b:bytes)h=(h^b)*1099511628211ull;return h;
}
struct NativeHudPrivateImportResult { NativeHudArchiveRef d2d,mapA1; explicit operator bool()const noexcept{return bool(d2d)&&bool(mapA1);} };
namespace native_hud_private_import_detail {
inline bool readAt(std::ifstream& file,uint64_t at,size_t size,std::vector<uint8_t>& out){
    if(at>uint64_t(INT64_MAX)||size>size_t(INT64_MAX))return false;
    file.clear();file.seekg(static_cast<std::streamoff>(at),std::ios::beg);if(!file)return false;
    std::vector<uint8_t> bytes(size);file.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(size));
    if(!file||file.gcount()!=static_cast<std::streamsize>(size))return false;out=std::move(bytes);return true;
}
inline bool validate(std::span<const uint8_t> bytes,const NativeHudPrivateResourceSpec& spec){
    if(bytes.size()!=spec.size||nativeHudPrivateDigest(bytes)!=spec.digest)return false;
    std::vector<NativeHudTexture> textures;return parseNativeHudPack(bytes,textures)&&textures.size()==spec.textureCount;
}
inline NativeHudPrivateImportResult preload(NativeHudSceneBridge& bridge,const std::array<std::vector<uint8_t>,2>& bytes,std::string* error){
    // Validate both files before registering either, avoiding partial imports
    // for an incomplete/mismatched private resource input.
    for(size_t i=0;i<bytes.size();++i)if(!validate(bytes[i],nativeHudFieldResources[i])){
        if(error)*error="Private HUD archive revision/format mismatch at IMAGE.BIN["+std::to_string(nativeHudFieldResources[i].rootIndex)+"]";return {};
    }
    auto d2d=bridge.preload(nativeHudFieldResources[0].rootIndex,bytes[0]);
    auto map=bridge.preload(nativeHudFieldResources[1].rootIndex,bytes[1]);
    if(!d2d||!map){if(error)*error="HUD resource registration failed (ensure no active frame or conflicting preload)";return {};}
    return {std::move(d2d),std::move(map)};
}
} // namespace native_hud_private_import_detail
inline NativeHudPrivateImportResult preloadNativeHudFieldFromIso(NativeHudSceneBridge& bridge,const std::filesystem::path& iso,std::string* error=nullptr,bool includeMap=true){
    using namespace native_hud_private_import_detail;
    if(error)error->clear();
    try{
        std::ifstream file(iso,std::ios::binary);if(!file){if(error)*error="Could not open private HUD ISO";return {};}
        constexpr uint64_t rootBase=1174858ull*2048, headerSize=0x4800;
        std::vector<uint8_t> root;std::array<std::vector<uint8_t>,2> archives;
        if(!readAt(file,rootBase,headerSize,root)||nativeHudU32(root,0)!=0x006b7066||nativeHudU32(root,8)!=1125||nativeHudPrivateDigest(root)!=0x588c77485c1154d8ull){
            if(error)*error="Private PAL RU IMAGE.BIN root revision mismatch";return {};
        }
        for(size_t i=0;i<(includeMap?nativeHudFieldResources.size():1);++i){const auto& spec=nativeHudFieldResources[i];const size_t row=0x80+size_t(spec.rootIndex)*16;
            if(nativeHudU32(root,row)!=0||nativeHudU32(root,row+4)!=spec.relativeOffset||nativeHudU32(root,row+8)!=spec.size||nativeHudU32(root,row+12)!=0||
               !readAt(file,rootBase+headerSize+spec.relativeOffset,spec.size,archives[i])){if(error)*error="Could not read validated private HUD archive";return {};}
        }
        if(!includeMap){if(!validate(archives[0],nativeHudFieldResources[0])){if(error)*error="Shared d2d resource identity mismatch";return {};}
            return {bridge.preload(nativeHudFieldResources[0].rootIndex,archives[0]),{}};}
        return preload(bridge,archives,error);
    }catch(const std::exception& e){if(error)*error=e.what();return {};}
}
inline NativeHudPrivateImportResult preloadNativeHudFieldFromFiles(NativeHudSceneBridge& bridge,const std::filesystem::path& d2d,const std::filesystem::path& mapA1,std::string* error=nullptr){
    using namespace native_hud_private_import_detail;
    if(error)error->clear();
    try{
        const std::array<std::filesystem::path,2> paths{d2d,mapA1};std::array<std::vector<uint8_t>,2> archives;
        for(size_t i=0;i<paths.size();++i){const auto& spec=nativeHudFieldResources[i];std::ifstream file(paths[i],std::ios::binary|std::ios::ate);
            if(!file||file.tellg()!=static_cast<std::streamoff>(spec.size)||!readAt(file,0,spec.size,archives[i])){if(error)*error="Could not read expected-length private HUD FPK";return {};}
        }
        return preload(bridge,archives,error);
    }catch(const std::exception& e){if(error)*error=e.what();return {};}
}
} // namespace drakengard

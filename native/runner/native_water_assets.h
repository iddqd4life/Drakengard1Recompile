#pragma once
#include "native_water_material.h"
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace drakengard {
// Original owner-local PAL/RU efwater.zim. Do not distribute this bundle.
inline constexpr size_t nativeWaterZimSize=11328;
inline constexpr uint64_t nativeWaterZimDigest=0xb377cb2f6b034dc4ull;
inline uint64_t nativeWaterDigest(std::span<const uint8_t> bytes) noexcept {
    uint64_t h=14695981039346656037ull;
    for(uint8_t b:bytes)h=(h^b)*1099511628211ull;
    return h;
}
struct NativeWaterAsset {
    std::vector<uint8_t> zim;
    native_terrain::WaterSource source;
};
inline bool parseNativeWaterBundle(std::span<const uint8_t> bundle,NativeWaterAsset& out) {
    native_terrain::WaterSource source;
    if(bundle.size()!=nativeWaterZimSize || nativeWaterDigest(bundle)!=nativeWaterZimDigest ||
       !native_terrain::parseWaterSource(bundle,source))return false;
    NativeWaterAsset asset;asset.zim.assign(bundle.begin(),bundle.end());asset.source=source;
    out=std::move(asset);return true;
}
inline bool loadNativeWaterBundle(const std::filesystem::path& path,NativeWaterAsset& out,std::string* error=nullptr) {
    if(error)error->clear();
    try{
        std::ifstream f(path,std::ios::binary|std::ios::ate);
        if(!f || f.tellg()!=static_cast<std::streamoff>(nativeWaterZimSize)){
            if(error)*error="Private water bundle missing or wrong size";return false;
        }
        f.seekg(0);std::vector<uint8_t> bytes(nativeWaterZimSize);
        f.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
        if(!f || !parseNativeWaterBundle(bytes,out)){
            if(error)*error="Private water bundle revision/format mismatch";return false;
        }
        return true;
    }catch(const std::exception& e){if(error)*error=e.what();return false;}
}
} // namespace drakengard


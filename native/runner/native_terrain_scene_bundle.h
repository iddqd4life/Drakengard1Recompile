#pragma once
#include "native_terrain_scene_bridge.h"
#include <filesystem>
#include <fstream>

namespace drakengard {
// Revision-pinned local test bundle produced from the owner's original ISO.
// This helper does not write or distribute resources.
inline bool preloadNativeFieldTerrainBundle(NativeTerrainSceneBridge& bridge,const std::filesystem::path& path) {
    try{
        const auto digest=[](std::span<const uint8_t> bytes){uint64_t h=14695981039346656037ull;for(auto b:bytes){h^=b;h*=1099511628211ull;}return h;};
        std::ifstream f(path,std::ios::binary);uint32_t count{};f.read(reinterpret_cast<char*>(&count),4);if(!f||count!=2)return false;
        constexpr std::array<uint32_t,2> sizes{6314720,456064};constexpr std::array<uint64_t,2> hashes{0x5a405189a91b671dull,0xd460b52cbbae350full};
        std::array<std::vector<uint8_t>,2> maps;
        for(size_t i=0;i<maps.size();++i){uint32_t n{};f.read(reinterpret_cast<char*>(&n),4);if(!f||n!=sizes[i])return false;
            maps[i].resize(n);f.read(reinterpret_cast<char*>(maps[i].data()),n);if(!f||digest(maps[i])!=hashes[i])return false;}
        if(f.peek()!=std::char_traits<char>::eof())return false;
        for(size_t i=0;i<maps.size();++i)if(!bridge.registerResource(i+1,std::move(maps[i])))return false;
        return true;
    }catch(...){return false;}
}
}

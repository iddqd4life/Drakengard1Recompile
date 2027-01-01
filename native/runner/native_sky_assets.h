#pragma once
#include "native_hud_guest.h"
#include "native_scene_mode.h"
#include <memory>
#include <mutex>
#include <algorithm>
#include <cstdio>
#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace drakengard {
// Private PAL RU source assets independently verified against original local ISO:
// root entry896/nested3 efsky_a.zim and root entry789/nested4 map_a1_p1.bin.
// This diagnostic revision-locked bundle contains only those original bytes.
// It is not a GS framebuffer/packet dump and must never be distributed.
inline constexpr size_t nativeSkyZimSize=329280, nativeSkyEnvSize=192;
inline uint64_t nativeSkyDigest(std::span<const uint8_t> bytes) noexcept {
    uint64_t h=14695981039346656037ull;for(uint8_t b:bytes)h=(h^b)*1099511628211ull;return h;
}
struct NativeSkyAsset {
    std::vector<uint8_t> zim;
    NativeHudTexture texture;
    std::array<uint8_t,4> clearRgba{},fogRgba{};
};
inline bool nativeSkyRuntimeAssetsEnabled() noexcept {
    static const bool enabled=[](){const char* q=std::getenv("DRAKENGARD_NATIVE_SKY_LIVE_ASSETS");return q&&q[0]=='1'&&q[1]=='\0';}();return enabled&&nativeRenderMode()==NativeRenderMode::Exclusive;
}
inline constexpr size_t nativeSkyLiveExtent=328224+1024;
inline bool nativeSkyTextureLayout(const NativeSkyAsset& a)noexcept {
    const auto& t=a.texture;return (a.zim.size()==nativeSkyZimSize||a.zim.size()==nativeSkyLiveExtent)&&t.entryOffset==0&&t.entrySize==a.zim.size()&&t.texelOffset==352&&t.texelBytes==327680&&t.paletteOffset==328224&&t.paletteBytes==1024&&t.width==1024&&t.height==320&&t.bitsPerTexel==8&&nativeHudU32(a.zim,0)==0x4d495a77u&&nativeHudU16(a.zim,0x2c)==1024&&nativeHudU16(a.zim,0x2e)==320&&nativeHudU32(a.zim,0x34)==327680&&nativeHudU32(a.zim,0x48)==328064&&nativeHudU32(a.zim,0x4c)==1024&&((nativeHudU64(a.zim,0x38)>>20)&63)==19;
}
inline std::shared_ptr<const NativeSkyAsset> copyNativeSkyLiveSource(std::span<const uint8_t> ram,uint32_t source){
    NativeHudTexture guest;if(!readNativeHudGuestTexture(ram,source,guest)||guest.entrySize!=nativeSkyLiveExtent||guest.texelOffset!=source+352||guest.paletteOffset!=source+328224||!nativeHudRange(source,nativeSkyLiveExtent,ram.size()))return {};
    NativeSkyAsset a;a.zim.assign(ram.begin()+source,ram.begin()+source+nativeSkyLiveExtent);a.texture={0,uint32_t(nativeSkyLiveExtent),352,327680,328224,1024,guest.width,guest.height,guest.bitsPerTexel};if(!nativeSkyTextureLayout(a))return {};
    return std::make_shared<const NativeSkyAsset>(std::move(a));
}
// Original fn22BCB4 takes slot in a0 and actual raw ZIM in a1. At
// 22BCF4 it stores the selected binding at 466CC8+4*slot. Sky fn22D278
// uses slot 4 (466CD8) at 22D338 then calls 22CE98/9C. Binding is used
// only as selection identity, never interpreted as an old graphics packet.
class NativeSkyLiveSlot {
    std::mutex mutex_;uint32_t source_{},binding_{},pendingSource_{};std::shared_ptr<const NativeSkyAsset> asset_,pending_;
public:
    void prepare(std::span<const uint8_t> ram,uint32_t slot,uint32_t source,uint32_t ra) noexcept {
        if(slot!=4)return;try{std::lock_guard lock(mutex_);asset_.reset();pending_.reset();source_=binding_=pendingSource_=0;
            if(ra!=0x19f8a4u&&ra!=0x19f9f8u)return;pending_=copyNativeSkyLiveSource(ram,source);if(pending_)pendingSource_=source;
        }catch(...){}
    }
    void commit(std::span<const uint8_t> ram,uint32_t slot,uint32_t binding)noexcept {
        if(slot!=4)return;try{std::lock_guard lock(mutex_);if(!pending_||!binding||!nativeHudRange(0x466cd8,4,ram.size())||nativeHudU32(ram,0x466cd8)!=binding){pending_.reset();pendingSource_=0;asset_.reset();source_=binding_=0;return;}
            asset_=std::move(pending_);source_=pendingSource_;binding_=binding;pendingSource_=0;std::fprintf(stderr,"[native-sky-source] slot=4 source=%x binding=%x id=%016llx\n",source_,binding_,(unsigned long long)nativeSkyDigest(asset_->zim));
        }catch(...){}
    }
    std::shared_ptr<const NativeSkyAsset> selected(std::span<const uint8_t> ram)noexcept {
        try{std::lock_guard lock(mutex_);if(!asset_||!nativeHudRange(0x466cd8,4,ram.size())||nativeHudU32(ram,0x466cd8)!=binding_)return {};
            NativeHudTexture t;if(!readNativeHudGuestTexture(ram,source_,t)||t.entrySize!=nativeSkyLiveExtent||t.texelOffset!=source_+352||t.paletteOffset!=source_+328224||t.width!=1024||t.height!=320||t.bitsPerTexel!=8)return {};
            if(!std::equal(ram.begin()+t.texelOffset,ram.begin()+t.texelOffset+t.texelBytes,asset_->zim.begin()+352)||!std::equal(ram.begin()+t.paletteOffset,ram.begin()+t.paletteOffset+t.paletteBytes,asset_->zim.begin()+328224)){auto fresh=copyNativeSkyLiveSource(ram,source_);if(!fresh)return {};asset_=std::move(fresh);}
            return asset_;
        }catch(...){return {};}
    }
};
inline NativeSkyLiveSlot nativeSkyLiveSlot;
inline bool parseNativeSkyBundle(std::span<const uint8_t> bundle,NativeSkyAsset& out) {
    if(bundle.size()!=nativeSkyZimSize+nativeSkyEnvSize)return false;
    auto z=bundle.first(nativeSkyZimSize),env=bundle.last(nativeSkyEnvSize);
    if(nativeSkyDigest(z)!=0x353ec257b44eaa98ull||nativeSkyDigest(env)!=0xb1e693d5d1f8bfb1ull)return false;
    if(nativeHudU32(z,0)!=0x4d495a77 || nativeHudU16(z,0x2c)!=1024 || nativeHudU16(z,0x2e)!=320 ||
       nativeHudU32(z,0x34)!=327680 || nativeHudU32(z,0x48)!=328064 || nativeHudU32(z,0x4c)!=1024 ||
       ((nativeHudU64(z,0x38)>>20)&63)!=19 || !nativeHudRange(352,327680,z.size()) ||
       !nativeHudRange(328064+0xa0,1024,z.size()))return false;
    NativeSkyAsset v;v.zim.assign(z.begin(),z.end());
    v.texture={0,uint32_t(z.size()),352,327680,328064+0xa0,1024,1024,320,8};
    for(size_t i=0;i<4;++i){v.clearRgba[i]=env[0x2c+i];v.fogRgba[i]=env[0x34+i];}
    out=std::move(v);return true;
}
inline bool loadNativeSkyBundle(const std::filesystem::path& path,NativeSkyAsset& out,std::string* error=nullptr) {
    if(error)error->clear();
    try{
        std::ifstream f(path,std::ios::binary|std::ios::ate);
        if(!f || f.tellg()!=static_cast<std::streamoff>(nativeSkyZimSize+nativeSkyEnvSize)){
            if(error)*error="Private sky bundle not present or wrong size";return false;}
        f.seekg(0); std::vector<uint8_t> b(nativeSkyZimSize+nativeSkyEnvSize);
        f.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size()));
        if(!f||!parseNativeSkyBundle(b,out)){if(error)*error="Private sky bundle identity/format mismatch";return false;}
        return true;
    }catch(const std::exception& e){if(error)*error=e.what();return false;}
}
} // namespace drakengard

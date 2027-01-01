#pragma once
#include "native_field_blur_scene.h"
#include <algorithm>
#include <array>
#include <span>
#include <vector>

namespace drakengard {
// Semantic offline sidecar: deliberately excludes guest OT addresses,
// packet hashes/QWC, raw graphics data and live provenance. It cannot
// synthesize a NativeFieldBlurSceneFrame accepted by a live collector.
struct NativeFieldBlurSnapshot {
    uint64_t frameId{};
    bool enabled{};
    uint32_t width{},height{},rgbaFirst{},rgbaSecond{},preserveMask{};
    std::array<uint32_t,4> scissor{};
    bool colorOverlay{};
    uint32_t level{};
};
inline bool validNativeFieldBlurSnapshot(const NativeFieldBlurSnapshot& f) noexcept {
    if(!f.frameId)return false;
    if(!f.enabled)return !f.colorOverlay&&!f.level&&!f.width&&!f.height&&!f.rgbaFirst&&!f.rgbaSecond&&!f.preserveMask&&f.scissor==std::array<uint32_t,4>{};
    if(f.preserveMask||f.scissor!=std::array<uint32_t,4>{0,0,639,479})return false;
    if(f.colorOverlay)return !f.level&&f.width==640&&f.height==480&&(f.rgbaFirst>>24)==128&&(f.rgbaSecond>>24)==128;
    return validNativeFieldBlurInput(NativeFieldBlurInput{f.width,f.height,f.rgbaFirst,f.rgbaSecond,0x00000000000a0050ull,0x01df0000027f0000ull,f.level});
}
inline bool makeNativeFieldBlurOperationSnapshot(const NativeFieldBlurOperation& frame,NativeFieldBlurSnapshot& output)noexcept {
    if(!validNativeFieldBlurOperation(frame))return false;
    NativeFieldBlurSnapshot f;f.frameId=frame.frameId;f.enabled=frame.enabled;f.colorOverlay=frame.colorOverlay;
    if(frame.enabled){const auto& in=frame.input;f.width=in.width;f.height=in.height;f.rgbaFirst=in.rgbaFirst;f.rgbaSecond=in.rgbaSecond;f.level=in.level;
        f.preserveMask=uint32_t(in.frameWord>>32);
        f.scissor={uint32_t(in.scissorWord)&0x7ffu,uint32_t(in.scissorWord>>32)&0x7ffu,uint32_t(in.scissorWord>>16)&0x7ffu,uint32_t(in.scissorWord>>48)&0x7ffu};}
    if(!validNativeFieldBlurSnapshot(f))return false;
    output=f;return true;
}
inline bool makeNativeFieldBlurSnapshot(const NativeFieldBlurSceneFrame& frame,NativeFieldBlurSnapshot& output)noexcept {
    return validNativeFieldBlurSceneFrame(frame)&&makeNativeFieldBlurOperationSnapshot(frame,output);
}
namespace native_field_blur_snapshot_detail {
inline constexpr std::array<uint8_t,8> Magic{'D','1','B','L','U','R','0','1'},LevelOneMagic{'D','1','B','L','U','R','0','2'};
inline constexpr size_t Size=64;
inline void put(std::vector<uint8_t>& b,uint64_t x,size_t n){for(size_t i=0;i<n;++i)b.push_back(uint8_t(x>>(8*i)));}
inline uint64_t hash(std::span<const uint8_t> bytes)noexcept {uint64_t h=14695981039346656037ull;for(auto b:bytes){h^=b;h*=1099511628211ull;}return h;}
inline uint64_t get(std::span<const uint8_t> b,size_t& pos,size_t n)noexcept {uint64_t x=0;for(size_t i=0;i<n;++i)x|=uint64_t(b[pos++])<<(8*i);return x;}
}
inline bool encodeNativeFieldBlurSnapshot(const NativeFieldBlurSnapshot& f,std::vector<uint8_t>& output) noexcept {
    using namespace native_field_blur_snapshot_detail;
    if(f.colorOverlay||!validNativeFieldBlurSnapshot(f))return false;
    try{const auto& magic=f.level?LevelOneMagic:Magic;std::vector<uint8_t>b(magic.begin(),magic.end());put(b,f.frameId,8);put(b,unsigned(f.enabled)|(f.level<<8),4);
        for(uint32_t x:{f.width,f.height,f.rgbaFirst,f.rgbaSecond,f.preserveMask})put(b,x,4);
        for(uint32_t x:f.scissor)put(b,x,4);
        put(b,hash(b),8);if(b.size()!=Size)return false;output=std::move(b);return true;}catch(...){return false;}
}
inline bool encodeNativeFieldBlurSnapshot(const NativeFieldBlurSceneFrame& f,std::vector<uint8_t>& output)noexcept {
    NativeFieldBlurSnapshot s;return !f.following&&makeNativeFieldBlurSnapshot(f,s)&&encodeNativeFieldBlurSnapshot(s,output);
}
inline bool decodeNativeFieldBlurSnapshot(std::span<const uint8_t> b,NativeFieldBlurSnapshot& output)noexcept {
    using namespace native_field_blur_snapshot_detail;
    if(b.size()!=Size)return false;const bool levelOne=std::equal(LevelOneMagic.begin(),LevelOneMagic.end(),b.begin());if(!levelOne&&!std::equal(Magic.begin(),Magic.end(),b.begin()))return false;
    size_t footer=Size-8;if(get(b,footer,8)!=hash(b.first(Size-8)))return false;
    size_t pos=8;NativeFieldBlurSnapshot f;f.frameId=get(b,pos,8);const auto enabled=get(b,pos,4);if(levelOne?enabled!=0x101:enabled>1)return false;f.enabled=bool(enabled&1);f.level=levelOne?1u:0u;
    for(auto* value:{&f.width,&f.height,&f.rgbaFirst,&f.rgbaSecond,&f.preserveMask})*value=uint32_t(get(b,pos,4));
    for(auto& value:f.scissor)value=uint32_t(get(b,pos,4));
    if(pos!=Size-8||!validNativeFieldBlurSnapshot(f))return false;output=f;return true;
}
} // namespace drakengard


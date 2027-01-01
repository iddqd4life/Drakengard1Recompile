#pragma once
#include "native_sky_trace.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

namespace drakengard {
// Marker-selected sky geometry snapshot. Only semantic input is serialized:
// no guest memory addresses, packets, textures, executable state or framebuffer.
struct NativeSkySnapshot { uint64_t frameId{}; NativeSkyInput input{}; };
namespace native_sky_snapshot_detail {
inline constexpr std::array<uint8_t,8> magic{'D','1','S','K','Y','S','N','1'};
inline constexpr size_t encodedSize=624;
inline uint64_t digest(std::span<const uint8_t> v) noexcept {uint64_t h=14695981039346656037ull;for(uint8_t b:v)h=(h^b)*1099511628211ull;return h;}
inline void put(std::vector<uint8_t>& b,uint64_t value,size_t n){for(size_t i=0;i<n;++i)b.push_back(uint8_t(value>>(8*i)));}
inline bool get(std::span<const uint8_t> b,size_t& pos,uint64_t& x,size_t n) noexcept {if(pos>b.size()||n>b.size()-pos)return false;x=0;for(size_t i=0;i<n;++i)x|=uint64_t(b[pos++])<<(8*i);return true;}
inline bool valid(const NativeSkySnapshot& s) noexcept {
    if(!s.frameId||s.input.alpha>128||!std::isfinite(s.input.angleStep)||!(s.input.clip[2]>0.f)||!(s.input.clip[3]>0.f))return false;
    for(float a:s.input.columns)if(!std::isfinite(a))return false;
    for(float a:s.input.clip)if(!std::isfinite(a))return false;
    for(float a:s.input.ring)if(!std::isfinite(a))return false;
    return true;
}
}
inline bool encodeNativeSkySnapshot(const NativeSkySnapshot& source,std::vector<uint8_t>& output) noexcept {
    using namespace native_sky_snapshot_detail;
    if(!valid(source))return false;
    try{
        std::vector<uint8_t> b(magic.begin(),magic.end());b.reserve(encodedSize);
        put(b,source.frameId,8);put(b,source.input.alpha,4);put(b,std::bit_cast<uint32_t>(source.input.angleStep),4);
        auto words=[&](const auto& a){for(float v:a)put(b,std::bit_cast<uint32_t>(v),4);};
        words(source.input.columns);words(source.input.clip);words(source.input.ring);put(b,digest(b),8);
        if(b.size()!=encodedSize)return false;output=std::move(b);return true;
    }catch(...){return false;}
}
inline bool decodeNativeSkySnapshot(std::span<const uint8_t> bytes,NativeSkySnapshot& output) noexcept {
    using namespace native_sky_snapshot_detail;
    if(bytes.size()!=encodedSize||!std::equal(magic.begin(),magic.end(),bytes.begin()))return false;
    size_t footer=bytes.size()-8;uint64_t hash{};
    if(!get(bytes,footer,hash,8)||hash!=digest(bytes.first(bytes.size()-8)))return false;
    NativeSkySnapshot result;size_t pos=8;uint64_t x{};
    if(!get(bytes,pos,result.frameId,8)||!get(bytes,pos,x,4))return false;result.input.alpha=uint32_t(x);
    if(!get(bytes,pos,x,4))return false;result.input.angleStep=std::bit_cast<float>(uint32_t(x));
    auto words=[&](auto& a){for(float& v:a){if(!get(bytes,pos,x,4))return false;v=std::bit_cast<float>(uint32_t(x));}return true;};
    if(!words(result.input.columns)||!words(result.input.clip)||!words(result.input.ring)||pos!=bytes.size()-8||!valid(result))return false;
    // NativeSkyInput's debug-only guest camera/caller fields remain zero.
    output=result;return true;
}
} // namespace drakengard

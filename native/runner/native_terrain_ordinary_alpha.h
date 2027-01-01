#pragma once
#include "native_terrain_texture.h"
#include <algorithm>
#include <optional>
namespace native_terrain {
// Source palette alpha range, computed once from the original authenticated
// KVM material. Every nearest/linear interpolation remains in this range.
// This is an upper/lower bound, so unused palette entries may cause extra
// safe draws but never an omitted fragment. No tree name/texture-ID guess.
struct OrdinaryPaletteAlpha {uint8_t lo{},hi{};bool opaque128()const noexcept{return lo==128&&hi==128;}};
inline std::optional<OrdinaryPaletteAlpha> ordinaryPaletteAlpha(std::span<const uint8_t> bytes,const TextureResource& p) noexcept {
 if(p.format!=TextureFormat::Rgba32Palette||!((p.width==8&&p.height==2)||(p.width==16&&p.height==16))||p.chunks.empty())return {};
 size_t total=0;uint8_t lo=255,hi=0;
 for(const auto& c:p.chunks){if((c.size&3u)||!c.size||!fits(c.offset,c.size,bytes.size())||total+c.size>size_t(p.width)*p.height*4u)return {};for(size_t i=3;i<c.size;i+=4){lo=std::min(lo,bytes[c.offset+i]);hi=std::max(hi,bytes[c.offset+i]);}total+=c.size;}
 if(total!=size_t(p.width)*p.height*4u)return {};return OrdinaryPaletteAlpha{lo,hi};
}
// fn251028 bit1 -> 25350C/25396C and bit10 -> 253FE0/2544B0;
// each emits TEST=0x5100d|(AREF<<4) for pass 0/1, 0x53001 for pass2.
// ALPHA 0x44 source-over and vertex alpha=128; original FB_ONLY means
// failing fragments still blend/write framebuffer RGBA, but never Z.
// Existing native low/high shaders partition those source fragments.
struct OrdinaryAlphaPlan {bool opaqueFast{},lowColorOnly{},highColorDepth{},rgbOnly{};};
inline OrdinaryAlphaPlan ordinaryAlphaPlan(uint32_t pass,uint8_t reference,OrdinaryPaletteAlpha source) noexcept {
 if(pass==2)return {false,false,false,true};if(pass>2||source.lo>source.hi)return {};
 if(source.opaque128()&&reference<128)return {true,false,false,false};
 return {false,source.lo<=reference,source.hi>reference,false};
}
}

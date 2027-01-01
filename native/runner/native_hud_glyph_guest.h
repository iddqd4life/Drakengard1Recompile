#pragma once
#include "native_hud_rect.h"

namespace drakengard {
struct NativeHudGlyphTraceData {
    uint32_t descriptor{},font{},headerWord{},fontField4{},nominal{},bitmapRel{},stride{},code{},record{},bitmapBlock{};
    int32_t metric{},packedIndex{},destinationX16{},destinationY16{},destinationSize{};
    uint32_t depth{},r{},g{},b{},alpha{};
    bool sentinel{},blockValid{};
};
// Original fn_2A6708 metadata. A glyph selects a block by signed packed
// index/2; the parity selects the group within that block. No GS buffer or
// upload packets, no raw glyph extraction, no guessed font atlas format.
inline bool decodeNativeHudGlyphTrace(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr,NativeHudGlyphTraceData& out) noexcept {
    auto word=[&](uint64_t p,uint32_t& v){if(p>SIZE_MAX||!nativeHudRange(size_t(p),4,ram.size()))return false;v=nativeHudU32(ram,size_t(p));return true;};
    NativeHudGlyphTraceData d{};d.descriptor=gpr[4];d.depth=gpr[8];d.destinationSize=int32_t(gpr[10]);d.alpha=gpr[11];
    const int64_t x=int64_t(int32_t(gpr[6]))-0x6c00,y=int64_t(int32_t(gpr[7]))-0x7100;
    if(x<INT32_MIN||x>INT32_MAX||y<INT32_MIN||y>INT32_MAX){out=d;return false;}d.destinationX16=int32_t(x);d.destinationY16=int32_t(y);
    if(!d.descriptor||!word(d.descriptor,d.font)||d.font<0x10000||!nativeHudRange(d.font,16,ram.size())||!nativeHudRange(gpr[9],1,ram.size())||
       !word(gpr[29],d.r)||!word(uint64_t(gpr[29])+8,d.g)||!word(uint64_t(gpr[29])+16,d.b)){out=d;return false;}
    d.code=ram[gpr[9]];d.headerWord=nativeHudU32(ram,d.font);d.fontField4=nativeHudU16(ram,d.font+4);d.nominal=nativeHudU16(ram,d.font+6);
    d.bitmapRel=nativeHudU32(ram,d.font+8);d.stride=nativeHudU32(ram,d.font+12);
    const uint64_t record=uint64_t(d.font)+0x10+4*d.code;
    if(record>UINT32_MAX||!nativeHudRange(size_t(record),4,ram.size())){out=d;return false;}
    d.record=uint32_t(record);d.metric=int16_t(nativeHudU16(ram,d.record));d.packedIndex=int16_t(nativeHudU16(ram,d.record+2));d.sentinel=d.packedIndex==-1;
    const bool headerValid=d.nominal>0&&d.nominal<=512&&d.stride>0&&d.stride<=65536&&d.bitmapRel>=0x14+4*d.code&&nativeHudRange(d.font,d.bitmapRel,ram.size());
    if(headerValid&&!d.sentinel&&d.packedIndex>=0&&uint32_t(d.packedIndex)<d.fontField4){const int64_t block=int64_t(d.font)+d.bitmapRel+int64_t(d.packedIndex/2)*d.stride;
        if(block>=int64_t(d.font)+d.bitmapRel&&block<=UINT32_MAX&&nativeHudRange(size_t(block),d.stride,ram.size())){d.bitmapBlock=uint32_t(block);d.blockValid=true;}}
    out=d;return headerValid;
}
} // namespace drakengard

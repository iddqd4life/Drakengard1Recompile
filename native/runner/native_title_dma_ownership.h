#pragma once
// PRIVATE PROPOSAL: validation of source ownership only. No GIF replay, no
// draw generation, no GS VRAM read, no suppression or presentation gating.
#include "native_title_live_capture.h"
#include <array>
#include <cstring>
#include <span>
namespace drakengard {
struct NativeTitleDmaSpan {uint32_t offset{},source{},bytes{},tag{};bool scratch{};};
struct NativeTitleDmaOwnershipResult {bool shape{},externalBytes{},arenaBytes{};size_t spans{},spriteExternal{},glyphExternal{},arenaSpans{};uint64_t packetDigest{};size_t receivedSpans{},failedCursor{},firstExternalMismatch{SIZE_MAX},firstArenaMismatch{SIZE_MAX};unsigned failReason{};uint32_t firstLocalTag{},priorLocalEnd{},reservedBegin{},reservedEnd{};NativeTitleDmaSpan expected{},actual{};explicit operator bool()const noexcept{return shape&&externalBytes&&arenaBytes&&packetDigest;}};
inline NativeTitleDmaOwnershipResult validateNativeTitleDmaOwnership(const NativeTitleUiFrame& frame,uint32_t root,uint32_t guestPack,uint32_t arenaEnd,uint32_t tadr,uint32_t chcr,std::span<const NativeTitleDmaSpan> spans,std::span<const uint8_t> packet,std::span<const uint8_t> originalArena={})noexcept {
 NativeTitleDmaOwnershipResult out{};out.receivedSpans=spans.size();if(frame.substate==NativeLogoSubstate)return out;constexpr uint32_t ramSize=0x2000000u,arenaStart=0xa40u,arenaLimit=0x23000u;
 if(!coherentNativeTitleUiFrame(frame)||root<0x10000u||root>ramSize-arenaLimit||(root&15u)||guestPack<0x10000u||(guestPack&15u)||arenaEnd<=root+arenaStart||arenaEnd>root+arenaLimit||(arenaEnd&15u)||tadr!=root+0xd0u||chcr!=0x70000105u||packet.empty()||packet.size()>2u*1024u*1024u)return out;
 const auto& draws=frame.ordered->draws;const auto& pack=*draws[0].archive;const uint64_t packEnd=uint64_t(guestPack)+pack.bytes.size();if(pack.rootIndex!=NativeTitleRoot||packEnd>ramSize||((uint64_t(guestPack)<arenaEnd)&&(uint64_t(root)<packEnd)))return out;
 const uint32_t begin=root+arenaStart;const bool haveArena=originalArena.size()==arenaEnd-begin;
 uint32_t streamOffset=0,localEnd=begin;size_t cursor=0;bool external=true,arena=haveArena;
 auto span=[&](uint32_t source,uint32_t bytes,uint32_t tag,bool local,bool ownedPayload,const uint8_t* expected,bool reservedFooter=false)->bool{
  out.failedCursor=cursor;out.expected={streamOffset,source,bytes,tag,false};out.actual=cursor<spans.size()?spans[cursor]:NativeTitleDmaSpan{};
  if(cursor>=spans.size()||!bytes||(bytes&15u)||uint64_t(streamOffset)+bytes>packet.size()){out.failReason=1;return false;}const auto& s=spans[cursor++];
  if(s.scratch||s.offset!=streamOffset||s.source!=source||s.bytes!=bytes||s.tag!=tag||(tag&15u)||(source&15u)){out.failReason=2;return false;}
  if(local){const uint64_t end=uint64_t(tag)+16+(ownedPayload?bytes:0);out.priorLocalEnd=localEnd;
   if(reservedFooter){ // Single observed out-of-order independent footer header; never move the normal monotone cursor backward.
    out.reservedBegin=begin;out.reservedEnd=begin+160u;
    if(!ownedPayload||bytes!=144||tag!=begin||end!=out.reservedEnd||end>arenaEnd||!out.firstLocalTag||out.firstLocalTag<end||localEnd<end){out.failReason=3;return false;}
   }else{if(tag<localEnd||tag<begin||end>arenaEnd){out.failReason=3;return false;}if(!out.firstLocalTag)out.firstLocalTag=tag;localEnd=uint32_t(end);}}
  if(ownedPayload){if(source!=tag+16u||source<begin||uint64_t(source)+bytes>arenaEnd){out.failReason=4;return false;}++out.arenaSpans;if(haveArena&&std::memcmp(packet.data()+streamOffset,originalArena.data()+source-begin,bytes)!=0){arena=false;if(out.firstArenaMismatch==SIZE_MAX)out.firstArenaMismatch=cursor-1;}}
  else if(!expected||std::memcmp(packet.data()+streamOffset,expected,bytes)!=0){external=false;if(out.firstExternalMismatch==SIZE_MAX)out.firstExternalMismatch=cursor-1;}
  streamOffset+=bytes;return true;
 };
 auto local=[&](uint32_t bytes){if(cursor>=spans.size())return false;const auto& s=spans[cursor];return span(s.tag+16u,bytes,s.tag,true,true,nullptr);};
 auto title=[&](uint32_t rel,uint32_t bytes){if(rel<16||uint64_t(rel)+bytes>pack.bytes.size())return false;const uint32_t source=guestPack+rel;if(!span(source,bytes,source-16u,false,false,pack.bytes.data()+rel))return false;++out.spriteExternal;return true;};
 if(!local(64))return out;
 for(size_t i=0;i<frame.sprites;++i){const auto& d=draws[i];if(d.archive.get()!=draws[0].archive.get()||d.entryIndex>=pack.textures.size())return out;const auto& t=pack.textures[d.entryIndex];if(t.texelOffset<16||t.paletteOffset<0x60||t.entryOffset>UINT32_MAX-0x100||t.texelBytes>UINT32_MAX-16||t.paletteBytes>UINT32_MAX-16)return out;
  if(!title(t.entryOffset+0x100u,64)||!title(t.texelOffset-16u,t.texelBytes+16u)||!local(32)||!title(t.paletteOffset-0x60u,64)||!title(t.paletteOffset-16u,t.paletteBytes+16u)||!local(i==0?208u:i+1==frame.sprites?128u:160u))return out;}
 std::array<unsigned,17> groups{10,10,10,10,10,14,14,14,14,14,9,9,9,9,9,frame.sprites==6?10u:14u,78};size_t glyph=frame.sprites;
 // Observed generation1678: six-sprite title's reserved header at
 // cursor403, packet offset755760, then the original 128-byte footer
 // group header. Only this whole exact packet shape is a candidate.
 const bool reservedFooter=frame.sprites==6&&frame.glyphAttempts==291&&frame.sentinels==38&&spans.size()==561&&packet.size()==798368;
 for(size_t groupIndex=0;groupIndex<groups.size();++groupIndex){const unsigned group=groups[groupIndex];
  if(reservedFooter&&groupIndex==16){out.reservedBegin=begin;out.reservedEnd=begin+160u;out.priorLocalEnd=localEnd;if(cursor!=403||streamOffset!=755760||glyph!=181||out.glyphExternal!=175||out.spriteExternal!=24||!span(begin+16u,144,begin,true,true,nullptr,true))return out;}
  if(!local(128))return out;for(unsigned i=0;i<group;++i){if(glyph>=draws.size()||cursor>=spans.size())return out;const auto& d=draws[glyph++];if(!d.archive||d.archive->rootIndex!=NativeHudBuiltinFontRootIndex||d.entryIndex>=d.archive->textures.size())return out;const auto& t=d.archive->textures[d.entryIndex];if(t.texelBytes!=288||t.texelOffset!=0x410u+(d.entryIndex/2u)*288u||uint64_t(t.texelOffset)+288>NativeHudBuiltinFontExtent)return out;const auto tag=spans[cursor].tag;
  if(!span(NativeHudBuiltinFontVa+t.texelOffset,288,tag,true,false,d.archive->bytes.data()+t.texelOffset))return out;++out.glyphExternal;if(!local(i+1==group?160u:256u))return out;}}
 if(glyph!=draws.size()||cursor!=spans.size()||streamOffset!=packet.size()||out.spriteExternal!=frame.sprites*4||out.glyphExternal!=frame.glyphAttempts-frame.sentinels||out.arenaSpans!=2*frame.sprites+18+out.glyphExternal+size_t(reservedFooter)){out.failReason=5;return out;}
 out.failReason=0;out.spans=cursor;out.shape=true;out.externalBytes=external;out.arenaBytes=arena;out.packetDigest=nativeHudFontHash(packet);return out;
}
} // namespace drakengard

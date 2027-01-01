#pragma once
// Called by the actual title parser admission failure path.
// First exact title footer shape rejection only; numeric provenance metadata;
// neither accepts a variation nor changes GS/preview presentation.
#include "native_title_source_receipt.h"
namespace drakengard {
template<class DmaSource> inline void traceNativeTitleRejectedTail(const NativeTitleDmaTicket& ticket,const DmaSource& source,std::span<const uint8_t> packet,const NativeTitleDmaOwnershipResult& r)noexcept {
 if(!ticket.frame||!ticket.frame->ui||!ticket.arena||source.overflow||source.count>580||r.failedCursor!=403||r.glyphExternal!=175||!ticket.frame->ui->ordered)return;
 const auto& draws=ticket.frame->ui->ordered->draws;const auto begin=ticket.key.root+0xa40u,end=ticket.key.arenaEnd;if(end<begin||ticket.arena->size()!=end-begin||r.failedCursor>=source.count)return;
 size_t nextGlyph=ticket.frame->ui->sprites+r.glyphExternal,local=0,font=0,unknown=0,bad=0;uint64_t total=0;uint32_t prevTag=0;
 std::fprintf(stderr,"[native-title-tail-begin] generation=%llu count=%zu start=%zu glyph_start=%zu packet_bytes=%zu arena_bytes=%zu\n",(unsigned long long)ticket.key.generation,size_t(source.count),r.failedCursor,nextGlyph,packet.size(),ticket.arena->size());
 for(size_t i=r.failedCursor;i<source.count;++i){const auto& s=source.spans[i];const bool bounds=!s.scratch&&s.bytes&&!(s.bytes&15u)&&!(s.source&15u)&&!(s.tag&15u)&&uint64_t(s.offset)+s.bytes<=packet.size();
  uint32_t expectedGlyph=0,expectedTag=0;bool glyphIdentity=false,arenaIdentity=false;unsigned kind=0;const uint64_t expectedLocalEnd=uint64_t(s.source)+s.bytes;
  if(nextGlyph<draws.size()){const auto& d=draws[nextGlyph];if(d.archive&&d.archive->rootIndex==NativeHudBuiltinFontRootIndex&&d.entryIndex<d.archive->textures.size()){const auto& t=d.archive->textures[d.entryIndex];if(t.texelBytes==288&&uint64_t(t.texelOffset)+288<=d.archive->bytes.size()){expectedGlyph=NativeHudBuiltinFontVa+t.texelOffset;glyphIdentity=bounds&&s.source==expectedGlyph&&s.bytes==288&&s.tag>=begin&&uint64_t(s.tag)+16<=end&&std::memcmp(packet.data()+s.offset,d.archive->bytes.data()+t.texelOffset,288)==0;}}}
  if(bounds&&s.source==s.tag+16u&&s.source>=begin&&expectedLocalEnd<=end){kind=1;++local;arenaIdentity=std::memcmp(packet.data()+s.offset,ticket.arena->data()+s.source-begin,s.bytes)==0;expectedTag=s.source-16u;}
  else if(glyphIdentity){kind=2;++font;++nextGlyph;}else ++unknown;
  if((kind==1&&!arenaIdentity)||!kind)++bad;total+=s.bytes;
  std::fprintf(stderr,"[native-title-tail-span] generation=%llu i=%zu offset=%u source=%x tag=%x bytes=%u scratch=%u kind=%u arena_exact=%u font_exact=%u expected_font=%x expected_local_tag=%x prior_tag=%x next_glyph=%zu\n",(unsigned long long)ticket.key.generation,i,s.offset,s.source,s.tag,s.bytes,unsigned(s.scratch),kind,unsigned(arenaIdentity),unsigned(glyphIdentity),expectedGlyph,expectedTag,prevTag,nextGlyph);prevTag=s.tag;
 }
 std::fprintf(stderr,"[native-title-tail-end] generation=%llu local=%zu font=%zu unknown=%zu bad=%zu remaining_bytes=%llu glyph_end=%zu expected_end=%zu\n",(unsigned long long)ticket.key.generation,local,font,unknown,bad,(unsigned long long)total,nextGlyph,draws.size());
}
} // namespace drakengard

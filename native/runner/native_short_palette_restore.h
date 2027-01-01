#pragma once
// Explicit isolated exact 8x2 original CT32 palette restoration proof. No whole-block
// release. Target page383 remains stale, except proved 16 logical words.
#include "native_blur_scratch_release.h"
#include "gs_dma_source.h"
namespace drakengard {
struct ScratchPaletteSource {
 uint64_t issue{},epoch{},serial{},hash{};uint32_t payloadOffset{},address{},tag{};unsigned variant{};
 bool valid()const noexcept{return issue&&epoch&&serial&&((variant==1&&address==0x17347a0&&tag==0x1734780&&hash==0x3c41149842ca4991ull)||(variant==2&&address==0x73a2a0&&tag==0x73a280&&hash==0x046eca94b33585afull));}
 bool operator==(const ScratchPaletteSource&)const=default;
};
inline bool scratchPaletteShape(const GSTransferCommand& c)noexcept {
 const auto& d=c.bitbltbuf;const auto& p=c.trxpos;const auto& s=c.trxreg;
 return c.direction==0&&d.sbp==0xccc&&d.sbw==12&&d.spsm==12&&d.dbp==0x2fe0&&d.dbw==1&&d.dpsm==0&&p.ssax==1228&&p.ssay==1228&&!p.dsax&&!p.dsay&&!p.dir&&s.rrw==8&&s.rrh==2;
}
inline bool scratchPaletteWholePageStale(const NativeScratchBlocks& s)noexcept {for(unsigned b=0x2fe0;b<0x3000;++b)if(!s[b])return false;return true;}
inline GsDmaAddress scratchPaletteUniqueAddress(const GsDmaSource* src,uint32_t off,uint32_t n)noexcept {
 if(!src||src->overflow||!src->active)return {};GsDmaAddress out{};for(size_t i=0;i<src->count;++i){const auto& s=src->spans[i];if(s.offset<=off&&uint64_t(off)+n<=uint64_t(s.offset)+s.bytes){if(out.known)return {};out={true,s.scratch,s.source+off-s.offset,s.tag};}}return out;
}
inline std::optional<ScratchPaletteSource> scratchPaletteExactSource(const GSTransferCommand& c,uint64_t serial,uint64_t epoch,uint64_t issue,unsigned path,const uint8_t* packet,uint32_t packetBytes,const GsDmaSource* raw,const uint8_t* payload,uint32_t n)noexcept {
 if(!scratchPaletteShape(c)||!packet||!payload||n!=64||path!=3||!raw||raw->key!=packet||raw->bytes!=packetBytes)return {};
 const auto base=reinterpret_cast<uintptr_t>(packet),at=reinterpret_cast<uintptr_t>(payload);if(at<base||at-base<112||at-base>packetBytes||packetBytes-(at-base)<64)return {};
 const uint32_t off=uint32_t(at-base);if(off&15)return {};
 const auto rd=[&](uint32_t o){uint64_t q{};std::memcpy(&q,packet+o,8);return q;};
 const std::array<uint64_t,14> exact={0x1000000000000001ull,0xe,0x12fe0ccccccccull,0x50,0x1000000000000003ull,0xe,0xccccccccull,0x51,0x200000008ull,0x52,0,0x53,0x0800000000008004ull,0};
 for(unsigned i=0;i<exact.size();++i)if(rd(off-112+8*i)!=exact[i])return {};
 const auto bitblt=scratchPaletteUniqueAddress(raw,off-112,32),setup=scratchPaletteUniqueAddress(raw,off-80,64),image=scratchPaletteUniqueAddress(raw,off-16,80);
 if(!bitblt.known||bitblt.scratch||!setup.known||setup.scratch||!image.known||image.scratch||image.address!=image.tag+16||setup.address!=setup.tag+16||setup.tag+80!=image.tag)return {};
 uint64_t hash=14695981039346656037ull;for(unsigned i=0;i<64;++i)hash=(hash^payload[i])*1099511628211ull;
 ScratchPaletteSource s{issue,epoch,serial,hash,off,image.address+16,image.tag,image.tag==0x1734780?1u:image.tag==0x73a280?2u:0u};return s.valid()?std::optional<ScratchPaletteSource>{s}:std::nullopt;
}
struct ScratchPalettePlan {
 ScratchPaletteSource source;std::array<uint8_t,8192> page{};std::bitset<64> words{};NativeScratchBlocks staleBefore{};
 bool valid()const noexcept{return source.valid()&&words.count()==16&&scratchPaletteWholePageStale(staleBefore);}
};
inline std::optional<ScratchPalettePlan> scratchPaletteStage(const ScratchPaletteSource& src,const uint8_t* data,uint32_t n,const NativeScratchBlocks& stale)noexcept {
 if(!src.valid()||!data||n!=64||!scratchPaletteWholePageStale(stale))return {};
 uint64_t hash=14695981039346656037ull;for(unsigned i=0;i<64;++i)hash=(hash^data[i])*1099511628211ull;if(hash!=src.hash)return {};
 ScratchPalettePlan p{};p.source=src;p.staleBefore=stale;
 for(unsigned y=0;y<2;++y)for(unsigned x=0;x<8;++x){const auto a=fastAddressByteC32(0x2fe0,1,x,y)-383*8192u;if(a>=256||(a&3)||p.words[a/4])return {};p.words.set(a/4);std::memcpy(p.page.data()+a,data+(y*8+x)*4,4);}
 return p.valid()?std::optional<ScratchPalettePlan>{p}:std::nullopt;
}
inline bool scratchPaletteDiscardAllowed(const ScratchPalettePlan& p,const NativeScratchBlocks& current,const std::bitset<512>& pending)noexcept {return p.valid()&&p.staleBefore==current&&!pending[383];}
struct ScratchPaletteValidity {
 ScratchPaletteSource source{};std::bitset<64> words{};std::array<uint32_t,16> expected{};bool valid{};
 bool commit(const ScratchPalettePlan& p,const NativeScratchBlocks& stale,bool orderedUpload,bool noReadback,unsigned direction,unsigned copied,unsigned total)noexcept {
  if(!p.valid()||p.staleBefore!=stale||!orderedUpload||!noReadback||direction!=3||copied!=16||total)return false;source=p.source;words=p.words;
  for(unsigned i=0;i<16;++i){const unsigned j=(i&~24u)|((i&8u)<<1)|((i&16u)>>1);const auto a=fastAddressByteC32(0x2fe0,1,j&15,j>>4)-383*8192u;if(a>=256||(a&3)||!words[a/4])return false;std::memcpy(&expected[i],p.page.data()+a,4);}
  valid=true;return true;
 }
 void invalidateAll()noexcept{valid=false;words.reset();source={};expected={};}
 template<class Clut> bool actualPaletteExact(const Clut& clut)const noexcept {if(!valid)return false;for(unsigned i=0;i<16;++i)if((uint32_t(clut[i])|(uint32_t(clut[i+256])<<16))!=expected[i])return false;return true;}
 void invalidateWrite(const NativeScratchFootprint& f)noexcept{if(!f.exact||f.blocks[0x2fe0])invalidateAll();}
 // writeWithDiscard zeros the entire discardable page even if the actual
 // payload does not touch this block (GPU-newer or host-newer alike).
 void invalidateRestored(const NativeScratchOverwritePlan& p)noexcept{if(p.discardablePages[383]||p.shape.blocks[0x2fe0])invalidateAll();}
 bool allows(const GSTex0Reg& t,const GSTexClutReg& c,const NativeScratchBlocks& stale)const noexcept {
  if(!valid||!source.valid()||!stale[0x2fe0]||t.psm!=GS_PSM_T4||t.cbp!=0x2fe0||t.cpsm!=GS_PSM_CT32||t.csm||t.csa||t.cld!=1||c.cbw||c.cou||c.cov||t.tbp0!=0x3000||t.tcc!=1||t.tfx)return false;
  if(source.variant==1?(t.tbw!=2||t.tw!=6||t.th!=4):(t.tbw!=4||t.tw!=8||t.th!=5))return false;
  for(unsigned i=0;i<16;++i){const unsigned j=(i&~24u)|((i&8u)<<1)|((i&16u)>>1);const auto a=fastAddressByteC32(0x2fe0,1,j&15,j>>4)-383*8192u;if(a>=256||(a&3)||!words[a/4])return false;}return true;
 }
};
}

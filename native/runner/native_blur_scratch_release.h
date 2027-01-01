#pragma once
// Isolated native blur scratch restoration: physical GS blocks, never
// release from frame clear or draw. Exact complete host upload only.
#include "gs_progressive_transfer.h"
#include "gs_cpu_fastpath.h"
#include <array>
#include <bitset>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <vector>
namespace drakengard {
using NativeScratchBlocks=std::bitset<16384>;
struct NativeScratchFootprint {NativeScratchBlocks blocks{};bool exact{};};
inline NativeScratchFootprint nativeScratchBlocks(uint32_t base,uint32_t bw,uint32_t psm,uint32_t x,uint32_t y,uint32_t w,uint32_t h)noexcept {
 NativeScratchFootprint out{};if(base>=16384||!bw||bw>63||!w||!h||x>2047||y>2047||w>2048-x||h>2048-y)return out;
 auto map=[&](const auto& tab,unsigned bx,unsigned by){const unsigned rows=sizeof(tab)/sizeof(tab[0]),cols=sizeof(tab[0])/sizeof(tab[0][0]),stride=bw*64/(cols*bx);out.exact=true;for(unsigned j=y/by;j<=(y+h-1)/by;++j)for(unsigned i=x/bx;i<=(x+w-1)/bx;++i)out.blocks.set((base+32*(j/rows*stride+i/cols)+tab[j%rows][i%cols])&16383);};
 static constexpr uint8_t z32[4][8]={{24,25,28,29,8,9,12,13},{26,27,30,31,10,11,14,15},{16,17,20,21,0,1,4,5},{18,19,22,23,2,3,6,7}};
 switch(psm){case GS_PSM_CT32:case GS_PSM_CT24:case GS_PSM_T8H:case GS_PSM_T4HL:case GS_PSM_T4HH:map(GSPSMCT32::blockTable32,8,8);break;
 case GS_PSM_Z32:case GS_PSM_Z24:map(z32,8,8);break;case GS_PSM_CT16:map(GSPSMCT16::blockTable16,16,8);break;case GS_PSM_CT16S:map(GSPSMCT16::blockTable16S,16,8);break;case GS_PSM_Z16:map(GSPSMCT16::blockTableZ16,16,8);break;case GS_PSM_Z16S:map(GSPSMCT16::blockTableZ16S,16,8);break;case GS_PSM_T8:map(GSPSMT8::blockTable8,16,16);break;case GS_PSM_T4:map(GSPSMT4::blockTable4,32,16);break;default:break;}return out;
}
struct NativeScratchUploadShape {
 uint32_t base{},bw{},psm{},x{},y{},w{},h{};uint64_t bytes{};NativeScratchBlocks blocks{};
 bool operator==(const NativeScratchUploadShape&)const=default;
};
inline std::optional<NativeScratchUploadShape> nativeScratchFullUploadShape(const GSTransferCommand& c)noexcept {
 const auto& d=c.bitbltbuf;const auto& p=c.trxpos;const auto& s=c.trxreg;
 if(c.direction!=0||(d.dpsm!=GS_PSM_T4&&d.dpsm!=GS_PSM_CT32))return {};
 const unsigned bx=d.dpsm==GS_PSM_T4?32:8,by=d.dpsm==GS_PSM_T4?16:8;
 if(p.dsax%bx||p.dsay%by||s.rrw%bx||s.rrh%by)return {};
 const auto fp=nativeScratchBlocks(d.dbp,d.dbw,d.dpsm,p.dsax,p.dsay,s.rrw,s.rrh);const uint64_t pixels=uint64_t(s.rrw)*s.rrh;
 const uint64_t bytes=d.dpsm==GS_PSM_T4?pixels/2:pixels*4;
 // Every aligned logical block must correspond to one different physical
 // block, including valid VRAM wrap. No overlapped pitch/alias accepted.
 if(!fp.exact||!bytes||bytes>4u*1024u*1024u||fp.blocks.count()*256!=bytes)return {};
 return NativeScratchUploadShape{d.dbp,d.dbw,d.dpsm,p.dsax,p.dsay,s.rrw,s.rrh,bytes,fp.blocks};
}
struct NativeScratchStagedBlock {uint16_t block{};std::array<uint8_t,256> data{};};
struct NativeScratchOverwritePlan {
 NativeScratchUploadShape shape{};std::vector<NativeScratchStagedBlock> data;std::bitset<512> pages{},wholePages{};uint64_t payloadFnv{},transaction{};
 NativeScratchBlocks taintAtPrepare{};std::bitset<512> discardablePages{};bool discardProofBound{};
 bool ready()const noexcept{
  if(!transaction||!shape.bytes||data.size()!=shape.blocks.count()||data.size()*256!=shape.bytes||!pages.any())return false;
  std::bitset<512> touched{},full{};std::array<uint8_t,512> counts{};int prior=-1;
  for(const auto& b:data){if(b.block>=16384||int(b.block)<=prior||!shape.blocks[b.block])return false;prior=b.block;touched.set(b.block/32);++counts[b.block/32];}
  for(unsigned i=0;i<512;++i)if(counts[i]==32)full.set(i);return touched==pages&&full==wholePages;
 }
 bool write(uint8_t* vram,size_t size)const noexcept {if(!ready()||!vram||size<4u*1024u*1024u)return false;for(const auto& b:data)std::memcpy(vram+unsigned(b.block)*256,b.data.data(),256);return true;}
 std::bitset<512> discardProofFor(const NativeScratchBlocks& stale)const noexcept {
  std::bitset<512> out;if(!ready())return out;
  for(unsigned page=0;page<512;++page)if(pages[page]&&!wholePages[page]){bool safe=true;for(unsigned i=0;i<32;++i){const unsigned b=page*32+i;if(!shape.blocks[b]&&!stale[b]){safe=false;break;}}if(safe)out.set(page);}
  return out;
 }
 void bindDiscardProof(const NativeScratchBlocks& stale)noexcept {taintAtPrepare=stale;discardablePages=discardProofFor(stale);discardProofBound=true;}
 bool validDiscardProof()const noexcept{return ready()&&discardProofBound&&discardablePages==discardProofFor(taintAtPrepare);}
 // Deterministic fresh zero for untouched *still tainted* blocks on an
 // independently proven discardable page; never claim their restoration.
 bool writeWithDiscard(uint8_t* vram,size_t size)const noexcept {
  if(!validDiscardProof()||!vram||size<4u*1024u*1024u)return false;
  for(unsigned p=0;p<512;++p)if(discardablePages[p])std::memset(vram+p*8192u,0,8192u);
  return write(vram,size);
 }
 uint32_t pageWrittenMask(unsigned page)const noexcept {uint32_t m=0;if(page<512)for(unsigned b=0;b<32;++b)if(shape.blocks[page*32+b])m|=uint32_t(1)<<b;return m;}

};
// CPU swizzle to fresh block-local storage. Every byte/nibble lane must
// be written exactly once. No original VRAM byte is read even for PSMT4.
inline std::optional<NativeScratchOverwritePlan> nativeScratchPrepareOverwrite(const NativeScratchUploadShape& shape,std::span<const uint8_t> source,uint64_t transaction){
 if(!transaction||source.size()!=shape.bytes||shape.blocks.none()||shape.blocks.count()*256!=shape.bytes)return {};
 GSTransferCommand c{};c.direction=0;c.bitbltbuf.dbp=shape.base;c.bitbltbuf.dbw=uint8_t(shape.bw);c.bitbltbuf.dpsm=uint8_t(shape.psm);c.trxpos.dsax=uint16_t(shape.x);c.trxpos.dsay=uint16_t(shape.y);c.trxreg.rrw=uint16_t(shape.w);c.trxreg.rrh=uint16_t(shape.h);
 const auto expected=nativeScratchFullUploadShape(c);if(!expected||*expected!=shape)return {};
 NativeScratchOverwritePlan p;p.shape=shape;p.transaction=transaction;p.payloadFnv=14695981039346656037ull;for(auto v:source)p.payloadFnv=(p.payloadFnv^v)*1099511628211ull;
 p.data.reserve(shape.blocks.count());std::array<int32_t,16384> indices;indices.fill(-1);std::array<uint8_t,512> counts{};
 for(unsigned b=0;b<16384;++b)if(shape.blocks[b]){indices[b]=int32_t(p.data.size());p.data.push_back({uint16_t(b),{}});p.pages.set(b/32);++counts[b/32];}
 for(unsigned i=0;i<512;++i)if(counts[i]==32)p.wholePages.set(i);
 std::vector<std::array<uint8_t,256>> coverage(p.data.size());
 auto write=[&](uint32_t addr,uint8_t mask,uint8_t value){const auto i=indices[addr/256];if(i<0)return false;auto& m=coverage[i][addr%256];if(m&mask)return false;m|=mask;p.data[i].data[addr%256]|=value&mask;return true;};
 for(uint32_t y=0;y<shape.h;++y)for(uint32_t x=0;x<shape.w;++x){const size_t pixel=size_t(y)*shape.w+x;
  if(shape.psm==GS_PSM_T4){uint32_t addr{},shift{};fastAddressByteP4(shape.base,shape.bw,shape.x+x,shape.y+y,addr,shift);if((shift!=0&&shift!=4)||!write(addr,uint8_t(15u<<shift),uint8_t(((source[pixel/2]>>((pixel&1)*4))&15u)<<shift)))return {};}
  else{const auto addr=fastAddressByteC32(shape.base,shape.bw,shape.x+x,shape.y+y);for(unsigned n=0;n<4;++n)if(!write(addr+n,255,source[pixel*4+n]))return {};}}
 for(const auto& b:coverage)for(auto m:b)if(m!=255)return {};return p;
}
// Partial-page writes may preserve clean neighboring blocks only when host
// backing is authoritative: no GPU-newer page or pending GPU write. Full
// pages are destination-independent and need no readback before overwrite.
inline bool nativeScratchGpuOverwriteSafe(const NativeScratchOverwritePlan& p,const std::bitset<512>& pending,const std::bitset<512>& newer)noexcept {
 return p.ready()&&((p.pages&~p.wholePages)&(pending|newer)).none();
}
inline bool nativeScratchGpuDiscardSafe(const NativeScratchOverwritePlan& p,const std::bitset<512>& pending,const std::bitset<512>& newer)noexcept {
 if(!p.validDiscardProof())return false;const auto partial=p.pages&~p.wholePages;
 return (partial&pending).none()&&(partial&newer&~p.discardablePages).none();
}

struct NativeScratchReleaseTransaction {
 std::optional<NativeScratchUploadShape> shape;uint64_t id{},epoch{};bool prepared{};
 bool begin(const NativeScratchUploadShape& s,uint64_t serial,uint64_t e)noexcept{if(shape||!serial||!e)return false;shape=s;id=serial;epoch=e;prepared=false;return true;}
 bool pending()const noexcept{return bool(shape);}
 std::optional<NativeScratchOverwritePlan> prepare(const GSTransferCommand& c,const uint8_t* src,uint32_t bytes,uint32_t direction,uint32_t copied,uint32_t total,uint32_t x,uint32_t y,uint64_t e){
  auto s=nativeScratchFullUploadShape(c);if(!shape||prepared||!s||*s!=*shape||!src||bytes!=shape->bytes||direction!=0||copied||uint64_t(total)!=uint64_t(shape->w)*shape->h||x!=shape->x||y!=shape->y||e!=epoch)return {};
  auto p=nativeScratchPrepareOverwrite(*shape,{src,bytes},id);prepared=bool(p);return p;
 }
 bool completed(const NativeScratchOverwritePlan& p,uint32_t direction,uint32_t copied,uint32_t total,uint64_t e,bool gpuCommitted)const noexcept {
  return shape&&prepared&&p.ready()&&p.shape==*shape&&p.transaction==id&&e==epoch&&gpuCommitted&&direction==3&&!total&&uint64_t(copied)==uint64_t(shape->w)*shape->h;
 }
 void reset()noexcept{shape.reset();id=epoch=0;prepared=false;}
};
struct NativeScratchTaint {
 NativeScratchBlocks stale{};
 void taintBlur()noexcept{for(unsigned b=320*32;b<384*32;++b)stale.set(b);}
 size_t count()const noexcept{return stale.count();}bool any()const noexcept{return stale.any();}
 bool clean(const NativeScratchFootprint& f)const noexcept{return !any()||(f.exact&&(stale&f.blocks).none());}
 bool release(const NativeScratchOverwritePlan& p,bool realComplete)noexcept{if(!realComplete||!p.ready()||(stale&p.shape.blocks).none())return false;stale&=~p.shape.blocks;return true;}
};
}

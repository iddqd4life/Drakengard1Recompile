#pragma once
// Private live provenance adapter. The caller must be the actual parser/backend
// seam; constructing metadata from a historical log is not accepted.
#include "native_water_current_omit_producer.h"
#include "native_water_backend_trace.h"
namespace drakengard::water_current_omit_private {
inline std::optional<ActualPort> currentActualPort(uint64_t epoch,unsigned kind,bool atParserStart=false)noexcept{
 using namespace water_backend_trace_detail;
 const auto& c=gsCapturePacketMetadata;
 if(c.path!=2||!c.issue||!c.data||!c.waterPath2||!epoch||(kind!=2&&kind!=3))return {};
 const uint32_t length=kind==2?WaterCntBytes:WaterRestoreBytes;
 if(c.bytes!=length)return {};
 const auto m=map(atParserStart?0:gsCurrentGifDataOffset,8);
 if(!m.exact||!m.stamp.key||m.stamp.kind!=kind)return {};
 auto r=waterPhysicalLookup(m.stamp.key);if(!r)return {};
 const uint32_t tag=kind==2?r->key.tag:WaterRestoreTag,base=tag+16;
 const uint64_t hash=kind==2?r->key.hash:r->restoreHash;
 if(m.stamp.payloadTag!=tag||m.stamp.payloadHash!=hash||m.address<base||m.address>=base+length||!c.waterPath2->pairCopy.valid()||c.waterPath2->pairCopy.key!=r->key)return {};
 if(atParserStart&&m.address!=base)return {};
 return ActualPort{r->key,c.waterPath2->pairCopy,c.issue,epoch,m.address-base,c.path,kind,true};
}
struct PaletteSnapshot {
 WaterPhysicalKey key{};uint64_t issue{},epoch{};uint32_t port{};
 WaterPairCopyProof pair{};std::array<uint32_t,256> rgba{};
 bool exact{};
 bool matches(const ActualPort& p)const noexcept{return exact&&key==p.key&&issue==p.issue&&epoch==p.epoch&&samePair(pair,p.pair);}
};
// Before the actual real load, allow only a current, fully identified TEX0
// CLD1 at the expected parser offset. This also scopes bypass of CLUT cache.
inline bool waterPaletteLoadExact(const ActualPort& p,const GSTex0Reg& t,uint32_t expectedPort)noexcept{
 if(!p.exactSource||p.path!=2||p.kind!=2||p.port!=expectedPort)return false;
 return waterPackedTex0(t)==(expectedPort==0xd0?0x20057c859930aba0ull:0x20057c059930ab60ull)&&(expectedPort==0xd0||expectedPort==0x130||expectedPort==0x160);
}
// Caller invokes AFTER actual LoadClutUnlocked, NOT cache hit/readback.
template<class ActualClut> std::optional<PaletteSnapshot> capturePalette(const ActualPort& p,const GSTex0Reg& t,const ActualClut& clut)noexcept{
 if(!waterPaletteLoadExact(p,t,p.port))return {};
 auto source=waterPhysicalLookup(p.key);if(!source||!source->asset)return {};
 PaletteSnapshot out{p.key,p.issue,p.epoch,p.port,p.pair,{},false};
 for(unsigned i=0;i<256;++i)out.rgba[i]=uint32_t(clut[i])|(uint32_t(clut[i+256])<<16);
 out.exact=paletteExact(out.rgba.data(),*source->asset,p.port==0xd0?1:0);
 if(!out.exact)return {};return out;
}
}



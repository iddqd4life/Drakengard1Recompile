#pragma once
// Strict-only observation of the actual serial VIF1 DMA chain and DIRECT delivery.
// Unknown is intentionally preserved for threaded/normal DMA, truncated chains,
// oversized diagnostics, missing command copies or lost arbiter identity.
#include "gs_capture_trace_mode.h"
#include "gs_dma_source.h"
#include <algorithm>
#include <limits>
#include <vector>
namespace drakengard {
struct HardVifSourceSpan { uint32_t offset{},physical{},bytes{},tag{};bool scratch{},tte{}; };
struct HardVifSourceAddress {bool known{},scratch{},tte{};uint32_t physical{},tag{};};
struct HardVifChainSource {
 uint64_t serial{};uint32_t tadr{},chcr{};GsDmaCpuContext cpu{};
 std::vector<uint8_t> copy;std::vector<HardVifSourceSpan> spans;
 HardVifSourceAddress address(uint32_t offset,uint32_t bytes)const noexcept{
  for(const auto&s:spans)if(offset>=s.offset&&uint64_t(offset)+bytes<=uint64_t(s.offset)+s.bytes)return {true,s.scratch,s.tte,s.physical+offset-s.offset,s.tag};
  return {};
 }
 bool matches(const uint8_t* d,size_t n)const noexcept{return d&&n==copy.size()&&std::equal(copy.begin(),copy.end(),d);}
};
struct HardVifDirectSource {
 std::shared_ptr<const HardVifChainSource> chain;
 uint32_t commandOffset{},code{},payloadOffset{},bytes{};
 HardVifSourceAddress address(uint32_t offset,uint32_t n=1)const noexcept {
  if(!chain||offset>=bytes||n>bytes-offset)return {};
  return chain->address(payloadOffset+offset,n);
 }
 bool matches(const uint8_t* data,uint32_t n)const noexcept{
  return chain&&data&&n==bytes&&payloadOffset<=chain->copy.size()&&n<=chain->copy.size()-payloadOffset&&std::equal(chain->copy.begin()+payloadOffset,chain->copy.begin()+payloadOffset+n,data);
 }
};
namespace hard_vif_path2_detail {
 template<class T> struct Queued {const uint8_t* key{};std::shared_ptr<const T> owned;};
 struct State {
  HardVifChainSource builder;bool active{},bad{},tagKnown{};uint32_t tag{};
  std::array<Queued<HardVifChainSource>,8> pending;size_t next{};
  std::array<Queued<HardVifDirectSource>,16> packets;size_t packetNext{};
 };
 inline State& state(){static thread_local State s;return s;}
 inline std::atomic<uint64_t> serial{};
 template<class T,size_t N> void forget(std::array<Queued<T>,N>& list,const uint8_t* key)noexcept{for(auto&item:list)if(item.key==key)item={};}
 template<class T,size_t N> std::shared_ptr<const T> take(std::array<Queued<T>,N>& list,const uint8_t* key)noexcept{
  if(!key)return {};std::shared_ptr<const T> result;
  for(auto&item:list)if(item.key==key){if(result){forget(list,key);return {};}result=std::move(item.owned);item={};}
  return result;
 }
 struct ChainScope {const uint8_t* key{};std::shared_ptr<const HardVifChainSource> map;};
 struct PacketScope {const uint8_t* key{};std::shared_ptr<const HardVifDirectSource> source;};
 inline ChainScope& currentScope(){static thread_local ChainScope value;return value;}
 inline PacketScope& offerScope(){static thread_local PacketScope value;return value;}
}
inline void hardVifChainBegin(uint32_t tadr,uint32_t chcr)noexcept{
 if(!hardNativeIngressProvenanceEnabled())return;
 using namespace hard_vif_path2_detail;
 try{auto&s=state();s.builder={};s.active=true;s.bad=s.tagKnown=false;s.builder.serial=serial.fetch_add(1,std::memory_order_relaxed)+1;s.builder.tadr=tadr;s.builder.chcr=chcr;s.builder.cpu=gsDmaCpuContext;}catch(...){}
}
inline void hardVifChainTag(uint32_t phys)noexcept{
 if(!hardNativeIngressProvenanceEnabled())return;
 auto&s=hard_vif_path2_detail::state();if(s.active){s.tag=phys;s.tagKnown=true;}
}
inline void hardVifChainAppend(size_t offset,uint32_t physical,uint32_t bytes,bool scratch,bool tte,const uint8_t* data)noexcept{
 if(!hardNativeIngressProvenanceEnabled())return;
 auto&s=hard_vif_path2_detail::state();auto& b=s.builder;if(!s.active||s.bad||!bytes)return;
 constexpr size_t limit=256u*1024u;
 if(!data||!s.tagKnown||offset!=b.copy.size()||offset>limit||bytes>limit-offset||uint64_t(physical)+bytes>UINT32_MAX||b.spans.size()>=1024){s.bad=true;return;}
 try{b.spans.push_back({uint32_t(offset),physical,bytes,s.tag,scratch,tte});b.copy.insert(b.copy.end(),data,data+bytes);}catch(...){s.bad=true;}
}
inline void hardVifChainQueue(const uint8_t* data,size_t n,bool ended)noexcept{
 if(!hardNativeIngressProvenanceEnabled())return;
 using namespace hard_vif_path2_detail;
 auto&s=state();forget(s.pending,data);const bool accept=s.active&&!s.bad&&ended&&s.builder.matches(data,n);s.active=false;
 if(!accept)return;try{s.pending[s.next++%s.pending.size()]={data,std::make_shared<const HardVifChainSource>(std::move(s.builder))};}catch(...){}
}
inline void hardVifForgetThreaded(const uint8_t* data)noexcept{
 if(hardNativeIngressProvenanceEnabled())hard_vif_path2_detail::forget(hard_vif_path2_detail::state().pending,data);
}
class HardVifChainScope {
 hard_vif_path2_detail::ChainScope previous_{};bool active_{};
public:
 HardVifChainScope(const uint8_t* data,uint32_t n)noexcept{
  if(!hardNativeIngressProvenanceEnabled())return;using namespace hard_vif_path2_detail;
  active_=true;previous_=std::move(currentScope());auto m=take(state().pending,data);currentScope()={data,m&&m->matches(data,n)?std::move(m):nullptr};
 }
 ~HardVifChainScope(){if(active_)hard_vif_path2_detail::currentScope()=std::move(previous_);}
};
class HardVifDirectScope {
 hard_vif_path2_detail::PacketScope previous_{};bool active_{};
public:
 HardVifDirectScope(const uint8_t* data,uint32_t n,uint32_t pos,uint32_t cmd,uint32_t bytes,bool truncated)noexcept{
  if(!hardNativeIngressProvenanceEnabled())return;using namespace hard_vif_path2_detail;active_=true;previous_=std::move(offerScope());offerScope()={};
  const auto& c=currentScope();if(truncated||!data||!c.map||c.key!=data||n!=c.map->copy.size()||pos<4u||pos>n||!bytes||bytes>n-pos||!c.map->matches(data,n)||((cmd>>24)&0x7fu)<0x50u||((cmd>>24)&0x7fu)>0x51u)return;
  uint32_t raw{};std::memcpy(&raw,data+pos-4,4);if(raw!=cmd)return;
  try{offerScope()={data+pos,std::make_shared<const HardVifDirectSource>(HardVifDirectSource{c.map,pos-4,cmd,pos,bytes})};}catch(...){}
 }
 ~HardVifDirectScope(){if(active_)hard_vif_path2_detail::offerScope()=std::move(previous_);}
};
inline void hardVifRelayDirect(const uint8_t* from,uint32_t bytes,const uint8_t* to)noexcept{
 if(!hardNativeIngressProvenanceEnabled())return;using namespace hard_vif_path2_detail;
 auto&s=state();forget(s.packets,to);
 if(offerScope().key!=from||!offerScope().source||!offerScope().source->matches(from,bytes)||!offerScope().source->matches(to,bytes))return;
 s.packets[s.packetNext++%s.packets.size()]={to,std::move(offerScope().source)};offerScope()={};
}
inline std::shared_ptr<const HardVifDirectSource> hardVifTakeDirect(const uint8_t* data,uint32_t bytes)noexcept{
 if(!hardNativeIngressProvenanceEnabled())return {};using namespace hard_vif_path2_detail;
 if(data&&offerScope().key==data){auto m=std::move(offerScope().source);offerScope()={};return m&&m->matches(data,bytes)?m:nullptr;}
 auto m=take(state().packets,data);return m&&m->matches(data,bytes)?m:nullptr;
}
}

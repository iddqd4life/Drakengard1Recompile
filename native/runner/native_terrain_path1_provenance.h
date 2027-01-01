#pragma once
// Private exact PATH1 provenance state machine. Diagnostic only: no skip API.
#include "native_terrain_lineage_core.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <span>
#include <type_traits>
#include <vector>
namespace drakengard {
namespace terrain_path1 {
using terrain_lineage::RunToken;using terrain_lineage::Owner;using Bytes=std::span<const uint8_t>;
struct Origin {RunToken run{};uint64_t id{},issueCycle{},submitCycle{},hash{};uint32_t issuePc{},submitPc{},source{},bytes{};bool water{};explicit operator bool()const{return id&&run&&bytes&&!(bytes&15u);}};
inline uint64_t digest(Bytes b)noexcept{uint64_t h=14695981039346656037ull;for(uint8_t x:b)h=(h^x)*1099511628211ull;return h;}
inline bool completeGif(Bytes b)noexcept{size_t off=0;if(b.empty()||(b.size()&15u))return false;while(off+16<=b.size()){uint64_t lo{};std::memcpy(&lo,b.data()+off,8);const uint32_t loops=lo&0x7fffu,fmt=(lo>>58)&3u,nreg0=(lo>>60)&15u,nreg=nreg0?nreg0:16u;const uint64_t qwc=fmt==0?uint64_t(loops)*nreg:fmt==1?(uint64_t(loops)*nreg+1)/2:loops;off+=16;if(qwc>(b.size()-off)/16u)return false;off+=size_t(qwc)*16u;if(lo&0x8000u)return off==b.size();}return false;}
struct Delivery {Origin origin{};uint64_t parserId{};explicit operator bool()const{return bool(origin);}};
struct Stats {uint64_t created{},offers{},copies{},deliveries{},parsers{},closed{},rejected{},evicted{},bytes{};};
class Registry {
 enum class Stage:uint8_t{Free,Producer,Offered,Copied,Delivered,Parser};
 struct Entry {Origin o{};Stage stage{};const uint8_t* offer{};const uint8_t* copied{};std::vector<uint8_t> exact;uint64_t parser{};};
 static constexpr size_t Capacity=256,MaxBytes=16u*1024u*1024u,MaxPacket=64u*1024u;
 std::array<Entry,Capacity> entries_{};std::mutex mutex_;Stats stats_{};uint64_t seq_{},parseSeq_{};size_t bytes_{};
 Entry* find(uint64_t id)noexcept{if(!id)return nullptr;for(auto&e:entries_)if(e.stage!=Stage::Free&&e.o.id==id)return &e;return nullptr;}
 static bool equal(const Entry& e,Bytes b)noexcept{return b.size()==e.exact.size()&&std::equal(b.begin(),b.end(),e.exact.begin());}
 void erase(Entry& e)noexcept{bytes_-=e.exact.size();e={};}
 bool reject(Entry* e=nullptr)noexcept{++stats_.rejected;if(e)erase(*e);return false;}
public:
 uint64_t finish(RunToken run,uint32_t issuePc,uint32_t submitPc,uint32_t source,uint64_t issue,uint64_t submit,Bytes packet,bool water)noexcept{
  if(!run||packet.empty()||packet.size()>MaxPacket||(packet.size()&15u)||submit<issue)return 0;
  try{std::lock_guard lock(mutex_);Entry* slot=nullptr;for(auto&e:entries_)if(e.stage==Stage::Free){slot=&e;break;}if(!slot||bytes_>MaxBytes-packet.size()){++stats_.evicted;return 0;}
   std::vector<uint8_t> exact(packet.begin(),packet.end());const auto id=++seq_;Origin o{run,id,issue,submit,digest(packet),issuePc,submitPc,source,uint32_t(packet.size()),water};
   *slot={o,Stage::Producer,nullptr,nullptr,std::move(exact),0};bytes_+=packet.size();++stats_.created;stats_.bytes+=packet.size();return id;
  }catch(...){return 0;}
 }
 bool offer(uint64_t id,const uint8_t* p,uint32_t n,uint32_t submitPc,uint32_t source,uint64_t issue,uint64_t submit)noexcept{
  if(!id)return false;std::lock_guard lock(mutex_);auto*e=find(id);if(!e||!p||e->stage!=Stage::Producer||e->o.submitPc!=submitPc||e->o.source!=source||e->o.issueCycle!=issue||e->o.submitCycle!=submit||!equal(*e,{p,n}))return reject(e);e->offer=p;e->stage=Stage::Offered;++stats_.offers;return true;
 }
 bool relay(uint64_t id,const uint8_t* source,uint32_t n,const uint8_t* copy)noexcept{
  std::lock_guard lock(mutex_);Entry* e=find(id);
  // New allocation invalidates any stale old copy association, including unknown source.
  for(auto&other:entries_)if(copy&&other.stage==Stage::Copied&&other.copied==copy&& &other!=e){erase(other);++stats_.rejected;}
  if(!id)return false;
  if(!e||!source||!copy||e->stage!=Stage::Offered||e->offer!=source||!equal(*e,{source,n})||!equal(*e,{copy,n}))return reject(e);
  e->offer=nullptr;e->copied=copy;e->stage=Stage::Copied;++stats_.copies;return true;
 }
 Delivery take(const uint8_t* copy,uint32_t n)noexcept{
  if(!copy)return {};std::lock_guard lock(mutex_);for(auto&e:entries_)if(e.stage==Stage::Copied&&e.copied==copy){if(!equal(e,{copy,n})){reject(&e);return {};}e.stage=Stage::Delivered;++stats_.deliveries;return {e.o,0};}return {};
 }
 Delivery enter(uint64_t id,const uint8_t* data,uint32_t n)noexcept{
  if(!id)return {};std::lock_guard lock(mutex_);auto*e=find(id);if(!e||!data||e->stage!=Stage::Delivered||e->copied!=data||!equal(*e,{data,n})){reject(e);return {};}
  e->stage=Stage::Parser;e->parser=++parseSeq_;++stats_.parsers;return {e->o,e->parser};
 }
 bool close(uint64_t id,uint64_t parser)noexcept{if(!id)return false;std::lock_guard lock(mutex_);auto*e=find(id);if(!e||e->stage!=Stage::Parser||e->parser!=parser)return reject(e);++stats_.closed;erase(*e);return true;}
 void cancelPending(uint64_t id)noexcept{if(!id)return;std::lock_guard lock(mutex_);auto*e=find(id);if(e&&(e->stage==Stage::Producer||e->stage==Stage::Offered||e->stage==Stage::Delivered))reject(e);}
 Origin origin(uint64_t id)noexcept{std::lock_guard lock(mutex_);auto*e=find(id);return e?e->o:Origin{};}
 Stats stats()noexcept{std::lock_guard lock(mutex_);return stats_;}
};
static_assert(std::is_trivially_copyable_v<RunToken>);static_assert(std::is_trivially_copyable_v<Origin>);
struct Producer {RunToken current{},issued{};const void* vu{};uint64_t issueCycle{};uint32_t issuePc{},source{};bool water{},issuedWater{};};
static_assert(std::is_trivially_copyable_v<Producer>);
inline thread_local Producer producer{}; // POD only, no nontrivial MinGW TLS init
class ProducerScope {RunToken prev{};bool water_{};public:ProducerScope(RunToken token,bool water)noexcept:prev(producer.current),water_(producer.water){producer.current=token;producer.water=water;}~ProducerScope(){producer.current=prev;producer.water=water_;}};
inline void issue(const void* owner,uint64_t cycle,uint32_t pc,uint32_t addr)noexcept{producer.issued=producer.current;producer.issuedWater=producer.water;producer.vu=owner;producer.issueCycle=cycle;producer.issuePc=pc;producer.source=addr;}
inline uint64_t finish(Registry& r,const void* owner,uint64_t issueCycle,uint64_t submitCycle,uint32_t submitPc,uint32_t source,Bytes packet)noexcept{
 if(producer.vu!=owner||producer.issueCycle!=issueCycle||producer.source!=source){producer.issued={};producer.vu=nullptr;return 0;}
 auto t=producer.issued;auto w=producer.issuedWater;producer.issued={};producer.vu=nullptr;return r.finish(t,producer.issuePc,submitPc,source,issueCycle,submitCycle,packet,w);
}
}
}

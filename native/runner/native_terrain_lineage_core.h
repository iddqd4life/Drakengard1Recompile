#pragma once
// Private CPU lineage prototype. No render, device, memory or skip side effects.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <span>
#include <vector>
namespace terrain_lineage {
using Bytes=std::span<const uint8_t>;
struct Frame {uint64_t id{},generation{};uint32_t root{};bool operator==(const Frame&)const=default;explicit operator bool()const{return id&&generation&&root>=0x10000&&!(root&15);}};
struct Key {uint64_t resource{};uint32_t ordinal{},cluster{},descriptor{},pass{},lod{};bool operator==(const Key&)const=default;explicit operator bool()const{return resource&&pass<3&&lod<4;}};
struct Range {Key key;uint32_t slot{},oldTail{},start{},geometry{},tail{};std::vector<uint8_t> sealed;bool water{};};
struct Asset{uint64_t resource{};uint32_t base{};std::shared_ptr<const std::vector<uint8_t>> bytes;};
struct Source {Key key;uint32_t address{};std::vector<uint8_t> bytes;}; // only after independent exact KVM/ELF source proof
struct Owner {enum Kind:uint8_t{Unknown,Draw,Structural,Other} kind=Unknown;Key key{};bool operator==(const Owner&)const=default;};
inline bool fits(Bytes b,uint64_t p,uint64_t n){return p<=b.size()&&n<=b.size()-p;}
inline uint32_t u32(Bytes b,size_t p){uint32_t x{};std::memcpy(&x,b.data()+p,4);return x;}
inline bool aligned(uint32_t x){return !(x&15u);}
inline bool expectedSlot(uint32_t slot,uint32_t pass){return (pass==0&&slot==3)||(pass==1&&slot==5)||(pass==2&&slot==10);}
struct Ledger {
 static constexpr size_t MaxDraws=1024,MaxBytes=16u*1024u*1024u;
 Frame frame{};std::vector<Range> ranges;std::vector<Source> sources;std::vector<Asset> assets;bool sealed{},bad{};size_t bytes{};
 bool begin(Frame f,Bytes ram){*this={};if(!f||!fits(ram,0x4f9250,4)||u32(ram,0x4f9250)!=f.root)return bad=true,false;frame=f;return true;}
 bool add(Key k,uint32_t slot,uint32_t oldTail,uint32_t start,uint32_t geometry,uint32_t tail,Bytes ram){
  if(bad||sealed||!frame||!k||k.ordinal!=ranges.size()||ranges.size()>=MaxDraws||!expectedSlot(slot,k.pass)||!aligned(oldTail)||!aligned(start)||!aligned(geometry)||!aligned(tail)||!(start<=geometry&&geometry<tail)||!fits(ram,start,uint64_t(tail)-start+16)||!fits(ram,oldTail,16)||!fits(ram,0x4f9250+8+4*slot,4)||u32(ram,0x4f9250)!=frame.root||u32(ram,0x4f9254)!=tail+16||u32(ram,0x4f9250+8+4*slot)!=tail||u32(ram,oldTail)!=0x20000000u||u32(ram,oldTail+4)!=(start&0x0fffffffu)||u32(ram,oldTail+8)||u32(ram,oldTail+12))return bad=true,false;
  for(const auto& r:ranges)if(start<=r.tail&&r.start<=tail)return bad=true,false;
  try{ranges.push_back({k,slot,oldTail,start,geometry,tail,{}});return true;}catch(...){return bad=true,false;}
 }
 bool approveSource(Key k,uint32_t address,Bytes exact){
  if(bad||sealed||exact.empty()||exact.size()>MaxBytes-bytes||uint64_t(address)+exact.size()>0x2000000ull)return bad=true,false;
  try{sources.push_back({k,address,{exact.begin(),exact.end()}});bytes+=exact.size();return true;}catch(...){return bad=true,false;}
 }
 bool seal(Frame f,Bytes ram,std::span<const Key> semantic){
  if(bad||sealed||f!=frame||!fits(ram,0x4f9250,4)||u32(ram,0x4f9250)!=frame.root||semantic.size()!=ranges.size()||ranges.empty())return bad=true,false;
  try{for(size_t i=0;i<ranges.size();++i){auto& r=ranges[i];const size_t n=size_t(r.tail)-r.start+16;
    if(r.key!=semantic[i]||!fits(ram,r.start,n)||n>MaxBytes-bytes||!fits(ram,r.oldTail,16)||u32(ram,r.oldTail)!=0x20000000u||u32(ram,r.oldTail+4)!=(r.start&0x0fffffffu)||u32(ram,r.oldTail+8)||u32(ram,r.oldTail+12))return bad=true,false;
    r.sealed.assign(ram.begin()+r.start,ram.begin()+r.start+n);bytes+=n;}
    for(auto& s:sources)if(std::none_of(ranges.begin(),ranges.end(),[&](const Range& r){return r.key==s.key;}))return bad=true,false;
    sealed=true;return true;
  }catch(...){return bad=true,false;}
 }
 Owner owner(uint32_t phys,Bytes exact,bool scratch)const noexcept{
  if(!sealed||bad||scratch||exact.size()!=16||!aligned(phys))return {};
  for(const auto& r:ranges){if(phys<r.start||phys>r.tail)continue;const size_t off=phys-r.start;if(!fits(r.sealed,off,16)||!std::equal(exact.begin(),exact.end(),r.sealed.begin()+off))return {};
   if(phys==r.tail){if(u32(exact,0)==0x20000000u&&!u32(exact,8)&&!u32(exact,12))return {Owner::Structural,{}};return {};}
   return {Owner::Draw,r.key};}
  // The committed old-tail structural link can be outside the draw range.
  for(const auto&r:ranges)if(phys==r.oldTail&&u32(exact,0)==0x20000000u&&u32(exact,4)==(r.start&0x0fffffffu)&&!u32(exact,8)&&!u32(exact,12))return {Owner::Structural,{}};
  return {};
 }
 bool payload(Owner o,uint32_t source,Bytes exact,bool scratch)const noexcept{
  if(o.kind!=Owner::Draw||scratch||exact.empty())return false;
  for(const auto&r:ranges)if(r.key==o.key&&source>=r.start&&fits(r.sealed,source-r.start,exact.size())&&std::equal(exact.begin(),exact.end(),r.sealed.begin()+source-r.start))return true;
  for(const auto&a:assets)if(a.resource==o.key.resource&&a.bytes&&source>=a.base&&fits(*a.bytes,source-a.base,exact.size())&&std::equal(exact.begin(),exact.end(),a.bytes->begin()+source-a.base))return true;
  for(const auto&s:sources)if(s.key==o.key&&source>=s.address&&fits(s.bytes,source-s.address,exact.size())&&std::equal(exact.begin(),exact.end(),s.bytes.begin()+source-s.address))return true;
  return false;
 }
};
struct Tag {uint32_t phys{},id{},qwc{},addr{},ordinal{},payloadBytes{},tteBytes{};bool scratch{},tte{};Owner owner{};std::array<uint8_t,16> exact{};};
struct Span {uint32_t offset{},physical{},tagOrdinal{};bool scratch{},tte{};Owner owner{};uint32_t size{};};
struct QueueMap {
 static constexpr size_t MaxTags=4096,MaxSpans=8192,MaxBytes=16u*1024u*1024u;
 Frame frame{};uint64_t issue{};uint32_t tadr{},chcr{};std::vector<Tag> tags;std::vector<Span> spans;std::vector<uint32_t> waterDraws;std::vector<uint8_t> copy;bool bad{},queued{},terminated{};
 bool begin(const Ledger& l,uint64_t serial,uint32_t initialTag,uint32_t control){*this={};if(!l.sealed||l.bad||!serial||!initialTag)return bad=true,false;frame=l.frame;issue=serial;tadr=initialTag;chcr=control;try{for(const auto&r:l.ranges)if(r.water)waterDraws.push_back(r.key.ordinal);}catch(...){return bad=true,false;}return true;}
 bool completeTag()const noexcept{if(tags.empty())return true;const auto&t=tags.back();return t.payloadBytes==t.qwc*16u&&t.tteBytes==(t.tte?8u:0u);}
 bool tag(const Ledger& l,uint32_t phys,bool scratch,Bytes exact,bool tte){
  if(bad||queued||!frame||!completeTag()||frame!=l.frame||exact.size()!=16||tags.size()>=MaxTags||tte!=bool(chcr&0x40))return bad=true,false;
  Tag t{};t.phys=phys;t.scratch=scratch;t.tte=tte;t.ordinal=uint32_t(tags.size());t.id=(u32(exact,0)>>28)&7;t.qwc=u32(exact,0)&0xffff;t.addr=u32(exact,4)&0x7fffffffu;t.owner=l.owner(phys,exact,scratch);std::copy(exact.begin(),exact.end(),t.exact.begin());
  // Duplicate physical tag visits are explicit ambiguity. Caller must supply
  // verified call-stack occurrence lineage before classifying such reuse.
  if(std::any_of(tags.begin(),tags.end(),[&](const Tag& old){return old.phys==phys&&old.scratch==scratch;}))t.owner={};
  try{tags.push_back(t);return true;}catch(...){return bad=true,false;}
 }
 bool append(const Ledger& l,uint32_t offset,uint32_t physical,bool scratch,Bytes exact,bool tte){
  if(bad||queued||frame!=l.frame||tags.empty()||offset!=copy.size()||exact.empty()||spans.size()>=MaxSpans||exact.size()>MaxBytes-copy.size())return bad=true,false;
  auto&t=tags.back();Owner owner=t.owner;
  if(tte){if(!t.tte||t.tteBytes||t.payloadBytes||physical!=t.phys+8||scratch!=t.scratch||exact.size()!=8||!std::equal(exact.begin(),exact.end(),t.exact.begin()+8))return bad=true,false;t.tteBytes=8;}
  else {if(t.tte&&t.tteBytes!=8u)return bad=true,false;if(exact.size()>t.qwc*16u-t.payloadBytes)return bad=true,false;const bool external=t.id==0||t.id==3||t.id==4;const uint64_t expect=(external?uint64_t(t.addr):uint64_t(t.phys)+16)+t.payloadBytes;if(scratch||expect!=physical||!l.payload(owner,physical,exact,scratch))owner={};t.payloadBytes+=uint32_t(exact.size());}
  try{spans.push_back({offset,physical,t.ordinal,scratch,tte,owner,uint32_t(exact.size())});copy.insert(copy.end(),exact.begin(),exact.end());return true;}catch(...){return bad=true,false;}
 }
 bool queue(Bytes actual,bool endOfChain,bool tagLimitOrError){
  if(bad||queued||!completeTag()||!endOfChain||tagLimitOrError||actual.size()!=copy.size()||!std::equal(actual.begin(),actual.end(),copy.begin()))return bad=true,false;
  terminated=endOfChain;queued=true;return true;
 }
 bool matches(Bytes actual)const noexcept{return queued&&!bad&&actual.size()==copy.size()&&std::equal(actual.begin(),actual.end(),copy.begin());}
 Owner command(uint32_t offset,uint32_t size)const noexcept{
  if(!queued||bad||!size||!fits(copy,offset,size))return {};
  uint32_t cursor=offset,end=offset+size;Owner o{};bool first=true;
  for(const auto&s:spans){if(s.offset+s.size<=cursor)continue;if(s.offset>cursor||s.owner.kind==Owner::Unknown)return {};if(first){o=s.owner;first=false;}else if(o!=s.owner)return {};cursor=std::min(end,s.offset+s.size);if(cursor==end)return o;}
  return {};
 }
 bool water(uint32_t ordinal)const noexcept{return std::find(waterDraws.begin(),waterDraws.end(),ordinal)!=waterDraws.end();}
 bool allSpansTerrain()const noexcept{return queued&&!bad&&terminated&&!spans.empty()&&std::all_of(tags.begin(),tags.end(),[](const Tag&t){return t.owner.kind==Owner::Draw||t.owner.kind==Owner::Structural;})&&std::all_of(spans.begin(),spans.end(),[](const Span&s){return s.owner.kind==Owner::Draw||s.owner.kind==Owner::Structural;});}
 bool allDrawKeysSeen(const Ledger& l)const noexcept {if(!allSpansTerrain()||!l.sealed||l.frame!=frame)return false;return std::all_of(l.ranges.begin(),l.ranges.end(),[&](const Range&r){return std::any_of(tags.begin(),tags.end(),[&](const Tag&t){return t.owner.kind==Owner::Draw&&t.owner.key==r.key;});});}
};
struct RunToken {Frame frame{};uint64_t queueIssue{},runId{},codeGeneration{},codeHash{};uint32_t commandOffset{},entry{},top{},itop{};Owner owner{};bool operator==(const RunToken&)const=default;explicit operator bool()const{return frame&&queueIssue&&runId&&owner.kind==Owner::Draw;}};
inline RunToken run(const QueueMap&m,uint64_t rid,uint32_t commandOffset,uint32_t entry,uint32_t top,uint32_t itop,uint64_t gen,uint64_t hash){const auto owner=m.command(commandOffset,4);return {m.frame,m.issue,rid,gen,hash,commandOffset,entry,top,itop,owner};}
// Token must be stored at actual XGKICK issue (not whichever run is current
// when packet retires); then tied to the exact arbiter copy at actual submit.
struct KickToken {RunToken run;uint64_t kickId{},issueCycle{};uint32_t issuePc{},vuAddress{};explicit operator bool()const{return run&&kickId;}};
}

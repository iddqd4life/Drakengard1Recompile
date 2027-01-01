#pragma once
// Private staged diagnostic only; cannot authorize suppression.
#include "native_water_ready_types.h"
#include "native_water_physical_source.h"
#include <memory>
#include <mutex>
#include <optional>
namespace drakengard {
enum class NativeWaterReadyStatus:uint8_t{Missing,Busy,Foreign,Committed,Prepared,Presented,GpuReady};
inline const char* nativeWaterReadyStatusName(NativeWaterReadyStatus s)noexcept{switch(s){case NativeWaterReadyStatus::Missing:return "missing";case NativeWaterReadyStatus::Busy:return "busy";case NativeWaterReadyStatus::Foreign:return "foreign";case NativeWaterReadyStatus::Committed:return "committed";case NativeWaterReadyStatus::Prepared:return "prepared";case NativeWaterReadyStatus::Presented:return "presented";case NativeWaterReadyStatus::GpuReady:return "gpu_ready";}return "unknown";}
inline std::atomic<uint64_t> nativeWaterCurrentLastReadyFrame{},nativeWaterCurrentLastReadyQueryFrame{};
inline void nativeWaterCurrentMax(std::atomic<uint64_t>& target,uint64_t frame)noexcept{auto old=target.load(std::memory_order_relaxed);while(old<frame&&!target.compare_exchange_weak(old,frame,std::memory_order_release,std::memory_order_relaxed)){} }
template<class Publication,size_t Slots=8> class NativeWaterReadyMailboxT {
 struct Slot {std::mutex mutex;WaterPhysicalKey key{};std::weak_ptr<const Publication> exact;const void* terrain{};std::array<NativeWaterReadyDrawKey,16> expected{};size_t count{};::native_terrain::WaterAnimation animation{};NativeWaterReadyTexture texture{};uint64_t prepared{},presented{},ready{};};
 std::array<Slot,Slots> slots_{};std::atomic<uint64_t> order_{};
 static bool same(const std::weak_ptr<const Publication>& a,const std::shared_ptr<const Publication>& b)noexcept{auto p=a.lock();return p&&b&&p==b&&!p.owner_before(b)&&!b.owner_before(p);}
 public:
 struct Prepared {WaterPhysicalKey key{};std::shared_ptr<const Publication> exact;NativeWaterReadyTexture texture{};uint64_t serial{};};
 struct Snapshot {NativeWaterReadyStatus status{NativeWaterReadyStatus::Missing};uint64_t prepared{},presented{},ready{},query{};NativeWaterReadyTexture texture{};size_t count{};};
 struct Authority {WaterPhysicalKey key{};std::shared_ptr<const Publication> exact;const void* terrain{};std::array<NativeWaterReadyDrawKey,16> expected{};size_t count{};::native_terrain::WaterAnimation animation{};Snapshot snapshot{};
  bool readyBeforeQuery()const noexcept{return key&&exact&&terrain&&count&&count==snapshot.count&&snapshot.status==NativeWaterReadyStatus::GpuReady&&snapshot.prepared&&snapshot.prepared<snapshot.presented&&snapshot.presented<snapshot.ready&&snapshot.ready<snapshot.query&&snapshot.texture.valid();}
 };
 bool commit(WaterPhysicalKey k,const std::shared_ptr<const Publication>& exact,const void* terrain,const std::array<NativeWaterReadyDrawKey,16>& expected,size_t count,const ::native_terrain::WaterAnimation& a)noexcept {
  if(!k||!exact||!terrain||!count||count>expected.size())return false;
  for(size_t i=0;i<count;++i){if(!expected[i].resource||expected[i].pass!=1)return false;for(size_t j=0;j<i;++j)if(expected[j]==expected[i])return false;}
  auto& s=slots_[k.generation%Slots];std::unique_lock lock(s.mutex,std::try_to_lock);if(!lock.owns_lock()||s.key.generation>=k.generation)return false;
  s.key=k;s.exact=exact;s.terrain=terrain;s.expected=expected;s.count=count;s.animation=a;s.texture={};s.prepared=s.presented=s.ready=0;return true;
 }
 std::optional<Prepared> prepare(uint64_t frame,const std::shared_ptr<const Publication>& exact,const NativeWaterSubmitTrace& draws,bool renderFenceCreated)noexcept {
  if(!frame||!exact||!renderFenceCreated)return {};std::optional<WaterPhysicalKey> key;
  for(auto& s:slots_){std::unique_lock lock(s.mutex,std::try_to_lock);if(!lock.owns_lock())return {};if(s.key.frame!=frame||!same(s.exact,exact))continue;if(key)return {};key=s.key;}
  if(!key)return {};auto& s=slots_[key->generation%Slots];std::unique_lock lock(s.mutex,std::try_to_lock);
  if(!lock.owns_lock()||s.key!=*key||!same(s.exact,exact)||!draws.matches(s.terrain,s.expected.data(),s.count,s.animation))return {};
  if(s.prepared&&s.texture!=draws.texture)return {};if(!s.prepared){s.texture=draws.texture;s.prepared=order_.fetch_add(1,std::memory_order_relaxed)+1;}
  return Prepared{*key,exact,s.texture,s.prepared};
 }
 bool presented(const Prepared& p,bool actualDraw,bool endDrawing)noexcept {
  if(!actualDraw||!endDrawing||!p.key)return false;auto& s=slots_[p.key.generation%Slots];std::unique_lock lock(s.mutex,std::try_to_lock);
  if(!lock.owns_lock()||s.key!=p.key||!same(s.exact,p.exact)||s.prepared!=p.serial||s.texture!=p.texture||!s.prepared)return false;
  if(!s.presented)s.presented=order_.fetch_add(1,std::memory_order_relaxed)+1;return true;
 }
 bool gpuReady(const Prepared& p,bool actualFenceSignaled)noexcept {
  if(!actualFenceSignaled||!p.key)return false;auto& s=slots_[p.key.generation%Slots];std::unique_lock lock(s.mutex,std::try_to_lock);
  if(!lock.owns_lock()||s.key!=p.key||!same(s.exact,p.exact)||s.prepared!=p.serial||s.texture!=p.texture||!s.presented)return false;
  if(!s.ready)s.ready=order_.fetch_add(1,std::memory_order_relaxed)+1;if(gsWaterCurrentConsumerTraceEnabled())nativeWaterCurrentMax(nativeWaterCurrentLastReadyFrame,p.key.frame);return true;
 }
 // EE coherent publication handoff: same exact key and immutable holder,
 // no mutation of parser-query order. GPU readiness not required to bind.
 std::optional<Authority> currentAuthority(WaterPhysicalKey k)noexcept {
  if(!k)return {};auto& s=slots_[k.generation%Slots];std::unique_lock lock(s.mutex,std::try_to_lock);if(!lock.owns_lock()||s.key!=k)return {};
  auto exact=s.exact.lock();if(!exact)return {};Authority out{k,exact,s.terrain,s.expected,s.count,s.animation,{}};
  out.snapshot={s.ready?NativeWaterReadyStatus::GpuReady:s.presented?NativeWaterReadyStatus::Presented:s.prepared?NativeWaterReadyStatus::Prepared:NativeWaterReadyStatus::Committed,s.prepared,s.presented,s.ready,0,s.texture,s.count};return out;
 }
 // Actual source-matched parser query with current strong owner. Missing,
 // busy or foreign still returns its explicit status; never infer readiness.
 Authority queryAuthority(WaterPhysicalKey k)noexcept {
  Authority out{};out.key=k;if(!k)return out;auto& s=slots_[k.generation%Slots];std::unique_lock lock(s.mutex,std::try_to_lock);if(!lock.owns_lock()){out.snapshot.status=NativeWaterReadyStatus::Busy;return out;}
  out.snapshot.query=order_.fetch_add(1,std::memory_order_relaxed)+1;if(!s.key)return out;auto exact=s.exact.lock();if(s.key!=k||!exact){out.snapshot.status=NativeWaterReadyStatus::Foreign;return out;}
  out.exact=std::move(exact);out.terrain=s.terrain;out.expected=s.expected;out.count=s.count;out.animation=s.animation;
  out.snapshot.prepared=s.prepared;out.snapshot.presented=s.presented;out.snapshot.ready=s.ready;out.snapshot.texture=s.texture;out.snapshot.count=s.count;out.snapshot.status=s.ready?NativeWaterReadyStatus::GpuReady:s.presented?NativeWaterReadyStatus::Presented:s.prepared?NativeWaterReadyStatus::Prepared:NativeWaterReadyStatus::Committed;return out;
 }
 Snapshot query(WaterPhysicalKey k)noexcept{return queryAuthority(k).snapshot;}
};
struct NativeFieldScenePublished;
using NativeWaterReadyMailbox=NativeWaterReadyMailboxT<NativeFieldScenePublished>;
inline NativeWaterReadyMailbox nativeWaterReadyMailbox;
inline NativeWaterReadyMailbox::Authority nativeWaterReadyParserQuery(WaterPhysicalKey key,uint64_t issue)noexcept{
 if(!gsWaterReadyTraceEnabled()||!key||!issue)return {};auto authority=nativeWaterReadyMailbox.queryAuthority(key);const auto& s=authority.snapshot;static std::atomic<uint64_t> logs{};const auto n=++logs;if(n>32&&n%60)return authority;
 std::fprintf(stderr,"[native-water-ready] stage=path2_parser_before_tag status=%s frame=%llu root_gen=%llu root=%x tag=%x hash=%016llx issue=%llu prepared=%llu presented=%llu ready=%llu query=%llu consumers=%zu texture=%u source_serial=%llu content_serial=%llu occurrence=%llu\n",nativeWaterReadyStatusName(s.status),(unsigned long long)key.frame,(unsigned long long)key.generation,key.root,key.tag,(unsigned long long)key.hash,(unsigned long long)issue,(unsigned long long)s.prepared,(unsigned long long)s.presented,(unsigned long long)s.ready,(unsigned long long)s.query,s.count,s.texture.texture,(unsigned long long)s.texture.sourceSerial,(unsigned long long)s.texture.contentSerial,(unsigned long long)n);return authority;
}
}

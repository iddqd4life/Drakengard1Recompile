#pragma once
// Opt-in timing diagnostic only, never authorizes skip.
// One bounded slot per generation; both producer and reader use try_lock.
// A busy, missing, expired or overwritten receipt is UNKNOWN, not success.
#include "gs_capture_trace_mode.h"
#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <atomic>
namespace drakengard::native_prepared_receipt_detail {
struct Key {
 uint64_t generation{},frame{},hash{};
 uint32_t root{},tag{};
 bool operator==(const Key&)const=default;
 bool valid()const noexcept{return generation&&frame&&hash&&root&&tag;}
};
enum class Status:uint8_t {Missing,Busy,Foreign,Committed,Prepared,Presented,GpuReady};
template<class Published,size_t Slots=8>
class Mailbox {
 static_assert(Slots>1);
 struct Slot {
  mutable std::mutex mutex;
  Key key{};
  std::weak_ptr<const Published> exact;
  uint64_t planSerial{},preparedOrder{},presentedOrder{},readyOrder{};
  bool blurSubmitted{};
 };
 std::array<Slot,Slots> slots_{};
 std::atomic<uint64_t> order_{};
 static bool same(const std::weak_ptr<const Published>& a,const std::shared_ptr<const Published>& b)noexcept {
  // Control-block identity plus actual object equality; never raw pointer
  // alone, and expiration cannot become a match through address reuse.
  auto p=a.lock();return p&&b&&p==b&&!p.owner_before(b)&&!b.owner_before(p);
 }
 Slot& slot(uint64_t g)noexcept{return slots_[g%Slots];}
 public:
 struct Prepared {Key key{};std::shared_ptr<const Published> exact;uint64_t planSerial{};};
 struct Snapshot {
  Status status{Status::Missing};
  uint64_t preparedOrder{},presentedOrder{},readyOrder{},queryOrder{};
 };
 // Called after exact coherent EE commit and copied generation/payload
 // validated, while actual immutable publication pointer is available.
 bool commit(Key k,const std::shared_ptr<const Published>& exact)noexcept {
  if(!k.valid()||!exact)return false;auto& s=slot(k.generation);
  std::unique_lock lock(s.mutex,std::try_to_lock);if(!lock.owns_lock())return false;
  if(s.key.generation>=k.generation)return false;
  s.key=k;s.exact=exact;s.planSerial=s.preparedOrder=s.presentedOrder=s.readyOrder=0;s.blurSubmitted=false;return true;
 }
 // GPU owner can resolve the generation from the exact published pointer,
 // since canonical NativeFieldScenePublished does not contain RootToken.
 // Busy slot -> unknown, not a guessed unique match. Prepare rechecks slot.
 std::optional<Key> findKey(uint64_t frame,uint64_t hash,uint32_t root,uint32_t tag,const std::shared_ptr<const Published>& exact)noexcept{
  if(!exact||!frame||!hash||!root||!tag)return {};
  std::optional<Key> result;
  for(auto& s:slots_){
   std::unique_lock lock(s.mutex,std::try_to_lock);if(!lock.owns_lock())return {};
   if(s.key.frame!=frame||s.key.hash!=hash||s.key.root!=root||s.key.tag!=tag||!same(s.exact,exact))continue;
   if(result)return {};result=s.key;
  }
  return result;
 }
 // GPU owner: render function must return actual pointer it consumed and
 // successful fieldFrame/blurSubmitted, not re-read latestLive afterward.
 std::optional<Prepared> prepare(Key k,const std::shared_ptr<const Published>& exact,uint64_t fieldFrame,bool blurSubmitted,bool readyFenceCreated)noexcept {
  if(!k.valid()||!exact||fieldFrame!=k.frame||!blurSubmitted||!readyFenceCreated)return {};
  auto& s=slot(k.generation);std::unique_lock lock(s.mutex,std::try_to_lock);
  if(!lock.owns_lock()||s.key!=k||!same(s.exact,exact))return {};
  if(s.planSerial)return Prepared{k,exact,s.planSerial}; // cached unchanged field
  s.planSerial=s.preparedOrder=order_.fetch_add(1,std::memory_order_relaxed)+1;s.blurSubmitted=true;
  return Prepared{k,exact,s.planSerial};
 }
 // UI owner only, after matching actual nativeDrawn and EndDrawing. This
 // proves host submission/swap returned, NOT display scanout/GPU completion.
 bool presented(const Prepared& p,bool nativeDrawn,bool endDrawingReturned)noexcept{
  if(!nativeDrawn||!endDrawingReturned)return false;
  auto& s=slot(p.key.generation);std::unique_lock lock(s.mutex,std::try_to_lock);
  if(!lock.owns_lock()||s.key!=p.key||s.planSerial!=p.planSerial||!s.blurSubmitted||!same(s.exact,p.exact))return false;
  if(!s.presentedOrder)s.presentedOrder=order_.fetch_add(1,std::memory_order_relaxed)+1;
  return true;
 }
 // UI owner poll only: glClientWaitSync on separate diagnostic consumer
 // fence, flags0/timeout0, ALREADY_SIGNALED or CONDITION_SATISFIED. Never
 // call GL on EE/GS parser; never wait for the fence in this diagnostic.
 bool gpuReady(const Prepared& p,bool diagnosticFenceSignaled)noexcept{
  if(!diagnosticFenceSignaled)return false;
  auto& s=slot(p.key.generation);std::unique_lock lock(s.mutex,std::try_to_lock);
  if(!lock.owns_lock()||s.key!=p.key||s.planSerial!=p.planSerial||!s.presentedOrder||!same(s.exact,p.exact))return false;
  if(!s.readyOrder)s.readyOrder=order_.fetch_add(1,std::memory_order_relaxed)+1;
  return true;
 }
 // Actual GS owner at first source-matched XYZ before raster. This is a
 // single observation; no later ready update can retroactively authorize.
 Snapshot query(Key k,const std::shared_ptr<const Published>& exact)noexcept{
  Snapshot out{};auto& s=slot(k.generation);std::unique_lock lock(s.mutex,std::try_to_lock);
  if(!lock.owns_lock()){out.status=Status::Busy;return out;}
  out.queryOrder=order_.fetch_add(1,std::memory_order_relaxed)+1;
  if(!s.key.valid())return out;
  if(s.key!=k||!same(s.exact,exact)){out.status=Status::Foreign;return out;}
  out.preparedOrder=s.preparedOrder;out.presentedOrder=s.presentedOrder;out.readyOrder=s.readyOrder;
  out.status=s.readyOrder?Status::GpuReady:s.presentedOrder?Status::Presented:s.preparedOrder?Status::Prepared:Status::Committed;
  return out;
 }
};
}
namespace drakengard {
struct NativeFieldScenePublished;
using NativePreparedTraceMailbox=native_prepared_receipt_detail::Mailbox<NativeFieldScenePublished>;
using NativePreparedTraceKey=native_prepared_receipt_detail::Key;
using NativePreparedTraceStatus=native_prepared_receipt_detail::Status;
inline NativePreparedTraceMailbox nativePreparedTraceMailbox;
inline const char* nativePreparedTraceStatusName(NativePreparedTraceStatus s)noexcept{
 switch(s){case NativePreparedTraceStatus::Missing:return "missing";case NativePreparedTraceStatus::Busy:return "busy";case NativePreparedTraceStatus::Foreign:return "foreign";case NativePreparedTraceStatus::Committed:return "committed";case NativePreparedTraceStatus::Prepared:return "prepared";case NativePreparedTraceStatus::Presented:return "presented";case NativePreparedTraceStatus::GpuReady:return "gpu_ready";}return "unknown";
}
}
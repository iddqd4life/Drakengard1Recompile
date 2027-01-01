#pragma once
#include "native_display_transaction_completion.h"
#include <chrono>
#include <mutex>
#include <algorithm>
namespace drakengard {
// No UI lease, GL calls, GPU waits, or EE-state access in this coordinator.
// A single independently allocated raster-owned target remains unavailable
// until all issued writes and any actual consumer have completed.
enum class NativeTerrainTaskState:uint8_t {Unavailable,Available,Reserved,Queued,Rendering,Fenced,Ready,Consuming,Draining,Poisoned};
enum class NativeTerrainTaskResult:uint8_t {Ok,Busy,Invalid,Unavailable,Failed};
struct NativeTerrainTargetReceipt {uint64_t generation{};uint32_t color{},framebuffer{},depth{};explicit operator bool()const{return generation&&color&&framebuffer&&depth;}bool operator==(const NativeTerrainTargetReceipt&)const=default;};
struct NativeTerrainRenderLease {NativeDisplayKey key;NativeTerrainTargetReceipt target;uint64_t serial{};bool operator==(const NativeTerrainRenderLease&)const=default;explicit operator bool()const{return key&&target&&serial;}};
template<class Publication> class NativeTerrainRenderReservation {
 using Clock=std::chrono::steady_clock;using Time=Clock::time_point;
 mutable std::mutex mutex_;NativeTerrainTaskState state_{NativeTerrainTaskState::Unavailable};NativeTerrainTargetReceipt target_{};NativeTerrainRenderLease lease_{};std::shared_ptr<const Publication> publication_;Time deadline_{};uint64_t serial_{},lastFrame_{},lastRootGeneration_{},normalFrame_{},independentStartedFrame_{};bool canceled_{},drainWithoutFence_{};
 bool exact(const NativeTerrainRenderLease& l)const{return l&&lease_==l;}
 void clear(){state_=NativeTerrainTaskState::Available;lease_={};publication_.reset();canceled_=drainWithoutFence_=false;}
 void expire(Time now){if(!lease_||now<deadline_)return;switch(state_){case NativeTerrainTaskState::Reserved:clear();break;case NativeTerrainTaskState::Queued:case NativeTerrainTaskState::Ready:state_=NativeTerrainTaskState::Draining;canceled_=drainWithoutFence_=true;break;case NativeTerrainTaskState::Rendering:case NativeTerrainTaskState::Fenced:canceled_=true;if(state_!=NativeTerrainTaskState::Rendering)state_=NativeTerrainTaskState::Draining;break;default:break;}}
public:
 struct Work {NativeTerrainRenderLease lease;std::shared_ptr<const Publication> publication;};
 struct Snapshot {NativeTerrainTaskState state;NativeTerrainRenderLease lease;};
 // Raster thread only, after independently allocated FBO completeness and
 // backend service readiness have been established. No UI target alias.
 bool provision(NativeTerrainTargetReceipt t){std::lock_guard lock(mutex_);if(!t||state_!=NativeTerrainTaskState::Unavailable||t.generation<=target_.generation)return false;target_=t;state_=NativeTerrainTaskState::Available;return true;}
 bool deprovision(NativeTerrainTargetReceipt t){std::lock_guard lock(mutex_);if(state_!=NativeTerrainTaskState::Available||t!=target_)return false;state_=NativeTerrainTaskState::Unavailable;return true;}
 // EE source thread, before 1412B8; immediate reject, never waits on renderer.
 NativeTerrainTaskResult reserve(NativeDisplayKey key,Time now,Time deadline,NativeTerrainRenderLease& out){out={};std::unique_lock lock(mutex_,std::try_to_lock);if(!lock.owns_lock())return NativeTerrainTaskResult::Busy;expire(now);if(!key||deadline<=now||deadline-now>std::chrono::seconds(1)||key.frame<=lastFrame_||key.frame<=normalFrame_||key.generation<=lastRootGeneration_)return NativeTerrainTaskResult::Invalid;if(state_==NativeTerrainTaskState::Unavailable||state_==NativeTerrainTaskState::Poisoned)return NativeTerrainTaskResult::Unavailable;if(state_!=NativeTerrainTaskState::Available)return NativeTerrainTaskResult::Busy;if(serial_==UINT64_MAX)return NativeTerrainTaskResult::Failed;lease_={key,target_,++serial_};lastFrame_=key.frame;lastRootGeneration_=key.generation;deadline_=deadline;state_=NativeTerrainTaskState::Reserved;out=lease_;return NativeTerrainTaskResult::Ok;}
 NativeTerrainTaskResult submit(const NativeTerrainRenderLease& l,std::shared_ptr<const Publication> p,Time now){std::unique_lock lock(mutex_,std::try_to_lock);if(!lock.owns_lock())return NativeTerrainTaskResult::Busy;expire(now);if(!exact(l)||state_!=NativeTerrainTaskState::Reserved||!p||!p->coherent()||p->frameId!=l.key.frame)return NativeTerrainTaskResult::Invalid;publication_=std::move(p);state_=NativeTerrainTaskState::Queued;return NativeTerrainTaskResult::Ok;}
 // One render owner per immutable publication. Both ordinary UI and older
 // synchronous source renderer must obtain this admission on raster owner.
 // Pending early source reservation blocks normal rendering for its frame;
 // after independent rendering begins, even a failed/expired result cannot
 // be silently rerendered as a new ordinary frame (global draw receipts).
 bool admitNormal(const std::shared_ptr<const Publication>& p,Time now){std::lock_guard lock(mutex_);expire(now);if(!p||!p->coherent()||p->frameId<=independentStartedFrame_||(lease_&&lease_.key.frame==p->frameId))return false;normalFrame_=std::max(normalFrame_,p->frameId);return true;}
 // Raster consumer takes owned immutable publication; no lock held during GL.
 std::optional<Work> take(Time now){std::lock_guard lock(mutex_);expire(now);if(state_==NativeTerrainTaskState::Draining&&drainWithoutFence_)clear();if(state_!=NativeTerrainTaskState::Queued)return {};state_=NativeTerrainTaskState::Rendering;independentStartedFrame_=lease_.key.frame;return Work{lease_,publication_};}
 bool issued(const NativeTerrainRenderLease& l,bool validFence,Time now){std::lock_guard lock(mutex_);expire(now);if(!exact(l)||state_!=NativeTerrainTaskState::Rendering)return false;if(!validFence){state_=NativeTerrainTaskState::Poisoned;return false;}state_=canceled_?NativeTerrainTaskState::Draining:NativeTerrainTaskState::Fenced;return true;}
 // A failed render may have issued partial writes. Only actual signaled fence
 // allows recycle; a fence/GL failure poisons the target until real teardown.
 bool completed(const NativeTerrainRenderLease& l,const std::shared_ptr<const Publication>& p,bool exactRender,bool signaled,Time now){std::lock_guard lock(mutex_);expire(now);if(!exact(l)||publication_!=p||(state_!=NativeTerrainTaskState::Fenced&&state_!=NativeTerrainTaskState::Draining))return false;if(!signaled){state_=NativeTerrainTaskState::Poisoned;return false;}if(canceled_||!exactRender){clear();return false;}state_=NativeTerrainTaskState::Ready;return true;}
 NativeTerrainTaskResult cancel(const NativeTerrainRenderLease& l){std::unique_lock lock(mutex_,std::try_to_lock);if(!lock.owns_lock())return NativeTerrainTaskResult::Busy;if(!exact(l))return NativeTerrainTaskResult::Invalid;switch(state_){case NativeTerrainTaskState::Reserved:clear();break;case NativeTerrainTaskState::Queued:case NativeTerrainTaskState::Ready:state_=NativeTerrainTaskState::Draining;canceled_=drainWithoutFence_=true;break;case NativeTerrainTaskState::Rendering:canceled_=true;break;case NativeTerrainTaskState::Fenced:state_=NativeTerrainTaskState::Draining;canceled_=true;break;default:return NativeTerrainTaskResult::Failed;}return NativeTerrainTaskResult::Ok;}
 std::optional<Snapshot> poll(Time now){std::unique_lock lock(mutex_,std::try_to_lock);if(!lock.owns_lock())return {};expire(now);return Snapshot{state_,lease_};}
 // No presenter integration yet. Future handoff must own exact texture until
 // consumer fence signals; cannot recycle by mere frame ID or timeout.
 bool takeReady(const NativeTerrainRenderLease& l,const std::shared_ptr<const Publication>& p,Time now){std::lock_guard lock(mutex_);expire(now);if(!exact(l)||state_!=NativeTerrainTaskState::Ready||publication_!=p)return false;state_=NativeTerrainTaskState::Consuming;return true;}
 bool consumerDone(const NativeTerrainRenderLease& l,bool signaled){std::lock_guard lock(mutex_);if(!exact(l)||state_!=NativeTerrainTaskState::Consuming)return false;if(!signaled){state_=NativeTerrainTaskState::Poisoned;return false;}clear();return true;}
};
}




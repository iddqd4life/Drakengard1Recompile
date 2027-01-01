#pragma once
#include "native_model_pass.h"
#include "native_display_env_ready_audit.h"
#include "native_terrain_render_reservation.h"
#include "native_terrain_prepared_consumer.h"
#include "native_loading_live.h"
namespace drakengard {
class NativeTerrainRenderReservationBackend {
 using Clock=std::chrono::steady_clock;using Pub=NativeFieldScenePublished;using Reservation=NativeTerrainRenderReservation<Pub>;using Sync=void*;
 using Fence=Sync(*)(uint32_t,uint32_t);using Wait=uint32_t(*)(Sync,uint32_t,uint64_t);using Delete=void(*)(Sync);using Flush=void(*)();
 struct Pending {Reservation::Work work;Sync fence{};bool exact{},envBaselineApplied{};std::vector<NativeGroundBloodPresentedGroup> blood;std::vector<NativeLinePresentReceipt> lines;bool pause{},cinematic{};};
 using Return=NativeTerrainConsumerReturn;
 native_model_pass_detail::State pass_;std::optional<Pending> pending_,ready_;std::mutex consumerMutex_;std::optional<Return> returned_,consumerPending_;Fence fence_{};Wait wait_{};Delete del_{};Flush flush_{};bool provisioned_{};uint64_t generation_{};
 void returnConsumer(Return r)noexcept{try{std::lock_guard lock(consumerMutex_);if(!returned_)returned_=r;}catch(...){/* reservation remains Consuming: never reuse */}}
public:
 // Move-only via unique_ptr. The actual producer GLsync is owned here until
 // UI waits/deletes it, or abandoned result returns it for raster deletion.
 class Consumer {
  friend class NativeTerrainRenderReservationBackend;
  Pending data_;NativeTerrainPreparedConsumerTransfer transfer_;
  Consumer()=default;
 public:
  ~Consumer()=default;
  Consumer(const Consumer&)=delete;Consumer& operator=(const Consumer&)=delete;
  const auto& publication()const{return data_.work.publication;}const auto& lease()const{return data_.work.lease;}Sync producerFence()const{return transfer_.producerFence();}
  auto takeBlood(){return std::move(data_.blood);}auto takeLines(){return std::move(data_.lines);}bool pause()const{return data_.pause;}bool cinematic()const{return data_.cinematic;}
  bool producerConsumed()noexcept{return transfer_.producerConsumed();}bool sampled()noexcept{return transfer_.sampled();}
  bool finish(Sync fence)noexcept{return transfer_.finish(fence);}
 };
 Reservation reservation;
 bool admitNormalOnRaster(const std::shared_ptr<const Pub>& p){return reservation.admitNormal(p,Clock::now());}
 std::unique_ptr<Consumer> takePreparedOnRaster(const std::shared_ptr<const Pub>& p){
  if(!ready_||ready_->work.publication!=p)return {};
  std::unique_ptr<Consumer> out(new Consumer);if(!reservation.takeReady(ready_->work.lease,p,Clock::now()))return {};
  out->data_=std::move(*ready_);ready_.reset();if(!out->transfer_.bind(out->data_.work.lease,out->data_.fence,this,[](void* p,Return r)noexcept{static_cast<NativeTerrainRenderReservationBackend*>(p)->returnConsumer(r);})){reservation.consumerDone(out->data_.work.lease,false);return {};}out->data_.fence=nullptr;return out;
 }
 bool provisionOnRaster(uint64_t generation){
  if(provisioned_||!generation||!nativeRenderExclusive()||!useGpuRaster())return false;
  fence_=reinterpret_cast<Fence>(gpuProc("glFenceSync"));wait_=reinterpret_cast<Wait>(gpuProc("glClientWaitSync"));del_=reinterpret_cast<Delete>(gpuProc("glDeleteSync"));flush_=reinterpret_cast<Flush>(gpuProc("glFlush"));if(!fence_||!wait_||!del_||!flush_)return false;
  try{native_model_pass_detail::createTarget(pass_);const auto& ui=native_model_pass_detail::state();if(!pass_.texture||pass_.texture==ui.texture||!pass_.framebuffer||pass_.framebuffer==ui.framebuffer||!pass_.depth||pass_.depth==ui.depth){native_model_pass_detail::release(pass_);return false;}provisioned_=reservation.provision({generation,pass_.texture,pass_.framebuffer,pass_.depth});if(!provisioned_)native_model_pass_detail::release(pass_);else generation_=generation;return provisioned_;}catch(...){return false;}
 }
 void serviceOnRaster(){
  if(!provisioned_)return;
  {std::lock_guard lock(consumerMutex_);if(returned_&&!consumerPending_){consumerPending_=std::move(returned_);returned_.reset();}}
  if(consumerPending_){auto& c=*consumerPending_;if(c.producer){del_(c.producer);c.producer=nullptr;}if(c.sampled&&!c.consumer){reservation.consumerDone(c.lease,false);consumerPending_.reset();return;}if(c.consumer){const auto status=wait_(c.consumer,0,0);if(status==0x911b)return;del_(c.consumer);reservation.consumerDone(c.lease,status==0x911a||status==0x911c);}else reservation.consumerDone(c.lease,!c.sampled);consumerPending_.reset();return;}
  if(ready_){auto s=reservation.poll(Clock::now());if(!s||s->state==NativeTerrainTaskState::Ready)return;del_(ready_->fence);ready_.reset();}
  if(pending_){const uint32_t status=wait_(pending_->fence,0,0);if(status==0x911b)return;const bool signaled=status==0x911a||status==0x911c;if(reservation.completed(pending_->work.lease,pending_->work.publication,pending_->exact,signaled,Clock::now())){nativeDisplayEnvReadyFence(pending_->work.publication,pending_->envBaselineApplied,status);ready_=std::move(pending_);}else del_(pending_->fence);pending_.reset();return;}
  auto w=reservation.take(Clock::now());if(!w)return;Pending result{};result.work=std::move(*w);
  // Legacy prepared/water trace mailbox transfer not yet closed. Reject this
  // exact source ticket rather than duplicate or fabricate those receipts.
  try{if(!gsNativePreparedTraceEnabled()&&!gsWaterReadyTraceEnabled()&&nativeFieldScenePublication.latestLive()==result.work.publication&&!nativeLoadingOwnsPresent()){
    const auto texture=renderNativeModelTexture(result.work.publication,&pass_);result.exact=texture==result.work.lease.target.color&&pass_.fieldFrame==result.work.lease.key.frame&&pass_.range10RenderedPublication==result.work.publication;
    if(result.exact){result.envBaselineApplied=pass_.nativeEnvBaselineApplied;const auto frame=result.work.lease.key.frame;result.blood=nativeGroundBloodPrepareProof(frame);result.lines=nativeLinePrepareProof(frame);result.pause=nativePauseSimpleEnabled()&&pass_.pauseSimpleProofFrame==frame;result.cinematic=nativeCinematicProofEnabled()&&pass_.cinematicProofFrame==frame;}
  }}catch(...){result.exact=false;}
  // Even failed/partial render may issue writes. Always obtain actual fence.
  auto f=fence_(0x9117,0);if(f)flush_();if(!reservation.issued(result.work.lease,bool(f),Clock::now())){if(f)del_(f);return;}result.fence=f;pending_.emplace(std::move(result));
 }
 bool closePreflightOnRaster(){if(!provisioned_)return true;{std::lock_guard lock(consumerMutex_);if(returned_||consumerPending_)return false;}if(pending_||ready_||!reservation.deprovision({generation_,pass_.texture,pass_.framebuffer,pass_.depth}))return false;native_model_pass_detail::release(pass_);provisioned_=false;return true;}
};
// Lifetime: installed before runtime.run; cleared after runtime joined, before
// raster detachment. No EE source reservation/submission call is installed.
inline std::atomic<NativeTerrainRenderReservationBackend*> nativeTerrainPreparedBackend{};
}


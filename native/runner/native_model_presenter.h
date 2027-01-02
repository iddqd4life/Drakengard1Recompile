#pragma once
#include "native_auto_field.h"

#include "gs_gpu_context.h"
#include "native_model_pass.h"
#include "native_display_env_ready_audit.h"
#include "native_terrain_render_reservation_backend.h"
#include "native_water_ready_trace.h"
#include "native_title_preview_renderer.h"
#include "native_hud_title_sampling.h"
#include "native_story_menu_renderer.h"
#include "native_title_cutover.h"
#include "native_scene_mode.h"
#include "host_picture_fit.h"
#include "native_quality_probe.h"
#include "native_gs_experimental_gate.h"
#include "native_phase_time.h"
#include "raylib.h"
#include "rlgl.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace drakengard {
namespace native_model_preview_detail {

inline bool enabled() {
    static const bool value = [] {
        const char* setting = std::getenv("DRAKENGARD_NATIVE_MODEL");
        return setting && std::string_view(setting) == "1" && useGpuRaster();
    }();
    return value;
}

using Sync = void*;
using FenceSync = Sync (*)(uint32_t, uint32_t);
using WaitSync = void (*)(Sync, uint32_t, uint64_t);
using DeleteSync = void (*)(Sync);
using Flush = void (*)(); using ClientWaitSync = uint32_t (*)(Sync,uint32_t,uint64_t);

template<class Function>
inline Function load(const char* name) {
    auto proc = gpuProc(name);
    if (!proc) throw std::runtime_error(std::string("OpenGL function unavailable: ") + name);
    return reinterpret_cast<Function>(proc);
}

struct State {
    Sync consumerFence{}; struct PreparedFence {Sync fence{};NativePreparedTraceMailbox::Prepared trace{};}; std::array<PreparedFence,4> preparedFences{}; uint64_t lastPreparedTraceSerial{},lastPresentedTraceSerial{};
    struct WaterPreparedFence{Sync fence{};NativeWaterReadyMailbox::Prepared trace{};};std::array<WaterPreparedFence,4> waterPreparedFences{};uint64_t lastWaterPreparedSerial{},lastWaterPresentedSerial{};
    bool passCalled{};
    bool logged{}, captureTaken{}, experimentalCaptureTaken{};
    std::chrono::steady_clock::time_point firstPresented{};
    std::chrono::steady_clock::time_point lastNativeRate{};
    uint64_t lastNativeFrame{},nativeFrames{},lastNativeRateFrames{};
    NativeFieldScenePublication::PausePanelLease pausePanelLease;
    uint64_t pauseLoadingStamp{},lastPresentedPanelFrame{};
    const NativeTerrainRenderReservationBackend* pauseNormalBackend{}; // exact lease's already accepted normal owner

    NativePhaseSnapshot lastNativePhases{}; GsGifWaitSnapshot lastNativeGifWait{};
};

// Only the raster queue orders writes/recycling after an actual window
// consumer fence. Under the boot target contract, a failed GL wait cannot
// silently become a release receipt.
inline bool orderPreviewConsumer(State& preview){
    if(!preview.consumerFence)return true;
    const auto wait=load<WaitSync>("glWaitSync");const auto del=load<DeleteSync>("glDeleteSync");
    using GetError=uint32_t(*)();
    const auto error=(nativeBootEnvTargets.provisionedOnRaster()||nativeTitleModalGlyphSourceGpuReady())?load<GetError>("glGetError"):nullptr;
    if(error&&error()){hardNativeMarkFatal("native-source-consumer-prior-gl-error");return false;}
    wait(preview.consumerFence,0,UINT64_MAX);
    if(error&&error()){hardNativeMarkFatal("native-source-consumer-wait");return false;}
    del(preview.consumerFence);preview.consumerFence=nullptr;return true;
}
inline std::timed_mutex textureOwner;
inline State& state() {
    static State value;
    return value;
}

// UI calls this only on the raster owner. Retain one exact candidate until
// admitted/presented, invalidated, or its bounded lease expires. A newer
// coherent same-scope publication cannot reset a pending GPU fence.
inline void clearPausePanelLease(State& preview)noexcept{
    preview.pausePanelLease={};preview.pauseLoadingStamp=0;preview.pauseNormalBackend=nullptr;
    native_model_pass_detail::discardNativePausePanelAdmission(native_model_pass_detail::state());
}
inline std::shared_ptr<const NativeFieldScenePublished> selectPausePanel(State& preview,const std::shared_ptr<const NativeFieldScenePublished>& live){
    const auto loadingStamp=nativeLoadingScopeStamp();
    if((loadingStamp&1u)||!live){clearPausePanelLease(preview);return {};}
    if(preview.pausePanelLease&&preview.pauseLoadingStamp==loadingStamp){
        const auto& pinned=preview.pausePanelLease.publication();
        if((pinned==live||(pinned->frameId>preview.lastPresentedPanelFrame&&native_model_pass_detail::state().pausePanelAdmission!=NativePausePanelAdmission::Rejected))&&nativeFieldScenePublication.admitPausePanel(preview.pausePanelLease).accepted)
            return pinned;
    }
    clearPausePanelLease(preview);
    auto lease=nativeFieldScenePublication.acquirePausePanel();
    if(!lease||lease.publication()->frameId<preview.lastPresentedPanelFrame||lease.publication()->pauseLoadingStamp!=loadingStamp||nativeLoadingScopeStamp()!=loadingStamp)return {};
    preview.pauseLoadingStamp=loadingStamp;preview.pausePanelLease=std::move(lease);
    return preview.pausePanelLease.publication();
}

} // namespace native_model_preview_detail

struct NativeModelPreparedPreview {
    std::unique_lock<std::timed_mutex> textureLease;
    uint32_t texture{};
    native_model_preview_detail::Sync readyFence{};
    uint64_t frameId{},storyEpoch{},bootEnvEpoch{};uint32_t titleDirectGlyphs{},titleDirectGlyphGroups{};bool titleDirectSolid{};
    std::shared_ptr<const NativeFieldScenePublished> range10Publication;bool envBaselineApplied{};
    NativeFieldScenePublication::PausePanelLease pausePanelLease;
    uint64_t pauseLoadingStamp{};
    NativePausePanelAdmission pausePanelAdmission{NativePausePanelAdmission::Ready};
    std::unique_ptr<NativeTerrainRenderReservationBackend::Consumer> independent;
    std::vector<NativeGroundBloodPresentedGroup> groundBloodProof;std::vector<NativeLinePresentReceipt> lineProof;
    bool continuous{},cinematicProof{},pauseSimpleProof{}; std::optional<NativePreparedTraceMailbox::Prepared> trace;std::optional<NativeWaterReadyMailbox::Prepared> waterTrace; std::shared_ptr<const NativeTitleLiveFrame> title;std::shared_ptr<const NativeStoryMenuFrame> story;
};
// Prepare on the owning raster context before the window decides whether it
// needs any old GS scanout. A complete native publication can skip the old
// host upload/draw without changing GS game-side state.
inline void logNativePreparedTraceHost(const char* stage,const NativePreparedTraceMailbox::Prepared& p,std::atomic<uint64_t>& count)noexcept{
    const auto n=++count;if(n>8&&n%60!=0)return;
    std::fprintf(stderr,"[native-prepared-trace] stage=%s frame=%llu generation=%llu hash=0x%llx root=0x%x tag=0x%x plan=%llu occurrence=%llu\n",
        stage,(unsigned long long)p.key.frame,(unsigned long long)p.key.generation,(unsigned long long)p.key.hash,p.key.root,p.key.tag,(unsigned long long)p.planSerial,(unsigned long long)n);
}
inline void logNativeWaterReadyHost(const char* stage,const NativeWaterReadyMailbox::Prepared& t)noexcept {
    static std::atomic<uint64_t> count{};const auto n=++count;if(n>64&&n%60)return;
    std::fprintf(stderr,"[native-water-ready] stage=%s frame=%llu root_gen=%llu root=%x tag=%x hash=%016llx serial=%llu texture=%u source_serial=%llu content_serial=%llu\n",stage,(unsigned long long)t.key.frame,(unsigned long long)t.key.generation,t.key.root,t.key.tag,(unsigned long long)t.key.hash,(unsigned long long)t.serial,t.texture.texture,(unsigned long long)t.texture.sourceSerial,(unsigned long long)t.texture.contentSerial);
}
inline void pollNativePreparedTraceFences()noexcept {
    using namespace native_model_preview_detail;
    if(!gsNativePreparedTraceEnabled()&&!gsWaterReadyTraceEnabled())return;
    auto& p=state();
    const auto poll=reinterpret_cast<ClientWaitSync>(gpuProc("glClientWaitSync"));
    const auto del=reinterpret_cast<DeleteSync>(gpuProc("glDeleteSync"));
    if(!del)return;
    static std::atomic<uint64_t> ready{},unknown{};
    for(auto& q:p.preparedFences)if(q.fence){
        const uint32_t status=poll?poll(q.fence,0,0):0x911d; // no flags, no wait
        if(status==0x911b)continue; // GL_TIMEOUT_EXPIRED, retry next UI loop
        if(status==0x911a||status==0x911c){if(nativePreparedTraceMailbox.gpuReady(q.trace,true))logNativePreparedTraceHost("gpu_ready",q.trace,ready);}
        else logNativePreparedTraceHost("gpu_ready_unknown",q.trace,unknown);
        del(q.fence);q={};
    }
    for(auto& q:p.waterPreparedFences)if(q.fence){
        const uint32_t status=poll?poll(q.fence,0,0):0x911d;if(status==0x911b)continue;
        if((status==0x911a||status==0x911c)&&nativeWaterReadyMailbox.gpuReady(q.trace,true))logNativeWaterReadyHost("gpu_ready",q.trace);
        else logNativeWaterReadyHost("gpu_ready_unknown",q.trace);
        del(q.fence);q={};
    }
}
inline void nativeWaterReadyTracePresented(const NativeModelPreparedPreview& prepared)noexcept {
    using namespace native_model_preview_detail;if(!gsWaterReadyTraceEnabled()||!prepared.waterTrace)return;auto& p=state();const auto& t=*prepared.waterTrace;
    if(t.serial==p.lastWaterPresentedSerial||!nativeWaterReadyMailbox.presented(t,true,true))return;p.lastWaterPresentedSerial=t.serial;logNativeWaterReadyHost("presented",t);
    const auto fence=reinterpret_cast<FenceSync>(gpuProc("glFenceSync"));const auto flush=reinterpret_cast<Flush>(gpuProc("glFlush"));const auto del=reinterpret_cast<DeleteSync>(gpuProc("glDeleteSync"));const auto poll=reinterpret_cast<ClientWaitSync>(gpuProc("glClientWaitSync"));
    if(fence&&flush&&del&&poll)for(auto& q:p.waterPreparedFences)if(!q.fence){q.fence=fence(0x9117,0);if(!q.fence)break;q.trace=t;flush();return;}
    logNativeWaterReadyHost("gpu_ready_unknown",t);
}
inline void nativePreparedTracePresented(const NativeModelPreparedPreview& prepared)noexcept {
    using namespace native_model_preview_detail;
    if(prepared.bootEnvEpoch){const auto command=prepared.title?prepared.title->bootEnv:prepared.story?prepared.story->bootEnv:std::optional<NativeBootEnvCommand>{};if(command&&prepared.texture){static uint64_t last{};if(last!=prepared.bootEnvEpoch){last=prepared.bootEnvEpoch;std::fprintf(stderr,"[native-boot-env-target-presented] serial=%llu epoch=%llu color=%u native_only=1 exact_same_target=1\n",(unsigned long long)command->key.serial,(unsigned long long)prepared.bootEnvEpoch,prepared.texture);}}else hardNativeMarkFatal("boot-target-present-identity");}
    if(prepared.titleDirectGlyphs||prepared.titleDirectGlyphGroups){
        if(!prepared.continuous||!prepared.texture||!prepared.title||!prepared.title->ui||!prepared.title->ui->modal||prepared.bootEnvEpoch){hardNativeMarkFatal("title-card-text-present-owner");return;}
        const auto& m=*prepared.title->ui->modal;uint32_t expected=0;for(const auto& r:m.directGlyphRanges)expected+=r.count;
        if(expected!=prepared.titleDirectGlyphs||m.directGlyphRanges.size()!=prepared.titleDirectGlyphGroups){hardNativeMarkFatal("title-card-text-present-shape");return;}
        static uint64_t last{};if(last!=prepared.title->source.cycle){last=prepared.title->source.cycle;std::fprintf(stderr,m.directGlyphRanges.front().kind==NativeTitleModalGlyphKind::DirectCardFormattedText?"[native-title-card-formatter-presented] frame=%llu cycle=%llu color=%u groups=%u glyphs=%u native_only=1 exact_target=1\n":"[native-title-card-text-presented] frame=%llu cycle=%llu color=%u groups=%u glyphs=%u native_only=1 exact_target=1\n",(unsigned long long)m.frameId,(unsigned long long)last,prepared.texture,prepared.titleDirectGlyphGroups,prepared.titleDirectGlyphs);}
    }
    if(prepared.titleDirectSolid){
        if(!prepared.continuous||!prepared.texture||!prepared.title||!prepared.title->ui||!prepared.title->ui->modal||!prepared.title->ui->modal->solidGpu||prepared.bootEnvEpoch){hardNativeMarkFatal("title-card-solid-present-owner");return;}
        const auto& p=*prepared.title->ui->modal->solidGpu;
        if(!nativeTitleModalSolidGpuPlanValid(p)||p.frame!=prepared.title->ui->frameId){hardNativeMarkFatal("title-card-solid-present-shape");return;}
        static uint64_t last{};if(last!=prepared.title->source.cycle){last=prepared.title->source.cycle;std::fprintf(stderr,"[native-title-card-solid-presented] frame=%llu cycle=%llu color=%u source=2c1624 caller=%x terminal_return=%u native_only=1 exact_target=1\n",(unsigned long long)p.frame,(unsigned long long)last,prepared.texture,p.caller,p.terminalReturn);}
    }
    if(prepared.cinematicProof&&prepared.continuous&&!prepared.title&&!prepared.story&&nativeCinematicProofEnabled()){
        static uint64_t last{};if(prepared.frameId!=last){last=prepared.frameId;std::fprintf(stderr,"[native-cinematic-present] frame=%llu source=1411d8 level=1 native_only=1\n",(unsigned long long)prepared.frameId);}
    }
    if(prepared.pauseSimpleProof&&prepared.continuous&&!prepared.title&&!prepared.story){static uint64_t last{};if(last!=prepared.frameId){last=prepared.frameId;std::fprintf(stderr,"[native-pause-simple-present] frame=%llu native_only=1\n",(unsigned long long)prepared.frameId);}}
    if(prepared.continuous&&!prepared.title&&!prepared.story&&nativeRenderExclusive()){nativeGroundBloodPresent(prepared.frameId,prepared.groundBloodProof);nativeLinePresent(prepared.frameId,prepared.lineProof);}
    if(nativeTerrainDynamicProofEnabled()&&prepared.continuous&&!prepared.title&&!prepared.story&&nativeRenderExclusive()&&prepared.range10Publication&&prepared.range10Publication->frameId==prepared.frameId){
        if(auto k=nativeTerrainDynamicProof.post(prepared.range10Publication.get()))std::fprintf(stderr,"[native-terrain-dynamic-proof-post] frame=%llu root_gen=%llu root=%x object=%x native_only=1\n",(unsigned long long)k->frame,(unsigned long long)k->generation,k->root,k->object);
    }
    nativeWaterReadyTracePresented(prepared);
    if(!gsNativePreparedTraceEnabled()||!prepared.trace)return;
    auto& p=state();const auto& t=*prepared.trace;
    if(t.planSerial==p.lastPresentedTraceSerial)return;
    if(!nativePreparedTraceMailbox.presented(t,true,true))return;
    p.lastPresentedTraceSerial=t.planSerial;
    static std::atomic<uint64_t> presented{},unknown{};
    logNativePreparedTraceHost("presented",t,presented);
    // Called after EndDrawing on the UI owning GL context, not on EE/GS.
    const auto fence=reinterpret_cast<FenceSync>(gpuProc("glFenceSync"));
    const auto flush=reinterpret_cast<Flush>(gpuProc("glFlush"));
    const auto del=reinterpret_cast<DeleteSync>(gpuProc("glDeleteSync"));
    const auto poll=reinterpret_cast<ClientWaitSync>(gpuProc("glClientWaitSync"));
    if(!fence||!flush||!del||!poll){logNativePreparedTraceHost("gpu_ready_unknown",t,unknown);return;}
    for(auto& q:p.preparedFences)if(!q.fence){q.fence=fence(0x9117,0);if(!q.fence)break;q.trace=t;flush();return;}
    logNativePreparedTraceHost("gpu_ready_unknown",t,unknown);
}
// Source-side exact field render prior to submitting old graphics ranges.
// A busy UI lease is a miss, never an overwritten prepared texture.
inline bool renderNativeTerrainSourceTask(const std::shared_ptr<const NativeFieldScenePublished>& pub)noexcept{
    using namespace native_model_preview_detail;
    if(!nativeTerrainSourceTaskEnabled()||!pub||!pub->coherent()||!nativeRenderExclusive()||nativeLoadingOwnsPresent()||nativeFieldScenePublication.latestLive()!=pub)return false;
    // This entry is called synchronously from the EE source task. Panel GPU
    // admission belongs exclusively to UI raster work; no lease, GPU task,
    // or GPU readiness credit is acquired on this path for such frames.
    if(native_model_pass_detail::needsNativePausePanelAdmission(pub->pauseSimple.get()))return false;
    NativeFieldSourceTaskProfile timing(pub->frameId);
    try{std::unique_lock<std::timed_mutex> lease(textureOwner,std::defer_lock);bool owns=false;{NativeFieldSourceTaskProfile::Scope measure(timing,NativeFieldSourceTaskProfile::Lease);owns=nativeTerrainFacingDynamicEnabled()?lease.try_lock_for(std::chrono::milliseconds(30)):lease.try_lock();}if(!owns){++nativeTerrainDynamicTaskBusy;return false;}
      bool ready=false;{NativeFieldSourceTaskProfile::Scope raster(timing,NativeFieldSourceTaskProfile::RasterTotal);runGpuTask([&]{if(auto* backend=nativeTerrainPreparedBackend.load(std::memory_order_acquire);backend&&!backend->admitNormalOnRaster(pub))return;auto& preview=state();const auto del=load<DeleteSync>("glDeleteSync");
        if(preview.consumerFence){NativeFieldSourceTaskProfile::Scope measure(timing,NativeFieldSourceTaskProfile::ConsumerWait);if(!orderPreviewConsumer(preview))return;}
        const auto pauseTaskFail=[&](const char* what){if(pub->pauseSimple){static uint64_t n{};static const char* prev{};const bool changed=prev!=what;prev=what;if(++n<=16||changed||n%120==0)std::fprintf(stderr,"[native-pause-gpu-task-reject] frame=%llu branch=%u reason=%s\n",(unsigned long long)pub->frameId,pub->pauseSimple->branch,what);}};
        {NativeFieldSourceTaskProfile::Scope measure(timing,NativeFieldSourceTaskProfile::Render);if(!renderNativeModelTexture(pub)){pauseTaskFail("render");return;}if(native_model_pass_detail::state().range10RenderedPublication!=pub){pauseTaskFail("publication-mismatch");return;}}
        auto fence=load<FenceSync>("glFenceSync")(0x9117,0);if(!fence){pauseTaskFail("fence-create");return;}load<Flush>("glFlush")();
        uint32_t status;{NativeFieldSourceTaskProfile::Scope measure(timing,NativeFieldSourceTaskProfile::Fence);status=load<ClientWaitSync>("glClientWaitSync")(fence,0,30000000u);del(fence);}
        ready=status==0x911au||status==0x911cu;if(!ready)pauseTaskFail("fence-wait");if(ready){nativeDisplayEnvReadyFence(pub,native_model_pass_detail::state().nativeEnvBaselineApplied,status);nativeRange10GpuReady(pub,status);const auto& proofFace=native_model_pass_detail::state().terrainProofFacing;const bool proof=nativeTerrainDynamicProofEnabled()&&nativeTerrainDynamicProof.gpu(pub.get(),proofFace);if(proof)std::fprintf(stderr,"[native-terrain-facing-native] frame=%llu draws=%zu slots=%zu,%zu,%zu water=%zu tested=%zu culled=%zu fully_culled=%zu\n",(unsigned long long)proofFace.frame,proofFace.draws,proofFace.a,proofFace.b,proofFace.c,proofFace.water,proofFace.tested,proofFace.culled,proofFace.fullyCulled);static unsigned n{};if(++n<=8||n%120==0||proof)std::fprintf(stderr,"[native-terrain-source-gpu-task] frame=%llu fence=signaled\n",(unsigned long long)pub->frameId);}
      });}timing.ok(ready);if(ready)++nativeTerrainDynamicTaskReady;else ++nativeTerrainDynamicTaskReject;return ready;
    }catch(...){++nativeTerrainDynamicTaskReject;return false;}
}
inline NativeModelPreparedPreview prepareNativeModelPreview() {
    using namespace native_model_preview_detail;
    NativeModelPreparedPreview result{};
    const bool nativeMode=nativeRenderMode()!=NativeRenderMode::Default;
    if(!useGpuRaster()||(!nativeMode&&!enabled()&&!nativeTitlePreviewEnabled()))return result;
    if(nativeTerrainSourceTaskEnabled()){nativeTerrainSourceGpuTask.store(renderNativeTerrainSourceTask,std::memory_order_release);result.textureLease=std::unique_lock<std::timed_mutex>(textureOwner);}
    pollNativePreparedTraceFences();
    result.continuous=nativeSceneContinuousEnabled();
    auto& preview=state();preview.passCalled=true;
    runGpuTask([&]{
        if(!orderPreviewConsumer(preview))return;
        // No prior sampler, or actual glWaitSync above ordered this raster queue's
        // next writes after the window consumer. The loan release path receives
        // that proof only from this raster entry.
        const bool priorConsumerOrdered=preview.consumerFence==nullptr;
        const bool loading=nativeMode&&nativeLoadingOwnsPresent();
        if(loading){clearPausePanelLease(preview);auto menu=renderNativeStoryMenuTexture(true,priorConsumerOrdered);if(menu.texture){result.texture=menu.texture;result.story=std::move(menu.frame);result.storyEpoch=menu.epoch;result.bootEnvEpoch=menu.bootEnvEpoch;result.continuous=true;}if(!result.texture)return;}
        if(!loading&&nativeRenderMode()!=NativeRenderMode::Field&&nativeTitlePreviewEnabled()&&!nativeGsExperimentalTainted()&&!nativeGsExperimentalFatal()){auto title=renderNativeTitlePreviewTexture(priorConsumerOrdered);if(title.bootEnvBlocked)return;if(title.texture&&(nativeMode||nativeTitlePresentEnabled())){result.texture=title.texture;result.title=std::move(title.frame);result.bootEnvEpoch=title.bootEnvEpoch;result.titleDirectGlyphs=title.directGlyphs;result.titleDirectGlyphGroups=title.directGlyphGroups;result.titleDirectSolid=title.directSolid;result.continuous=nativeMode;}}
        if(!result.texture&&nativeMode&&nativeStoryMenuEnabled()){auto menu=renderNativeStoryMenuTexture(false,priorConsumerOrdered);if(menu.bootEnvBlocked)return;if(menu.texture){result.texture=menu.texture;result.story=std::move(menu.frame);result.storyEpoch=menu.epoch;result.bootEnvEpoch=menu.bootEnvEpoch;result.continuous=true;}}
        if(!result.texture&&(nativeMode||enabled())){
            auto live=result.continuous?nativeFieldScenePublication.latestLive():std::shared_ptr<const NativeFieldScenePublished>{};
            auto* backend=result.continuous?nativeTerrainPreparedBackend.load(std::memory_order_acquire):nullptr;
            if(result.continuous&&!live){clearPausePanelLease(preview);return;}
            if(live&&native_model_pass_detail::needsNativePausePanelAdmission(live->pauseSimple.get())){
                const auto pinned=selectPausePanel(preview,live);
                if(!pinned){result.pausePanelAdmission=NativePausePanelAdmission::Rejected;return;}
                // Respect any independent reservation; this family never
                // starts GPU validation on the independent/source owner.
                // Claim this exact normal owner once. The reservation's
                // normalFrame watermark permanently excludes later independent
                // ownership of the pinned generation. Do not retry its old
                // frame against a newer independentStartedFrame watermark.
                if(backend&&preview.pauseNormalBackend!=backend){
                    if(!backend->admitNormalOnRaster(pinned)){clearPausePanelLease(preview);return;}
                    preview.pauseNormalBackend=backend;
                }
                result.texture=renderNativeModelTexture(pinned);
            }else{
                if(preview.pausePanelLease)clearPausePanelLease(preview);
                if(backend){
                    if(auto independent=backend->takePreparedOnRaster(live)){
                        native_model_pass_detail::discardNativePausePanelAdmission(native_model_pass_detail::state());
                        result.texture=independent->lease().target.color;result.frameId=independent->lease().key.frame;result.readyFence=independent->producerFence();result.range10Publication=live;
                        result.groundBloodProof=independent->takeBlood();result.lineProof=independent->takeLines();result.pauseSimpleProof=independent->pause();result.cinematicProof=independent->cinematic();result.independent=std::move(independent);
                        return; // exact producer fence and metadata, no second renderer or old credit
                    }
                    if(!backend->admitNormalOnRaster(live))return;
                }
                result.texture=renderNativeModelTexture(live);
            }
        }
        auto& pass=native_model_pass_detail::state();
        if(result.title||result.story)clearPausePanelLease(preview);
        else result.pausePanelAdmission=pass.pausePanelAdmission;
        if(!result.texture)return; // Pending/Rejected are not prepared textures.
        if(!result.title&&!result.story&&pass.fieldRenderedPublication&&native_model_pass_detail::needsNativePausePanelAdmission(pass.fieldRenderedPublication->pauseSimple.get())){
            if(pass.pausePanelAdmission!=NativePausePanelAdmission::Ready||!preview.pausePanelLease||
                preview.pausePanelLease.publication()!=pass.fieldRenderedPublication){result.texture=0;return;}
            result.pausePanelLease=preview.pausePanelLease;result.pauseLoadingStamp=preview.pauseLoadingStamp;
        }
        result.frameId=result.title?result.title->ui->frameId:(result.story?result.story->frame:native_model_pass_detail::state().fieldFrame);
        if(!result.title&&!result.story){result.groundBloodProof=nativeGroundBloodPrepareProof(result.frameId);result.lineProof=nativeLinePrepareProof(result.frameId);}
        result.pauseSimpleProof=nativePauseSimpleEnabled()&&!result.title&&!result.story&&result.frameId&&native_model_pass_detail::state().pauseSimpleProofFrame==result.frameId;
        result.cinematicProof=nativeCinematicProofEnabled()&&!result.title&&!result.story&&result.frameId&&native_model_pass_detail::state().cinematicProofFrame==result.frameId;
        if(!result.title&&!result.story&&nativeTerrainRange10DirectEnabled()){const auto& pub=native_model_pass_detail::state().range10RenderedPublication;if(pub&&pub->frameId==result.frameId){result.range10Publication=pub;result.envBaselineApplied=native_model_pass_detail::state().nativeEnvBaselineApplied;}}
        result.readyFence=load<FenceSync>("glFenceSync")(0x9117,0);
        if(!result.readyFence)throw std::runtime_error("Could not fence native model preview render");
        if(!result.title&&!result.story&&gsNativePreparedTraceEnabled()){
            const auto& pass=native_model_pass_detail::state();const auto& f=pass.traceRenderedPublication;
            if(f&&f->frameId==result.frameId&&f->blur&&f->blur->enabled&&pass.blurSubmitted){
                const auto& b=f->blur->provenance;
                if(auto k=nativePreparedTraceMailbox.findKey(f->frameId,b.packetHash,b.otRoot,b.packetStart,f)){
                    result.trace=nativePreparedTraceMailbox.prepare(*k,f,result.frameId,pass.blurSubmitted,true);
                    if(result.trace&&result.trace->planSerial!=preview.lastPreparedTraceSerial){preview.lastPreparedTraceSerial=result.trace->planSerial;static std::atomic<uint64_t> prepared{};logNativePreparedTraceHost("prepared",*result.trace,prepared);}
                }
            }
        }
        if(!result.title&&!result.story&&gsWaterReadyTraceEnabled()){
            const auto& pass=native_model_pass_detail::state();const auto& f=pass.waterTraceRenderedPublication;
            if(f&&f->frameId==result.frameId){result.waterTrace=nativeWaterReadyMailbox.prepare(result.frameId,f,pass.waterSubmitTrace,true);
                if(result.waterTrace&&result.waterTrace->serial!=preview.lastWaterPreparedSerial){preview.lastWaterPreparedSerial=result.waterTrace->serial;logNativeWaterReadyHost("prepared",*result.waterTrace);}}
        }
        load<Flush>("glFlush")();
        if(result.range10Publication){const auto status=load<ClientWaitSync>("glClientWaitSync")(result.readyFence,0,0);nativeDisplayEnvReadyFence(result.range10Publication,result.envBaselineApplied,status);nativeRange10GpuReady(result.range10Publication,status);}
        if(result.title&&gsTitleCutoverEnabled()){const auto status=load<ClientWaitSync>("glClientWaitSync")(result.readyFence,0,0);if(status==0x911au||status==0x911cu)nativeTitleCutoverReady.gpuReady(result.title);}
    });
    return result;
}
inline void cancelPreparedNativeModelPreview(NativeModelPreparedPreview& prepared) {
    if(prepared.independent){prepared.independent.reset();prepared.readyFence=nullptr;}else if(prepared.readyFence){native_model_preview_detail::load<native_model_preview_detail::DeleteSync>("glDeleteSync")(prepared.readyFence);prepared.readyFence=nullptr;}
    if(prepared.textureLease.owns_lock())prepared.textureLease.unlock();
}
inline bool drawPreparedNativeModelPreview(NativeModelPreparedPreview& prepared,float screenWidth,float screenHeight) {
    using namespace native_model_preview_detail;
    struct ReleaseTextureLease{std::unique_lock<std::timed_mutex>& lease;~ReleaseTextureLease(){if(lease.owns_lock())lease.unlock();}} releaseTextureLease{prepared.textureLease};
    if(!prepared.texture||!prepared.readyFence)return false;
    if(prepared.independent&&nativeFieldScenePublication.latestLive()!=prepared.independent->publication()){cancelPreparedNativeModelPreview(prepared);return false;}
    NativeFieldScenePublication::PausePanelLeaseAdmission panelAdmission{};
    if(prepared.pausePanelLease){
        panelAdmission=nativeFieldScenePublication.admitPausePanel(prepared.pausePanelLease);
        if(prepared.pausePanelAdmission!=NativePausePanelAdmission::Ready||!panelAdmission.permitsActualFrame(prepared.pausePanelLease,prepared.frameId,state().lastPresentedPanelFrame)||
            nativeLoadingScopeStamp()!=prepared.pauseLoadingStamp||
            nativeTitleLiveMailbox.latest()||nativeStoryMenuMailbox.acquire().frame){
            cancelPreparedNativeModelPreview(prepared);return false;
        }
    }
    if(prepared.title&&!nativeTitleLiveMailbox.isCurrent(prepared.title)){cancelPreparedNativeModelPreview(prepared);return false;}
    if(prepared.titleDirectGlyphs||prepared.titleDirectGlyphGroups){
        uint32_t expected=0;const auto* m=prepared.title&&prepared.title->ui&&prepared.title->ui->modal?&*prepared.title->ui->modal:nullptr;
        if(m)for(const auto& r:m->directGlyphRanges)expected+=r.count;
        if(!m||!prepared.continuous||prepared.bootEnvEpoch||!nativeTitleModalGlyphSourceGpuReady()||expected!=prepared.titleDirectGlyphs||m->directGlyphRanges.size()!=prepared.titleDirectGlyphGroups){hardNativeMarkFatal("title-card-text-consumer-identity");cancelPreparedNativeModelPreview(prepared);return false;}
    }
    if(prepared.titleDirectGlyphs&&prepared.title&&prepared.title->ui&&prepared.title->ui->modal&&!prepared.title->ui->modal->directGlyphRanges.empty()&&prepared.title->ui->modal->directGlyphRanges.front().kind==NativeTitleModalGlyphKind::DirectCardFormattedText&&(!prepared.titleDirectSolid||!nativeTitleModalGlyphFormatterRequested()||!nativeTitleModalSolidSourceGpuReady())){hardNativeMarkFatal("title-card-formatter-consumer-owner");cancelPreparedNativeModelPreview(prepared);return false;}
    if(prepared.titleDirectSolid){
        const auto* m=prepared.title&&prepared.title->ui&&prepared.title->ui->modal?&*prepared.title->ui->modal:nullptr;
        if(!m||!m->solidGpu||!prepared.continuous||prepared.bootEnvEpoch||!nativeTitleModalSolidSourceGpuReady()||!nativeTitleModalSolidGpuPlanValid(*m->solidGpu)||m->solidGpu->frame!=prepared.title->ui->frameId){hardNativeMarkFatal("title-card-solid-consumer-identity");cancelPreparedNativeModelPreview(prepared);return false;}
    }
    const bool loadingFrame=prepared.story&&prepared.story->producer==NativeLoadingSource;
    if(nativeLoadingOwnsPresent()!=loadingFrame){cancelPreparedNativeModelPreview(prepared);return false;}
    NativeStoryMenuMailbox::Admission storyAdmission{};
    if(prepared.story){storyAdmission=(loadingFrame?nativeLoadingMailbox:nativeStoryMenuMailbox).admit({prepared.story,prepared.storyEpoch});if(!storyAdmission.accepted){cancelPreparedNativeModelPreview(prepared);return false;}}
    auto& preview=state();const uint32_t texture=prepared.texture;
    if(prepared.range10Publication&&!prepared.independent){const auto status=load<ClientWaitSync>("glClientWaitSync")(prepared.readyFence,0,1000000u);nativeDisplayEnvReadyFence(prepared.range10Publication,prepared.envBaselineApplied,status);nativeRange10GpuReady(prepared.range10Publication,status);}
    if(prepared.title&&gsTitleCutoverEnabled()){const auto status=load<ClientWaitSync>("glClientWaitSync")(prepared.readyFence,0,5000000u);if(status==0x911au||status==0x911cu)nativeTitleCutoverReady.gpuReady(prepared.title);}
    using GetGpuError=uint32_t(*)();const auto gpuError=(prepared.titleDirectGlyphs||prepared.titleDirectSolid)?load<GetGpuError>("glGetError"):nullptr;
    if(gpuError&&gpuError()){hardNativeMarkFatal("title-card-text-consumer-prior-error");cancelPreparedNativeModelPreview(prepared);return false;}
    load<WaitSync>("glWaitSync")(prepared.readyFence,0,UINT64_MAX);
    const bool waitFailed=gpuError&&gpuError();
    load<DeleteSync>("glDeleteSync")(prepared.readyFence);prepared.readyFence=nullptr;
    if(waitFailed){hardNativeMarkFatal("title-card-text-consumer-wait");return false;}
    if(prepared.independent&&!prepared.independent->producerConsumed())throw std::runtime_error("Invalid native source producer fence transfer");
    if(screenWidth<=0.f||screenHeight<=0.f)return false;
    const bool continuous=prepared.continuous;
    constexpr float width = native_model_pass_detail::kTargetWidth;
    constexpr float height = native_model_pass_detail::kTargetHeight;
    const Rectangle fullRect=fitGamePicture(screenWidth,screenHeight,true);
    const float panelSize = continuous?fullRect.width:std::min(screenHeight*0.4f,screenWidth*0.4f);
    if(panelSize<=0.0f)return false;
    const float margin=std::min(12.0f,panelSize*0.05f);
    const float panelHeight=panelSize*height/width;
    const Rectangle source{0.0f,0.0f,width,-height};
    const Rectangle destination=continuous?fullRect:
        Rectangle{screenWidth-panelSize-margin,margin,panelSize,panelHeight};

    rlDrawRenderBatchActive();
    // Full native preview must not leak the separately evaluated legacy
    // raster through the alpha channel. Flush it, clear, then copy opaque.
    if(continuous)ClearBackground(BLACK);if(continuous||prepared.title)rlDisableColorBlend();
    const Texture2D previewTexture{
        texture, native_model_pass_detail::kTargetWidth, native_model_pass_detail::kTargetHeight, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    if(prepared.independent&&!prepared.independent->sampled())throw std::runtime_error("Invalid native source consumer admission");
    DrawTexturePro(previewTexture, source, destination, Vector2{0.0f, 0.0f}, 0.0f, WHITE);
    rlDrawRenderBatchActive();
    if(continuous||prepared.title)rlEnableColorBlend();

    if(prepared.independent){
        auto consumerFence=load<FenceSync>("glFenceSync")(0x9117,0);if(!consumerFence)throw std::runtime_error("Could not fence native source consumer");load<Flush>("glFlush")();
        if(!prepared.independent->finish(consumerFence)){load<DeleteSync>("glDeleteSync")(consumerFence);throw std::runtime_error("Invalid native source consumer fence transfer");}
    }else{
        preview.consumerFence = load<FenceSync>("glFenceSync")(0x9117, 0);
        if (!preview.consumerFence) throw std::runtime_error("Could not fence native model preview consumer");
        load<Flush>("glFlush")();
    }
    if(prepared.pausePanelLease){
        if(panelAdmission.queued&&preview.lastPresentedPanelFrame!=prepared.frameId){
            static uint64_t n{};if(++n<=32||n%120==0)std::fprintf(stderr,
                "[native-pause-panel-lease-present] frame=%llu current=%llu root=%x actual_older_frame=1\n",
                (unsigned long long)prepared.frameId,(unsigned long long)panelAdmission.currentFrame,
                prepared.pausePanelLease.publication()->pauseSimple->root);
        }
        preview.lastPresentedPanelFrame=prepared.frameId;
    }
    if(continuous) nativeAutoFieldPresented(prepared.title&&prepared.title->ui ? unsigned(prepared.title->ui->substate) : (prepared.story?254u:255u));
    if(prepared.story){
        if(storyAdmission.queued){static unsigned reports{};if(reports++<32||reports%120==0)std::fprintf(stderr,"[native-story-queue-present] frame=%llu source_cycle=%llu latest=%llu epoch=%llu producer=%x state=%u mode=%u actual_older_frame=1\n",(unsigned long long)prepared.frameId,(unsigned long long)prepared.story->cycle,(unsigned long long)storyAdmission.currentFrame,(unsigned long long)prepared.storyEpoch,prepared.story->producer,prepared.story->state,prepared.story->mode);}
        if(loadingFrame){static uint32_t previous=UINT32_MAX;static unsigned n=0;if(previous!=prepared.story->mode||++n%60==0){previous=prepared.story->mode;std::fprintf(stderr,"[native-loading-present] frame=%llu source=%x flag=%x visible=%u glyphs=%u native_only=1\n",(unsigned long long)prepared.frameId,prepared.story->producer,prepared.story->state,prepared.story->mode,prepared.story->glyphs);}return true;}
        if(prepared.story->producer==NativeStorySource){static std::array<int32_t,5> prev={-2,-2,-2,-2,-2};static unsigned reports=0;const std::array<int32_t,5> selection={int32_t(prepared.story->state),int32_t(prepared.story->mode),prepared.story->selected,prepared.story->row,prepared.story->subrow};if(selection!=prev){prev=selection;if(reports++<256)std::fprintf(stderr,"[native-story-menu-selection] state=%u mode=%u frame=%llu selected=%d row=%d subrow=%d\n",prepared.story->state,prepared.story->mode,(unsigned long long)prepared.frameId,prepared.story->selected,prepared.story->row,prepared.story->subrow);}}
        if(nativeStoryMapAnimationTrace()&&prepared.story->mapOrdered){static uint64_t lastMapFrame{};const auto& m=*prepared.story;if(m.frame!=lastMapFrame){lastMapFrame=m.frame;std::fprintf(stderr,"[native-story-map-frame-present] frame=%llu state=%u half=%u wipe=%u solids=%u prompt_glyphs=%u ordered=1 sprites=%u glyphs=%u\n",(unsigned long long)m.frame,m.state,unsigned(m.mapHalf),unsigned(m.mapWipe),m.solids,unsigned(m.mapPromptGlyphs),m.sprites,m.glyphs);}}
        static uint32_t lastProducer=0,lastState=UINT32_MAX,lastMode=UINT32_MAX;if(lastProducer!=prepared.story->producer||lastState!=prepared.story->state||lastMode!=prepared.story->mode){lastProducer=prepared.story->producer;lastState=prepared.story->state;lastMode=prepared.story->mode;std::fprintf(stderr,"[native-story-menu-present] producer=%x state=%u mode=%u frame=%llu sprites=%u glyphs=%u solids=%u\n",lastProducer,lastState,lastMode,(unsigned long long)prepared.frameId,prepared.story->sprites,prepared.story->glyphs,prepared.story->solids);}return true;}
    if(prepared.title&&continuous&&prepared.title->ui){
        static bool titleSeen=false,pressSeen=false,loadSeen=false;
        const auto& ui=*prepared.title->ui;
        // Opt-in regression receipt after the actual native texture reaches the window.
        static const bool traceAnimation=[] {const char* v=std::getenv("DRAKENGARD_NATIVE_TITLE_ANIMATION_TRACE");return v&&v[0]=='1'&&v[1]=='\0';}();
        if(traceAnimation&&ui.substate==6&&ui.pressMode<=2&&ui.pressRow>=52&&ui.pressRow<=59){static uint64_t lastFrame{};if(ui.frameId!=lastFrame){lastFrame=ui.frameId;std::fprintf(stderr,"[native-title-animation-present] frame=%llu sourceMode=%u sourceRow=%u draws=%zu sprites=%zu glyphs=%zu glyph_attempts=%zu sentinels=%zu\n",(unsigned long long)ui.frameId,unsigned(ui.pressMode),ui.pressRow,ui.ordered->draws.size(),ui.sprites,ui.glyphAttempts-ui.sentinels,ui.glyphAttempts,ui.sentinels);}}
        if(ui.substate==NativeLogoSubstate){const auto& d=ui.ordered->draws.front();static uint32_t previous=UINT32_MAX;if(d.entryIndex!=previous){previous=d.entryIndex;uint8_t rawAlpha{};if(nativeHudDirectLogoRawAlpha(d,rawAlpha))std::fprintf(stderr,"[native-logo-present] frame=%llu row=%u alpha_raw=%u native_draws=1 direct=1\n",(unsigned long long)ui.frameId,d.entryIndex,unsigned(rawAlpha));else std::fprintf(stderr,"[native-logo-present] frame=%llu row=%u alpha_scale=%.4f native_draws=1 direct=0\n",(unsigned long long)ui.frameId,d.entryIndex,d.rect.rgbaScale[3]);}}
        static unsigned transitionSeen=0;
        if(ui.substate>=3&&ui.substate<=5&&!(transitionSeen&(1u<<ui.substate))){
            transitionSeen|=1u<<ui.substate;
            std::fprintf(stderr,"[native-title-transition-present] sub=%u frame=%llu draws=%zu sprites=%zu glyphs=%zu\n",unsigned(ui.substate),(unsigned long long)ui.frameId,ui.ordered->draws.size(),ui.sprites,ui.glyphAttempts-ui.sentinels);
        }
        if(ui.substate==6&&ui.pressMode<=2&&ui.pressRow<128){
            static uint32_t lastOption=UINT32_MAX;static unsigned optionFrames=0;
            const uint32_t key=ui.pressRow|(uint32_t(ui.pressMode)<<16);const bool changed=key!=lastOption;lastOption=key;
            if(changed||++optionFrames%30==0)std::fprintf(stderr,"[native-title-option-present] sub=6 frame=%llu mode=%u row=%u sprites=%zu glyph_attempts=%zu sentinels=%zu draws=%zu\n",(unsigned long long)ui.frameId,unsigned(ui.pressMode),ui.pressRow,ui.sprites,ui.glyphAttempts,ui.sentinels,ui.ordered->draws.size());
        }
        if((ui.substate==1&&!titleSeen)||(ui.substate==2&&!pressSeen)||(ui.substate==6&&!loadSeen)){
            std::fprintf(stderr,"[native-title-fullscreen] substate=%u frame=%llu draws=%zu sprites=%u glyphs=%u\n",unsigned(ui.substate),(unsigned long long)ui.frameId,ui.ordered->draws.size(),unsigned(ui.sprites),unsigned(ui.glyphAttempts-ui.sentinels));
            if(ui.substate==1)titleSeen=true;else if(ui.substate==2)pressSeen=true;else loadSeen=true;
        }
    }
    if(prepared.title){static bool loggedTitle=false;if(!loggedTitle){loggedTitle=true;if(continuous)std::fprintf(stderr,"[native-title-preview] fullscreen native texture\n");else std::fprintf(stderr,"[native-title-preview] diagnostic panel: original GS active, native-only texture\n");}return true;}
    if (!preview.logged) {
        preview.logged = true;
        preview.firstPresented = std::chrono::steady_clock::now();
        std::cerr << "[native-model-preview] presented shared 640x480 texture in "
                  << panelSize << "x" << panelSize * height / width << (continuous?" fullscreen native texture\n":" panel\n");
    }
    // Capture only a new native publication presented after actual raster omission.
    if(continuous&&!preview.experimentalCaptureTaken&&nativeGsExperimentalTainted()&&!nativeGsExperimentalFatal()&&
       nativeGsExperimentalArmNativeFrame()&&prepared.frameId>nativeGsExperimentalArmNativeFrame()) {
        if(const char* path=std::getenv("DRAKENGARD_NATIVE_GS_OMITTED_SCREENSHOT");path&&*path){
            preview.experimentalCaptureTaken=true;TakeScreenshot(path);
            std::cerr<<"[native-gs-experimental] post-omission native screenshot frame="<<prepared.frameId<<" arm_native_frame="<<nativeGsExperimentalArmNativeFrame()<<'\n';
        }
    }
    // Explicit diagnostic only; wait past the first fade-in before capturing.
    if (!prepared.title&&!preview.captureTaken) {
        if (const char* path = std::getenv("DRAKENGARD_NATIVE_MODEL_SCREENSHOT"); path && *path) {
            const char* trigger = std::getenv("DRAKENGARD_NATIVE_MODEL_SCREENSHOT_TRIGGER");
            std::error_code ec;
            const bool ready = trigger && *trigger ? std::filesystem::exists(trigger,ec) && !ec :
                std::chrono::steady_clock::now() - preview.firstPresented >= std::chrono::seconds(7);
            if (ready) {
                preview.captureTaken = true;
                TakeScreenshot(path);
            }
        }
    }
    return true;
}

inline NativeQualityScene nativeQualityPreparedScene(const NativeModelPreparedPreview& p,bool drawn)noexcept{
 NativeQualityScene s{};if(!drawn)return s;s.frame=p.frameId;
 if(p.title&&p.title->ui){const auto& u=*p.title->ui;s.domain=1;s.state=u.substate;s.mode=u.pressMode;s.aux=u.pressRow;s.draws=u.ordered?uint32_t(u.ordered->draws.size()):0;
  if(u.modal&&u.modal->composed){s.draws+=uint32_t(u.modal->composed->draws.size());if(u.modalOnly){s.mode=0x100u+u.modal->dialogMode;s.aux=u.modal->cardAction;
    const auto c=u.clear.rgba();const auto& d=u.modal->composed->draws;
    s.authoredBlank=std::max({c[0],c[1],c[2]})<=8&&d.size()==1&&d[0].sourceFunction==0x2e8874u;
  }}
  if(u.substate==NativeLogoSubstate&&u.ordered&&u.ordered->draws.size()==1){const auto& d=u.ordered->draws.front();s.alphaMilli=nativeHudTitleAlphaMilli(d);const auto c=u.clear.rgba();s.authoredBlank=s.alphaMilli>=0&&s.alphaMilli<=10&&std::max({c[0],c[1],c[2]})<=8;}
 }else if(p.story){const auto& u=*p.story;s.domain=u.producer==NativeLoadingSource?3:(u.producer==NativeTitleTransferSource||u.producer==NativeTitleCallSource)?1:2;s.state=u.state;s.mode=u.mode;s.aux=u.producer;s.draws=u.ordered?uint32_t(u.ordered->draws.size()):0;s.authoredBlank=u.authoredBlank||(s.domain==3&&!u.mode&&!s.draws);}
 else{s.domain=4;const auto source=nativeQualityCurrentSource();if(source.domain==4&&source.frame==p.frameId){s.state=source.state;s.mode=source.mode;s.aux=source.aux;}}
 return s;
}
inline void drawNativeModelPreview(float screenWidth,float screenHeight) {
    auto prepared=prepareNativeModelPreview();
    drawPreparedNativeModelPreview(prepared,screenWidth,screenHeight);
}
// Native frame IDs count the actual new visible native publications, not
// old GS source ticks, duplicated window flips or the render-only benchmark.
inline void nativePreviewWindowPresented(uint64_t frameId) {
    using namespace native_model_preview_detail;
    auto& p=state();const auto now=std::chrono::steady_clock::now();
    if(frameId&&frameId!=p.lastNativeFrame){p.lastNativeFrame=frameId;++p.nativeFrames;
        static const bool flightProof=[] {const char* q=std::getenv("DRAKENGARD_NATIVE_FLIGHT_PROOF");return q&&q[0]=='1'&&q[1]=='\0';}();
        if(nativeOverlayProofEnabled()&&nativeRenderExclusive())std::cerr<<"[native-overlay-present] frame="<<frameId<<" unique_updates="<<p.nativeFrames<<'\n';
        if(nativePauseProofEnabled())std::cerr<<"[native-pause-present] frame="<<frameId<<" unique_updates="<<p.nativeFrames<<'\n';
        if(flightProof&&nativeRenderExclusive())std::cerr<<"[native-flight-present] frame="<<frameId<<" unique_updates="<<p.nativeFrames<<'\n';
    }
    static const bool profile=std::getenv("DRAKENGARD_PROFILE")||std::getenv("DRAKENGARD_PROFILE_SAMPLES");
    if(p.lastNativeRate.time_since_epoch().count()==0){
        if(profile){measureNativePhases.store(true,std::memory_order_relaxed);p.lastNativePhases=NativePhaseSnapshot{};p.lastNativeGifWait=GsGifWaitSnapshot{};}
        p.lastNativeRate=now;p.lastNativeRateFrames=p.nativeFrames;return;
    }
    const double seconds=std::chrono::duration<double>(now-p.lastNativeRate).count();if(seconds<1.0)return;
    const double rate=double(p.nativeFrames-p.lastNativeRateFrames)/seconds;
    const auto title=std::string(nativeRenderExclusive()?"Drakengard PAL RU | Native rendering | ":"Drakengard PAL RU | Native preview (GS active) | ")+std::to_string(unsigned(rate+.5))+" updates/s";
    SetWindowTitle(title.c_str());std::cerr<<"[native-present] frame="<<frameId<<" unique_updates="<<p.nativeFrames<<" updates_per_second="<<rate<<'\n';
    if(profile){const NativePhaseSnapshot current{};const GsGifWaitSnapshot gif{};
        std::cerr<<"[native-present-profile] seconds="<<seconds<<" tainted="<<nativeGsExperimentalTainted()
            <<" iop_ms="<<(current.iop-p.lastNativePhases.iop)/1e6<<" vif1_ms="<<(current.vif1-p.lastNativePhases.vif1)/1e6
            <<" vu1_ms="<<(current.vu1-p.lastNativePhases.vu1)/1e6<<" xgkick_ms="<<(current.xgkick-p.lastNativePhases.xgkick)/1e6
            <<" latch_ms="<<(current.latch-p.lastNativePhases.latch)/1e6
            <<" gif_wait_ms="<<(gif.drainWaitNanoseconds-p.lastNativeGifWait.drainWaitNanoseconds)/1e6
            <<" gif_lock_ms="<<(gif.submissionLockWaitNanoseconds-p.lastNativeGifWait.submissionLockWaitNanoseconds)/1e6<<'\n';
        p.lastNativePhases=current;p.lastNativeGifWait=gif;
    }
    p.lastNativeRate=now;p.lastNativeRateFrames=p.nativeFrames;
}

inline void releaseNativeModelPreview() {
    using namespace native_model_preview_detail;
    auto& preview = state();
    if ((!enabled()&&!nativeTitlePreviewEnabled()&&nativeRenderMode()==NativeRenderMode::Default) || !preview.passCalled) return; if(gsNativePreparedTraceEnabled()){if(auto del=reinterpret_cast<DeleteSync>(gpuProc("glDeleteSync")))for(auto& q:preview.preparedFences)if(q.fence){del(q.fence);q={};}} if(gsWaterReadyTraceEnabled()){if(auto del=reinterpret_cast<DeleteSync>(gpuProc("glDeleteSync")))for(auto& q:preview.waterPreparedFences)if(q.fence){del(q.fence);q={};}}

    runGpuTask([&] {
        if(!orderPreviewConsumer(preview))return;
        clearPausePanelLease(preview);preview.lastPresentedPanelFrame=0;
        if(nativeTitlePreviewEnabled())releaseNativeTitlePreviewTexture(preview.consumerFence==nullptr);
        releaseNativeStoryMenuTexture(preview.consumerFence==nullptr);
        if(enabled()||nativeRenderMode()!=NativeRenderMode::Default)releaseNativeModelTexture();
    });
    preview.passCalled = false;
}

} // namespace drakengard

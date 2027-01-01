#pragma once
#include "native_actor_scene.h"
#include "native_pause_source.h"
#include "native_pause_simple_map.h"
#include "native_field_env_plan.h"
#include "native_actor_impostor_trace.h"
#include "native_terrain_scene_bridge.h"
#include "native_hud_glyph_snapshot.h"
#include "native_hud_enemy_bar.h"
#include "native_hud_player_health.h"
#include "native_hud_ot_plan.h"
#include "native_sky_trace.h"
#include "native_sky_sun.h"
#include "native_field_gradient_scene.h"
#include "native_field_blur_scene.h"
#include "native_particle_lines.h"
#include <chrono>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <optional>
#include <thread>

namespace drakengard {
struct NativeSkyAsset;
struct NativeWaterAsset;

// A transaction of one game frame, assembled only on the owning EE thread.
// Imported assets are immutable and may be shared across successive frames.
// Optional draw categories are represented by null, never a previous frame.
struct NativeFieldSceneStage {
    uint64_t frameId{};
    std::shared_ptr<const NativeTerrainSceneFrame> terrain;
    std::shared_ptr<const NativeHudSceneFrame> baseHud,mergedHud;
    std::shared_ptr<const NativeSkySceneFrame> skyFrame;
    std::shared_ptr<const NativeSkyAsset> skyAsset;
    std::shared_ptr<const NativeWaterAsset> waterAsset;
    std::shared_ptr<const NativeHudGlyphSnapshot> glyphSnapshot;
    std::array<uint8_t,4> clearRgba{};
    std::shared_ptr<const NativeFieldGradientSceneFrame> gradient{};
    std::shared_ptr<const NativeHudEnemyBarSnapshot> enemyBarSnapshot{};
    std::shared_ptr<const NativeFieldBlurSceneFrame> blur{};
    std::shared_ptr<const NativeHudPlayerHealthSnapshot> playerHealth{};
    std::shared_ptr<const NativeHudOtPlan> hudOt{};
    std::shared_ptr<const NativeParticleLineFrame> particleLines{};

    bool cinematicMapBypass{}; // actual 1411d8 zero-map branch + matched source clear
    std::shared_ptr<const NativePauseFrame> pause;
    std::shared_ptr<const NativeSkySunFrame> sun;
    std::shared_ptr<const NativePauseSimpleFrame> pauseSimple;
    std::optional<NativeFieldEnvPlan> nativeEnv; // exact authored field source; optional proof only
    bool coherent() const noexcept {
        if(pause&&(pause->primary!=frameId||!pause->coherent()))return false;
        if(pauseSimple&&(pause||pauseSimple->primary!=frameId||!pauseSimple->coherent()))return false;
        if(sun&&(sun->frameId!=frameId||sun->owner.frame!=frameId||!sun->asset))return false;
        if(cinematicMapBypass&&(!terrain||!terrain->sourceEmptyConfirmed||!terrain->draws.empty()))return false;
        if(!frameId||!terrain||!baseHud||terrain->frameId!=frameId||baseHud->frameId!=frameId)return false;
        if(nativeEnv&&!nativeFieldEnvPlanMatchesHost(*nativeEnv,frameId,terrain->viewport.x,terrain->viewport.y,terrain->viewport.width,terrain->viewport.height,clearRgba))return false;
        if(particleLines&&particleLines->frameId!=frameId)return false;
        if(blur&&(blur->frameId!=frameId||!validNativeFieldBlurSceneFrame(*blur)))return false;
        if(skyFrame&&(skyFrame->frameId!=frameId||skyFrame->input.camera||skyFrame->input.caller))return false;
        if(gradient&&(gradient->frameId!=frameId||!validNativeFieldGradientSceneFrame(*gradient)))return false;
        if(bool(mergedHud)!=bool(glyphSnapshot))return false;
        if(glyphSnapshot) {
            if(mergedHud->frameId!=frameId||glyphSnapshot->frameId!=frameId||!glyphSnapshot->hudPublished||
               glyphSnapshot->baseHudCount!=baseHud->draws.size()||!native_hud_glyph_snapshot_detail::valid(*glyphSnapshot))return false;
            size_t extra=0;for(auto& glyph:glyphSnapshot->glyphs)if(glyph.packedIndex!=-1)++extra;
            if(mergedHud->draws.size()!=baseHud->draws.size()+extra)return false;
        }
        if(enemyBarSnapshot&&(!glyphSnapshot||enemyBarSnapshot->frameId!=frameId||
            enemyBarSnapshot->baseHudCount!=baseHud->draws.size()||enemyBarSnapshot->glyphCount!=glyphSnapshot->glyphs.size()||
            !validNativeHudEnemyBarSnapshot(*enemyBarSnapshot)))return false;
        if(playerHealth&&(!glyphSnapshot||playerHealth->frameId!=frameId||playerHealth->baseHudCount!=baseHud->draws.size()||playerHealth->glyphCount!=glyphSnapshot->glyphs.size()))return false;
        if(hudOt&&(!glyphSnapshot||!enemyBarSnapshot||!playerHealth||hudOt->frameId!=frameId))return false;
        return true;
    }
    std::shared_ptr<const NativeHudSceneFrame> hud() const noexcept {return mergedHud?mergedHud:baseHud;}
};
struct NativeFieldScenePublished:NativeFieldSceneStage {
    std::shared_ptr<const NativeActorSceneFrame> actors;
    std::chrono::steady_clock::time_point publishedAt{};
    std::shared_ptr<const NativeActorImpostorFrame> impostor;
    bool impostorCaptureEnabled{};
    bool coherent()const noexcept{
        if(!NativeFieldSceneStage::coherent()||!actors||actors->frameId!=frameId)return false;
        if(impostor&&(!impostorCaptureEnabled||impostor->frameId!=frameId||impostor->actors!=actors||!nativeActorImpostorGroupsValid(*impostor)))return false;
        return !impostorCaptureEnabled||bool(impostor)==(nativeActorWorldDrawCount(*actors)!=actors->draws.size());
    }
};

// No render caller reads the separate latest() values. Stage then actor
// commit publishes one immutable bundle; partial, wrong-frame or foreign
// transactions cannot replace the last valid bundle. A reader retaining
// latest() owns the original data even while later frames are published.
class NativeFieldScenePublication {
    mutable std::mutex mutex_;
    std::optional<NativeFieldSceneStage> pending_;
    uint64_t lastAttempt_{},invalidatedThrough_{};
    std::thread::id producer_{};
    std::shared_ptr<const NativeFieldScenePublished> latest_;
    enum class Reject : unsigned { StageOwner, StageStale, StageCoherence, CommitNoPending, CommitOwner, CommitStale, CommitCoherence, ImpostorCapture, PublishedCoherence, Exception, Count };
    void logReject(Reject reason,uint64_t id,size_t actors=0,size_t world=0)const noexcept {
        static const bool enabled=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_HUD_OT");return v&&v[0]=='1'&&v[1]=='\0';}();if(!enabled)return;
        static std::array<uint64_t,unsigned(Reject::Count)> counts{};const auto n=++counts[unsigned(reason)];if(n>4&&n%120!=0)return;
        std::fprintf(stderr,"[native-field-commit-blocker] frame=%llu reason=%u pending=%llu last_attempt=%llu invalidated=%llu actors=%zu world=%zu occurrence=%llu\n",(unsigned long long)id,unsigned(reason),(unsigned long long)(pending_?pending_->frameId:0),(unsigned long long)lastAttempt_,(unsigned long long)invalidatedThrough_,actors,world,(unsigned long long)n);
    }
    void forget() noexcept {pending_.reset();}
    void invalidate(uint64_t id) noexcept {
        if(id>invalidatedThrough_)invalidatedThrough_=id;
    }
    // A single EE producer owns the lifetime of this publication. Retaining
    // producer identity after commit prevents foreign/stale calls, including
    // when no transaction is pending, from invalidating the live image.
    bool producer() noexcept {
        const auto caller=std::this_thread::get_id();
        if(producer_==std::thread::id{})producer_=caller;
        return producer_==caller;
    }
public:
    bool stage(NativeFieldSceneStage field) noexcept {
        try {
            std::lock_guard lock(mutex_);
            if(!field.frameId||!producer()){logReject(Reject::StageOwner,field.frameId);return false;}
            if(field.frameId<=lastAttempt_) {
                // A duplicate active generation is an explicit rejection;
                // stale generations cannot invalidate a newer committed/pending one.
                logReject(Reject::StageStale,field.frameId);if(pending_&&pending_->frameId==field.frameId){invalidate(field.frameId);forget();}
                return false;
            }
            forget();lastAttempt_=field.frameId;
            if(!field.coherent()){logReject(Reject::StageCoherence,field.frameId);invalidate(field.frameId);return false;}
            // Staging a valid newer frame is not itself a reason to hide the
            // last live frame. Commit or explicit rejection resolves it.
            pending_=std::move(field);return true;
        }catch(...){return false;}
    }
    bool discard(uint64_t frameId) noexcept {
        try {
            std::lock_guard lock(mutex_);
            if(!frameId||!producer()||frameId<lastAttempt_||
               (latest_&&frameId<=latest_->frameId))return false;
            forget();lastAttempt_=frameId;invalidate(frameId);return true;
        }catch(...){return false;}
    }
    bool commitActor(std::shared_ptr<const NativeActorSceneFrame> actors) noexcept {
        try {
            std::lock_guard lock(mutex_);
            const uint64_t actorId=actors?actors->frameId:0;const size_t actorCount=actors?actors->draws.size():0;
            if(!pending_){logReject(Reject::CommitNoPending,actorId,actorCount);return false;}if(!producer()){logReject(Reject::CommitOwner,actorId,actorCount);return false;}
            const uint64_t id=pending_->frameId;
            if(actors&&actors->frameId<id){logReject(Reject::CommitStale,actorId,actorCount);return false;} // stale callback; preserve the newer in-flight frame
            if(!actors||actors->frameId!=id||!pending_->coherent()) {logReject(Reject::CommitCoherence,actorId,actorCount);invalidate(id);forget();return false;}
            NativeFieldSceneStage field=std::move(*pending_);
            forget();
            try {
                std::shared_ptr<const NativeActorImpostorFrame> impostor;
                const bool captureImpostor=nativeActorImpostorEnabled();
                if(captureImpostor&&!finishNativeActorImpostorCapture(actors,impostor)){logReject(Reject::ImpostorCapture,id,actorCount,nativeActorWorldDrawCount(*actors));invalidate(id);return false;}
                auto frame=std::make_shared<const NativeFieldScenePublished>(NativeFieldScenePublished{
                    std::move(field),std::move(actors),std::chrono::steady_clock::now(),std::move(impostor),captureImpostor});
                if(!frame->coherent()){logReject(Reject::PublishedCoherence,id,actorCount,nativeActorWorldDrawCount(*frame->actors));invalidate(id);return false;}
                latest_=std::move(frame);return true;
            }catch(...){logReject(Reject::Exception,id,actorCount);invalidate(id);return false;}
        }catch(...){return false;}
    }
    // Offline inspection retains the last complete generation, even if a
    // newer loading/transition transaction was rejected.
    std::shared_ptr<const NativeFieldScenePublished> latest()const noexcept {
        try {std::lock_guard lock(mutex_);return latest_;}catch(...){return {};}
    }
    // Live rendering only: no old field may cover a newer rejected/loading
    // generation. A coherent in-flight stage alone does not clear a valid frame.
    std::shared_ptr<const NativeFieldScenePublished> latestLive(uint64_t* invalidated=nullptr)const noexcept {
        try {
            std::lock_guard lock(mutex_);
            if(invalidated)*invalidated=invalidatedThrough_;
            return latest_&&latest_->frameId>invalidatedThrough_?latest_:std::shared_ptr<const NativeFieldScenePublished>{};
        }catch(...){if(invalidated)*invalidated=0;return {};}
    }
};
inline NativeFieldScenePublication nativeFieldScenePublication;
} // namespace drakengard

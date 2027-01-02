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
#include <algorithm>
#include <functional>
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
    uint32_t pausePrimaryOwner{}; // actual joined kind-3 primary object, only for panel lease
    uint64_t pauseLoadingStamp{};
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

// Same semantic pause ownership across committed immutable frames. Physical
// OT roots are distinct source identities: they are *not* merged here.
// Every intermediate commit gets checked, and the final admission separately
// requires the exact pinned root to equal the current root.
inline bool nativePausePanelScope(const NativeFieldSceneStage& a,const NativeFieldSceneStage& b)noexcept{
    if(a.pausePrimaryOwner!=0x3b4c20u||b.pausePrimaryOwner!=a.pausePrimaryOwner||a.pauseLoadingStamp!=b.pauseLoadingStamp||(a.pauseLoadingStamp&1u)||!a.pauseSimple||!b.pauseSimple||
       a.pauseSimple->branch==1||b.pauseSimple->branch!=a.pauseSimple->branch||
       b.pauseSimple->selection!=a.pauseSimple->selection||b.pauseSimple->compassExpected!=a.pauseSimple->compassExpected||
       b.pauseSimple->generation<=a.pauseSimple->generation||b.pauseSimple->generation-a.pauseSimple->generation!=1||
       b.frameId<=a.frameId||a.cinematicMapBypass||b.cinematicMapBypass||
       !a.terrain||!b.terrain||a.terrain->sourceEmptyConfirmed!=b.terrain->sourceEmptyConfirmed||
       a.skyAsset!=b.skyAsset||a.waterAsset!=b.waterAsset||a.clearRgba!=b.clearRgba||
       bool(a.nativeEnv)!=bool(b.nativeEnv)||(a.nativeEnv&&a.nativeEnv->sourceIdentity!=b.nativeEnv->sourceIdentity))return false;
    const auto& av=a.terrain->viewport;const auto& bv=b.terrain->viewport;
    if(av.x!=bv.x||av.y!=bv.y||av.width!=bv.width||av.height!=bv.height)return false;
    // Actual immutable original KVM identities, independent of changing
    // visible draw subsets/LODs within the same resource set. The importer
    // bounds resources to eight; no new allocation on the game thread.
    const auto resources=[](const NativeTerrainSceneFrame& f,std::array<const NativeTerrainSceneResource*,8>& out){
        size_t used=0;for(const auto& d:f.draws){const auto* r=d.resource.get();if(!r)return false;
            if(std::find(out.begin(),out.begin()+used,r)!=out.begin()+used)continue;
            if(used==out.size())return false;out[used++]=r;}
        std::sort(out.begin(),out.begin()+used,std::less<const NativeTerrainSceneResource*>{});
        return used!=0||f.sourceEmptyConfirmed;
    };
    std::array<const NativeTerrainSceneResource*,8> ar{},br{};
    if(!resources(*a.terrain,ar)||!resources(*b.terrain,br)||ar!=br)return false;
    // At most the one map panel and the optional compass. Compare the exact
    // frozen material bytes only when their independently checked source
    // identity/address match and the wrapper is freshly copied.
    const auto panels=[](const NativePauseSimpleFrame& f,std::array<const NativeHudSceneSubmission*,2>& out){
        size_t n=0;for(const auto& d:f.draws.draws)if(d.sourceFunction==0x26f9d8u){
            if(n==out.size())return false;out[n++]=&d;}
        return n==1u+size_t(f.compassExpected);
    };
    std::array<const NativeHudSceneSubmission*,2> ap{},bp{};
    if(!panels(*a.pauseSimple,ap)||!panels(*b.pauseSimple,bp))return false;
    for(size_t i=0;i<ap.size();++i){
        if(!ap[i]&&!bp[i])continue;if(!ap[i]||!bp[i])return false;
        const auto& x=*ap[i];const auto& y=*bp[i];
        if(x.gameCaller!=y.gameCaller||x.contentId!=y.contentId||!x.archive||!y.archive||!x.pausePanelEvidence||!y.pausePanelEvidence||
           x.pausePanelEvidence->textureAddress!=y.pausePanelEvidence->textureAddress||
           x.pausePanelEvidence->sourceWidth!=y.pausePanelEvidence->sourceWidth||x.pausePanelEvidence->sourceHeight!=y.pausePanelEvidence->sourceHeight||
           (x.archive!=y.archive&&(x.archive->rootIndex!=y.archive->rootIndex||x.archive->identities!=y.archive->identities||x.archive->bytes!=y.archive->bytes)))return false;
    }
    return true;
}

// No render caller reads the separate latest() values. Stage then actor
// commit publishes one immutable bundle; partial, wrong-frame or foreign
// transactions cannot replace the last valid bundle. A reader retaining
// latest() owns the original data even while later frames are published.
class NativeFieldScenePublication {
    mutable std::mutex mutex_;
    std::optional<NativeFieldSceneStage> pending_;
    uint64_t lastAttempt_{},invalidatedThrough_{},pauseScopeEpoch_{};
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
        if(id>invalidatedThrough_){invalidatedThrough_=id;++pauseScopeEpoch_;}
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
    using PauseClock=std::chrono::steady_clock;
    class PausePanelLease {
        friend class NativeFieldScenePublication;
        const NativeFieldScenePublication* owner_{};
        std::shared_ptr<const NativeFieldScenePublished> publication_;
        uint64_t epoch_{};
        PausePanelLease(const NativeFieldScenePublication* owner,std::shared_ptr<const NativeFieldScenePublished> p,uint64_t epoch)noexcept:owner_(owner),publication_(std::move(p)),epoch_(epoch){}
    public:
        PausePanelLease()=default;
        const auto& publication()const noexcept{return publication_;}
        explicit operator bool()const noexcept{return owner_&&publication_&&epoch_;}
    };
    struct PausePanelLeaseAdmission {
        bool accepted{},rootCurrent{},queued{};uint64_t currentFrame{};
        bool permitsActualFrame(const PausePanelLease& lease,uint64_t actualFrame,uint64_t lastPresented)const noexcept{
            return accepted&&rootCurrent&&lease&&actualFrame==lease.publication()->frameId&&actualFrame>=lastPresented&&actualFrame<=currentFrame;
        }
    };
    static bool pausePanelFresh(const std::shared_ptr<const NativeFieldScenePublished>& p,PauseClock::time_point now)noexcept{
        return p&&p->pausePrimaryOwner==0x3b4c20u&&!(p->pauseLoadingStamp&1u)&&p->pauseSimple&&p->pauseSimple->branch!=1&&now>=p->publishedAt&&now-p->publishedAt<=std::chrono::milliseconds(250);
    }
    PausePanelLease acquirePausePanel(PauseClock::time_point now=PauseClock::now())const noexcept{
        try{std::lock_guard lock(mutex_);if(!pauseScopeEpoch_||!pausePanelFresh(latest_,now)||latest_->frameId<=invalidatedThrough_)return {};
            return PausePanelLease(this,latest_,pauseScopeEpoch_);
        }catch(...){return {};}
    }
    PausePanelLeaseAdmission admitPausePanel(const PausePanelLease& lease,PauseClock::time_point now=PauseClock::now())const noexcept{
        try{std::lock_guard lock(mutex_);
            if(!lease||lease.owner_!=this||lease.epoch_!=pauseScopeEpoch_||!pausePanelFresh(lease.publication_,now)||!pausePanelFresh(latest_,now)||
               lease.publication_->frameId<=invalidatedThrough_||latest_->frameId<lease.publication_->frameId||
               latest_->pauseSimple->generation<lease.publication_->pauseSimple->generation)return {};
            // Root must be exact for actual UI draw; keep a pending exact
            // candidate across a different current root only to poll it.
            return {true,latest_->pauseSimple->root==lease.publication_->pauseSimple->root,latest_!=lease.publication_,latest_->frameId};
        }catch(...){return {};}
    }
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
            if(pending_)++pauseScopeEpoch_; // superseded uncommitted transaction has no continuity proof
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
                if(!latest_||!nativePausePanelScope(*latest_,*frame))++pauseScopeEpoch_;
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

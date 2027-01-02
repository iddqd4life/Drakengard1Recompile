#pragma once

#include "gs_gpu_context.h"
#include "native_model_feed.h"
#include "native_model_renderer.h"
#include "native_actor_scene_bridge.h"
#include "native_actor_scene_renderer.h"
#include "native_actor_impostor_renderer.h"
#include "native_field_scene_capture.h"
#include "native_field_scene_snapshot.h"
#include "native_experimental_snapshot_receipt.h"
#include "native_gs_experimental_gate.h"
#include "native_field_scene_publication.h"
#include "native_field_env_baseline.h"
#include "native_prepared_receipt_trace.h"
#include "native_scene_mode.h"
#include <chrono>
#include "native_sky_snapshot.h"
#include "native_sky_renderer.h"
#include "native_field_gradient_renderer.h"
#include "native_field_blur_renderer.h"
#include "native_field_blur_snapshot.h"
#include "native_terrain_scene_renderer.h"
#include "native_terrain_domain_producer.h"
#include "native_terrain_range10.h"
#include "native_field_phase_profile.h"
#include "native_hud_scene_renderer.h"
#include "native_hud_enemy_bar_renderer.h"
#include "native_particle_line_renderer.h"
#include "native_sp_particle_renderer.h"
#include "native_hud_ot_sorted_view.h"
#include <fstream>

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace drakengard {
namespace native_model_pass_detail {

#if defined(_WIN32)
#define DRAKENGARD_NATIVE_PASS_GL_CALL __stdcall
#else
#define DRAKENGARD_NATIVE_PASS_GL_CALL
#endif

using Enum = uint32_t;
using UInt = uint32_t;
using Int = int32_t;
using Size = int32_t;
using GenTextures = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Size, UInt*);
using BindTexture = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum, UInt);
using TexParameteri = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum, Enum, Int);
using TexImage2D = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum, Int, Int, Size, Size, Int,
                                                          Enum, Enum, const void*);
using DeleteTextures = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Size, const UInt*);
using GenFramebuffers = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Size, UInt*);
using BindFramebuffer = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum, UInt);
using FramebufferTexture2D = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum, Enum, Enum, UInt, Int);
using CheckFramebufferStatus = Enum (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum);
using DeleteFramebuffers = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Size, const UInt*);
using GenRenderbuffers = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Size, UInt*);
using BindRenderbuffer = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum, UInt);
using RenderbufferStorage = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum, Enum, Size, Size);
using FramebufferRenderbuffer = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum, Enum, Enum, UInt);
using DeleteRenderbuffers = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Size, const UInt*);
using GetIntegerv = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum, Int*);
using ReadPixels = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Int, Int, Size, Size, Enum, Enum, void*);
using PixelStorei = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum, Int);
using BindBuffer = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum, UInt);
using ClearBufferfv = void (DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum, Int, const float*);

template<class Function>
Function load(const char* name) {
    auto function = reinterpret_cast<Function>(gpuProc(name));
    if (!function) throw std::runtime_error(std::string("OpenGL function unavailable: ") + name);
    return function;
}

struct Gl {
    GenTextures genTextures = load<GenTextures>("glGenTextures");
    BindTexture bindTexture = load<BindTexture>("glBindTexture");
    TexParameteri texParameteri = load<TexParameteri>("glTexParameteri");
    TexImage2D texImage2D = load<TexImage2D>("glTexImage2D");
    DeleteTextures deleteTextures = load<DeleteTextures>("glDeleteTextures");
    GenFramebuffers genFramebuffers = load<GenFramebuffers>("glGenFramebuffers");
    BindFramebuffer bindFramebuffer = load<BindFramebuffer>("glBindFramebuffer");
    FramebufferTexture2D framebufferTexture2D = load<FramebufferTexture2D>("glFramebufferTexture2D");
    CheckFramebufferStatus checkFramebufferStatus =
        load<CheckFramebufferStatus>("glCheckFramebufferStatus");
    DeleteFramebuffers deleteFramebuffers = load<DeleteFramebuffers>("glDeleteFramebuffers");
    GenRenderbuffers genRenderbuffers = load<GenRenderbuffers>("glGenRenderbuffers");
    BindRenderbuffer bindRenderbuffer = load<BindRenderbuffer>("glBindRenderbuffer");
    RenderbufferStorage renderbufferStorage = load<RenderbufferStorage>("glRenderbufferStorage");
    FramebufferRenderbuffer framebufferRenderbuffer =
        load<FramebufferRenderbuffer>("glFramebufferRenderbuffer");
    DeleteRenderbuffers deleteRenderbuffers = load<DeleteRenderbuffers>("glDeleteRenderbuffers");
    GetIntegerv getIntegerv = load<GetIntegerv>("glGetIntegerv");
    ClearBufferfv clearBufferfv = load<ClearBufferfv>("glClearBufferfv");
    ReadPixels readPixels = load<ReadPixels>("glReadPixels");
    PixelStorei pixelStorei = load<PixelStorei>("glPixelStorei");
    BindBuffer bindBuffer = load<BindBuffer>("glBindBuffer");
};

inline const Gl& glApi() {
    static const Gl api;
    return api;
}
// Load these additional state functions only for the exact typed host plan.
struct NativeFieldBaselineGl {
    using GetBooleanv=void(DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum,uint8_t*);using GetDoublev=void(DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum,double*);using IsEnabled=uint8_t(DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum);
    using Toggle=void(DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum);using Viewport=void(DRAKENGARD_NATIVE_PASS_GL_CALL*)(Int,Int,Size,Size);using DepthRange=void(DRAKENGARD_NATIVE_PASS_GL_CALL*)(double,double);using ColorMask=void(DRAKENGARD_NATIVE_PASS_GL_CALL*)(uint8_t,uint8_t,uint8_t,uint8_t);using DepthMask=void(DRAKENGARD_NATIVE_PASS_GL_CALL*)(uint8_t);using DepthFunc=void(DRAKENGARD_NATIVE_PASS_GL_CALL*)(Enum);
    GetIntegerv getIntegerv=load<GetIntegerv>("glGetIntegerv");GetBooleanv getBooleanv=load<GetBooleanv>("glGetBooleanv");GetDoublev getDoublev=load<GetDoublev>("glGetDoublev");IsEnabled isEnabled=load<IsEnabled>("glIsEnabled");Toggle enable=load<Toggle>("glEnable"),disable=load<Toggle>("glDisable");Viewport viewport=load<Viewport>("glViewport");DepthRange depthRange=load<DepthRange>("glDepthRange");ColorMask colorMask=load<ColorMask>("glColorMask");DepthMask depthMask=load<DepthMask>("glDepthMask");DepthFunc depthFunc=load<DepthFunc>("glDepthFunc");
};
inline const NativeFieldBaselineGl& nativeFieldBaselineGl(){static const NativeFieldBaselineGl api;return api;}


constexpr Enum kTexture2D = 0x0de1;
constexpr Enum kRgba8 = 0x8058;
constexpr Enum kRgba = 0x1908;
constexpr Enum kUnsignedByte = 0x1401;
constexpr Enum kTextureMinFilter = 0x2801;
constexpr Enum kTextureMagFilter = 0x2800;
constexpr Enum kNearest = 0x2600;
constexpr Enum kFramebuffer = 0x8d40;
constexpr Enum kColorAttachment0 = 0x8ce0;
constexpr Enum kDepthAttachment = 0x8d00;
constexpr Enum kRenderbuffer = 0x8d41;
constexpr Enum kDepthComponent24 = 0x81a6;
constexpr Enum kFramebufferComplete = 0x8cd5;
constexpr Enum kDrawFramebufferBinding = 0x8ca6;
constexpr Enum kReadFramebufferBinding = 0x8caa;
constexpr Enum kTextureBinding2D = 0x8069;
constexpr Enum kRenderbufferBinding = 0x8ca7;
constexpr Enum kColor = 0x1800;
constexpr Enum kDepth = 0x1801;
// Diagnostic viewport verified only for Chapter 2 Verse 1 PAL captures.
constexpr Size kTargetWidth = 640, kTargetHeight = 480;

struct GlState {
    const Gl& gl;
    Int drawFramebuffer{}, readFramebuffer{}, texture{}, renderbuffer{};

    GlState() : gl(glApi()) {
        gl.getIntegerv(kDrawFramebufferBinding, &drawFramebuffer);
        gl.getIntegerv(kReadFramebufferBinding, &readFramebuffer);
        gl.getIntegerv(kTextureBinding2D, &texture);
        gl.getIntegerv(kRenderbufferBinding, &renderbuffer);
    }

    ~GlState() {
        gl.bindFramebuffer(0x8ca9, static_cast<UInt>(drawFramebuffer));
        gl.bindFramebuffer(0x8ca8, static_cast<UInt>(readFramebuffer));
        gl.bindTexture(kTexture2D, static_cast<UInt>(texture));
        gl.bindRenderbuffer(kRenderbuffer, static_cast<UInt>(renderbuffer));
    }
};

struct State {
    native_model::Renderer renderer;
    bool nativeEnvBaselineApplied{};
    NativeActorSceneRenderer sceneRenderer;
    NativeActorImpostorRenderer impostorRenderer;
    NativeTerrainSceneRenderer terrainRenderer;
    NativeTerrainDomainPlan terrainDomain59Cache;
    uint64_t range10Frame{};std::shared_ptr<const NativeFieldScenePublished> range10RenderedPublication;NativeTerrainProofFacing terrainProofFacing;
    NativeHudSceneRenderer hudRenderer;
    // The exact immutable publication remains pinned until admission is
    // resolved or superseded. No result can be transferred to another frame.
    std::shared_ptr<const NativeFieldScenePublished> pausePanelCandidate,fieldRenderedPublication;
    NativePausePanelAdmission pausePanelAdmission{NativePausePanelAdmission::Ready};
    NativeHudEnemyBarRenderer enemyBarRenderer;
    NativeParticleLineRenderer particleLineRenderer;
    NativeSpParticleRenderer spParticleRenderer;
    NativeSkyRenderer skyRenderer,sunRenderer;
    NativeFieldGradientRenderer gradientRenderer;
    native_feedback_copy::Renderer blurRenderer;
    uint64_t sceneFrame{},fieldFrame{},liveFrames{},lastLiveReportFrames{},cinematicProofFrame{},pauseSimpleProofFrame{};
    uint64_t terrainRejectedFrame{},blurRejectedFrame{},worldOtRejectedFrame{},hudOtRejectedFrame{};bool terrainAnomalySaved{};
    bool livePublicationAvailable{};uint64_t lastLivePublicationFrame{};
    std::chrono::steady_clock::time_point lastLiveReport{};
    bool diagnosticSaved{},gradientSubmitted{},gradientDiagnostic{},blurSubmitted{},blurDiagnostic{},hudOtSubmitted{}; std::shared_ptr<const NativeFieldScenePublished> traceRenderedPublication;
    std::shared_ptr<const NativeFieldScenePublished> waterTraceRenderedPublication;NativeWaterSubmitTrace waterSubmitTrace{};
    size_t actorWorldExpected{},actorOffscreen{},playerHpSolid{},playerHpGlow{},actorImpostorSprites{},actorSpecialStrips{},actorSpecialVertices{};
    UInt texture{}, framebuffer{}, depth{};
    uint64_t generation{};
    bool rendered{};
    std::array<std::shared_ptr<const std::vector<uint8_t>>, 3> meshParts;
    std::vector<uint8_t> meshBytes;
    NativeMesh mesh;
    bool meshCached{};
    bool missingMaterialsLogged{}, firstDrawLogged{};
};

inline State& state() {
    static State value;
    return value;
}

inline bool needsNativePausePanelAdmission(const NativePauseSimpleFrame* pause) noexcept {
    return pause&&pause->branch!=1; // branch 1 has options only, no panel
}
inline void discardNativePausePanelAdmission(State& pass) noexcept {
    pass.hudRenderer.discardPausePanelAdmission();
    pass.pausePanelCandidate.reset();
    pass.pausePanelAdmission=NativePausePanelAdmission::Ready;
}

inline void release(State& pass) {
    const Gl& gl = glApi();
    if (pass.depth) gl.deleteRenderbuffers(1, &pass.depth);
    if (pass.framebuffer)
        gl.deleteFramebuffers(1, &pass.framebuffer);
    if (pass.texture) gl.deleteTextures(1, &pass.texture);
    pass.renderer.shutdown();
    pass.sceneRenderer.shutdown();
    pass.impostorRenderer.shutdown();
    pass.terrainRenderer.shutdown();
    pass.hudRenderer.shutdown();
    pass.pausePanelCandidate.reset();pass.fieldRenderedPublication.reset();
    pass.pausePanelAdmission=NativePausePanelAdmission::Ready;
    pass.enemyBarRenderer.shutdown();pass.particleLineRenderer.shutdown();pass.spParticleRenderer.shutdown();
    pass.skyRenderer.shutdown();pass.sunRenderer.shutdown();
    pass.gradientRenderer.shutdown();
    pass.blurRenderer.shutdown();
    pass.sceneFrame=pass.fieldFrame=pass.liveFrames=pass.lastLiveReportFrames=pass.cinematicProofFrame=pass.pauseSimpleProofFrame=0; pass.traceRenderedPublication.reset();pass.waterTraceRenderedPublication.reset();pass.waterSubmitTrace={};
    pass.range10Frame=0;pass.range10RenderedPublication.reset();
    pass.terrainRejectedFrame=pass.blurRejectedFrame=pass.worldOtRejectedFrame=pass.hudOtRejectedFrame=0;pass.terrainAnomalySaved=false;
    pass.livePublicationAvailable=false;pass.lastLivePublicationFrame=0;
    pass.lastLiveReport={};pass.diagnosticSaved=pass.gradientSubmitted=pass.gradientDiagnostic=pass.blurSubmitted=pass.blurDiagnostic=pass.hudOtSubmitted=false;
    pass.depth = pass.framebuffer = pass.texture = 0;
    pass.generation = 0;
    pass.rendered = false;
    pass.meshParts = {};
    pass.meshBytes.clear();
    pass.mesh = {};
    pass.meshCached = false;
    pass.missingMaterialsLogged = pass.firstDrawLogged = false;
}

inline void createTarget(State& pass) {
    GlState restore;
    const Gl& gl = glApi();
    gl.genTextures(1, &pass.texture);
    gl.bindTexture(kTexture2D, pass.texture);
    gl.texParameteri(kTexture2D, kTextureMinFilter, kNearest);
    gl.texParameteri(kTexture2D, kTextureMagFilter, kNearest);
    gl.texImage2D(kTexture2D, 0, static_cast<Int>(kRgba8), kTargetWidth, kTargetHeight, 0,
                  kRgba, kUnsignedByte, nullptr);

    gl.genFramebuffers(1, &pass.framebuffer);
    gl.bindFramebuffer(kFramebuffer, pass.framebuffer);
    gl.framebufferTexture2D(kFramebuffer, kColorAttachment0, kTexture2D, pass.texture, 0);
    gl.genRenderbuffers(1, &pass.depth);
    gl.bindRenderbuffer(kRenderbuffer, pass.depth);
    gl.renderbufferStorage(kRenderbuffer, kDepthComponent24, kTargetWidth, kTargetHeight);
    gl.framebufferRenderbuffer(kFramebuffer, kDepthAttachment, kRenderbuffer, pass.depth);
    if (!pass.texture || !pass.framebuffer || !pass.depth ||
        gl.checkFramebufferStatus(kFramebuffer) != kFramebufferComplete) {
        release(pass);
        throw std::runtime_error("Could not create native model RGBA8+depth target");
    }
}

// Opt-in local screenshot of ONLY the native color attachment, not the
// old GS scene nor the diagnostic overlay composited by the presenter.
inline bool captureFieldPpm(const State& pass,const std::filesystem::path& path) {
    if(path.empty())return false;
    GlState restore;
    const Gl& gl=glApi();
    std::vector<uint8_t> rgb(size_t(kTargetWidth)*kTargetHeight*3);
    constexpr Enum packBuffer=0x88eb, packBufferBinding=0x88ed;
    constexpr std::array<Enum,4> params{0x0d05,0x0d02,0x0d03,0x0d04};
    std::array<Int,4> old{};Int oldBuffer{};
    gl.getIntegerv(packBufferBinding,&oldBuffer);gl.bindBuffer(packBuffer,0);
    for(size_t i=0;i<params.size();++i){gl.getIntegerv(params[i],&old[i]);gl.pixelStorei(params[i],i?0:1);}
    gl.bindFramebuffer(0x8ca8,pass.framebuffer);
    gl.readPixels(0,0,kTargetWidth,kTargetHeight,0x1907,kUnsignedByte,rgb.data());
    for(size_t i=0;i<params.size();++i)gl.pixelStorei(params[i],old[i]);
    gl.bindBuffer(packBuffer,static_cast<UInt>(oldBuffer));
    std::ofstream out(path,std::ios::binary);
    out<<"P6\n"<<kTargetWidth<<" "<<kTargetHeight<<"\n255\n";
    for(int y=kTargetHeight-1;y>=0;--y)out.write(reinterpret_cast<const char*>(rgb.data()+size_t(y)*kTargetWidth*3),kTargetWidth*3);
    if(out)std::cerr<<"[native-field-scene-pass] native-only screenshot written\n";
    return bool(out);
}

// The only known pre-effect HUD submissions are world-space enemy marker
// textures and the validated enemy-bar solid quads. Reject a mixed prefix
// or orphan marker rather than reordering other UI/glyph content.
inline bool nativePreBlurHudPrefix(const NativeHudSceneFrame& merged,const NativeHudSceneFrame& base,
    const NativeHudGlyphSnapshot& glyphs,const NativeHudEnemyBarSnapshot& bars,
    std::span<const NativeHudEnemyBarRun> runs,size_t& prefix) {
    std::vector<size_t> visible(glyphs.glyphs.size()+1);
    for(size_t i=0;i<glyphs.glyphs.size();++i)visible[i+1]=visible[i]+size_t(glyphs.glyphs[i].packedIndex!=-1);
    std::vector<uint8_t> marker(merged.draws.size());
    const auto isMarker=[](const NativeHudSceneSubmission& d){return d.sourceFunction==0x2a931c&&d.gameCaller==0x2b12f0;};
    for(const auto& record:bars.bars)if(record.enemyClass>=2){
        if(record.beforeHudOrdinal>=base.draws.size()||record.beforeGlyphOrdinal>=visible.size())return false;
        size_t ordinal=record.beforeHudOrdinal+visible[record.beforeGlyphOrdinal];
        if(ordinal>=merged.draws.size()||marker[ordinal])return false;
        const auto& a=base.draws[record.beforeHudOrdinal];const auto& b=merged.draws[ordinal];
        if(!isMarker(a)||!isMarker(b)||b.ordinal!=ordinal||a.archive!=b.archive||!b.archive||
           b.archive->rootIndex!=1028||a.entryIndex!=28||b.entryIndex!=28||a.contentId!=b.contentId||
           a.rect.depth!=b.rect.depth||a.rect.destination!=b.rect.destination||a.rect.source!=b.rect.source||
           a.rect.rgbaScale!=b.rect.rgbaScale||a.rect.transform!=b.rect.transform||a.alternateQuad||b.alternateQuad)return false;
        marker[ordinal]=1;
    }
    prefix=0;while(prefix<marker.size()&&marker[prefix])++prefix;
    for(size_t i=prefix;i<marker.size();++i)
        if(marker[i]||isMarker(merged.draws[i])||merged.draws[i].rect.depth!=0xffffu)return false;
    for(const auto& run:runs)if(run.beforeMergedOrdinal>prefix)return false;
    return true;
}

// The identical native-only compositor is used by the live snapshot and the
// independent offline replay tool. Always diagnostic until all passes match.
inline bool drawFieldSnapshot(State& pass,const NativeFieldSnapshot& f,NativeTerrainSceneMode terrainMode=NativeTerrainSceneMode::DualShadedFogApproxLinearRepeat,
                              const NativeSkySnapshot* sky=nullptr,const NativeSkyAsset* skyAsset=nullptr,
                              const NativeWaterAsset* waterAsset=nullptr,bool verifiedActorPlan=false,bool quiet=false,
                              const NativeFieldGradientSceneFrame* gradient=nullptr,
                              const NativeHudEnemyBarSnapshot* enemyBars=nullptr,const NativeHudSceneFrame* baseHud=nullptr,const NativeHudGlyphSnapshot* glyphSnapshot=nullptr,
                              bool requireTerrainCoverage=false,const NativeFieldBlurSnapshot* blur=nullptr,bool fastActorPlan=false,const NativeHudPlayerHealthSnapshot* playerHealth=nullptr,const NativeHudOtPlan* hudOt=nullptr,const NativeActorImpostorFrame* impostor=nullptr,const NativeParticleLineFrame* particles=nullptr,const NativeFieldBlurSceneFrame* liveFeedback=nullptr,bool cinematicActorSource=false,const NativePauseFrame* pause=nullptr,const NativeSkySunFrame* sun=nullptr,const NativePauseSimpleFrame* pauseSimple=nullptr,const NativeFieldEnvPlan* nativeEnv=nullptr) {
    NativeFieldPhaseProfile timing(f.actors?f.actors->frameId:0);
    pass.nativeEnvBaselineApplied=false;
    pass.pauseSimpleProofFrame=0;nativeGroundBloodBeginDraw();nativeLineBeginDraw();
    const auto pauseFail=[&](const char* reason){if(pauseSimple){static uint64_t count{};static const char* previous{};const bool changed=previous!=reason;previous=reason;if(++count<=16||changed||count%120==0)std::fprintf(stderr,"[native-pause-render-reject] frame=%llu branch=%u generation=%llu reason=%s actor_draws=%zu terrain_draws=%zu base_hud=%zu\n",(unsigned long long)pauseSimple->primary,pauseSimple->branch,(unsigned long long)pauseSimple->generation,reason,f.actors?f.actors->draws.size():0,f.terrain?f.terrain->draws.size():0,baseHud?baseHud->draws.size():0);}return false;};
    pass.waterSubmitTrace={};
    // A matched primary scene callback may intentionally draw zero actors.
    // Admit the actorless case only for the complete strict native scene;
    // nonempty offscreen-only and incomplete/diagnostic inputs stay rejected.
    const bool actorless=f.actors&&f.actors->draws.empty()&&verifiedActorPlan&&requireTerrainCoverage&&hudOt;
    const bool terrainless=f.terrain&&f.terrain->draws.empty()&&f.terrain->sourceEmptyConfirmed&&verifiedActorPlan&&requireTerrainCoverage&&hudOt;
    if(!f.coherent())return pauseFail("field-coherence");
    if(!actorless&&nativeActorWorldDrawCount(*f.actors)==0)return pauseFail("actor-world-empty");
    if(!terrainless&&f.terrain->draws.empty())return pauseFail("terrain-empty");
    if(gradient&&(gradient->frameId!=f.actors->frameId||!validNativeFieldGradientSceneFrame(*gradient)))return pauseFail("gradient-source");
    pass.blurSubmitted=pass.blurDiagnostic=pass.hudOtSubmitted=false;
    pass.actorImpostorSprites=0;pass.actorSpecialStrips=pass.actorSpecialVertices=0;
    const auto rejectBlur=[&](const char* reason){
        pass.fieldFrame=0;const uint64_t frameId=f.actors->frameId;
        if(pass.blurRejectedFrame!=frameId){pass.blurRejectedFrame=frameId;std::cerr<<"[native-blur-rejected] frame="<<frameId<<" detail="<<reason<<'\n';}
        return false;
    };
    const auto rejectHudOt=[&](const char* reason){
        pass.fieldFrame=0;const uint64_t frameId=f.actors->frameId;
        if(pass.hudOtRejectedFrame!=frameId){pass.hudOtRejectedFrame=frameId;std::cerr<<"[native-hud-ot-rejected] frame="<<frameId<<" detail="<<reason<<'\n';}
        return false;
    };
    if(pause&&(!hudOt||!glyphSnapshot||pause->primary!=f.actors->frameId||!pause->coherent()))return rejectHudOt("invalid current pause source");
    if(pauseSimple&&(!hudOt||!glyphSnapshot||pause||pauseSimple->primary!=f.actors->frameId||!pauseSimple->coherent()))return rejectHudOt("invalid current simple map pause source");
    if(blur&&(blur->frameId!=f.actors->frameId||!validNativeFieldBlurSnapshot(*blur)))return rejectBlur("invalid same-frame semantic blur input");
    if(liveFeedback&&(!validNativeFieldBlurSceneFrame(*liveFeedback)||liveFeedback->frameId!=f.actors->frameId||(!hudOt&&!liveFeedback->glare.empty())))return rejectBlur("invalid ordered feedback source");
    const bool activeBlur=(blur&&blur->enabled)||(liveFeedback&&!liveFeedback->glare.empty());
    std::vector<NativeHudEnemyBarQuad> barQuads;std::vector<NativeHudEnemyBarRun> barRuns;
    std::optional<NativeHudPlayerHealthPlan> playerHealthPlan;
    NativeHudOtSortedView orderedHud;
    const NativeHudSceneFrame* hudDraws=f.hud.get();
    size_t preBlurPrefix=0;
    if(hudOt){
        if(!baseHud||!glyphSnapshot||!enemyBars||!playerHealth||hudOt->frameId!=f.actors->frameId)
            return rejectHudOt("incomplete same-frame HUD OT metadata");
        // This narrow HUD executor runs after world slots. A dynamic HUD key
        // earlier than the verified late interval needs the full global
        // semantic scheduler, not relocation to this late pass.
        for(const auto& item:hudOt->items)if(item.slot<143||item.slot>163)
            return rejectHudOt("HUD OT slot outside verified late interval 143..163");
        if(!buildNativeHudOtSortedView(*hudOt,*baseHud,*glyphSnapshot,*f.hud,enemyBars,playerHealth,
            activeBlur,gradient&&gradient->enabled,orderedHud,nullptr,particles?particles->sprites.size():0))return rejectHudOt("same-frame sorted HUD order validation failed");
        hudDraws=&orderedHud.frame;
        barQuads=std::move(orderedHud.barQuads);barRuns=std::move(orderedHud.barRuns);playerHealthPlan=orderedHud.health;
    }else{
        if(enemyBars){
            if(!baseHud||!glyphSnapshot||enemyBars->frameId!=f.actors->frameId||
               !nativeHudEnemyBarRuns(*enemyBars,*baseHud,*glyphSnapshot,barQuads,barRuns))return false;
            size_t visible=0;for(const auto& g:glyphSnapshot->glyphs)if(g.packedIndex!=-1)++visible;
            if(f.hud->draws.size()!=baseHud->draws.size()+visible||(!barRuns.empty()&&barRuns.back().beforeMergedOrdinal>f.hud->draws.size()))return false;
        }
        if(playerHealth&&(!baseHud||!glyphSnapshot||!buildNativeHudPlayerHealthPlan(*playerHealth,*baseHud,*glyphSnapshot,*f.hud,playerHealthPlan)))return false;
        if(activeBlur&&(!enemyBars||!baseHud||!glyphSnapshot||!nativePreBlurHudPrefix(*f.hud,*baseHud,*glyphSnapshot,*enemyBars,barRuns,preBlurPrefix)))
            return rejectBlur("pre-effect enemy marker/bar order incomplete or unverified");
        if(activeBlur&&playerHealthPlan&&playerHealthPlan->beforeMergedOrdinal<preBlurPrefix)return rejectBlur("player health unexpectedly precedes blur");
    }
    // Graphics-owner, pre-frame gate. No FBO allocation, clear, target
    // binding, or draw may occur until all panel/compass source evidence
    // was checked by the GPU. Pending is not a rejected source or a frame.
    if(needsNativePausePanelAdmission(pauseSimple)){
        std::string admissionError;
        pass.pausePanelAdmission=pass.hudRenderer.admitPausePanels(pauseSimple->draws,&admissionError);
        if(pass.pausePanelAdmission!=NativePausePanelAdmission::Ready){
            pass.fieldFrame=0;
            static uint64_t pendingCount{},rejectedCount{};
            const bool pending=pass.pausePanelAdmission==NativePausePanelAdmission::Pending;
            auto& count=pending?pendingCount:rejectedCount;
            if(++count<=16||count%120==0)std::fprintf(stderr,
                "[native-pause-panel-admission] frame=%llu branch=%u generation=%llu status=%s detail=%s\n",
                (unsigned long long)pauseSimple->primary,pauseSimple->branch,
                (unsigned long long)pauseSimple->generation,pending?"pending":"rejected",admissionError.c_str());
            return false;
        }
    }else discardNativePausePanelAdmission(pass);

    if(!pass.texture)createTarget(pass);
    GlState restore;const auto& gl=glApi();gl.bindFramebuffer(kFramebuffer,pass.framebuffer);
    const auto& viewport=f.terrain->viewport;if(nativeEnv&&!nativeFieldEnvPlanMatchesHost(*nativeEnv,f.terrain->frameId,viewport.x,viewport.y,viewport.width,viewport.height,f.clearRgba))return pauseFail("typed-env-host-mismatch");
    std::optional<NativeFieldEnvBaselineScope<NativeFieldBaselineGl>> baseline;
    // Initial admitted field only, never cinematic/simple-map/pause. All
    // actual native source material passes set their own ABE/TEST/sampler.
    if(nativeEnv&&!pause&&!pauseSimple&&!cinematicActorSource&&nativeFieldEnvNoLegacyStateConsumers()){
        baseline.emplace(nativeFieldBaselineGl(),*nativeEnv);pass.nativeEnvBaselineApplied=true;
    }
    // Real authored clear and depth semantics are consumed by host GL. Source
    // viewport/origin exactly matches the existing immutable geometry transform.
    const auto& rgba=nativeEnv?nativeEnv->clearRgba:f.clearRgba;
    const float color[4]{rgba[0]/255.f,rgba[1]/255.f,rgba[2]/255.f,rgba[3]/255.f};
    const float depth[1]{nativeEnv?nativeEnv->depthClear:1.f};
    gl.clearBufferfv(kColor,0,color);gl.clearBufferfv(kDepth,0,depth);
    if(sky || skyAsset){
        if(!sky||!skyAsset||sky->frameId!=f.actors->frameId)return pauseFail("sky-source");
        NativeSkyProjection projected;const auto& v=f.terrain->viewport;
        if(!projectNativeSky(sky->input,{v.x,v.y},projected))return pauseFail("sky-project-invalid");
        if(projected.quads.empty()){
            // Tactical map camera can legitimately clip all original sky quads.
            // Do not admit zero on an absent/malformed source or stale pause.
            if(!pauseSimple||pauseSimple->primary!=sky->frameId||!pauseSimple->coherent()||!nativeSkyTextureLayout(*skyAsset)||!nativeSkyProjectionEmptyComplete(projected))return pauseFail("sky-project-empty");
            static uint64_t n{};if(++n<=16||n%120==0)std::fprintf(stderr,"[native-pause-sky-source-empty] frame=%llu branch=%u points=%u,%u clipped=%u,%u source_complete=1 native_draws=0\n",(unsigned long long)sky->frameId,pauseSimple->branch,projected.pointsValid,projected.pointsInvalid,projected.rejectedInvalid,projected.rejectedClip);
        }else{
            std::string error;const auto result=pass.skyRenderer.draw(projected,*skyAsset,pass.framebuffer,kTargetWidth,kTargetHeight,v.width,v.height,&error);
            if(!quiet)std::cerr<<"[native-sky-pass] frame="<<sky->frameId<<" quads="<<result.quads<<" failed="<<result.failed<<" detail="<<error<<'\n';
            if(!result.submitted||result.failed){if(pauseSimple)std::fprintf(stderr,"[native-pause-sky-draw-reject] frame=%llu detail=%s\n",(unsigned long long)sky->frameId,error.c_str());return pauseFail("sky-draw");}
        }
    }
    if(sun){
        if(sun->frameId!=f.actors->frameId)return pauseFail("sun-source");const auto& v=f.terrain->viewport;std::string error;
        const auto result=pass.sunRenderer.drawSun(*sun,{v.x,v.y},pass.framebuffer,kTargetWidth,kTargetHeight,v.width,v.height,&error);
        if(!result.submitted||result.failed||result.quads!=2)return pauseFail("sun-draw");
        static uint64_t count{};if(++count<=8||count%120==0)std::fprintf(stderr,"[native-sky-sun-pass] frame=%llu quads=2 id=%016llx\n",(unsigned long long)sun->frameId,(unsigned long long)nativeSunContent);
    }
    std::string te,ae,he;
    if(waterAsset&&f.terrain->waterAnimation){std::string error;if(!pass.terrainRenderer.setWaterSource(waterAsset->zim,&error))std::cerr<<"[native-water-pass] original source rejected: "<<error<<'\n';}
    const auto& v=f.terrain->viewport;
    NativeTerrainSceneDrawResult tr{};NativeActorSceneDrawResult ar{};
    struct WorldCoveragePart {uint32_t slot{};size_t drawn{},expected{},failed{},unsupported{},offscreen{};std::string error;};
    std::array<WorldCoveragePart,5> worldCoverageParts{};size_t worldCoverageCount{};
    const auto reportWorldCoverage=[&](const char* reason){
        static unsigned samples{};const auto expectedOffscreen=f.actors->draws.size()-nativeActorWorldDrawCount(*f.actors);
        const std::array<size_t,8> counts{ar.offscreen,expectedOffscreen,ar.failed,ar.drawn,ar.expected,tr.failed,tr.unsupported,ar.unsupported};
        static std::array<size_t,8> previous{};static std::string prevActor,prevTerrain;
        const bool changed=counts!=previous||ae!=prevActor||te!=prevTerrain;previous=counts;prevActor=ae;prevTerrain=te;
        if(++samples>24&&!changed&&samples%120)return;
        std::fprintf(stderr,"[native-world-coverage-reject] reason=%s actor_frame=%llu terrain_frame=%llu impostor_frame=%llu actor_draws=%zu world=%zu offscreen=%zu/%zu actor_ops=%zu/%zu actor_failed=%zu actor_unsupported=%zu terrain_drawn=%zu terrain_failed=%zu terrain_unsupported=%zu terrain_material=%zu terrain_dual=%zu terrain_water=%zu actor_error=%s terrain_error=%s\n",reason,(unsigned long long)f.actors->frameId,(unsigned long long)f.terrain->frameId,(unsigned long long)(impostor?impostor->frameId:0),f.actors->draws.size(),nativeActorWorldDrawCount(*f.actors),ar.offscreen,expectedOffscreen,ar.drawn,ar.expected,ar.failed,ar.unsupported,tr.drawn,tr.failed,tr.unsupported,tr.materialUnsupported,tr.dualUnsupported,tr.waterUnsupported,ae.c_str(),te.c_str());
        for(size_t i=0;i<worldCoverageCount;++i){const auto& c=worldCoverageParts[i];std::fprintf(stderr,"[native-world-coverage-part] frame=%llu slot=%u drawn=%zu expected=%zu failed=%zu unsupported=%zu offscreen=%zu error=%s\n",(unsigned long long)f.actors->frameId,c.slot,c.drawn,c.expected,c.failed,c.unsupported,c.offscreen,c.error.c_str());}
    };
    bool actorVisibility=false;
    if(cinematicActorSource&&terrainless&&!f.actors->draws.empty()&&nativeActorCinematicVisibilityEnabled()){
        static uint64_t previous{};static unsigned seen{},reported{};
        if(previous!=f.actors->frameId){previous=f.actors->frameId;++seen;if(reported<24&&(seen<=12||seen%12==0)){++reported;actorVisibility=true;logNativeActorCinematicVisibility(*f.actors,{v.x,v.y},{v.width,v.height});}}
    }
    static const bool extendedDepth16=[](){const auto* q=std::getenv("DRAKENGARD_NATIVE_CINEMATIC_DEPTH16");return q&&q[0]=='1'&&q[1]=='\0';}();
    const bool cinematicExtendedDepth16=extendedDepth16&&cinematicActorSource&&terrainless;
    timing.prepared();
    const auto actorPhase=[&](NativeActorSceneRenderer::PassPhase phase,std::string* err){
        NativeFieldPhaseProfile::Scope measure(timing,NativeFieldPhaseProfile::ActorMain);
        return pass.sceneRenderer.drawVerifiedPassPlan(*f.actors,pass.framebuffer,pass.texture,kTargetWidth,kTargetHeight,{v.x,v.y},{v.width,v.height},phase,{},err,fastActorPlan,fastActorPlan,fastActorPlan,actorVisibility,cinematicExtendedDepth16);
    };
    static const bool worldOt=[](){const char* q=std::getenv("DRAKENGARD_NATIVE_WORLD_OT");return q&&q[0]=='1'&&q[1]=='\0';}();
    const auto rejectImpostor=[&](const std::string& reason){
        pass.fieldFrame=0;pass.worldOtRejectedFrame=f.actors->frameId;
        std::cerr<<"[native-impostor-rejected] frame="<<f.actors->frameId<<" detail="<<reason<<'\n';return false;
    };
    if(impostor&&(!worldOt||!verifiedActorPlan||impostor->frameId!=f.actors->frameId||impostor->actors.get()!=f.actors.get()||
       !nativeActorImpostorGroupsValid(*impostor)))return rejectImpostor("source/consumer not in verified world OT and same publication");
    // Proven original scene slot subset only: other runtime overrides must
    // enter the complete semantic scheduler, not get silently flattened.
    if(worldOt){
        if(!verifiedActorPlan){pass.fieldFrame=0;std::cerr<<"[native-world-ot-rejected] fast verified actor plan required\n";return false;}
        for(const auto& actor:f.actors->draws){if(nativeActorIsOffscreen(actor))continue;const auto& slots=actor.passInputs;
            if(!slots.hasSlots||slots.primarySlot!=8||slots.secondarySlot!=14){pass.fieldFrame=0;
                if(pass.worldOtRejectedFrame!=f.actors->frameId){pass.worldOtRejectedFrame=f.actors->frameId;std::cerr<<"[native-world-ot-rejected] frame="<<f.actors->frameId<<" caller="<<actor.sourceCaller<<" slots="<<slots.primarySlot<<','<<slots.secondarySlot<<" known="<<slots.hasSlots<<'\n';}return false;}}
        // Source-owned first terrain domain. Other source scopes keep the existing
        // native renderer; admitted scope has one producer and no duplicate draw.
        static const bool domain59=[](){const char* q=std::getenv("DRAKENGARD_NATIVE_TERRAIN_DOMAIN_59");return q&&q[0]=='1'&&q[1]=='\0';}();
        std::optional<NativeTerrainDomainProducer> domain;
        if(domain59&&!terrainless&&(nativeTerrainFacingDynamicEnabled()?nativeTerrainDynamicDomainMatches(*f.terrain):nativeTerrainDomainMatches(*f.terrain))){
            NativeFieldPhaseProfile::Scope measure(timing,NativeFieldPhaseProfile::TerrainPlan);
            auto& cache=pass.terrainDomain59Cache;
            const auto waterBytes=waterAsset?std::span<const uint8_t>(waterAsset->zim):std::span<const uint8_t>{};if((!waterAsset&&(!nativeTerrainFacingDynamicEnabled()||f.terrain->waterDraws))||(!rebindNativeTerrainDomainPlan(cache,f.terrain,waterBytes)&&!buildNativeTerrainDomainPlan(f.terrain,waterBytes,cache))){std::fprintf(stderr,"[native-terrain-domain59-reject] frame=%llu source preflight failed\n",(unsigned long long)f.terrain->frameId);return false;}
            domain.emplace(cache);
        }
        const auto terrainSlot=[&](uint32_t slot){if(terrainless)return;NativeFieldPhaseProfile::Scope measure(timing,NativeFieldPhaseProfile::TerrainDraw);std::string error;NativeTerrainSceneDrawResult r{};
            const auto render=[&](const NativeTerrainSceneFrame& frame,uint32_t sourceSlot)->const NativeTerrainSceneDrawResult&{r=pass.terrainRenderer.drawSlot(frame,sourceSlot,pass.framebuffer,kTargetWidth,kTargetHeight,terrainMode,&error);return r;};
            if(domain){if(!domain->submit(slot,render)&&error.empty())error="source-owned slot submission incomplete";}else render(*f.terrain,slot);
            if(worldCoverageCount<worldCoverageParts.size())worldCoverageParts[worldCoverageCount++]={slot,r.drawn,0,r.failed,r.unsupported,0,error};
            tr.drawn+=r.drawn;tr.diagnostic+=r.diagnostic;tr.unsupported+=r.unsupported;tr.dualUnsupported+=r.dualUnsupported;tr.materialUnsupported+=r.materialUnsupported;tr.failed+=r.failed;
            tr.rgbOnlyBlendDrawn+=r.rgbOnlyBlendDrawn;tr.baseAlphaDiagnostic+=r.baseAlphaDiagnostic;tr.dualDrawn+=r.dualDrawn;tr.dualPrimarySplitDiagnostic+=r.dualPrimarySplitDiagnostic;tr.dualSecondaryBatches+=r.dualSecondaryBatches;
            tr.facingTested+=r.facingTested;tr.facingCulled+=r.facingCulled;tr.facingFullyCulled+=r.facingFullyCulled;tr.nativeClipDrawn+=r.nativeClipDrawn;tr.waterDrawn+=r.waterDrawn;tr.waterUnsupported+=r.waterUnsupported;if(gsWaterReadyTraceEnabled())tr.waterReadyTrace.merge(r.waterReadyTrace);if(te.empty())te=error;};
        const auto actors=[&](NativeActorSceneRenderer::PassPhase phase){std::string error;const auto r=actorPhase(phase,&error);
            if(worldCoverageCount<worldCoverageParts.size())worldCoverageParts[worldCoverageCount++]={phase==NativeActorSceneRenderer::PassPhase::Base?8u:14u,r.drawn,r.expected,r.failed,r.unsupported,r.offscreen,error};
            ar.drawn+=r.drawn;ar.diagnostic+=r.diagnostic;ar.specialStrips+=r.specialStrips;ar.specialVertices+=r.specialVertices;ar.unsupported+=r.unsupported;ar.failed+=r.failed;ar.expected+=r.expected;ar.offscreen=std::max(ar.offscreen,r.offscreen);ar.depthDiagnostic|=r.depthDiagnostic;if(ae.empty())ae=error;};
        terrainSlot(3);terrainSlot(5);actors(NativeActorSceneRenderer::PassPhase::Base);terrainSlot(10);actors(NativeActorSceneRenderer::PassPhase::Deferred);
        if(domain){if(!domain->complete()){reportWorldCoverage("source-domain59");std::fprintf(stderr,"[native-terrain-domain59-reject] frame=%llu incomplete native source slots\n",(unsigned long long)f.terrain->frameId);return false;}if(nativeTerrainRange10DirectEnabled())pass.range10Frame=f.terrain->frameId;if(nativeTerrainFacingDynamicEnabled()){if(nativeTerrainDynamicProofEnabled())pass.terrainProofFacing={f.terrain->frameId,tr.drawn,pass.terrainDomain59Cache.groups[0].size(),pass.terrainDomain59Cache.groups[1].size(),pass.terrainDomain59Cache.groups[2].size(),pass.terrainDomain59Cache.waterDraws,tr.facingTested,tr.facingCulled,tr.facingFullyCulled};static unsigned n{};if(++n<=16||n%120==0)std::fprintf(stderr,"[native-terrain-facing-native] frame=%llu draws=%zu slots=%zu,%zu,%zu water=%zu tested=%zu culled=%zu fully_culled=%zu\n",(unsigned long long)f.terrain->frameId,tr.drawn,pass.terrainDomain59Cache.groups[0].size(),pass.terrainDomain59Cache.groups[1].size(),pass.terrainDomain59Cache.groups[2].size(),pass.terrainDomain59Cache.waterDraws,tr.facingTested,tr.facingCulled,tr.facingFullyCulled);}static unsigned n{};if(++n<=8||n%120==0)std::fprintf(stderr,"[native-terrain-domain59-native] frame=%llu draws=%zu slots=%zu,%zu,%zu water=%zu legacy_transport=retained\n",(unsigned long long)f.terrain->frameId,tr.drawn,pass.terrainDomain59Cache.groups[0].size(),pass.terrainDomain59Cache.groups[1].size(),pass.terrainDomain59Cache.groups[2].size(),pass.terrainDomain59Cache.waterDraws); }
        if(impostor){
            NativeFieldPhaseProfile::Scope measure(timing,NativeFieldPhaseProfile::ActorFbo);
            std::string err;
            if(ar.offscreen!=f.actors->draws.size()-nativeActorWorldDrawCount(*f.actors)||ar.failed||ar.drawn!=ar.expected||tr.failed||tr.unsupported){reportWorldCoverage("impostor");return rejectImpostor("world/source coverage incomplete");}
            // OT slots16+2*i /17+2*i alias the same original 128x128 source.
            // Complete each consumer slot before reusing the native FBO.
            for(size_t n=0;n<impostor->groups.size();++n){
                if(!impostor->groups[n].spriteCount)continue; // exact early-return or unchanged source-only odd OT terminal; no main consumer
                auto source=nativeActorImpostorGroupFrame(*impostor,n);if(!source)return rejectImpostor("invalid impostor source group");
                if(!pass.impostorRenderer.renderSource(*source,source->fogPacked,&err)||
                   !pass.impostorRenderer.renderConsumers(*source,source->sourceSecondarySlot,pass.framebuffer,kTargetWidth,kTargetHeight,&err))return rejectImpostor(err);
                if(!quiet)std::cerr<<"[native-impostor-render] frame="<<source->frameId<<" source_slot="<<source->sourcePrimarySlot<<" consumer_slot="<<source->sourceSecondarySlot<<" sprites="<<source->sprites.size()<<'\n';
            }
            pass.actorImpostorSprites=impostor->sprites.size();ar.offscreen=0;
        }
        if(!quiet)std::cerr<<"[native-world-ot] frame="<<f.actors->frameId<<" slots=0,3,5,8,10,14 terrain="<<tr.drawn<<" actor_ops="<<ar.drawn<<" offscreen_unrendered="<<ar.offscreen<<'\n';
    }else{
        if(!terrainless)tr=pass.terrainRenderer.draw(*f.terrain,pass.framebuffer,kTargetWidth,kTargetHeight,terrainMode,&te);
        ar=verifiedActorPlan?actorPhase(NativeActorSceneRenderer::PassPhase::All,&ae):
            pass.sceneRenderer.draw(*f.actors,pass.framebuffer,kTargetWidth,kTargetHeight,{v.x,v.y},{v.width,v.height},&ae,native_model::DepthMode::Shared16Diagnostic);
    }
    // Source-authored line groups are drawn only on their verified ordering
    // interval. Unmapped slots and textured emitters remain explicit diagnostics.
    auto drawParticleLine=[&](const NativeParticleLines& q){
        std::string err;if(!pass.particleLineRenderer.draw(q,pass.framebuffer,pass.texture,kTargetWidth,kTargetHeight,err))
            std::fprintf(stderr,"[native-particle-draw-rejected] frame=%llu slot=%u error=%s\n",(unsigned long long)f.actors->frameId,q.slot,err.c_str());
        else {nativeLineRememberDraw(f.actors->frameId,q);static unsigned samples{};if(samples<8||samples%60==0)std::fprintf(stderr,"[native-particle-line-draw] frame=%llu slot=%u points=%u source_accepted=%u\n",(unsigned long long)f.actors->frameId,q.slot,q.sourceCount,q.acceptedCount);++samples;}
    };
    auto drawParticleQueue=[&](const NativeParticleQueueDraw& q){
        NativeFieldPhaseProfile::Scope measure(timing,NativeFieldPhaseProfile::Particles);
        if(q.ground){if(q.ordinal>=particles->ground.size())return;const auto& g=particles->ground[q.ordinal];std::string err;size_t drawn=0;for(const auto& b:g.quads){if(!pass.spParticleRenderer.draw(b,pass.framebuffer,pass.texture,kTargetWidth,kTargetHeight,err)){std::fprintf(stderr,"[native-ground-blood-draw-rejected] frame=%llu slot=%u error=%s\n",(unsigned long long)f.actors->frameId,q.slot,err.c_str());return;}++drawn;}static unsigned samples{};if(nativeGroundBloodProofEnabled()||samples<64||samples%60==0)std::fprintf(stderr,"[native-ground-blood-draw] frame=%llu slot=%u queue=%x ordinal=%u quads=%zu drawn=%zu digest=%llx\n",(unsigned long long)f.actors->frameId,q.slot,g.queue,g.queueOrdinal,g.quads.size(),drawn,(unsigned long long)nativeGroundBloodGroupDigest(g));++samples;nativeGroundBloodRememberDraw(f.actors->frameId,g);return;}

        if(!q.oriented){if(q.ordinal<particles->lines.size())drawParticleLine(particles->lines[q.ordinal]);return;}
        if(q.ordinal>=particles->billboards.size())return;const auto& b=particles->billboards[q.ordinal];std::string err;
        if(!pass.spParticleRenderer.draw(b,pass.framebuffer,pass.texture,kTargetWidth,kTargetHeight,err))
            std::fprintf(stderr,"[native-particle-billboard-rejected] frame=%llu slot=%u error=%s\n",(unsigned long long)f.actors->frameId,q.slot,err.c_str());
        else {nativeBillboardRememberDraw(f.actors->frameId,b);if(b.hit.serial){static unsigned reports=0;if(reports<256){++reports;std::fprintf(stderr,"[native-hit-billboard-render] frame=%llu id=%x part=%u object=%x serial=%llu atlas=%u slot=%u source_count=%u accepted=%u drawn=%zu\n",(unsigned long long)f.actors->frameId,b.hit.id,b.hit.part,b.hit.object,(unsigned long long)b.hit.serial,b.asset->id,q.slot,b.sourceCount,b.acceptedCount,b.acceptedQuads.size());}}static unsigned samples{};if(samples<8||samples%60==0)std::fprintf(stderr,"[native-particle-billboard-draw] frame=%llu slot=%u points=%u source_accepted=%u atlas=%u\n",(unsigned long long)f.actors->frameId,q.slot,b.sourceCount,b.acceptedCount,b.asset->id);++samples;}
    };
    if(particles&&particles->frameId==f.actors->frameId&&worldOt){
        for(const auto& q:particles->queueDraws)if(q.slot>=32u&&q.slot<143u)drawParticleQueue(q);
    }
    // "drawn" counts one selected descriptor (including ordered dual layers
    // and water), not GPU submissions. Diagnostic fidelity is separate from
    // coverage; no intentionally omitted descriptor is a valid live preview.
    if(requireTerrainCoverage&&(tr.drawn!=f.terrain->draws.size()||tr.failed||tr.unsupported||
       tr.waterDrawn!=f.terrain->waterDraws)){
        pass.fieldFrame=0;
        if(pass.terrainRejectedFrame!=f.terrain->frameId){
            pass.terrainRejectedFrame=f.terrain->frameId;
            std::cerr<<"[native-terrain-anomaly] frame="<<f.terrain->frameId
                     <<" expected="<<f.terrain->draws.size()<<" drawn="<<tr.drawn<<" unsupported="<<tr.unsupported
                     <<" failed="<<tr.failed<<" dual_unsupported="<<tr.dualUnsupported
                     <<" material_unsupported="<<tr.materialUnsupported<<" expected_water="<<f.terrain->waterDraws
                     <<" water_drawn="<<tr.waterDrawn<<" water_unsupported="<<tr.waterUnsupported
                     <<" detail="<<te<<'\n';
        }
        return false;
    }
    NativeFieldPhaseProfile::Scope lateTiming(timing,NativeFieldPhaseProfile::LateInclusive);
    NativeHudSceneDrawResult hr{};NativeHudEnemyBarDrawResult br{};std::string be;
    pass.actorWorldExpected=ar.expected;pass.actorOffscreen=ar.offscreen;
    size_t hudCursor=0;bool lateHud=!activeBlur||hudOt;
    const auto hudRange=[&](size_t end){
        if(end<=hudCursor)return;
        NativeFieldPhaseProfile::Scope measure(timing,NativeFieldPhaseProfile::Hud);
        std::string error;const auto r=pass.hudRenderer.drawRange(*hudDraws,hudCursor,end-hudCursor,pass.framebuffer,kTargetWidth,kTargetHeight,640,480,&error,true,lateHud&&playerHealthPlan?&*playerHealthPlan:nullptr);
        hr.drawn+=r.drawn;hr.failed+=r.failed;hr.diagnosticDepth+=r.diagnosticDepth;hr.diagnosticGlyphLinear+=r.diagnosticGlyphLinear;hr.playerHealthSolid+=r.playerHealthSolid;hr.playerHealthGlow+=r.playerHealthGlow;hr.diagnosticPlayerGlow+=r.diagnosticPlayerGlow;if(he.empty())he=error;hudCursor=end;
    };
    const auto barRun=[&](const NativeHudEnemyBarRun& run){
        NativeFieldPhaseProfile::Scope measure(timing,NativeFieldPhaseProfile::Hud);
        const auto r=pass.enemyBarRenderer.draw(std::span<const NativeHudEnemyBarQuad>(barQuads).subspan(run.first,run.count),pass.framebuffer,kTargetWidth,kTargetHeight,true,640,480,&be);
        br.drawn+=r.drawn;br.alphaRejected+=r.alphaRejected;br.failed+=r.failed;br.diagnosticBlendRounding+=r.diagnosticBlendRounding;
        return r.complete;
    };
    const auto drawBlurEffect=[&](const NativeFieldBlurSnapshot& b,size_t preCount,bool glare){
        NativeFieldPhaseProfile::Scope measure(timing,NativeFieldPhaseProfile::Feedback);
        if(tr.failed||ar.failed||ar.drawn!=ar.expected)return rejectBlur("world draw failed before blur");
        const auto unpack=[](uint32_t x){return std::array<uint8_t,4>{uint8_t(x),uint8_t(x>>8),uint8_t(x>>16),uint8_t(x>>24)};};
        native_feedback_copy::Input input;
        input.width=b.width;input.height=b.height;input.storageWidth=kTargetWidth;input.storageHeight=kTargetHeight;
        for(size_t j=0;j<input.scissor.size();++j)input.scissor[j]=int32_t(b.scissor[j]);
        input.copyShade={128,128,128,128};
        input.firstShade=unpack(b.rgbaFirst);
        input.secondShade=unpack(b.rgbaSecond);
        input.colorOverlay=b.colorOverlay;input.level=b.level;
        input.finalPreserveMask=b.preserveMask;input.edge=native_feedback_copy::Edge::ClampActiveDiagnostic;
        std::string error;
        const auto dispatchesBefore=pass.blurRenderer.dispatches();
        if(!pass.blurRenderer.draw(pass.texture,input,&error))return rejectBlur(error.c_str());
        pass.blurSubmitted=pass.blurDiagnostic=true;
        static bool reportedColorOverlay=false;
        if(glare)std::fprintf(stderr,"[native-glare-draw] frame=%llu slot=151 first=%08x second=%08x feedback=%llu\n",(unsigned long long)b.frameId,b.rgbaFirst,b.rgbaSecond,(unsigned long long)(pass.blurRenderer.dispatches()-dispatchesBefore));
        if(!glare&&b.colorOverlay&&(nativeOverlayProofEnabled()||!quiet||!reportedColorOverlay))std::cerr<<"[native-color-overlay-pass] frame="<<b.frameId
            <<" first=0x"<<std::hex<<b.rgbaFirst<<" second=0x"<<b.rgbaSecond<<std::dec
              <<" feedback="<<(pass.blurRenderer.dispatches()-dispatchesBefore)<<" diagnostic_sampling=1 diagnostic_aliasing=1\n";
        if(!glare&&b.colorOverlay)reportedColorOverlay=true;
        if(!quiet&&!b.colorOverlay)std::cerr<<"[native-blur-pass] frame="<<b.frameId<<" enabled=1 alpha="<<unsigned(input.firstShade[3])<<","<<unsigned(input.secondShade[3])
            <<" pre_marker="<<preCount<<" pre_bar_quads="<<barQuads.size()<<" border=active_clamp_diagnostic missing_axis_taps=1,1 dispatches="<<(pass.blurRenderer.dispatches()-dispatchesBefore)<<" level="<<b.level<<"\n";
        if(!glare&&b.level==1){static unsigned level1Samples{};if(nativeCinematicProofEnabled()||level1Samples++<8||level1Samples%60==0)std::fprintf(stderr,"[native-blur-level1-draw] frame=%llu feedback=%llu\n",(unsigned long long)b.frameId,(unsigned long long)(pass.blurRenderer.dispatches()-dispatchesBefore));}
        return true;
    };
    const auto drawAllFeedback=[&](size_t preCount){
        bool primaryDrawn=!blur||!blur->enabled;
        const auto* following=liveFeedback&&liveFeedback->following?&*liveFeedback->following:nullptr;
        bool followingDrawn=!following;
        auto drawBefore=[&](uint64_t limit){
            if(!primaryDrawn&&(!liveFeedback||nativeFeedbackStart(*liveFeedback)<limit)){if(!drawBlurEffect(*blur,preCount,false))return false;primaryDrawn=true;}
            if(!followingDrawn&&nativeFeedbackStart(*following)<limit){if(!primaryDrawn)return false;NativeFieldBlurSnapshot q;if(!makeNativeFieldBlurOperationSnapshot(*following,q)||!drawBlurEffect(q,preCount,false))return false;followingDrawn=true;}
            return true;
        };
        if(liveFeedback)for(const auto& e:liveFeedback->glare){
            if(!drawBefore(e.start))return false;
            NativeFieldBlurSnapshot g;g.frameId=e.frame;g.enabled=g.colorOverlay=true;g.width=640;g.height=480;g.rgbaFirst=e.first;g.rgbaSecond=e.second;g.scissor={0,0,639,479};
            if(!drawBlurEffect(g,preCount,true))return false;
        }
        if(!drawBefore(UINT64_MAX)||!primaryDrawn||!followingDrawn)return false;
        if(following)std::fprintf(stderr,"[native-blur-ordered-pair-draw] frame=%llu slot=151 first=%08x,%08x second=%08x,%08x completed=2\n",(unsigned long long)following->frameId,blur->rgbaFirst,blur->rgbaSecond,following->input.rgbaFirst,following->input.rgbaSecond);
        return true;
    };
    const auto drawGradientEffect=[&]{
        NativeFieldPhaseProfile::Scope measure(timing,NativeFieldPhaseProfile::Feedback);
        pass.gradientSubmitted=pass.gradientDiagnostic=false;
        if(!gradient)return true;
        std::string error;const auto gr=pass.gradientRenderer.draw(*gradient,pass.framebuffer,kTargetWidth,kTargetHeight,&error);
        pass.gradientSubmitted=gr.submitted;pass.gradientDiagnostic=gr.diagnostic;
        const bool accepted=nativeFieldGradientDrawAccepted(gradient->enabled,gr);
        if(!quiet||!accepted)std::cerr<<"[native-gradient-pass] frame="<<gradient->frameId<<" enabled="<<gradient->enabled<<" quads="<<gr.quads<<" failed="<<gr.failed<<" submitted="<<gr.submitted<<" diagnostic="<<gr.diagnostic<<" detail="<<(error.empty()&&!accepted?"gradient renderer rejected draw without detail":error)<<'\n';
        return accepted;
    };
    if(hudOt){
        if(tr.failed||ar.failed||ar.drawn!=ar.expected){reportWorldCoverage("hud");return rejectHudOt("world draw failed before ordered HUD");}
        size_t nextBar=0;
        const auto advanceHud=[&](size_t end,size_t barLimit=SIZE_MAX){
            if(end<hudCursor||end>hudDraws->draws.size())return false;
            while(nextBar<barRuns.size()&&nextBar<barLimit&&barRuns[nextBar].beforeMergedOrdinal<=end){
                const auto& run=barRuns[nextBar++];
                if(run.beforeMergedOrdinal<hudCursor)return false;
                hudRange(run.beforeMergedOrdinal);if(hr.failed||!barRun(run))return false;
            }
            hudRange(end);return !hr.failed&&!br.failed;
        };
        if(particles&&particles->frameId==f.actors->frameId){
            for(const auto& item:orderedHud.particles){
                if(item.sourceOrdinal>=particles->sprites.size()||!advanceHud(item.beforeDraw,item.afterBarRuns)||nextBar!=item.afterBarRuns)
                    return rejectHudOt("source sprite particle ordering failed");
                NativeFieldPhaseProfile::Scope measure(timing,NativeFieldPhaseProfile::Particles);
                std::string err;const auto& batch=particles->sprites[item.sourceOrdinal];
                if(!pass.spParticleRenderer.draw(batch,pass.framebuffer,pass.texture,kTargetWidth,kTargetHeight,err))
                    return rejectHudOt(("native CSpEffectParticle submission failed: "+err).c_str());
                static unsigned samples{};if(samples<8||samples%60==0)std::fprintf(stderr,"[native-sp-particle-draw] frame=%llu slot=143 ordinal=%zu count=%zu\n",(unsigned long long)f.actors->frameId,item.sourceOrdinal,batch.points.size());++samples;
            }
        }
        // Same cursor indices are intentional: bar slot143 precedes
        if(particles&&particles->frameId==f.actors->frameId){
            for(const auto& q:particles->queueDraws)if(q.slot>143u&&q.slot<151u){
                size_t prefix=0;bool conflict=false;
                for(const auto& item:hudOt->items){if(item.slot==q.slot){conflict=true;break;}if(item.slot>q.slot)break;
                    if(item.event.kind==NativeHudOtKind::Sprite)++prefix;
                    else if(item.event.kind==NativeHudOtKind::Glyph&&glyphSnapshot->glyphs[item.event.ordinal].packedIndex!=-1)++prefix;
                }
                if(!conflict&&advanceHud(prefix))drawParticleQueue(q);
                else std::fprintf(stderr,"[native-particle-slot-unmapped] frame=%llu slot=%u\n",(unsigned long long)f.actors->frameId,q.slot);
            }
        }
        // Pause update precedes primary rendering in this same outer/OT
        // generation. Its slot151 effect is first within that slot.
        if(pause&&pause->strength>0.f){
            const auto prefix=nativePauseBeforeSlot(*hudOt,*glyphSnapshot,151);
            if(prefix==SIZE_MAX||!advanceHud(prefix))return rejectHudOt("pause blur order invalid");
            NativeFieldBlurSnapshot p;p.frameId=pause->primary;p.enabled=true;p.width=640;p.height=480;p.rgbaFirst=pause->blur.rgbaFirst;p.rgbaSecond=pause->blur.rgbaSecond;p.scissor={0,0,639,479};
            if(!validNativeFieldBlurSnapshot(p)||!drawBlurEffect(p,prefix,false))return rejectBlur("native pause blur failed");
        }
        // blur151, then gradient152, even when no textured draw separates them.
        if(orderedHud.blurAt){
            if(!advanceHud(*orderedHud.blurAt)||br.drawn+br.alphaRejected!=barQuads.size())
                return rejectHudOt("ordered pre-blur bar/HUD coverage failed");
            if(!drawAllFeedback(*orderedHud.blurAt))return false;
        }else if(blur&&!quiet)std::cerr<<"[native-blur-pass] frame="<<blur->frameId<<" enabled=0\n";
        if(orderedHud.gradientAt){
            if(!advanceHud(*orderedHud.gradientAt)||br.drawn+br.alphaRejected!=barQuads.size()||!drawGradientEffect())
                return rejectHudOt("ordered pre-gradient coverage or gradient failed");
        }else if(!drawGradientEffect())return rejectHudOt("disabled gradient input failed");
        if(pause){
            NativeHudSceneFrame pauseHud{pause->primary,pause->draws};size_t begin=0;
            while(begin<pauseHud.draws.size()){
                const auto slot=pause->slots[begin];size_t end=begin+1;while(end<pause->slots.size()&&pause->slots[end]==slot)++end;
                const auto prefix=nativePauseBeforeSlot(*hudOt,*glyphSnapshot,slot);
                if(prefix==SIZE_MAX||!advanceHud(prefix))return rejectHudOt("pause overlay slot order invalid");
                std::string err;const auto draw=pass.hudRenderer.drawRange(pauseHud,begin,end-begin,pass.framebuffer,kTargetWidth,kTargetHeight,640,480,&err,true);
                if(draw.failed||draw.drawn!=end-begin)return rejectHudOt(("native pause overlay draw failed: "+err).c_str());begin=end;
            }
            static unsigned pauseSamples{};if(nativePauseProofEnabled()||pauseSamples++<16||pauseSamples%60==0)std::fprintf(stderr,"[native-pause-draw] frame=%llu source_outer=%llu strength=%f tint=%u buttons=%u draws=%zu slots=151,155,156,162\n",(unsigned long long)pause->primary,(unsigned long long)pause->outer,pause->strength,pause->tintAlpha,unsigned(pause->buttons),pause->draws.size());
        }
        if(pauseSimple){
            // Every original menu group attaches slot154. Reject concurrent ordinary HUD slot154 and any later real depth reader; never use stale field depth.
            for(const auto& item:hudOt->items){if(item.slot<154u)continue;if(item.slot==154u||(pauseSimple->stageStart<pauseSimple->draws.draws.size()&&item.slot==157u))return rejectHudOt("simple pause map same-slot field collision");
                if(item.event.kind==NativeHudOtKind::Glyph){if(item.event.ordinal>=glyphSnapshot->glyphs.size()||glyphSnapshot->glyphs[item.event.ordinal].input.depth!=0xffffu)return rejectHudOt("simple pause map later glyph depth");continue;}
                if(item.event.kind!=NativeHudOtKind::Sprite||item.event.ordinal>=baseHud->draws.size())return rejectHudOt("simple pause map later non-sprite depth consumer");const auto& d=baseHud->draws[item.event.ordinal];if(d.rect.depth!=0xffffu||d.gameCaller==0x2b12f0u||nativeHudMagicPip(d)||nativeHudAerialEffectSprite(d)||d.magicCoreWidth!=NativeHudMagicNoCore||d.magicChargeWidthAfter!=NativeHudMagicNoCore)return rejectHudOt("simple pause map later sprite depth consumer");}
            if(particles&&std::any_of(particles->queueDraws.begin(),particles->queueDraws.end(),[](const auto& q){return q.slot>=154u;}))return rejectHudOt("simple pause map later particle depth consumer");
            const auto prefix=nativePauseBeforeSlot(*hudOt,*glyphSnapshot,154);if(prefix==SIZE_MAX||!advanceHud(prefix))return rejectHudOt("simple pause map slot order invalid");
            std::string err;const auto receipt=pass.hudRenderer.drawRange(pauseSimple->draws,0,pauseSimple->stageStart,pass.framebuffer,kTargetWidth,kTargetHeight,640,480,&err,false);if(!receipt.complete||receipt.failed||receipt.drawn!=pauseSimple->stageStart)return rejectHudOt(("simple pause map draw failed: "+err).c_str());size_t drawn=receipt.drawn;if(pauseSimple->stageStart<pauseSimple->draws.draws.size()){const auto stagePrefix=nativePauseBeforeSlot(*hudOt,*glyphSnapshot,157);if(stagePrefix==SIZE_MAX||!advanceHud(stagePrefix))return rejectHudOt("pause stage slot order invalid");const auto count=pauseSimple->draws.draws.size()-pauseSimple->stageStart;const auto stage=pass.hudRenderer.drawRange(pauseSimple->draws,pauseSimple->stageStart,count,pass.framebuffer,kTargetWidth,kTargetHeight,640,480,&err,false);if(!stage.complete||stage.failed||stage.drawn!=count)return rejectHudOt(("pause stage draw failed: "+err).c_str());drawn+=stage.drawn;}
            std::fprintf(stderr,"[native-pause-simple-draw] frame=%llu branch=%u selection=%u draws=%zu slot=154 native_only=1 stage_slot=%u\n",(unsigned long long)pauseSimple->primary,pauseSimple->branch,pauseSimple->selection,drawn,pauseSimple->stageStart<pauseSimple->draws.draws.size()?157u:0u);
        }
        if(!advanceHud(hudDraws->draws.size())||nextBar!=barRuns.size()||
           hr.drawn!=hudDraws->draws.size()||br.drawn+br.alphaRejected!=barQuads.size())
            return rejectHudOt("ordered late HUD/bar coverage incomplete");
        pass.hudOtSubmitted=true;
        if(!quiet)std::cerr<<"[native-hud-ot] frame="<<hudDraws->frameId<<" items="<<hudOt->items.size()
            <<" draws="<<hr.drawn<<" bars="<<br.drawn<<" blur_at="<<(orderedHud.blurAt?std::to_string(*orderedHud.blurAt):"-")
            <<" gradient_at="<<(orderedHud.gradientAt?std::to_string(*orderedHud.gradientAt):"-")<<'\n';
    }else{
        // Prior diagnostic route is unchanged unless explicitly selected.
        if(activeBlur){
            if(tr.failed||ar.failed||ar.drawn!=ar.expected)return rejectBlur("world draw failed before blur");
            for(const auto& run:barRuns){hudRange(run.beforeMergedOrdinal);if(hr.failed||!barRun(run))return rejectBlur("pre-effect enemy marker/bar draw failed");}
            hudRange(preBlurPrefix);if(hr.failed||hr.drawn!=preBlurPrefix||br.failed||br.drawn+br.alphaRejected!=barQuads.size())
                return rejectBlur("pre-effect world HUD coverage incomplete");
            if(!drawAllFeedback(preBlurPrefix))return false;
        }else if(blur&&!quiet)std::cerr<<"[native-blur-pass] frame="<<blur->frameId<<" enabled=0\n";
        if(!drawGradientEffect())return false;
        if(activeBlur){
            lateHud=true;hudRange(f.hud->draws.size());if(!hr.failed&&hr.drawn!=f.hud->draws.size())++hr.failed;
        }else if(enemyBars&&!barRuns.empty()){
            for(const auto& run:barRuns){hudRange(run.beforeMergedOrdinal);if(hr.failed||!barRun(run))break;}
            if(!hr.failed&&!br.failed)hudRange(f.hud->draws.size());
            if(!hr.failed&&hr.drawn!=f.hud->draws.size())++hr.failed;
        }else if(playerHealthPlan)hr=pass.hudRenderer.drawRange(*f.hud,0,f.hud->draws.size(),pass.framebuffer,kTargetWidth,kTargetHeight,640,480,&he,false,&*playerHealthPlan);
        else hr=pass.hudRenderer.draw(*f.hud,pass.framebuffer,kTargetWidth,kTargetHeight,640,480,&he);
    }
    if(playerHealthPlan&&(hr.playerHealthSolid!=1||hr.playerHealthGlow!=40))return false;
    pass.playerHpSolid=hr.playerHealthSolid;pass.playerHpGlow=hr.playerHealthGlow;
    if(!quiet)std::cerr<<"[native-field-scene-pass] frame="<<f.actors->frameId<<" terrain="<<tr.drawn<<" terrain_unsupported="<<tr.unsupported<<" terrain_failed="<<tr.failed<<" terrain_rgb_only="<<tr.rgbOnlyBlendDrawn<<" terrain_base_alpha_diagnostic="<<tr.baseAlphaDiagnostic<<" water="<<tr.waterDrawn<<" water_unsupported="<<tr.waterUnsupported<<" actor_mode="<<(verifiedActorPlan?"verified-strip-operations":"legacy-diagnostic-instances")<<" actors="<<ar.drawn<<" actor_expected="<<ar.expected<<" actor_offscreen="<<ar.offscreen<<" actor_special_strips="<<ar.specialStrips<<" actor_special_vertices="<<ar.specialVertices<<" actor_diagnostic="<<ar.diagnostic<<" actor_failed="<<ar.failed<<" hud="<<hr.drawn<<" hud_failed="<<hr.failed<<" enemy_bar_quads="<<br.drawn<<" enemy_bar_alpha_rejected="<<br.alphaRejected<<" enemy_bar_failed="<<br.failed<<" enemy_bar_blend_diagnostic="<<br.diagnosticBlendRounding<<" diagnostic=1 details="<<te<<"; "<<ae<<"; "<<he<<"; "<<be<<'\n';
    // A validated zero-map source is a complete native terrain submission,
    // not a missing draw. The strict provenance/terrain count/water coverage
    // checks above still apply, and a nonempty scene cannot use this branch.
    const bool success=(tr.drawn>0||(terrainless&&tr.drawn==0))&&(ar.drawn>0||(actorless&&ar.expected==0))&&!tr.failed&&!ar.failed&&!hr.failed&&!br.failed;
    if(success){pass.fieldFrame=f.actors->frameId;if(pauseSimple)pass.pauseSimpleProofFrame=pass.fieldFrame;pass.actorSpecialStrips=ar.specialStrips;pass.actorSpecialVertices=ar.specialVertices;if(gsWaterReadyTraceEnabled())pass.waterSubmitTrace=tr.waterReadyTrace;
        if(nativeActorOmissionProofEnabled()&&worldOt&&verifiedActorPlan&&hudOt&&ar.drawn==ar.expected&&!ar.failed&&!ar.unsupported&&ar.drawn)
            std::fprintf(stderr,"[native-actor-omission-draw] frame=%llu actor_ops=%zu/%zu failed=%zu unsupported=%zu special_strips=%zu offscreen=%zu world_ot=1 native_only=1\n",(unsigned long long)f.actors->frameId,ar.drawn,ar.expected,ar.failed,ar.unsupported,ar.specialStrips,ar.offscreen);
    }else pass.fieldFrame=0;timing.ok(success);return success;
}

inline bool makeMesh(const NativeModelSnapshot& snapshot, State& pass) {
    if (pass.meshCached && pass.meshParts == snapshot.parts) return true;
    std::array<uint32_t, 3> offsets{};
    size_t total{};
    for (size_t i = 0; i < snapshot.parts.size(); ++i) {
        const auto& part = snapshot.parts[i];
        if (!part || total > std::numeric_limits<uint32_t>::max() ||
            part->size() > std::numeric_limits<uint32_t>::max() - total ||
            part->size() > pass.meshBytes.max_size() - total)
            return false;
        offsets[i] = static_cast<uint32_t>(total);
        total += part->size();
    }
    std::vector<uint8_t> bytes;
    bytes.reserve(total);
    for (const auto& part : snapshot.parts)
        bytes.insert(bytes.end(), part->begin(), part->end());
    NativeMesh mesh;
    if (!NativeMesh::parse(bytes, offsets, mesh)) return false;
    pass.meshParts = snapshot.parts;
    pass.meshBytes = std::move(bytes);
    pass.mesh = std::move(mesh);
    pass.meshCached = true;
    return true;
}

} // namespace native_model_pass_detail

inline uint32_t renderNativeModelTexture(const std::shared_ptr<const NativeFieldScenePublished>& exact={},native_model_pass_detail::State* independent=nullptr) {
    using namespace native_model_pass_detail;
    const bool continuous=nativeSceneContinuousEnabled();
    uint64_t invalidated=0;
    const auto published=exact?exact:(continuous?nativeFieldScenePublication.latestLive(&invalidated):nativeFieldScenePublication.latest());
    auto& pass=independent?*independent:state();
    const bool panel=published&&needsNativePausePanelAdmission(published->pauseSimple.get());
    // An independent one-shot reservation treats false as terminal; it does
    // not yet have the pending-admission lifecycle. Never start admission
    // there or pretend that a source-side GPU credit has been earned.
    if(!panel||pass.pausePanelCandidate!=published)discardNativePausePanelAdmission(pass);
    if(panel&&independent){
        pass.fieldFrame=0;pass.fieldRenderedPublication.reset();
        pass.pausePanelAdmission=NativePausePanelAdmission::Rejected;return 0;
    }
    if(continuous){
        const bool available=published&&published->coherent()&&
            std::chrono::steady_clock::now()-published->publishedAt<std::chrono::milliseconds(1500);
        if(available!=pass.livePublicationAvailable){
            if(available)std::cerr<<"[native-live-transition] native field resumed frame="<<published->frameId<<'\n';
            else std::cerr<<"[native-live-transition] "<<(nativeRenderExclusive()?"missing publication after native frame=":"legacy fallback after native frame=")<<pass.lastLivePublicationFrame
                          <<" invalidated_through="<<invalidated
                          <<" available_frame="<<(published?published->frameId:0)
                          <<" coherent="<<unsigned(published&&published->coherent())
                          <<" age_ms="<<(published?std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-published->publishedAt).count():-1)<<'\n';
            pass.livePublicationAvailable=available;
        }
        if(available)pass.lastLivePublicationFrame=published->frameId;
    }
    if(published&&published->coherent()&&(!continuous||std::chrono::steady_clock::now()-published->publishedAt<std::chrono::milliseconds(1500))) {
        if(pass.terrainRejectedFrame==published->frameId||pass.blurRejectedFrame==published->frameId||pass.worldOtRejectedFrame==published->frameId||pass.hudOtRejectedFrame==published->frameId)return 0;
        if(pass.fieldFrame==published->frameId&&pass.fieldRenderedPublication==published&&pass.texture&&(!panel||(pass.pausePanelCandidate==published&&pass.pausePanelAdmission==NativePausePanelAdmission::Ready))){if(pass.range10RenderedPublication!=published)pass.range10RenderedPublication.reset();if(gsNativePreparedTraceEnabled()&&pass.traceRenderedPublication!=published)pass.traceRenderedPublication.reset();if(gsWaterReadyTraceEnabled()&&pass.waterTraceRenderedPublication!=published){pass.waterTraceRenderedPublication.reset();pass.waterSubmitTrace={};}return pass.texture;} if(gsNativePreparedTraceEnabled())pass.traceRenderedPublication.reset();if(gsWaterReadyTraceEnabled())pass.waterTraceRenderedPublication.reset();
        try {
            pass.fieldRenderedPublication.reset();
            if(panel)pass.pausePanelCandidate=published;
            pass.range10Frame=0;pass.range10RenderedPublication.reset();
            NativeFieldSnapshot field{published->actors,published->terrain,published->baseHud,published->clearRgba};
            NativeFieldSnapshot displayed=field;displayed.hud=published->hud();
            const bool glyphReady=bool(published->mergedHud)&&bool(published->glyphSnapshot);
            const bool skyReady=bool(published->skyFrame)&&bool(published->skyAsset);
            NativeSkySnapshot sky{};if(skyReady)sky={published->frameId,published->skyFrame->input};
            const auto renderStart=std::chrono::steady_clock::now();
            const auto* clipSetting=std::getenv("DRAKENGARD_NATIVE_TERRAIN_CLIP");
            const bool nativeClip=continuous&&clipSetting&&std::string_view(clipSetting)=="1";
            const auto terrainMode=nativeClip?NativeTerrainSceneMode::DualShadedFogApproxLinearRepeatNativeClip:
                NativeTerrainSceneMode::DualShadedFogApproxLinearRepeat;
            const auto* blurSetting=std::getenv("DRAKENGARD_NATIVE_FIELD_BLUR");
            const bool wantBlur=blurSetting&&std::string_view(blurSetting)=="1";
            NativeFieldBlurSnapshot blur{};
            if(wantBlur&&(!published->blur||!makeNativeFieldBlurSnapshot(*published->blur,blur))){
                pass.fieldFrame=0;pass.blurRejectedFrame=published->frameId;
                std::cerr<<"[native-blur-rejected] frame="<<published->frameId<<" missing validated blur publication\n";return 0;
            }
            const auto* actorFast=std::getenv("DRAKENGARD_NATIVE_ACTOR_FAST_PLAN");
            const bool useFastActorPlan=continuous&&actorFast&&std::string_view(actorFast)=="1";
            static const bool wantHudOt=[](){const auto* q=std::getenv("DRAKENGARD_NATIVE_HUD_OT");return q&&q[0]=='1'&&q[1]=='\0';}();
            if(wantHudOt&&!published->hudOt){pass.fieldFrame=0;pass.hudOtRejectedFrame=published->frameId;
                std::cerr<<"[native-hud-ot-rejected] frame="<<published->frameId<<" missing immutable HUD OT publication\n";return 0;}
            static const bool wantImpostor=[](){const auto* q=std::getenv("DRAKENGARD_NATIVE_ACTOR_IMPOSTOR");return q&&q[0]=='1'&&q[1]=='\0';}();
            if(wantImpostor&&(!published->impostorCaptureEnabled||(!published->impostor&&std::any_of(displayed.actors->draws.begin(),displayed.actors->draws.end(),nativeActorIsOffscreen)))){
                pass.fieldFrame=0;pass.worldOtRejectedFrame=published->frameId;
                std::cerr<<"[native-impostor-rejected] frame="<<published->frameId<<" missing strict capture publication\n";return 0;
            }
            if(!drawFieldSnapshot(pass,displayed,terrainMode,skyReady?&sky:nullptr,skyReady?published->skyAsset.get():nullptr,published->waterAsset.get(),useFastActorPlan,continuous,published->gradient.get(),published->enemyBarSnapshot.get(),published->baseHud.get(),published->glyphSnapshot.get(),true,wantBlur?&blur:nullptr,useFastActorPlan,published->playerHealth.get(),wantHudOt?published->hudOt.get():nullptr,wantImpostor?published->impostor.get():nullptr,published->particleLines.get(),wantBlur?published->blur.get():nullptr,published->cinematicMapBypass,published->pause.get(),published->sun.get(),published->pauseSimple.get(),published->nativeEnv?&*published->nativeEnv:nullptr)){
                // Preserve the first rejected coherent input separately from
                // the one-shot success snapshot. Explicit local capture paths
                // only; never repeatedly encode or overwrite it each tick.
                if(pass.terrainRejectedFrame==published->frameId&&!pass.terrainAnomalySaved&&!nativeGsExperimentalTainted()&&!nativeGsExperimentalFatal()){
                    std::filesystem::path path;
                    if(const auto* p=std::getenv("DRAKENGARD_NATIVE_TERRAIN_ANOMALY_SNAPSHOT");p&&*p)path=p;
                    else if(const auto* p=std::getenv("DRAKENGARD_NATIVE_FIELD_SNAPSHOT");p&&*p){path=p;path+=".terrain-anomaly";}
                    if(!path.empty()){
                        pass.terrainAnomalySaved=true;
                        std::vector<uint8_t> bytes;
                        std::error_code ec;
                        if(!std::filesystem::exists(path,ec)&&!ec&&encodeNativeFieldSnapshot(field,bytes)){
                            std::ofstream out(path,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
                            if(out)std::cerr<<"[native-terrain-anomaly] private snapshot saved frame="<<published->frameId<<" bytes="<<bytes.size()<<'\n';
                            else std::cerr<<"[native-terrain-anomaly] private snapshot write failed\n";
                        }else std::cerr<<"[native-terrain-anomaly] snapshot exists or encode rejected\n";
                    }
                }
                return 0;
            }
            if(published->nativeEnv){const auto& e=*published->nativeEnv;static uint64_t n{};if(++n<=16||n%128==0)std::fprintf(stderr,"[native-display-env-consumer] occurrence=%llu frame=%llu source_identity=%016llx extent=%ux%u origin_q4=%u,%u rgba=%u,%u,%u,%u depth_clear=1 host_draw=1 semantic_closed=0\n",(unsigned long long)n,(unsigned long long)e.frame,(unsigned long long)e.sourceIdentity,e.width,e.height,e.originXq4,e.originYq4,e.clearRgba[0],e.clearRgba[1],e.clearRgba[2],e.clearRgba[3]);}
            if(published->nativeEnv&&pass.nativeEnvBaselineApplied){const auto& e=*published->nativeEnv;static uint64_t n{};if(++n<=16||n%128==0)std::fprintf(stderr,"[native-display-env-baseline] occurrence=%llu frame=%llu source_identity=%016llx extent=%ux%u depth=lequal depth_write=1 color_write=rgba clip=full dither=0 srgb=0 blend=per_source primitive_state=1 host_draw=1 restored=1 semantic_closed=0\n",(unsigned long long)n,(unsigned long long)e.frame,(unsigned long long)e.sourceIdentity,e.width,e.height);}
            // Exact cinematic source receipt carried in the immutable stage.
            // Capture a bounded native FBO sample, not the host window or GS.
            pass.cinematicProofFrame=0;
            if(nativeCinematicProofEnabled()&&published->cinematicMapBypass&&continuous&&wantBlur&&blur.enabled&&blur.level==1&&pass.blurSubmitted&&published->blur&&published->blur->directBlur&&published->blur->provenance.packetQwc==0&&published->coherent()&&pass.fieldFrame==published->frameId&&!nativeGsExperimentalTainted()&&!nativeGsExperimentalFatal()){
                pass.cinematicProofFrame=published->frameId;
                const unsigned group=published->actors->draws.empty()?0u:1u;static unsigned seen[2]{},saved[2]{};const unsigned n=++seen[group];
                if(const auto* dir=std::getenv("DRAKENGARD_NATIVE_CINEMATIC_CAPTURE_DIR");dir&&*dir&&saved[group]<8&&(n<=4||n%12==0)){
                    const auto name=std::string("native-cinematic-")+std::to_string(published->frameId)+".ppm";const auto path=std::filesystem::path(dir)/name;std::error_code ec;
                    if(std::filesystem::is_directory(path.parent_path(),ec)&&!ec&&!std::filesystem::exists(path,ec)&&!ec&&captureFieldPpm(pass,path)&&std::filesystem::file_size(path,ec)==921615u&&!ec){++saved[group];std::fprintf(stderr,"[native-cinematic-fbo] frame=%llu source=1411d8 level=1 actors=%zu hud=%zu native_only=1 file=%s\n",(unsigned long long)published->frameId,published->actors->draws.size(),published->baseHud->draws.size(),name.c_str());
                        // Diagnostic only: this publication has no terrain draws,
                        // so D1FIELD2 cannot encode it. Save actor and base HUD
                        // inputs separately; never use these to render the game.
                        if(const auto* audit=std::getenv("DRAKENGARD_NATIVE_CINEMATIC_SOURCE_AUDIT");audit&&audit[0]=='1'&&audit[1]=='\0'){
                            try{
                                const auto stem=path.parent_path()/path.stem();
                                const auto write=[&](const char* suffix,const std::vector<uint8_t>& bytes){
                                    auto target=stem;target+=suffix;std::error_code e;
                                    if(bytes.empty()||std::filesystem::exists(target,e)||e)return false;
                                    std::ofstream out(target,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));out.close();return bool(out);
                                };
                                std::vector<uint8_t> actorBytes,hudBytes;
                                const bool actorOk=encodeNativeActorSceneSnapshot(*published->actors,actorBytes)&&write(".actor",actorBytes);
                                const bool hudOk=encodeNativeHudSceneSnapshot(*published->baseHud,hudBytes)&&write(".hud",hudBytes);
                                std::fprintf(stderr,"[native-cinematic-source-detail] frame=%llu actor=%u actor_bytes=%zu hud=%u hud_bytes=%zu base=%zu displayed=%zu terrain=0\n",(unsigned long long)published->frameId,unsigned(actorOk),actorBytes.size(),unsigned(hudOk),hudBytes.size(),published->baseHud->draws.size(),displayed.hud->draws.size());
                                for(const auto& d:published->baseHud->draws)std::fprintf(stderr,"[native-cinematic-hud-source] frame=%llu ordinal=%u source=%x caller=%x root=%x row=%u id=%016llx xywh=%g,%g,%g,%g rgba=%g,%g,%g,%g depth=%x\n",(unsigned long long)published->frameId,d.ordinal,d.sourceFunction,d.gameCaller,d.archive?d.archive->rootIndex:0,d.entryIndex,(unsigned long long)d.contentId,d.rect.destination[0],d.rect.destination[1],d.rect.destination[2],d.rect.destination[3],d.rect.rgbaScale[0],d.rect.rgbaScale[1],d.rect.rgbaScale[2],d.rect.rgbaScale[3],d.rect.depth);
                            }catch(...){std::fprintf(stderr,"[native-cinematic-source-detail] frame=%llu exception=1\n",(unsigned long long)published->frameId);}
                        }
                    }
                }
            }
            // Optional bounded *native-only* smoke readback. The exact immutable
            // effect publication just submitted supplies every logged parameter;
            // no host-window timing, legacy framebuffer, or subsequent frame.
            if(const auto* dir=std::getenv("DRAKENGARD_NATIVE_EFFECT_CAPTURE_DIR");dir&&*dir&&
                continuous&&nativeRenderExclusive()&&wantBlur&&blur.enabled&&pass.blurSubmitted&&
                published->blur&&published->blur->glare.empty()&&!published->blur->following&&published->coherent()&&pass.fieldFrame==published->frameId&&
                !nativeGsExperimentalTainted()&&!nativeGsExperimentalFatal()){
                const auto& proof=published->blur->provenance;
                const unsigned qwc=proof.packetQwc;
                const bool direct=published->blur->directOverlay||published->blur->directBlur;
                const char* familyName=blur.colorOverlay?"overlay":"blur";
                const auto armed=[](const char* name){
                    const auto* path=std::getenv(name);std::error_code ec;
                    return path&&*path&&std::filesystem::exists(path,ec)&&!ec;
                };
                const bool semanticSource=direct?((published->blur->directOverlay!=published->blur->directBlur)&&blur.colorOverlay==published->blur->directOverlay&&!qwc&&!proof.packetHash&&published->blur->directReservationStart&&published->blur->directReservationEnd&&published->blur->directReservationEnd-published->blur->directReservationStart==(blur.colorOverlay?11072u:2512u)):
                    (qwc==(blur.colorOverlay?689u:154u)&&proof.packetHash);
                if(semanticSource&&proof.frameId==published->frameId&&
                    armed("DRAKENGARD_NATIVE_EFFECT_CAPTURE_ARM")&&
                    (!blur.colorOverlay||armed("DRAKENGARD_NATIVE_EFFECT_CAPTURE_TRIANGLE_ARM"))){
                    const unsigned family=blur.colorOverlay?0u:1u;
                    const unsigned level=blur.colorOverlay?(blur.rgbaFirst&255u):(blur.rgbaFirst>>24);
                    // Three buckets per family, at most six 640x480 PPM files.
                    // Buckets do not alter effect math or pretend two ramps match.
                    const unsigned stage=blur.colorOverlay?(level<100u?0u:level<200u?1u:2u):
                        (level<0x30u?0u:level<0x70u?1u:2u);
                    static unsigned attempts[2]{};
                    const unsigned bit=1u<<stage;
                    if(!(attempts[family]&bit)){
                        attempts[family]|=bit;
                        const auto filename=std::string("native-effect-")+familyName+"-"+
                            std::to_string(stage)+"-"+std::to_string(published->frameId)+".ppm";
                        const auto path=std::filesystem::path(dir)/filename;
                        std::error_code ec;
                        const bool available=std::filesystem::is_directory(path.parent_path(),ec)&&!ec&&
                            !std::filesystem::exists(path,ec)&&!ec;
                        if(available&&captureFieldPpm(pass,path)&&
                            std::filesystem::file_size(path,ec)==921615u&&!ec)
                            std::fprintf(stderr,"[native-effect-smoke] frame=%llu family=%s qwc=%u direct=%u stage=%u rgba_first=0x%08x rgba_second=0x%08x hash=0x%llx reservation_start=%x reservation_end=%x coherent=1 submitted=1 actor_expected=%zu hud_ot=%u file=%s\n",
                                (unsigned long long)published->frameId,familyName,qwc,unsigned(direct),stage,blur.rgbaFirst,blur.rgbaSecond,
                                (unsigned long long)proof.packetHash,published->blur->directReservationStart,published->blur->directReservationEnd,pass.actorWorldExpected,unsigned(pass.hudOtSubmitted),filename.c_str());
                        else std::fprintf(stderr,"[native-effect-smoke] capture_failed frame=%llu qwc=%u stage=%u\n",
                            (unsigned long long)published->frameId,qwc,stage);
                    }
                }
            }
            if(continuous){
                ++pass.liveFrames;const auto now=std::chrono::steady_clock::now();
                if(pass.lastLiveReport.time_since_epoch().count()==0||now-pass.lastLiveReport>=std::chrono::seconds(1)){
                    const double submitMs=std::chrono::duration<double,std::milli>(now-renderStart).count();
                    const double elapsed=std::chrono::duration<double>(now-pass.lastLiveReport).count();
                    std::cerr<<"[native-live] frame="<<published->frameId<<" rendered="<<pass.liveFrames<<" updates="<<(pass.lastLiveReport.time_since_epoch().count()?double(pass.liveFrames-pass.lastLiveReportFrames)/elapsed:0.0)<<" submit_ms="<<submitMs<<" actor_fast="<<useFastActorPlan<<" world_ot="<<(std::getenv("DRAKENGARD_NATIVE_WORLD_OT")&&std::string_view(std::getenv("DRAKENGARD_NATIVE_WORLD_OT"))=="1")<<" actor_special_strips="<<pass.actorSpecialStrips<<" actor_special_vertices="<<pass.actorSpecialVertices<<" actor_world_expected="<<pass.actorWorldExpected<<" actor_offscreen_unrendered="<<pass.actorOffscreen<<" impostor_sprites="<<pass.actorImpostorSprites<<" player_hp_solid="<<pass.playerHpSolid<<" player_hp_glow="<<pass.playerHpGlow<<" sky="<<skyReady<<" glyph="<<glyphReady<<" gradient="<<bool(published->gradient)<<" gradient_draw="<<pass.gradientSubmitted<<" gradient_diagnostic="<<pass.gradientDiagnostic<<" enemy_bars="<<bool(published->enemyBarSnapshot)<<" hud_ot="<<pass.hudOtSubmitted<<" blur_draw="<<pass.blurSubmitted<<" blur_diagnostic="<<pass.blurDiagnostic<<" water="<<bool(published->waterAsset&&published->terrain->waterAnimation)<<"\n";
                    pass.lastLiveReport=now;pass.lastLiveReportFrames=pass.liveFrames;
                }
            }
            bool saveRequested=!continuous;
            if(continuous&&!pass.diagnosticSaved){const auto* trigger=std::getenv("DRAKENGARD_NATIVE_SCENE_CAPTURE_TRIGGER");std::error_code ec;
                saveRequested=trigger&&*trigger&&std::filesystem::exists(trigger,ec)&&!ec;}
            if(saveRequested){const auto* activeOnly=std::getenv("DRAKENGARD_NATIVE_FIELD_BLUR_CAPTURE_ACTIVE_ONLY");
                if(activeOnly&&std::string_view(activeOnly)=="1"&&(!wantBlur||!blur.enabled||!pass.blurSubmitted))saveRequested=false;}
            if(saveRequested&&(nativeGsExperimentalTainted()||nativeGsExperimentalFatal()))saveRequested=false;
            if(saveRequested){
                const auto save=[](const char* path,const auto& bytes){if(!path||!*path||bytes.empty())return false;std::ofstream out(path,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));out.flush();if(!out)return false;out.close();std::error_code ec;return bool(out)&&std::filesystem::file_size(path,ec)==bytes.size()&&!ec;};
                unsigned savedSidecars=0;
                if(skyReady){std::vector<uint8_t> bytes;if(encodeNativeSkySnapshot(sky,bytes)&&save(std::getenv("DRAKENGARD_NATIVE_FIELD_SKY_SNAPSHOT"),bytes))++savedSidecars;}
                if(glyphReady){std::vector<uint8_t> bytes;if(encodeNativeHudGlyphSnapshot(*published->glyphSnapshot,bytes)&&save(std::getenv("DRAKENGARD_NATIVE_FIELD_GLYPH_SNAPSHOT"),bytes))++savedSidecars;}
                if(published->enemyBarSnapshot){std::vector<uint8_t> bytes;if(encodeNativeHudEnemyBarSnapshot(*published->enemyBarSnapshot,bytes)&&save(std::getenv("DRAKENGARD_NATIVE_FIELD_ENEMY_BAR_SNAPSHOT"),bytes))++savedSidecars;}
                if(published->gradient){std::vector<uint8_t> bytes;if(encodeNativeFieldGradientSnapshot(*published->gradient,bytes)&&save(std::getenv("DRAKENGARD_NATIVE_FIELD_GRADIENT_SNAPSHOT"),bytes))++savedSidecars;}
                if(wantBlur){std::vector<uint8_t> bytes;if(encodeNativeFieldBlurSnapshot(blur,bytes)&&save(std::getenv("DRAKENGARD_NATIVE_FIELD_BLUR_SNAPSHOT"),bytes)){++savedSidecars;
                    std::cerr<<"[native-blur-snapshot] frame="<<blur.frameId<<" enabled="<<blur.enabled<<" submitted="<<pass.blurSubmitted<<'\n';}}
                if(const auto* path=std::getenv("DRAKENGARD_NATIVE_FIELD_SCREENSHOT");path&&*path)captureFieldPpm(pass,path);
                if(const auto* path=std::getenv("DRAKENGARD_NATIVE_FIELD_SNAPSHOT");path&&*path){std::vector<uint8_t> bytes;
                    const bool written=encodeNativeFieldSnapshot(field,bytes)&&save(path,bytes);
                    if(written){
                        std::cerr<<"[native-field-scene-pass] private immutable snapshot bytes="<<bytes.size()<<" frame="<<published->frameId<<'\n';
                        // This bundle is the exact immutable input just rendered;
                        // do not read a new publication or infer a marker frame.
                        // D1FIELD2 serializes actors/terrain/base HUD only; the
                        // other checked live inputs are bundle/sidecar evidence.
                        if(nativeGsExperimentalRequested()&&!nativeGsExperimentalTainted()&&!nativeGsExperimentalFatal()){
                            NativeExperimentalSnapshotHeader header;
                            const bool strict=continuous&&nativeClip&&nativeSceneSkipLegacyHostScanout()&&useFastActorPlan&&nativeGsExperimentalEnv("DRAKENGARD_NATIVE_WORLD_OT")&&wantHudOt&&wantImpostor&&wantBlur&&
                                pass.fieldFrame==published->frameId&&published->coherent()&&skyReady&&glyphReady&&published->gradient&&published->enemyBarSnapshot&&published->playerHealth&&published->hudOt&&published->blur&&published->impostorCaptureEnabled&&published->waterAsset&&published->terrain->waterAnimation&&
                                pass.actorWorldExpected>0&&!pass.actorOffscreen&&pass.hudOtSubmitted&&pass.blurSubmitted==published->blur->enabled&&pass.gradientSubmitted==published->gradient->enabled&&
                                pass.actorImpostorSprites==(published->impostor?published->impostor->sprites.size():0)&&savedSidecars==5;
                            const bool exact=strict&&inspectNativeExperimentalSnapshot(bytes,header)&&header.frame==published->frameId&&header.actors==published->actors->draws.size()&&header.terrain==published->terrain->draws.size()&&header.hud==published->baseHud->draws.size()&&header.waterDraws==published->terrain->waterDraws&&header.waterAnimation&&header.waterDraws>0;
                            if(exact)std::fprintf(stderr,"[native-experimental-snapshot] frame=%llu bundle_coherent=1 strict_draw=1 written=1 snapshot_sections=3 bytes=%llu fnv=0x%016llx actors=%u terrain=%u hud=%u water_draws=%u water_animation=1 merged_hud=%zu glyphs=%zu enemy_bars=%zu hud_ot_items=%zu actor_world_expected=%zu actor_offscreen_unrendered=0 impostor_sprites=%zu sky=1 glyph=1 gradient=1 gradient_enabled=%u gradient_draw=%u enemy_bar_metadata=1 player_health_metadata=1 hud_ot=1 blur=1 blur_enabled=%u blur_draw=%u water=1 actor_fast=1 world_ot=1 native_clip=1 sidecars=5\n",
                                (unsigned long long)header.frame,(unsigned long long)header.bytes,(unsigned long long)header.fnv,header.actors,header.terrain,header.hud,header.waterDraws,published->mergedHud->draws.size(),published->glyphSnapshot->glyphs.size(),published->enemyBarSnapshot->bars.size(),published->hudOt->items.size(),pass.actorWorldExpected,pass.actorImpostorSprites,unsigned(published->gradient->enabled),unsigned(pass.gradientSubmitted),unsigned(published->blur->enabled),unsigned(pass.blurSubmitted));
                            else std::fprintf(stderr,"[native-experimental-snapshot-rejected] frame=%llu strict_draw=%u sidecars=%u\n",(unsigned long long)published->frameId,unsigned(strict),savedSidecars);
                        }
                    }else std::cerr<<"[native-field-scene-pass] snapshot encode/write rejected\n";}
                pass.diagnosticSaved=true;
            }
            if(nativeTerrainRange10DirectEnabled()&&pass.fieldFrame==published->frameId&&pass.range10Frame==published->frameId)pass.range10RenderedPublication=published;
            if(gsNativePreparedTraceEnabled()&&pass.fieldFrame==published->frameId&&pass.blurSubmitted)pass.traceRenderedPublication=published;
            if(gsWaterReadyTraceEnabled()&&pass.fieldFrame==published->frameId&&pass.waterSubmitTrace.count==published->terrain->waterDraws&&!pass.waterSubmitTrace.rejected&&pass.waterSubmitTrace.count)pass.waterTraceRenderedPublication=published;
            pass.fieldRenderedPublication=published;
            return pass.texture;
        }catch(const std::exception& e){if(panel){discardNativePausePanelAdmission(pass);pass.pausePanelAdmission=NativePausePanelAdmission::Rejected;pass.fieldFrame=0;}std::cerr<<"[native-field-scene-pass] "<<e.what()<<'\n';return 0;}
    }
    discardNativePausePanelAdmission(pass);
    pass.fieldRenderedPublication.reset();
    // Never present a stale or partial field as a new live native frame.
    if(continuous)return 0;
    const auto scene = nativeActorSceneBridge.latest();
    if(scene && !scene->draws.empty()) {
        if(pass.sceneFrame==scene->frameId && pass.texture) return pass.texture;
        try {
            if(!pass.texture) createTarget(pass);
            GlState restore; const Gl& gl=glApi();
            gl.bindFramebuffer(kFramebuffer,pass.framebuffer);
            constexpr float color[4]{0,0,0,0}, depth[1]{1};
            gl.clearBufferfv(kColor,0,color); gl.clearBufferfv(kDepth,0,depth);
            std::string error;
            const auto result=pass.sceneRenderer.draw(*scene,pass.framebuffer,kTargetWidth,kTargetHeight,{1728.f,1808.f},{640.f,480.f},&error);
            std::cerr<<"[native-actor-scene-pass] frame="<<scene->frameId<<" draws="<<result.drawn<<" diagnostic="<<result.diagnostic<<" unsupported="<<result.unsupported<<" failed="<<result.failed<<" detail="<<error<<'\n';
            pass.sceneFrame=scene->frameId;
            return pass.texture;
        } catch(const std::exception& e){std::cerr<<"[native-actor-scene-pass] "<<e.what()<<'\n';return 0;}
    }
    const auto snapshot = nativeModelFeed.latest();
    if (!snapshot) return 0;

    if (pass.rendered && pass.generation == snapshot->generation) return pass.texture;
    try {
        if (!pass.texture) createTarget(pass);
        if (!makeMesh(*snapshot, pass)) {
            std::cerr << "[native-model-pass] snapshot geometry is invalid\n";
            return 0;
        }

        const std::span<const uint8_t> materials =
            snapshot->materials ? std::span<const uint8_t>(*snapshot->materials)
                                : std::span<const uint8_t>{};
        if (materials.empty() && !pass.missingMaterialsLogged) {
            pass.missingMaterialsLogged = true;
            std::cerr << "[native-model-pass] no material bytes; drawing without materials\n";
        }

        GlState restore;
        const Gl& gl = glApi();
        gl.bindFramebuffer(kFramebuffer, pass.framebuffer);
        constexpr float clearColor[4]{0.0f, 0.0f, 0.0f, 0.0f};
        constexpr float clearDepth[1]{1.0f};
        gl.clearBufferfv(kColor, 0, clearColor);
        gl.clearBufferfv(kDepth, 0, clearDepth);
        std::string error;
        if (!pass.renderer.setPose(snapshot->boneMatrices, &error) ||
            !pass.renderer.setProjection(snapshot->camera, snapshot->scale,
                                         {1728.0f, 1808.0f}, {640.0f, 480.0f})) {
            std::cerr << "[native-model-pass] invalid pose or camera: " << error << '\n';
            return 0;
        }
        pass.renderer.clearLighting();
        if (snapshot->ordinaryLighting && !pass.renderer.setLighting(snapshot->light, snapshot->color)) {
            std::cerr << "[native-model-pass] invalid lighting matrix\n";
            return 0;
        }
        if (!pass.renderer.draw(pass.meshBytes, pass.mesh, pass.framebuffer,
                                kTargetWidth, kTargetHeight, materials, &error)) {
            std::cerr << "[native-model-pass] " << error << '\n';
            return 0;
        }
        pass.generation = snapshot->generation;
        pass.rendered = true;
        if (!pass.firstDrawLogged) {
            pass.firstDrawLogged = true;
            std::cerr << "[native-model-pass] first draw parts=" << snapshot->parts.size()
                      << " bones=" << snapshot->boneCount
                      << " material_bytes=" << materials.size()
                      << " ordinary_lighting=" << snapshot->ordinaryLighting
                      << " generation=" << snapshot->generation << '\n';
        }
        return pass.texture;
    } catch (const std::exception& error) {
        std::cerr << "[native-model-pass] " << error.what() << '\n';
        return 0;
    } catch (...) {
        std::cerr << "[native-model-pass] render failed\n";
        return 0;
    }
}

inline void releaseNativeModelTexture() {
    native_model_pass_detail::release(native_model_pass_detail::state());
}

} // namespace drakengard

#undef DRAKENGARD_NATIVE_PASS_GL_CALL


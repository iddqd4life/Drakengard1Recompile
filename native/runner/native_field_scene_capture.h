#pragma once
#include "native_hud_private_import.h"
#include "native_quality_source.h"
#include "native_pause_source.h"
#include "native_pause_menu_source.h"
#include "native_loading_live.h"
#include "native_terrain_scene_bundle.h"
#include "native_sky_assets.h"
#include "native_title_clear_correlation.h"
#include "native_water_assets.h"
#include "native_hud_glyph_live.h"
#include "native_hud_enemy_bar_order.h"
#include "native_hud_player_health.h"
#include "native_hud_ot_live.h"
#include "native_hud_ot_sorted_view.h"
#include "native_field_scene_publication.h"
#include "native_scene_mode.h"
#include <mutex>
#include <array>
#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace drakengard {
// Explicitly opt-in, revision-pinned field snapshot importer. Assets remain on
// the owner's machine, with an original local ISO and private extracted KVM
// bundle; no GS buffers or generated raster packets are used by the consumer.
// Exact primary terrain dispatch gate: 1A1248 returns [gp-2708] in v0;
// 1411D8 BEQZ jumps straight to 141368, past the only 1A1448 selector call.
inline bool nativeCinematicMapBypassSource(uint32_t entryObject,uint32_t object,uint32_t mode,uint32_t pc,uint32_t ra,uint64_t v0,uint32_t ready)noexcept{
    return entryObject!=0&&object==entryObject&&mode==3&&pc==0x1411d8u&&ra==0x1411d8u&&!v0&&!ready;
}
class NativeFieldSceneCapture {
    NativeHudSceneBridge hud_;
    NativeHudBuiltinFont font_;
    NativeHudGlyphLiveBridge glyphs_;
    NativeHudEnemyBarLiveBridge enemyBars_;
    std::optional<NativeEnemyBarSolidReceipt> enemyBarSolidReceipt_;
    NativeHudPlayerHealthBridge playerHealth_;
    mutable std::mutex mergedHudMutex_;
    std::shared_ptr<const NativeHudSceneFrame> mergedHud_;
    bool loaded_{}, attemptedLoad_{};
    std::array<uint8_t,4> clearRgba_{};bool liveClearSeen_{},liveClearBad_{};
    std::optional<NativeFieldEnvPlan> nativeEnv_;
    bool terrainSelectorSeen_{},terrainSelectorBad_{},terrainSelectorEmpty_{},terrainEndClear_{},cinematicBypassSeen_{};
    uint32_t cinematicObject_{},pauseSimpleOwner_{};uint64_t pauseLoadingStamp_{};bool pauseSimpleRequired_{};
    NativeTitleClearDescriptor terrainClearStart_{};
    static NativeTitleClearDescriptor sourceClear(const uint8_t* mem)noexcept{if(!mem)return {};const auto b=std::span<const uint8_t>(mem,0x2000000);return {nativeHudU32(b,0x4f57d0+0xfe8),nativeHudU32(b,0x4f57d0+0x1040),nativeHudU32(b,0x4f57d0+0x1044),nativeHudU64(b,0x4f57d0+0xff8)};}
    static bool emptyTerrainEnabled()noexcept{static const bool on=[](){const char* q=std::getenv("DRAKENGARD_NATIVE_CINEMATIC_EMPTY_TERRAIN");return q&&q[0]=='1'&&!q[1];}();return on&&nativeSkyRuntimeAssetsEnabled()&&nativeRenderExclusive();}
    void observeLiveClear(const uint8_t* mem)noexcept {
        if(!nativeSkyRuntimeAssetsEnabled())return;if(!mem){liveClearBad_=true;return;}const auto b=std::span<const uint8_t>(mem,0x2000000);
        const NativeTitleClearDescriptor d{nativeHudU32(b,0x4f57d0+0xfe8),nativeHudU32(b,0x4f57d0+0x1040),nativeHudU32(b,0x4f57d0+0x1044),nativeHudU64(b,0x4f57d0+0xff8)};
        if(!nativeLoadingClearDescriptorValid(d)){liveClearBad_=true;return;}const std::array<uint8_t,4> rgba{uint8_t(d.rgbaq),uint8_t(d.rgbaq>>8),uint8_t(d.rgbaq>>16),uint8_t(d.rgbaq>>24)};
        if(liveClearSeen_&&clearRgba_!=rgba)liveClearBad_=true;else {clearRgba_=rgba;liveClearSeen_=true;}
    }
    std::shared_ptr<const NativeSkyAsset> sky_;
    std::shared_ptr<const NativeWaterAsset> water_;
    uint64_t active_{};
    bool load() {
        if(attemptedLoad_)return loaded_;
        attemptedLoad_=true;
        const auto* iso=std::getenv("DRAKENGARD_NATIVE_FIELD_ISO");
        const auto* bundle=std::getenv("DRAKENGARD_NATIVE_FIELD_KVM_BUNDLE");
        if(!iso||!*iso||(!nativeTerrainRuntimeSourceEnabled()&&(!bundle||!*bundle)))return false;
        std::string err;
        if(!nativeTerrainRuntimeSourceEnabled()&&!preloadNativeFieldTerrainBundle(nativeTerrainSceneBridge,bundle))return false;
        const bool liveHud=nativeHudRuntimeAssetsEnabled();auto h=preloadNativeHudFieldFromIso(hud_,std::filesystem::path(iso),&err,!liveHud);
        if(!h.d2d||(!liveHud&&!h.mapA1)){std::fprintf(stderr,"[native-field-scene] HUD import failed: %s\n",err.c_str());return false;}
        if(const auto* sky=std::getenv("DRAKENGARD_NATIVE_FIELD_SKY_BUNDLE");!nativeSkyRuntimeAssetsEnabled()&&sky&&*sky){
            NativeSkyAsset original;if(!loadNativeSkyBundle(sky,original,&err)){std::fprintf(stderr,"[native-field-scene] sky resource import failed: %s\n",err.c_str());return false;}
            // Exact original map-param clear color, same as the observed field.
            // The sky texture itself still needs its separate native draw pass.
            clearRgba_=original.clearRgba;sky_=std::make_shared<const NativeSkyAsset>(std::move(original));
        }
        if(const auto* water=std::getenv("DRAKENGARD_NATIVE_FIELD_WATER_BUNDLE");water&&*water){
            NativeWaterAsset original;if(loadNativeWaterBundle(water,original,&err))water_=std::make_shared<const NativeWaterAsset>(std::move(original));
            else std::fprintf(stderr,"[native-field-scene] water import unavailable: %s\n",err.c_str());
        }
        if(const auto* elf=std::getenv("DRAKENGARD_NATIVE_FIELD_BOOT_ELF");elf&&*elf){
            std::ifstream file(elf,std::ios::binary|std::ios::ate);auto n=file.tellg();
            if(file&&n>0&&n<=64*1024*1024){std::vector<uint8_t> bytes(static_cast<size_t>(n));file.seekg(0);file.read(reinterpret_cast<char*>(bytes.data()),n);
                if(!file||!importNativeHudBuiltinFont(bytes,font_))std::fprintf(stderr,"[native-field-scene] original font import rejected\n");}
        }
        return loaded_=true;
    }
public:
    bool begin(uint64_t id) noexcept {
        if(active_||!id) return false;
        try {
            if(!load()){
                if(std::getenv("DRAKENGARD_NATIVE_FIELD_ISO"))std::fprintf(stderr,"[native-field-scene] private import unavailable\n");
                return false;
            }
            if(!nativeTerrainSceneBridge.begin(id,{1728.f,1808.f,640.f,480.f}))return false;
            if(!hud_.begin(id)){nativeTerrainSceneBridge.abort(id);return false;}
            if(font_.archive){glyphs_.begin(id);enemyBars_.begin(id);playerHealth_.begin(id);}
            if(!nativeHudOtLive.begin(id)){nativeTerrainSceneBridge.abort(id);hud_.abort(id);glyphs_.abort(id);enemyBars_.abort(id);playerHealth_.abort(id);return false;}
            if(nativeParticleLinesEnabled())nativeParticleLineCollector.begin(id);
            active_=id;enemyBarSolidReceipt_.reset();nativeEnv_.reset();liveClearSeen_=liveClearBad_=false;terrainSelectorSeen_=terrainSelectorBad_=terrainSelectorEmpty_=terrainEndClear_=cinematicBypassSeen_=false;cinematicObject_=pauseSimpleOwner_=0;pauseLoadingStamp_=0;pauseSimpleRequired_=false;return true;
        }catch(...){nativeTerrainSceneBridge.abort(id);hud_.abort(id);glyphs_.abort(id);enemyBars_.abort(id);playerHealth_.abort(id);return false;}
    }
    void notePrimaryScene(const uint8_t* ram,uint64_t id,uint32_t object)noexcept{
        if(nativeQualityDirectory()&&ram&&object==0x3b4c20u){const auto b=std::span<const uint8_t>(ram,0x2000000);nativeQualityNoteSource(4,nativeHudU32(b,object+4),nativeHudU32(b,object+0x7c),nativeHudU32(b,object+0x84),id);}
        nativePauseMenuSource.primary(ram,id,object);nativePauseCapture.join(ram,id,object);
        if(nativePauseSimpleEnabled()&&ram&&object==0x3b4c20u){const auto b=std::span<const uint8_t>(ram,0x2000000);pauseSimpleRequired_=nativePauseMenuOwner(object,nativeHudU32(b,object+4),nativeHudU32(b,object+0x7c),nativeHudU32(b,object+0x84));if(id==active_){pauseSimpleOwner_=pauseSimpleRequired_?object:0u;pauseLoadingStamp_=nativeLoadingScopeStamp();}}
        if(!active_||id!=active_||!emptyTerrainEnabled()||!ram||!nativeHudRange(object,0x8c,0x2000000))return;
        const auto b=std::span<const uint8_t>(ram,0x2000000);const std::array<uint32_t,4> sample{object,nativeHudU32(b,object+4),nativeHudU32(b,object+0x7c),nativeHudU32(b,object+0x88)};
        if(sample[1]==3)cinematicObject_=object;
        static std::array<uint32_t,4> previous{};static bool seen=false;static unsigned n=0;if((nativeCinematicProofEnabled()&&sample[1]==3)||!seen||sample!=previous||++n%120==0){seen=true;previous=sample;std::fprintf(stderr,"[native-primary-scene-source] frame=%llu source=1409e8 object=%x mode=%u flags7c=%x flags88=%x\n",(unsigned long long)id,sample[0],sample[1],sample[2],sample[3]);}
    }
    // Observes the actual original branch, not merely the lack of draw calls.
    void cinematicMapBypass(const uint8_t* ram,uint64_t id,uint32_t pc,uint32_t ra,uint32_t object,uint32_t gp,uint64_t v0)noexcept{
        if(!active_||id!=active_||!emptyTerrainEnabled()||!cinematicObject_||v0)return;
        if(cinematicBypassSeen_||terrainSelectorSeen_||!ram||gp<0x2708u||!nativeHudRange(gp-0x2708u,4,0x2000000u)||!nativeHudRange(object,0x8c,0x2000000u)){terrainSelectorBad_=true;return;}
        const auto b=std::span<const uint8_t>(ram,0x2000000);const auto mode=nativeHudU32(b,object+4),ready=nativeHudU32(b,gp-0x2708u);
        if(!nativeCinematicMapBypassSource(cinematicObject_,object,mode,pc,ra,v0,ready)){terrainSelectorBad_=true;return;}
        cinematicBypassSeen_=true;terrainClearStart_=sourceClear(ram);observeLiveClear(ram);
        static unsigned samples{};if(nativeCinematicProofEnabled()||samples<8||samples%120==0)std::fprintf(stderr,"[native-terrain-cinematic-bypass] frame=%llu source=1411d8 object=%x mode=3 map_ready=0 branch_target=141368\n",(unsigned long long)id,object);++samples;
    }
    // Original primary callback 14131c->1a1448 builds a selected map list.
    // At 1a15a0, S2==0 takes the branch that skips every map draw.
    void terrainSelection(const uint8_t* ram,uint64_t id,uint32_t pc,uint32_t sp,uint64_t selected) noexcept {
        if(!active_||id!=active_||!emptyTerrainEnabled())return;
        if(terrainSelectorSeen_||cinematicBypassSeen_||!ram||pc!=0x1a15a0u||(sp&15)||!nativeHudRange(sp,0xf30u,0x2000000u)){terrainSelectorBad_=true;return;}
        terrainSelectorSeen_=true;const auto b=std::span<const uint8_t>(ram,0x2000000);
        const uint64_t caller=nativeHudU64(b,sp+0xf28u);if(caller!=0x141324u){terrainSelectorBad_=true;return;}
        terrainSelectorEmpty_=selected==0;if(terrainSelectorEmpty_){terrainClearStart_=sourceClear(ram);observeLiveClear(ram);}
        static unsigned samples{};if(samples<8||samples%120==0)std::fprintf(stderr,"[native-terrain-selector] frame=%llu source=1a1448 pc=1a15a0 caller=141324 selected=%llu empty=%u\n",(unsigned long long)id,(unsigned long long)selected,unsigned(terrainSelectorEmpty_));++samples;
    }
    void confirmTerrainlessClear(const uint8_t* ram)noexcept{
        // Existing exact primary end checkpoint, before immutable publication.
        if(active_&&ram&&nativeFieldEnvConsumerEnabled()){
            const auto source=std::span<const uint8_t>(ram,0x2000000u);const char* reason{};nativeEnv_=readNativeFieldEnvPlan(source,active_,&reason);
            if(!nativeEnv_){static uint64_t count{};static const char* previous{};const bool changed=previous!=reason;previous=reason;const auto w=[&](uint32_t o){return nativeEnvWord(source,0x4f57d0u+o);};
                if(++count<=8||changed||count%256==0)std::fprintf(stderr,"[native-display-env-consumer-reject] frame=%llu source=primary-end reason=%s mode=%x resolve=%u,%u,%u,%u draw=%u,%u,%u,%u origin=%u,%u depth=%u,%x,%x clear_enabled=%u\n",(unsigned long long)active_,reason?reason:"unknown",w(0xff4),w(0x1018),w(0x101c),w(0x1020),w(0x1024),w(0x1038),w(0x103c),w(0x1040),w(0x1044),w(0x1048),w(0x104c),w(0x1050),w(0x1054),w(0x1058),w(0xfe8));}
        }
        if(active_&&emptyTerrainEnabled()&&((terrainSelectorSeen_&&terrainSelectorEmpty_)||cinematicBypassSeen_)&&!terrainSelectorBad_){observeLiveClear(ram);terrainEndClear_=nativeLoadingClearDescriptorValid(terrainClearStart_)&&sourceClear(ram)==terrainClearStart_;}
    }
    void terrain(const uint8_t* ram,uint32_t owner,uint32_t cluster,uint32_t pass,uint32_t lod) noexcept {
        if(active_){observeLiveClear(ram);nativeTerrainSceneBridge.capture(ram,owner,cluster,pass,lod);}
    }
    bool hud(const uint8_t* ram,uint32_t pc,std::span<const uint32_t,32> regs,float angle,float scale) noexcept {
        if(!active_)return false;
        bool ordered=true;uint32_t caller{};
        if(nativeHudOtEnabled()){auto word=[&](uint32_t p,uint32_t& v){if(!ram||p>0x1fffffcu)return false;v=nativeHudU32(std::span<const uint8_t>(ram,0x2000000),p);return true;};caller=(pc==0x2c04c8||pc==0x2c0c28)?nativeHudAlternateOuterCaller(regs,word):nativeHudOuterCaller(regs,word);ordered=nativeHudOtLive.record(NativeHudOtKind::Sprite,hud_.stats().attempted,pc,caller);}
        const bool captured=hud_.capture(ram?std::span<const uint8_t>(ram,0x2000000):std::span<const uint8_t>{},pc,regs,angle,scale);
        if(enemyBarSolidReceipt_&&ordered&&captured&&pc==0x2a931cu&&caller==0x2b12f0u&&nativeHudOtLive.activeProducer()==0x2b0ce8u)enemyBarSolidReceipt_->markerAccepted=true;
        return ordered&&captured;
    }
    bool glyph(const uint8_t* ram,std::span<const uint32_t,32> regs) noexcept {
        if(!active_||!font_.archive)return false;
        const bool ordered=!nativeHudOtEnabled()||nativeHudOtLive.record(NativeHudOtKind::Glyph,glyphs_.stats().attempted,0x2a6708u,regs[31]);
        const bool captured=glyphs_.capture(active_,hud_.stats().attempted,ram?std::span<const uint8_t>(ram,0x2000000):std::span<const uint8_t>{},regs);
        return ordered&&captured;
    }
    bool directGlyphMatchesFont(std::span<const uint8_t> ram,std::span<const uint32_t,32> regs)const noexcept {NativeHudGlyphTraceData d{};return active_&&decodeNativeHudGlyphTrace(ram,regs,d)&&matchNativeHudGlyphSource(font_,ram,d.font,d.code);
    }
    bool aerialFullSource(const uint8_t* ram,const NativeAerialFullSource& source) noexcept {if(!active_||!ram||source.frame!=active_||!nativeHudOtLive.record(NativeHudOtKind::Sprite,hud_.stats().attempted,0x2a9754u,0x1cc3b4u))return false;return hud_.aerialFullSource({ram,0x2000000},source)&&nativeHudOtLive.sealNativeAerial(0x1cbe40u);}
    bool aerialSource(const uint8_t* ram,uint32_t pc,std::span<const uint32_t,32> regs) noexcept{return active_&&hud_.aerialSource(ram?std::span<const uint8_t>(ram,0x2000000):std::span<const uint8_t>{},pc,regs); }
    void magicCharge(std::span<const uint32_t,32> regs) noexcept {if(active_)hud_.magicCharge(regs);}
    void playerHealth(const uint8_t* ram,std::span<const uint32_t,32> regs) noexcept {
        if(active_&&font_.archive){if(nativeHudOtEnabled())nativeHudOtLive.record(NativeHudOtKind::HealthSolid,0,0x2bb1c0u,regs[31]);playerHealth_.capture(active_,hud_.stats().attempted,glyphs_.stats().attempted,ram?std::span<const uint8_t>(ram,0x2000000):std::span<const uint8_t>{},regs);}
    }
    void enemyBar(const uint8_t* ram,std::span<const uint32_t,32> regs) noexcept {
        enemyBarSolidReceipt_.reset();if(active_&&font_.archive){const bool ordered=!nativeHudOtEnabled()||nativeHudOtLive.record(NativeHudOtKind::EnemyBar,enemyBars_.stats().attempted,0x2b10f4u,regs[31]);const auto hs=hud_.stats();const auto gs=glyphs_.stats();const auto bytes=ram?std::span<const uint8_t>(ram,0x2000000):std::span<const uint8_t>{};const bool captured=enemyBars_.capture(active_,hs.attempted,gs.attempted,bytes,regs);
            if(ordered&&captured&&nativeEnemyBarSolidDirectEnabled()&&nativeRenderExclusive()&&nativeHudOtLive.activeProducer()==0x2b0ce8u)enemyBarSolidReceipt_=NativeEnemyBarSolidReceipt::prepare(active_,bytes,regs,hs.attempted,hs.captured,gs.attempted);}
    }
    bool enemyBarMarkerSourceReady(const uint8_t* ram,std::span<const uint32_t,32> regs)noexcept{
        if(!active_||!enemyBarSolidReceipt_||!nativeEnemyBarSolidDirectEnabled()||!nativeRenderExclusive()||nativeHudOtLive.activeProducer()!=0x2b0ce8u||!ram)return false;
        const auto&r=*enemyBarSolidReceipt_;const auto bytes=std::span<const uint8_t>(ram,0x2000000);const auto sp=regs[29];const auto hs=hud_.stats();const auto gs=glyphs_.stats();return r.frame==active_&&r.enemyClass>=2&&!r.markerAccepted&&uint64_t(sp)+0xb0u==r.sp&&nativeHudRange(sp,0xb0u,bytes.size())&&nativeHudU32(bytes,sp+0x68u)==r.record&&nativeHudU32(bytes,sp+0x88u)==r.index&&hs.attempted==r.hudAttempted&&hs.captured==r.hudCaptured&&gs.attempted==r.glyphAttempted;
    }
    bool retireEnemyBarSolids(const uint8_t* ram,std::span<const uint32_t,32> regs)noexcept{
        if(!active_||!nativeEnemyBarSolidDirectEnabled()||!nativeRenderExclusive()||nativeHudOtLive.activeProducer()!=0x2b0ce8u||!enemyBarSolidReceipt_)return false;
        const auto receipt=*enemyBarSolidReceipt_;enemyBarSolidReceipt_.reset();const auto hs=hud_.stats();const auto gs=glyphs_.stats();if(!receipt.matches(active_,ram?std::span<const uint8_t>(ram,0x2000000):std::span<const uint8_t>{},regs,hs.attempted,hs.captured,gs.attempted))return false;
        static uint64_t n{};if(++n<=16||n%120==0)std::fprintf(stderr,"[native-enemy-bar-solids-direct] frame=%llu source=2b10f4 branch=2b12f0 native_quads=4 enemy_class=%u list=%u legacy_solids=0 occurrence=%llu\n",(unsigned long long)active_,receipt.enemyClass,receipt.index,(unsigned long long)n);return true;
    }
    void end(uint64_t id,size_t terrainAttempts,size_t hudAttempts,bool matched,std::shared_ptr<const NativeFieldBlurSceneFrame> blur={}) noexcept {
        if(!active_||active_!=id){nativeFieldScenePublication.discard(id);return;}
        active_=0;
        auto particleLines=nativeParticleLinesEnabled()?nativeParticleLineCollector.end(id,matched):nullptr;
        bool terrainOK=false,hudOK=false;
        const bool emptySource=emptyTerrainEnabled()&&((terrainSelectorSeen_&&terrainSelectorEmpty_)||cinematicBypassSeen_)&&!terrainSelectorBad_&&terrainEndClear_&&liveClearSeen_&&!liveClearBad_&&!terrainAttempts;
        if(matched){terrainOK=nativeTerrainSceneBridge.end(id,terrainAttempts,emptySource);hudOK=hud_.end(id,hudAttempts);}
        if(matched&&terrainOK&&emptySource){static unsigned samples{};if((cinematicBypassSeen_&&nativeCinematicProofEnabled())||samples<8||samples%120==0)std::fprintf(stderr,"[native-terrain-empty-source] frame=%llu source=%s selected=0 actual_draws=0 clear_matched=1\n",(unsigned long long)id,cinematicBypassSeen_?"1411d8":"1a1448");++samples;}
        if(!matched){nativeTerrainSceneBridge.abort(id);hud_.abort(id);}
        std::shared_ptr<const NativeHudSceneFrame> thisMerged;
        std::shared_ptr<const NativeHudGlyphSnapshot> thisGlyph;
        if(font_.archive){
            if(matched&&glyphs_.end(id,hudAttempts,hudOK)){
                auto g=glyphs_.latest();auto base=hud_.latest();std::shared_ptr<const NativeHudSceneFrame> merged;
                if(g&&base&&mergeNativeHudGlyphs(*base,font_,*g,merged)){thisMerged=merged;thisGlyph=g;std::lock_guard lock(mergedHudMutex_);mergedHud_=std::move(merged);
                    if(nativeSceneVerboseCapture())std::fprintf(stderr,"[native-field-scene] glyph_frame=%llu glyphs=%zu merged_hud=%zu\n",(unsigned long long)id,g->glyphs.size(),mergedHud_->draws.size());}
                else if(nativeSceneVerboseCapture())std::fprintf(stderr,"[native-field-scene] glyph merge rejected frame=%llu\n",(unsigned long long)id);
            }else glyphs_.abort(id);
        }
        std::shared_ptr<const NativeHudEnemyBarSnapshot> thisBars;
        if(font_.archive){
            if(matched&&thisGlyph&&enemyBars_.end(id,hudAttempts,thisGlyph->glyphs.size(),hudOK))thisBars=enemyBars_.latest();
            else enemyBars_.abort(id);
            if(thisBars){std::vector<NativeHudEnemyBarQuad> quads;std::vector<NativeHudEnemyBarRun> runs;const auto base=hud_.latest();
                if(thisBars->frameId!=id||!base||!thisGlyph||!nativeHudEnemyBarRuns(*thisBars,*base,*thisGlyph,quads,runs)){
                    if(nativeSceneVerboseCapture())std::fprintf(stderr,"[native-field-scene] enemy bar interleave rejected frame=%llu\n",(unsigned long long)id);thisBars.reset();}}

        }
        std::shared_ptr<const NativeHudPlayerHealthSnapshot> thisHealth;
        if(font_.archive){
            if(matched&&thisGlyph&&thisMerged&&playerHealth_.end(id,hudAttempts,thisGlyph->glyphs.size(),hudOK))thisHealth=playerHealth_.latest(id);
            else playerHealth_.abort(id);
            if(thisHealth){std::optional<NativeHudPlayerHealthPlan> plan;const auto base=hud_.latest();
                if(!base||!buildNativeHudPlayerHealthPlan(*thisHealth,*base,*thisGlyph,*thisMerged,plan)){
                    if(nativeSceneVerboseCapture())std::fprintf(stderr,"[native-field-scene] player health plan rejected frame=%llu\n",(unsigned long long)id);thisHealth.reset();}}
        }
        std::shared_ptr<const NativeHudOtPlan> otPlan;uint32_t sortedRejectLine=0;bool otPlanBuilt=false;
        if(nativeHudOtEnabled()){
            auto g=nativeFieldGradientSceneCollector.latest();const bool grad=g&&g->frameId==id&&g->enabled;
            const bool blurOn=blur&&blur->frameId==id&&(blur->enabled||!blur->glare.empty());
            const bool complete=matched&&terrainOK&&hudOK&&thisGlyph&&thisMerged&&thisBars&&thisHealth;
            otPlan=nativeHudOtLive.end(id,complete,{uint32_t(hudAttempts),uint32_t(thisGlyph?thisGlyph->glyphs.size():0),uint32_t(thisBars?thisBars->bars.size():0),uint32_t(thisHealth&&thisHealth->event),uint32_t(grad),uint32_t(blurOn)},uint32_t(particleLines?particleLines->sprites.size():0));
            NativeHudOtSortedView view;auto base=hud_.latest();otPlanBuilt=bool(otPlan);
            if(!otPlan||!base||!thisGlyph||!thisMerged||!buildNativeHudOtSortedView(*otPlan,*base,*thisGlyph,*thisMerged,thisBars.get(),thisHealth.get(),blurOn,grad,view,&sortedRejectLine,particleLines?particleLines->sprites.size():0)){
                if(nativeSceneVerboseCapture())std::fprintf(stderr,"[native-hud-ot] frame=%llu rejected=1 unknown_or_unsealed=1\n",(unsigned long long)id);otPlan.reset();
            }else if(nativeSceneVerboseCapture())std::fprintf(stderr,"[native-hud-ot] frame=%llu published=1 events=%zu\n",(unsigned long long)id,otPlan->items.size());
        }
        const bool liveSky=nativeSkyRuntimeAssetsEnabled();auto sky=nativeSkySceneCollector.latest();if(sky&&sky->frameId!=id)sky.reset();const auto skyStats=nativeSkySceneCollector.stats();
        const bool liveSkyReady=!liveSky||(liveClearSeen_&&!liveClearBad_&&(!skyStats.attempted||(sky&&sky->asset)));
        const bool sunReady=!nativeSkySunEnabled()||nativeSkySunCollector.end(id,matched);
        auto sun=nativeSkySunEnabled()?nativeSkySunCollector.latest():std::shared_ptr<const NativeSkySunFrame>{};
        if(sun&&sun->frameId!=id)sun.reset();
        const bool pauseSimpleReady=!pauseSimpleRequired_||bool(nativePauseMenuSource.joined(id));
        if(!pauseSimpleReady){static unsigned n{};if(n++<16||n%120==0)std::fprintf(stderr,"[native-pause-simple-unresolved] frame=%llu source=12b3ec no_fallback=1\n",(unsigned long long)id);}
        const bool stageReady=pauseSimpleReady&&matched&&terrainOK&&hudOK&&(!nativeFieldBlurEnabled()||blur)&&(!nativeHudOtEnabled()||otPlan)&&liveSkyReady&&sunReady;
        if(liveSky&&!liveSkyReady){static unsigned n=0;if(n++<32)std::fprintf(stderr,"[native-sky-field-reject] frame=%llu clear=%u bad=%u attempted=%llu captured=%llu\n",(unsigned long long)id,unsigned(liveClearSeen_),unsigned(liveClearBad_),(unsigned long long)skyStats.attempted,(unsigned long long)skyStats.captured);}
        if(liveSky&&stageReady){static std::array<uint8_t,4> previous{};static bool seen=false;if(!seen||previous!=clearRgba_){seen=true;previous=clearRgba_;std::fprintf(stderr,"[native-field-live-clear] frame=%llu rgba=%u,%u,%u,%u\n",(unsigned long long)id,unsigned(clearRgba_[0]),unsigned(clearRgba_[1]),unsigned(clearRgba_[2]),unsigned(clearRgba_[3]));}}
        if(nativeHudOtEnabled()){
            const auto d=nativeHudOtLive.diagnostic();const auto h=hud_.stats();const auto g=glyphs_.stats();const auto b=enemyBars_.stats();const auto t=nativeTerrainSceneBridge.stats();
            // First 16 distinct blocker signatures and periodic repeated state,
            // plus one recovery; no per-frame log flood, never alter acceptance.
            const uint32_t mask=uint32_t(matched)|(uint32_t(terrainOK)<<1)|(uint32_t(hudOK)<<2)|(uint32_t(bool(thisGlyph))<<3)|(uint32_t(bool(thisMerged))<<4)|(uint32_t(bool(thisBars))<<5)|(uint32_t(bool(thisHealth))<<6)|(uint32_t(bool(blur))<<7)|(uint32_t(otPlanBuilt)<<8)|(uint32_t(bool(otPlan))<<9);
            using Key=std::array<uint32_t,5>;const Key key{mask,unsigned(d.reason),d.pc,d.caller,sortedRejectLine};static std::array<Key,16> seen{};static size_t seenCount=0;static uint64_t rejected=0;static bool previousReady=true;
            if(!stageReady){++rejected;bool newKey=false;if(std::find(seen.begin(),seen.begin()+seenCount,key)==seen.begin()+seenCount&&seenCount<seen.size()){seen[seenCount++]=key;newKey=true;}
                if(newKey||previousReady||rejected%120==0)std::fprintf(stderr,"[native-field-ot-blocker] frame=%llu matched=%u terrain=%u hud=%u glyph=%u merged=%u bars=%u health=%u blur_required=%u blur_snapshot=%u ot_built=%u ot_sorted=%u sorted_line=%u reason=%u producer=%x pc=%x caller=%x event=%u,%u address=%x pending=%u stack=%u collected=%u committed=%u terrain_attempted=%zu rejected=%zu hud_attempted=%zu rejected=%zu glyph_attempted=%zu rejected=%zu bar_attempted=%zu rejected=%zu\n",(unsigned long long)id,unsigned(matched),unsigned(terrainOK),unsigned(hudOK),unsigned(bool(thisGlyph)),unsigned(bool(thisMerged)),unsigned(bool(thisBars)),unsigned(bool(thisHealth)),unsigned(nativeFieldBlurEnabled()),unsigned(bool(blur)),unsigned(otPlanBuilt),unsigned(bool(otPlan)),sortedRejectLine,unsigned(d.reason),d.producer,d.pc,d.caller,d.kind,d.ordinal,d.address,d.pending,d.stackDepth,d.collected,d.committed,t.attempted,t.rejectedCount(),h.attempted,h.rejected,g.attempted,g.rejected,b.attempted,b.rejected);
            }else if(!previousReady)std::fprintf(stderr,"[native-field-ot-blocker] frame=%llu recovered=1\n",(unsigned long long)id);previousReady=stageReady;
        }
        if(stageReady){
            auto skyAsset=liveSky?(sky?sky->asset:std::shared_ptr<const NativeSkyAsset>{}):sky_;
            auto gradient=nativeFieldGradientSceneCollector.latest();if(gradient&&gradient->frameId!=id)gradient.reset();
            NativeFieldSceneStage staged{id,nativeTerrainSceneBridge.latest(),hud_.latest(),thisMerged,sky,skyAsset,water_,thisGlyph,clearRgba_,gradient,thisBars,std::move(blur),thisHealth,std::move(otPlan),std::move(particleLines),cinematicBypassSeen_&&emptySource,nativePauseCapture.joined(id)};
            staged.sun=std::move(sun);staged.pauseSimple=nativePauseMenuSource.joined(id);if(staged.pauseSimple&&pauseLoadingStamp_==nativeLoadingScopeStamp()&&!(pauseLoadingStamp_&1u)){staged.pausePrimaryOwner=pauseSimpleOwner_;staged.pauseLoadingStamp=pauseLoadingStamp_;}
            if(nativeEnv_&&staged.terrain&&nativeFieldEnvPlanMatchesHost(*nativeEnv_,id,staged.terrain->viewport.x,staged.terrain->viewport.y,staged.terrain->viewport.width,staged.terrain->viewport.height,staged.clearRgba))staged.nativeEnv=nativeEnv_;
            else if(nativeEnv_){static uint64_t count{};if(++count<=8||count%256==0)std::fprintf(stderr,"[native-display-env-consumer-reject] frame=%llu source=publication reason=host-mismatch\n",(unsigned long long)id);}
            if(!nativeFieldScenePublication.stage(std::move(staged)))nativeFieldScenePublication.discard(id);
        }else nativeFieldScenePublication.discard(id);
        const auto t=nativeTerrainSceneBridge.stats();const auto h=hud_.stats();
        if(!nativeSceneVerboseCapture())return;
        std::fprintf(stderr,"[native-field-scene] frame=%llu matched=%u terrain_published=%u terrain_attempted=%zu terrain_captured=%zu terrain_dual=%zu terrain_rejected=%zu hud_published=%u hud_attempted=%zu hud_captured=%zu hud_rejected=%zu\n",(unsigned long long)id,unsigned(matched),unsigned(terrainOK),t.attempted,t.captured,t.dualVariant,t.rejectedCount(),unsigned(hudOK),h.attempted,h.captured,h.rejected);
        const auto bars=enemyBars_.stats();std::fprintf(stderr,"[native-field-scene] enemy_bars_frame=%llu attempted=%zu captured=%zu rejected=%zu published=%u\n",(unsigned long long)id,bars.attempted,bars.captured,bars.rejected,unsigned(bool(thisBars)));
        for(size_t i=0;i<t.rejected.size();++i)if(t.rejected[i])std::fprintf(stderr,"[native-field-scene] terrain_reject_reason=%zu count=%zu\n",i,t.rejected[i]);
    }
    std::array<uint8_t,4> clearRgba() const noexcept {return clearRgba_;}
    std::shared_ptr<const NativeSkyAsset> skyAsset() const noexcept {return sky_;}
    std::shared_ptr<const NativeWaterAsset> waterAsset() const noexcept {return water_;}
    std::shared_ptr<const NativeHudSceneFrame> mergedHud()const {std::lock_guard lock(mergedHudMutex_);return mergedHud_;}
    auto glyphSnapshot() const {return glyphs_.latest();}
    const NativeHudSceneBridge& hudBridge() const noexcept {return hud_;}
};
inline NativeFieldSceneCapture nativeFieldSceneCapture;
} // namespace drakengard

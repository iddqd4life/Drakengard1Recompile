#pragma once
#include "native_terrain_render_reservation_backend.h"
#include "native_boot_env_target_pool.h"
#include "native_title_preview_renderer.h"
#include "native_display_field_resolve_cut.h"
#include "native_display_main_clear_cut.h"
#include "native_loading_text_direct.h"
#include <memory>
namespace drakengard {
// Persistent raster service owner. Terrain preflight remains optional and does
// not install an EE source submitter; boot target service is independent of
// any field publication and can be provisioned before the first display.
class NativeTerrainRasterPreflight {
 struct Service {
  std::unique_ptr<NativeTerrainRenderReservationBackend> terrain;
  bool boot{},text{},installed{},joint{};
  std::atomic<bool> active{true};
 };
 std::unique_ptr<Service> state_;
 static void service(void* p) noexcept {
  auto* s=static_cast<Service*>(p);if(!s||!s->active.load(std::memory_order_acquire))return;
  if(s->boot)nativeBootEnvTargets.serviceOnRaster();
  if(s->terrain)try{s->terrain->serviceOnRaster();static bool first=true;if(first){first=false;std::fprintf(stderr,"[native-terrain-raster-service] owner=raster_worker source_submission=disabled\n");}}catch(...){/* reservation never gains fabricated completion */}
 }
 static bool requested(const char* name)noexcept{const char* s=std::getenv(name);return s&&s[0]=='1'&&!s[1]&&nativeRenderExclusive();}
public:
 NativeTerrainRasterPreflight() noexcept {
  const bool terrainWanted=requested("DRAKENGARD_NATIVE_TERRAIN_RASTER_PREFLIGHT");
  const bool bootWanted=nativeBootEnvEnabled();
  const bool textWanted=nativeTitleModalGlyphSourceRequested();
  const bool solidWanted=nativeTitleModalSolidSourceRequested();
  const bool formatterWanted=nativeTitleModalGlyphFormatterRequested();
  if(formatterWanted&&!solidWanted){hardNativeMarkFatal("title-card-formatter-requires-solid-source");return;}
  if(solidWanted&&(!textWanted||nativeTitleModalSolidBootConflict())){hardNativeMarkFatal("title-card-solid-requires-retained-text-owner-boot-off");return;}
  const bool joint=nativeBootTextJointRequested();
  if(nativeTitleModalGlyphBootConflict()){hardNativeMarkFatal("boot-and-title-card-text-source-conflict");return;}
  if(joint&&(!bootWanted||!textWanted||!hardNativeStrictEnabled()||!nativeTitlePreviewEnabled()||!nativeCardDimDiagnosticRequested()||!nativeCardDimZeroNoLegacyReaders()||!nativeFieldResolveCutEnabled()||!nativeMainClearCutEnabled()||!nativeLoadingTextDirectEnabled())){hardNativeMarkFatal("boot-text-joint-profile");return;}
  if(!terrainWanted&&!bootWanted&&!textWanted)return;
  if(!nativeRasterIdleServiceSupported()){if(joint)hardNativeMarkFatal("boot-text-joint-raster-owner");std::fprintf(stderr,"[native-raster-preflight] unavailable=platform_no_owner source_submission=disabled boot_target=0\n");return;}
  try{
   state_=std::make_unique<Service>();state_->joint=joint;
   runGpuTask([&]{
    if(terrainWanted){auto terrain=std::make_unique<NativeTerrainRenderReservationBackend>();if(terrain->provisionOnRaster(1))state_->terrain=std::move(terrain);}
    if(bootWanted)state_->boot=nativeBootEnvTargets.provisionOnRaster();
    if(textWanted)state_->text=provisionNativeTitleModalGlyphOnRaster();
    if(joint&&(!state_->boot||!state_->text)){
     if(state_->terrain)state_->terrain->closePreflightOnRaster();if(state_->boot)nativeBootEnvTargets.closeOnRaster();if(state_->text)closeNativeTitleModalGlyphPreflightOnRaster();
     hardNativeMarkFatal("boot-text-joint-provision");return;
    }
    if(!state_->terrain&&!state_->boot&&!state_->text)return;
    state_->installed=installNativeRasterIdleService(service,state_.get());
    if(!state_->installed){if(joint)hardNativeMarkFatal("boot-text-joint-service");if(state_->terrain)state_->terrain->closePreflightOnRaster();if(state_->boot)nativeBootEnvTargets.closeOnRaster();if(state_->text)closeNativeTitleModalGlyphPreflightOnRaster();return;}
    if(state_->terrain)nativeTerrainPreparedBackend.store(state_->terrain.get(),std::memory_order_release);
    if(joint){
     // Both actual resources and the service are installed before either EE
     // admission. Startup has not begun guest execution at this boundary.
     if(!enableNativeTitleModalGlyphPreflightOnRaster()){nativeBootEnvTargets.disableClaims();closeNativeTitleModalGlyphPreflightOnRaster();hardNativeMarkFatal("boot-text-joint-enable");return;}
     nativeBootEnvTargets.enableClaimsOnRaster();
    }else{
     if(state_->boot)nativeBootEnvTargets.enableClaimsOnRaster();
     if(state_->text&&!enableNativeTitleModalGlyphPreflightOnRaster())closeNativeTitleModalGlyphPreflightOnRaster();
    }
   });
  }catch(...){nativeBootEnvTargets.disableClaims();disableNativeTitleModalGlyphPreflight();if(joint)hardNativeMarkFatal("boot-text-joint-preflight-exception");}
  std::fprintf(stderr,"[native-terrain-raster-preflight] independent_fbo=%u service=%u source_submission=disabled\n",unsigned(state_&&state_->installed&&state_->terrain),unsigned(state_&&state_->installed));
  if(bootWanted)std::fprintf(stderr,"[native-boot-env-target-preflight] targets=%u service=%u owner=raster_worker\n",unsigned(state_&&state_->installed&&state_->boot?6:0),unsigned(state_&&state_->installed));
  if(textWanted&&!nativeTitleModalGlyphSourceGpuReady())std::fprintf(stderr,"[native-title-card-text-gpu-preflight] ready=0 source_submission=disabled\n");
  if(solidWanted&&!nativeTitleModalSolidSourceGpuReady())std::fprintf(stderr,"[native-title-card-solid-gpu-preflight] ready=0 source_submission=disabled\n");
 }
 ~NativeTerrainRasterPreflight(){
  if(!state_||!state_->installed)return;
  state_->active.store(false,std::memory_order_release);
  nativeTerrainPreparedBackend.store(nullptr,std::memory_order_release);nativeBootEnvTargets.disableClaims();disableNativeTitleModalGlyphPreflight();
  bool detached=false,closed=true;
  try{runGpuTask([&]{
    detached=removeNativeRasterIdleService(service,state_.get());
    if(detached){if(state_->terrain)closed=state_->terrain->closePreflightOnRaster()&&closed;if(state_->boot)closed=(state_->joint?nativeBootEnvTargets.closeWhenLoansReturnedOnRaster():nativeBootEnvTargets.closeOnRaster())&&closed;if(state_->text)closeNativeTitleModalGlyphPreflightOnRaster();}
   });}catch(...){closed=false;}
  // If service ownership cannot be detached, preserve callback lifetime until
  // context teardown rather than leave a pointer to freed storage.
  if(!detached||!closed)(void)state_.release();
  std::fprintf(stderr,"[native-terrain-raster-preflight] stopped=%u released=%u\n",unsigned(detached),unsigned(closed));
 }
 NativeTerrainRasterPreflight(const NativeTerrainRasterPreflight&)=delete;
 NativeTerrainRasterPreflight& operator=(const NativeTerrainRasterPreflight&)=delete;
};
}

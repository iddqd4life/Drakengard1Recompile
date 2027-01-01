#pragma once
#include "native_terrain_render_reservation_backend.h"
#include <memory>
namespace drakengard {
// Opt-in startup preflight only. No EE source accessor, no submitter, no image
// selected by presenter, no duplicate full-field render or legacy omission.
class NativeTerrainRasterPreflight {
 std::unique_ptr<NativeTerrainRenderReservationBackend> backend_;bool installed_{};
 static void service(void* p) noexcept {if(p)try{static_cast<NativeTerrainRenderReservationBackend*>(p)->serviceOnRaster();static bool first=true;if(first){first=false;std::fprintf(stderr,"[native-terrain-raster-service] owner=raster_worker source_submission=disabled\n");}}catch(...){/* reservation never gains fabricated completion */}}
public:
 NativeTerrainRasterPreflight() noexcept {
  const char* s=std::getenv("DRAKENGARD_NATIVE_TERRAIN_RASTER_PREFLIGHT");if(!s||s[0]!='1'||s[1]||!nativeRenderExclusive())return;
  if(!nativeRasterIdleServiceSupported()){std::fprintf(stderr,"[native-terrain-raster-preflight] unavailable=platform_no_owner source_submission=disabled\n");return;}
  try{backend_=std::make_unique<NativeTerrainRenderReservationBackend>();runGpuTask([&]{if(!backend_->provisionOnRaster(1))return;installed_=installNativeRasterIdleService(service,backend_.get());if(!installed_)backend_->closePreflightOnRaster();else nativeTerrainPreparedBackend.store(backend_.get(),std::memory_order_release);});}catch(...){installed_=false;}
  std::fprintf(stderr,"[native-terrain-raster-preflight] independent_fbo=%u service=%u source_submission=disabled\n",unsigned(installed_),unsigned(installed_));
 }
 ~NativeTerrainRasterPreflight(){if(!installed_)return;nativeTerrainPreparedBackend.store(nullptr,std::memory_order_release);bool detached=false,closed=false;
  try{runGpuTask([&]{detached=removeNativeRasterIdleService(service,backend_.get());if(detached)closed=backend_->closePreflightOnRaster();});}catch(...){}
  // If service ownership cannot be detached, preserve callback lifetime until
  // process context teardown rather than leave a pointer to freed storage.
  if(!detached||!closed)(void)backend_.release();
  std::fprintf(stderr,"[native-terrain-raster-preflight] stopped=%u released=%u\n",unsigned(detached),unsigned(closed));
 }
 NativeTerrainRasterPreflight(const NativeTerrainRasterPreflight&)=delete;NativeTerrainRasterPreflight& operator=(const NativeTerrainRasterPreflight&)=delete;
};
}


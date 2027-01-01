#pragma once
#include <cstdlib>
namespace drakengard {
inline bool gsCaptureTraceEnv(const char* key)noexcept{auto* v=std::getenv(key);return v&&v[0]=='1'&&v[1]=='\0';}
// Explicit isolated experimental extension. Diagnostic flags alone can
// never enable suppression. The main arm still owns all other prerequisites.
inline bool gsExperimentalBlurSkipEnabled()noexcept{static bool enabled=gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_BLUR_SKIP")&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SKIP")&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_FIELD_BLUR")&&!gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_ORDERED_CAPTURE");return enabled;}
inline bool gsExperimentalBlurScratchReleaseEnabled()noexcept{static bool enabled=gsExperimentalBlurSkipEnabled()&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SCRATCH_RELEASE");return enabled;}
inline bool gsExperimentalWaterOverwriteEnabled()noexcept{static bool enabled=gsExperimentalBlurScratchReleaseEnabled()&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_WATER_OVERWRITE");return enabled;}
inline bool gsExperimentalShortPaletteEnabled()noexcept{static bool enabled=gsExperimentalWaterOverwriteEnabled()&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SHORT_PALETTE");return enabled;}
inline bool gsOrderedGeometryEnabled()noexcept{static bool enabled=gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_ORDERED_CAPTURE")&&!gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SKIP");return enabled;}
inline bool gsOrderedNonemptyCaptureEnabled()noexcept{static bool enabled=gsOrderedGeometryEnabled()&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_ORDERED_CAPTURE_NONEMPTY");return enabled;}
inline bool gsBlurBackendReceiptEnabled()noexcept{static bool enabled=gsExperimentalBlurSkipEnabled()||(gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_BLUR_BACKEND_RECEIPT")&&!gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SKIP")&&!gsOrderedGeometryEnabled());return enabled;}
inline bool gsOtGenerationTraceEnabled()noexcept{static bool enabled=gsExperimentalBlurSkipEnabled()||(gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_OT_GENERATION_TRACE")&&!gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SKIP"));return enabled;}
inline bool gsNativePreparedTraceEnabled()noexcept{static bool enabled=gsExperimentalBlurSkipEnabled()||(gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_NATIVE_PREPARED_TRACE")&&gsOtGenerationTraceEnabled()&&!gsOrderedGeometryEnabled());return enabled;}
inline bool gsBlurSourceTraceEnabled()noexcept{static bool enabled=gsExperimentalBlurSkipEnabled()||((gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_BLUR_SOURCE_TRACE")||gsBlurBackendReceiptEnabled()||gsOtGenerationTraceEnabled())&&!gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SKIP"));return enabled;}
inline bool gsWaterPhysicalTraceEnabled()noexcept{static bool enabled=gsExperimentalWaterOverwriteEnabled()||(gsCaptureTraceEnv("DRAKENGARD_NATIVE_WATER_PHYSICAL_TRACE")&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_WATER_CLOSURE_TRACE")&&!gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SKIP"));return enabled;}
inline bool gsTitleReceiptTraceEnabled()noexcept{static bool enabled=gsCaptureTraceEnv("DRAKENGARD_NATIVE_TITLE_RECEIPT_TRACE")&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_TITLE_PREVIEW")&&!gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SKIP");return enabled;}
// Separate native title transport cutover: source receipt hooks do not enable
// the legacy GS proof/parser hooks. Exact retired title remains native-only.
inline bool gsTitleCutoverEnabled()noexcept{static const bool e=gsCaptureTraceEnv("DRAKENGARD_NATIVE_TITLE_CUTOVER")&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_RENDER_ONLY")&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_TITLE_PREVIEW")&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_TITLE_PRESENT")&&!gsTitleReceiptTraceEnabled()&&!gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SKIP")&&!gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_ORDERED_CAPTURE")&&!gsCaptureTraceEnv("DRAKENGARD_CPU_GS_WORKER")&&!std::getenv("DRAKENGARD_GS_METRICS_OUTPUT")&&!std::getenv("DRAKENGARD_CAIM_VIF_TRACE")&&!std::getenv("DRAKENGARD_FRAME_OUTPUT");return e;}
inline bool gsTitleSourceTicketEnabled()noexcept{return gsTitleReceiptTraceEnabled()||gsTitleCutoverEnabled();}
// Isolated future fail-stop trial only. Main/blur/scratch/palette prerequisites
// and actual runtime arm are separate; no ordinary raw capture compatibility.
inline bool gsExperimentalWaterSkipEnabled()noexcept{static const bool e=[] {const char* request=std::getenv("DRAKENGARD_NATIVE_WATER_CURRENT_CONSUMER_REQUEST");return gsExperimentalShortPaletteEnabled()&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_WATER_SKIP")&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_WATER_READY_TRACE")&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_WATER_CURRENT_CONSUMER_TRACE")&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_TERRAIN_VIF_LINEAGE")&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_TERRAIN_PATH1_ADMISSION")&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_SUPPRESSION_DRYRUN")&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_SCENE_NO_GS_SCANOUT")&&!gsCaptureTraceEnv("DRAKENGARD_CPU_GS_WORKER")&&!gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_ORDERED_CAPTURE")&&request&&*request;}();return e;}
inline bool gsWaterCurrentConsumerTraceEnabled()noexcept{static bool enabled=gsExperimentalWaterSkipEnabled()||(gsWaterPhysicalTraceEnabled()&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_WATER_READY_TRACE")&&gsCaptureTraceEnv("DRAKENGARD_NATIVE_WATER_CURRENT_CONSUMER_TRACE")&&!gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SKIP"));return enabled;}
inline bool hardNativeIngressProvenanceEnabled()noexcept{
#if defined(DRAKENGARD_HARD_NATIVE_GRAPHICS) && DRAKENGARD_HARD_NATIVE_GRAPHICS
 static const bool e=gsCaptureTraceEnv("DRAKENGARD_HARD_NATIVE_INGRESS_PROVENANCE")||gsCaptureTraceEnv("DRAKENGARD_HARD_NATIVE_REQUIRE_NO_GS_PRIMITIVE");return e;
#else
 return false;
#endif
}
inline bool gsCapturePacketProvenanceEnabled()noexcept{return hardNativeIngressProvenanceEnabled()||gsOrderedGeometryEnabled()||gsBlurSourceTraceEnabled()||gsWaterPhysicalTraceEnabled()||gsTitleSourceTicketEnabled();}
}


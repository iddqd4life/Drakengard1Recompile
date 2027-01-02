#pragma once
#include "native_field_env_plan.h"
#include "native_boot_text_joint_mode.h"
#include <chrono>
#include <mutex>
#include <optional>
namespace drakengard {
inline bool nativeBootEnvNoLegacyStateConsumers()noexcept {
#if defined(DRAKENGARD_HARD_NATIVE_GRAPHICS) && DRAKENGARD_HARD_NATIVE_GRAPHICS
 // Strict ingress PATH2 identity tracing and source-only OT generation are
 // allowed: they follow actual source metadata, not old framebuffer/GS state.
 // Explicit blur-source capture and every actual legacy state consumer remain
 // excluded; the original field guard is NOT relaxed.
 static const bool safe=[](){if(gsOrderedGeometryEnabled()||gsBlurBackendReceiptEnabled()||gsCaptureTraceEnv("DRAKENGARD_NATIVE_GS_BLUR_SOURCE_TRACE")||gsWaterPhysicalTraceEnabled()||gsTitleReceiptTraceEnabled())return false;
  for(const char* key:{"DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SKIP","DRAKENGARD_NATIVE_GS_SUPPRESSION_DRYRUN","DRAKENGARD_GS_METRICS_OUTPUT","DRAKENGARD_GS_FRAGMENT_OUTPUT","DRAKENGARD_GIF_SOURCE_OUTPUT","DRAKENGARD_CAIM_VIF_TRACE","DRAKENGARD_FRAME_OUTPUT","DRAKENGARD_GS_REPLAY_TICK","DRAKENGARD_GS_DISPATCH_SELF_CHECK","DRAKENGARD_GS_GPU_TEST_MODE","DRAKENGARD_GS_GPU_TEST_CYCLE","DRAKENGARD_CPU_GS_WORKER","DRAKENGARD_VIF1_THREAD","DRAKENGARD_MTVU"}){const auto* p=std::getenv(key);if(p&&*p&&std::string_view(p)!="0")return false;}return true;}();return safe&&nativeRenderExclusive();
#else
 return false;
#endif
}
inline bool nativeBootEnvEnabled()noexcept{
 static const bool e=[](){const auto* p=std::getenv("DRAKENGARD_NATIVE_BOOT_ENV_CUT");return p&&p[0]=='1'&&!p[1];}();return e&&nativeBootEnvNoLegacyStateConsumers();
}

struct NativeBootEnvKey {
 uint64_t serial{},generation{},outerFrame{};uint32_t object{},root{};
 bool operator==(const NativeBootEnvKey&)const=default;
 explicit operator bool()const noexcept{return serial&&generation&&outerFrame&&object>=0x10000u&&!(object&3u)&&object<=0x2000000u-0x1a0u&&root>=0x10000u&&!(root&15u)&&root<=0x2000000u-164u*16u;}
};
struct NativeBootEnvCommand {
 NativeBootEnvKey key;NativeFieldEnvPlan plan;uint32_t phase{};uint64_t clearQ{};NativeBootTextScope drawableScope{};
 bool operator==(const NativeBootEnvCommand&)const=default;
 explicit operator bool()const noexcept{return key&&plan&&plan.frame==key.outerFrame&&phase<=1&&(clearQ==0||clearQ==0x3f800000u)&&nativeBootTextScopeValid(drawableScope,key.outerFrame);}
};
enum class NativeBootEnvRasterStatus:uint8_t {Pending,Ready,Failed};
struct NativeBootEnvTerminal {NativeBootEnvRasterStatus status{NativeBootEnvRasterStatus::Pending};uint64_t targetEpoch{};};
// One in-flight immutable source command. The only cross-thread completion is
// terminal from the raster owner; no guest context/guest memory lives here.
class NativeBootEnvMailbox {
public:using Wake=bool(*)(void*,uint64_t)noexcept;
private:
 std::mutex mutex_;std::optional<NativeBootEnvCommand> command_;NativeBootEnvTerminal terminal_{};
 bool taken_{},rasterAvailable_{},rasterStopped_{};void* owner_{};Wake wake_{};uint64_t lastSerial_{};
public:
 void setRasterAvailable(bool available){std::lock_guard lock(mutex_);rasterAvailable_=available&&!rasterStopped_;}
 // Sticky under the same lock as availability updates. Returning an old
 // consumer-ordered loan cannot reactivate source admission during shutdown.
 void stopRasterClaims()noexcept{std::lock_guard lock(mutex_);rasterStopped_=true;rasterAvailable_=false;}
 bool rasterClaimsStopped()noexcept{std::lock_guard lock(mutex_);return rasterStopped_;}
 bool claim(const NativeBootEnvCommand& c,void* owner,Wake wake){
  std::lock_guard lock(mutex_);if(!rasterAvailable_||!c||!owner||!wake||command_||c.key.serial<=lastSerial_)return false;
  command_=c;owner_=owner;wake_=wake;lastSerial_=c.key.serial;taken_=false;terminal_={};return true;
 }
 std::optional<NativeBootEnvCommand> takePending(){std::lock_guard lock(mutex_);if(!command_||taken_||terminal_.status!=NativeBootEnvRasterStatus::Pending)return {};taken_=true;return command_;}
 bool finish(const NativeBootEnvCommand& c,NativeBootEnvRasterStatus status,uint64_t epoch){
  std::lock_guard lock(mutex_);
  if(!command_||*command_!=c||!taken_||terminal_.status!=NativeBootEnvRasterStatus::Pending||(status!=NativeBootEnvRasterStatus::Ready&&status!=NativeBootEnvRasterStatus::Failed)||(status==NativeBootEnvRasterStatus::Ready)!=bool(epoch))return false;
  terminal_={status,epoch};if(wake_(owner_,c.key.serial))return true;terminal_={NativeBootEnvRasterStatus::Failed,0};return false;
 }
 std::optional<NativeBootEnvTerminal> terminal(const NativeBootEnvCommand& c){std::lock_guard lock(mutex_);if(!command_||*command_!=c)return {};return terminal_;}
 bool retire(const NativeBootEnvCommand& c){std::lock_guard lock(mutex_);if(!command_||*command_!=c||terminal_.status!=NativeBootEnvRasterStatus::Ready)return false;command_.reset();owner_=nullptr;wake_=nullptr;return true;}
 // Called only after UI/raster thread has stopped, before runtime lifetime ends.
 void shutdown()noexcept{std::lock_guard lock(mutex_);command_.reset();owner_=nullptr;wake_=nullptr;taken_=false;rasterAvailable_=false;rasterStopped_=true;terminal_={};}
};
inline NativeBootEnvMailbox nativeBootEnvMailbox;
// Exact EE-owned display boundary marker; no RAM pointer crosses to raster.
struct NativeBootEnvDisplayBoundary {std::optional<NativeBootEnvCommand> command;uint32_t displaySp{};bool prepared{};};
inline NativeBootEnvDisplayBoundary& nativeBootEnvBoundary(){static thread_local NativeBootEnvDisplayBoundary state;return state;}
inline bool nativeBootEnvDisplayClaimActive()noexcept{return bool(nativeBootEnvBoundary().command);}
inline std::optional<NativeBootEnvCommand> nativeBootEnvCurrentCommandForDisplayEnd(uint32_t sp,uint32_t ra,uint32_t root)noexcept{
 const auto& b=nativeBootEnvBoundary();return b.command&&b.prepared&&ra==0x27f288u&&uint64_t(sp)+16u==b.displaySp&&b.command->key.root==root?b.command:std::nullopt;
}
}

#pragma once
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
namespace drakengard {
// CPU wall timers only around existing source/FBO calls. No extra fences,
// GPU queries, readback, waits, or changed rendering state.
inline bool nativeFieldPhaseProfileEnabled()noexcept{static const bool e=[](){auto* q=std::getenv("DRAKENGARD_NATIVE_FIELD_PHASES");return q&&q[0]=='1'&&!q[1];}();return e;}
class NativeFieldPhaseProfile {
 using Clock=std::chrono::steady_clock;
public:
 enum Bin{Prepare,TerrainPlan,TerrainDraw,ActorMain,ActorFbo,LateInclusive,Hud,Feedback,Particles,Count};
private:
 bool active_;uint64_t frame_;Clock::time_point start_;std::array<double,Count> ms_{};bool success_{};
public:
 explicit NativeFieldPhaseProfile(uint64_t f)noexcept:active_(f&&nativeFieldPhaseProfileEnabled()),frame_(f),start_(active_?Clock::now():Clock::time_point{}){}
 struct Scope{NativeFieldPhaseProfile* p;Bin bin;Clock::time_point start;Scope(NativeFieldPhaseProfile& a,Bin b)noexcept:p(a.active_?&a:nullptr),bin(b),start(p?Clock::now():Clock::time_point{}){}~Scope(){if(p)p->ms_[bin]+=std::chrono::duration<double,std::milli>(Clock::now()-start).count();}};
 void prepared()noexcept{if(active_)ms_[Prepare]=std::chrono::duration<double,std::milli>(Clock::now()-start_).count();}
 void ok(bool v)noexcept{success_=v;}
 ~NativeFieldPhaseProfile(){if(!active_)return;const auto total=std::chrono::duration<double,std::milli>(Clock::now()-start_).count();static uint64_t seen{},logged{};const auto n=++seen;if(logged>=256||(n>8&&n%15&&total<60.0))return;++logged;
  std::fprintf(stderr,"[native-field-phase-profile] frame=%llu success=%u total_ms=%.3f prepare_ms=%.3f terrain_plan_ms=%.3f terrain_draw_ms=%.3f actor_main_ms=%.3f actor_fbo_ms=%.3f late_inclusive_ms=%.3f hud_ms=%.3f feedback_ms=%.3f particles_ms=%.3f\n",(unsigned long long)frame_,unsigned(success_),total,ms_[Prepare],ms_[TerrainPlan],ms_[TerrainDraw],ms_[ActorMain],ms_[ActorFbo],ms_[LateInclusive],ms_[Hud],ms_[Feedback],ms_[Particles]);}
};
class NativeFieldSourceTaskProfile {
 using Clock=std::chrono::steady_clock;
public:
 enum Bin{Lease,RasterTotal,ConsumerWait,Render,Fence,Count};
private:
 bool active_;uint64_t frame_;Clock::time_point start_;std::array<double,Count> ms_{};bool success_{};
public:
 explicit NativeFieldSourceTaskProfile(uint64_t f)noexcept:active_(f&&nativeFieldPhaseProfileEnabled()),frame_(f),start_(active_?Clock::now():Clock::time_point{}){}
 struct Scope{NativeFieldSourceTaskProfile* p;Bin bin;Clock::time_point start;Scope(NativeFieldSourceTaskProfile& a,Bin b)noexcept:p(a.active_?&a:nullptr),bin(b),start(p?Clock::now():Clock::time_point{}){}~Scope(){if(p)p->ms_[bin]+=std::chrono::duration<double,std::milli>(Clock::now()-start).count();}};
 void ok(bool v)noexcept{success_=v;}
 ~NativeFieldSourceTaskProfile(){if(!active_)return;const auto total=std::chrono::duration<double,std::milli>(Clock::now()-start_).count();static uint64_t seen{},logged{};const auto n=++seen;if(logged>=256||(n>8&&n%15&&total<60.0))return;++logged;
  std::fprintf(stderr,"[native-field-source-task-profile] frame=%llu success=%u total_ms=%.3f lease_ms=%.3f raster_inclusive_ms=%.3f consumer_wait_ms=%.3f render_ms=%.3f fence_ms=%.3f\n",(unsigned long long)frame_,unsigned(success_),total,ms_[Lease],ms_[RasterTotal],ms_[ConsumerWait],ms_[Render],ms_[Fence]);}
};
}

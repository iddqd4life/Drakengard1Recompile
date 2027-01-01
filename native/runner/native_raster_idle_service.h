#pragma once
#include <chrono>
namespace drakengard {
using NativeRasterServiceFn=void(*)(void*) noexcept;
// Raster owner only. No mutex/GPU calls here; callback may submit native work
// on already-current context. One service, explicit identity and bounded ticks.
class NativeRasterIdleService {
 using Clock=std::chrono::steady_clock;
 NativeRasterServiceFn fn_{};void* context_{};Clock::time_point next_{};std::chrono::milliseconds period_{4};
public:
 bool install(NativeRasterServiceFn fn,void* context,Clock::time_point now){if(fn_||!fn||!context)return false;fn_=fn;context_=context;next_=now;return true;}
 bool remove(NativeRasterServiceFn fn,void* context){if(!fn_||fn_!=fn||context_!=context)return false;fn_=nullptr;context_=nullptr;next_={};return true;}
 bool active()const{return fn_!=nullptr;}bool due(Clock::time_point now)const{return active()&&now>=next_;}Clock::time_point next()const{return next_;}
 bool tick(Clock::time_point now){if(!due(now))return false;auto f=fn_;auto p=context_;f(p);if(fn_==f&&context_==p)next_=Clock::now()+period_;return true;}
};
}

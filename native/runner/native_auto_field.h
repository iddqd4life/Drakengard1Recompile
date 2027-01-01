#pragma once
#include <array>
#include <atomic>
#include <cstdint>
namespace drakengard {
inline std::atomic<unsigned> nativeAutoFieldSubstate{256};
inline std::atomic<bool> nativeAutoFieldReached{false};
inline void nativeAutoFieldPresented(unsigned substate) noexcept {
    if(substate==255) nativeAutoFieldReached.store(true,std::memory_order_release);
    else nativeAutoFieldSubstate.store(substate,std::memory_order_release);
}
class NativeAutoFieldRoute {
    enum class Phase { Title, Load, Route, Done };
    Phase phase_=Phase::Title;
    uint64_t start_=0, routeStart_=0, release_=0;
    bool started_=false;
    unsigned next_=0;
    uint16_t held_=0xffff;
    struct Tap {uint64_t at; uint16_t mask;};
    static constexpr std::array<Tap,10> taps{{
        {0,0xbfff},{1900,0xff7f},{4000,0xbfff},{24000,0xbfff},
        {28500,0xff7f},{30400,0xff7f},{32300,0xffbf},{34200,0xbfff},{36100,0xbfff},{43000,0xbfff}
    }};
public:
    uint16_t sample(uint64_t now,bool enabled,bool exclusive,bool fileControl,
                    unsigned substate,bool field) noexcept {
        if(phase_==Phase::Done)return 0xffff;
        if(!enabled || !exclusive || fileControl || field) {phase_=Phase::Done;return 0xffff;}
        if(!started_){started_=true;start_=now;}
        if(now-start_>=180000){phase_=Phase::Done;return 0xffff;}
        if(now<release_)return held_;
        held_=0xffff;
        if(phase_==Phase::Title) {
            if(substate!=2)return 0xffff;
            phase_=Phase::Load;held_=0xfff7;release_=now+145;return held_;
        }
        if(phase_==Phase::Load) {
            if(substate!=6)return 0xffff;
            phase_=Phase::Route;routeStart_=now;
        }
        if(phase_==Phase::Route) {
            if(next_==taps.size()) {phase_=Phase::Done;return 0xffff;}
            if(now-routeStart_>=taps[next_].at) {
                held_=taps[next_++].mask;release_=now+145;return held_;
            }
        }
        return 0xffff;
    }
};
}

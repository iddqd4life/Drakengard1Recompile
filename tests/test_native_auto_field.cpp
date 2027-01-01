#include "../native/runner/native_auto_field.h"
#include <cassert>
using drakengard::NativeAutoFieldRoute;
int main() {
    NativeAutoFieldRoute disabled, nonexclusive, file, timeout, route, handoff;
    assert(disabled.sample(0,false,true,false,2,false)==0xffff);
    assert(nonexclusive.sample(0,true,false,false,2,false)==0xffff);
    assert(file.sample(0,true,true,true,2,false)==0xffff);
    assert(timeout.sample(0,true,true,false,0,false)==0xffff);
    assert(timeout.sample(180000,true,true,false,2,false)==0xffff);
    assert(route.sample(0,true,true,false,6,false)==0xffff);
    assert(route.sample(10,true,true,false,2,false)==0xfff7);
    assert(route.sample(100,true,true,false,6,false)==0xfff7);
    assert(route.sample(155,true,true,false,0,false)==0xffff);
    constexpr std::array<uint64_t,10> times{0,1900,4000,24000,28500,30400,32300,34200,36100,43000};
    constexpr std::array<uint16_t,10> masks{0xbfff,0xff7f,0xbfff,0xbfff,0xff7f,0xff7f,0xffbf,0xbfff,0xbfff,0xbfff};
    for(unsigned i=0;i<times.size();++i) {
        const auto at=1000+times[i];
        if(i) assert(route.sample(at-1,true,true,false,6,false)==0xffff);
        assert(route.sample(at,true,true,false,6,false)==masks[i]);
        assert(route.sample(at+144,true,true,false,6,false)==masks[i]);
        assert(route.sample(at+145,true,true,false,6,false)==0xffff);
    }
    assert(handoff.sample(0,true,true,false,2,false)==0xfff7);
    assert(handoff.sample(10,true,true,false,6,true)==0xffff);
    assert(handoff.sample(1000,true,true,false,6,false)==0xffff);
}

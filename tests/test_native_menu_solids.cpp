#include "../native/runner/native_menu_solids.h"
#include <cassert>
#include <vector>
int main() {
    drakengard::NativeMenuSolidCollector c;
    std::vector<uint8_t> ram(0x2000);
    int16_t colors[8]={40,30,20,170,108,70,0,0};
    std::memcpy(ram.data()+0x100+0xc58,colors,sizeof(colors));
    c.begin(1);
    assert(c.capture(1,ram,0x1234,0x100,0,12,34));
    assert(!c.capture(2,ram,0x1234,0x100,0,12,34));
    auto f=c.end(1);
    assert(f&&f->solids.size()==1&&f->solids[0].colors[0]==40&&f->solids[0].colors[4]==108);
    c.begin(3);
    assert(!c.capture(3,ram,0,0x1fff,0,0,0));
    assert(!c.end(3));
    c.begin(6);
    assert(!c.capture(6,std::span<const uint8_t>(ram.data(),0xd67),0,0x100,0,0,0));
    assert(!c.end(6));
    c.begin(4);
    assert(!c.end(5));
}

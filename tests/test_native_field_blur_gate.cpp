#include "../native/runner/native_field_blur_snapshot.h"
#include <cassert>
#include <vector>

int main() {
    using namespace drakengard;
    std::vector<uint8_t> ram(0x500000);
    auto write = [&](uint32_t p, uint32_t v) {
        for (unsigned n=0;n<4;++n) ram[p+n]=uint8_t(v>>(8*n));
    };
    constexpr uint32_t block=0x410e28, effect=0x420000;
    write(block,0x3f800000);
    write(block+4,effect);
    for (uint32_t type=0;type<=5;++type) {
        NativeFieldBlurCollector collector;
        NativeFieldBlurSceneFrame frame;
        write(effect,type);
        assert(collector.begin(1));
        const bool gate=collector.gate(1,ram,0x1a09e4,0x141440);
        assert(gate==(type==0||type==2||type==3||type==5));
        const bool complete=collector.end(1,true,frame);
        assert(complete==(type==0||type==5));
        if(complete) assert(!frame.enabled&&validNativeFieldBlurSceneFrame(frame));
    }
    NativeFieldBlurSceneFrame disabled;
    disabled.frameId=1;disabled.colorOverlay=true;
    assert(!validNativeFieldBlurSceneFrame(disabled));
    NativeFieldBlurSnapshot snap;
    snap.frameId=1;snap.colorOverlay=true;
    assert(!validNativeFieldBlurSnapshot(snap));
    auto write64=[&](uint32_t p,uint64_t v){write(p,uint32_t(v));write(p+4,uint32_t(v>>32));};
    write(effect,2);
    write(0x4f6810,640);write(0x4f6814,480);
    write64(0x4f6ba0,0xa0050);
    write64(0x4f6bc0,0x01df0000027f0000ull);
    constexpr uint32_t packet=0x440000,tail=0x450000,root=0x460000;
    constexpr uint32_t after=packet+16+689*16+16,g=packet+16;
    auto prepare=[&] {
        write(0x4f9250,root);write(0x4f9254,packet);
        write(0x4f9258+151*4,tail);
    };
    auto packetReady=[&] {
        write(packet,0x100002b1);write(0x4f9254,after+16);
        write(0x4f9258+151*4,after);
        write64(tail,(uint64_t(packet)<<32)|0x20000000u);
        write64(after-16,(uint64_t(0x4f6b80)<<32)|0x50000000u);
        write64(g,0x1000000000000007ull);write64(g+8,0xe);
        write64(g+0x18,0x3f);write64(g+0x28,0x4f);
        write(g+0x40,0x80282828);write(g+0x44,0x80100808);
    };
    for(unsigned scenario=0;scenario<12;++scenario) {
        NativeFieldBlurCollector collector;
        NativeFieldBlurSceneFrame frame;
        prepare();
        assert(collector.begin(1));
        assert(collector.gate(1,ram,0x1a09e4,0x141440));
        collector.unsupported(1);
        if(scenario==10) collector.unsupported(1);
        auto args=[&](uint32_t ra=0x232c78) {
            collector.overlayArguments(1,ram,0x2328a4,ra,151,0x80282828,0x80100808);
        };
        auto composite=[&](uint32_t ra=0x232be8) {
            return collector.composite(1,0x231ef8,ra,0x01df0000027f0000ull,
                0x466f50,0xa0050,640*16,480*16,0x40808080,0x40808080);
        };
        if(scenario!=1) args();
        if(scenario==2) args();
        if(scenario==3) args(0xdead);
        if(scenario==4) collector.overlayReceipt(1,ram,0x1a0b48);
        else if(scenario!=1 && scenario!=2 && scenario!=3 && scenario!=5 && scenario!=10) {
            if(scenario==8) assert(!collector.composite(1,0x231ef8,0x232be8,
                0x01df0000027f0000ull,0x466f50,0xa0050,640*16,480*16,0,0x40808080));
            else assert(composite());
            if(scenario==6) assert(!composite());
            if(scenario==7) assert(!composite(0xdead));
        }
        packetReady();
        collector.overlayReceipt(1,ram,scenario==9?0xdead:0x1a0b48);
        if(scenario==11) collector.overlayReceipt(1,ram,0x1a0b48);
        const bool ok=collector.end(1,true,frame);
        assert(ok==(scenario==0));
        if(ok) assert(frame.enabled&&frame.colorOverlay&&validNativeFieldBlurSceneFrame(frame));
    }
}

#include "../native/runner/native_water_assets.h"
#include <cassert>
#include <iostream>
#include <iterator>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
int main(int argc,char** argv){
    using namespace native_terrain;
    WaterAnimation a;
    assert(waterAnimation(9.7f,0,a));
    assert(a.uv[0][0]==419 && a.uv[0][1]==98 && a.uv[1][0]==190 && a.uv[1][1]==266 && a.uv[2][0]==525 && a.uv[2][1]==31);
    assert(waterAnimation(0.f,0,a));
    assert(a.uv[0][0]==64 && a.uv[0][1]==64);
    assert(waterFirst(100,64)==50);
    assert(waterNext(20,50,64)==65 && waterNext(100,50,64)==25);
    std::vector<uint8_t> ram(0x549f90);
    auto put=[&](size_t o,uint32_t v){for(int i=0;i<4;++i)ram[o+i]=uint8_t(v>>(8*i));};
    assert(!waterAnimationFromRam(ram,a));
    put(0x466cb8,0x549f80);put(0x549f8c,0x22b5a4);put(0x466cbc,std::bit_cast<uint32_t>(9.7f));
    assert(waterAnimationFromRam(ram,a) && a.uv[2][1]==31);
    WaterSource s;
    assert(!parseWaterSource(std::span<const uint8_t>{},s));
    if(argc>1 && std::string_view(argv[1])!="--stdin") {
        drakengard::NativeWaterAsset asset;std::string error;
        assert(drakengard::loadNativeWaterBundle(argv[1],asset,&error));
        assert(asset.zim.size()==drakengard::nativeWaterZimSize);
        auto corrupted=asset.zim;corrupted.back()^=1;
        assert(!drakengard::parseNativeWaterBundle(corrupted,asset));
    } else if(argc>1){
#ifdef _WIN32
        _setmode(_fileno(stdin),_O_BINARY);
#endif
        std::cin.sync_with_stdio(false);
        std::vector<uint8_t> b((std::istreambuf_iterator<char>(std::cin)),{});
        assert(parseWaterSource(b,s));
        drakengard::NativeWaterAsset asset;assert(drakengard::parseNativeWaterBundle(b,asset));
        std::cout<<"Original water source: 2 index images + 2 CLUTs validated\n";
    }
    std::cout<<"Water animation, bounds and blend reference passed\n";
}




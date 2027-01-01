#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "gs_gpu_wgl.h"
#include "native_model_pass.h"
#include "native_hud_glyph_snapshot.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <string_view>
#include <vector>
#include <GL/gl.h>

int main(int argc,char** argv){
    using namespace drakengard;
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
    try{
        if(argc!=5&&argc!=6&&argc!=8&&argc!=10){std::cerr<<"usage: native_field_replay <snapshot> <private-kvm-bundle> <original-iso> <output.ppm> [nearest|fog-nearest|fog-linear|dual|clip|geometry [same-frame-sky-snapshot private-sky-bundle [same-frame-glyph-snapshot original-boot-elf]]]\n";return 2;}
        auto mode=NativeTerrainSceneMode::DualShadedFogApproxLinearRepeat;
        if(argc>=6){std::string_view m=argv[5];if(m=="nearest")mode=NativeTerrainSceneMode::TextureApproxNearestRepeat;else if(m=="fog-nearest")mode=NativeTerrainSceneMode::PlainModulateFogApproxNearestRepeat;else if(m=="dual")mode=NativeTerrainSceneMode::DualShadedFogApproxLinearRepeat;else if(m=="clip")mode=NativeTerrainSceneMode::DualShadedFogApproxLinearRepeatNativeClip;else if(m=="geometry")mode=NativeTerrainSceneMode::GeometryDiagnostic;else if(m=="fog-linear")mode=NativeTerrainSceneMode::PlainModulateFogApproxLinearRepeat;else throw std::runtime_error("Unknown diagnostic mode");}
        if(std::filesystem::exists(argv[4]))throw std::runtime_error("Will not overwrite existing output");
        std::ifstream in(argv[1],std::ios::binary|std::ios::ate);auto n=in.tellg();
        if(!in||n<=0||n>80*1024*1024+8)throw std::runtime_error("Invalid snapshot length");
        std::vector<uint8_t> bytes(static_cast<size_t>(n));in.seekg(0);in.read(reinterpret_cast<char*>(bytes.data()),n);if(!in)throw std::runtime_error("Snapshot read failed");
        NativeTerrainSceneBridge terrain;NativeHudSceneBridge hud;std::string err;
        if(!preloadNativeFieldTerrainBundle(terrain,argv[2]))throw std::runtime_error("Private KVM bundle mismatch");
        auto h=preloadNativeHudFieldFromIso(hud,argv[3],&err);if(!h)throw std::runtime_error(err);
        std::array<NativeHudArchiveRef,2> archives{h.d2d,h.mapA1};NativeFieldSnapshot frame;
        if(!decodeNativeFieldSnapshot(bytes,terrain,archives,frame))throw std::runtime_error("Incomplete or mismatched snapshot");
        NativeSkySnapshot sky;NativeSkyAsset skyAsset;const bool withSky=argc>=8;
        if(withSky){
            std::ifstream skyFile(argv[6],std::ios::binary|std::ios::ate);auto sn=skyFile.tellg();
            if(!skyFile||sn!=624)throw std::runtime_error("Invalid sky snapshot size");
            std::array<uint8_t,624> sb{};skyFile.seekg(0);skyFile.read(reinterpret_cast<char*>(sb.data()),sb.size());
            if(!skyFile||!decodeNativeSkySnapshot(sb,sky)||sky.frameId!=frame.actors->frameId)throw std::runtime_error("Sky snapshot frame ID or checksum mismatch");
            if(!loadNativeSkyBundle(argv[7],skyAsset,&err)||skyAsset.clearRgba!=frame.clearRgba)throw std::runtime_error("Sky resource / captured clear parameter mismatch");
        }
        std::shared_ptr<const NativeHudSceneFrame> baseHud=frame.hud;NativeHudGlyphSnapshot glyph;
        if(argc==10){
            auto read=[](const char* path,size_t limit){std::ifstream f(path,std::ios::binary|std::ios::ate);auto n=f.tellg();if(!f||n<=0||uint64_t(n)>limit)throw std::runtime_error("Invalid private glyph/font input length");std::vector<uint8_t> b(static_cast<size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);if(!f)throw std::runtime_error("Private glyph/font input read failed");return b;};
            const auto glyphBytes=read(argv[8],1024*1024),elf=read(argv[9],64*1024*1024);
            NativeHudBuiltinFont font;std::shared_ptr<const NativeHudSceneFrame> merged;
            if(!importNativeHudBuiltinFont(elf,font)||!decodeNativeHudGlyphSnapshot(glyphBytes,glyph)||!mergeNativeHudGlyphs(*frame.hud,font,glyph,merged))throw std::runtime_error("Original font or same-frame glyph metadata mismatch");
            std::cerr<<"[native-glyph-pass] merged glyphs="<<merged->draws.size()-frame.hud->draws.size()<<" frame="<<merged->frameId<<'\n';frame.hud=std::move(merged);
        }
        NativeHudEnemyBarSnapshot enemyBars;bool withEnemyBars=false;
        if(const auto* path=std::getenv("DRAKENGARD_NATIVE_FIELD_ENEMY_BAR_SNAPSHOT");path&&*path){
            if(argc!=10)throw std::runtime_error("Enemy bar replay requires exact same-frame glyph metadata");
            std::ifstream f(path,std::ios::binary|std::ios::ate);auto n=f.tellg();if(!f||n<36||n>36+128*64)throw std::runtime_error("Invalid enemy bar metadata length");
            std::vector<uint8_t> b(static_cast<size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);
            if(!f||!decodeNativeHudEnemyBarSnapshot(b,enemyBars)||enemyBars.frameId!=frame.actors->frameId)throw std::runtime_error("Enemy bar snapshot mismatch");withEnemyBars=true;
        }
        NativeFieldGradientSceneFrame gradient;bool withGradient=false;
        if(const auto* path=std::getenv("DRAKENGARD_NATIVE_FIELD_GRADIENT_SNAPSHOT");path&&*path){
            std::ifstream f(path,std::ios::binary|std::ios::ate);auto n=f.tellg();
            if(!f||n!=native_field_gradient_snapshot_detail::Size)throw std::runtime_error("Invalid gradient metadata length");
            std::vector<uint8_t> b(static_cast<size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);
            if(!f||!decodeNativeFieldGradientSnapshot(b,gradient)||gradient.frameId!=frame.actors->frameId)throw std::runtime_error("Gradient snapshot mismatch");
            withGradient=true;
        }
        NativeFieldBlurSnapshot blur;bool withBlur=false;
        if(const auto* path=std::getenv("DRAKENGARD_NATIVE_REPLAY_BLUR_SNAPSHOT");path&&*path){
            std::ifstream f(path,std::ios::binary|std::ios::ate);auto n=f.tellg();
            if(!f||n!=native_field_blur_snapshot_detail::Size)throw std::runtime_error("Invalid blur metadata length");
            std::vector<uint8_t> b(static_cast<size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);
            if(!f||!decodeNativeFieldBlurSnapshot(b,blur)||blur.frameId!=frame.actors->frameId)throw std::runtime_error("Blur snapshot mismatch");
            if(blur.enabled&&(!withEnemyBars||argc!=10||!withGradient))throw std::runtime_error("Active blur requires same-frame pre-effect enemy marker/bar, glyph and gradient metadata");
            withBlur=true;
        }
        NativeWaterAsset waterAsset;bool withWater=false;
        if(const auto* path=std::getenv("DRAKENGARD_NATIVE_FIELD_WATER_BUNDLE");path&&*path){
            if(!loadNativeWaterBundle(path,waterAsset,&err))throw std::runtime_error(err);withWater=true;
        }
        const bool actorPlan=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_REPLAY_ACTOR_PASS_PLAN");return v&&v[0]=='1'&&v[1]=='\0';}();
        const bool scopedTerrain=[](){
            const auto one=[](const char* v){return v&&v[0]=='1'&&v[1]=='\0';};
            return one(std::getenv("DRAKENGARD_NATIVE_TERRAIN_SCOPED"))||one(std::getenv("DRAKENGARD_NATIVE_REPLAY_TERRAIN_SCOPED_BATCHES"));
        }();
        unsigned benchmarkFrames=0;
        if(const auto* raw=std::getenv("DRAKENGARD_NATIVE_FIELD_BENCH_FRAMES");raw){
            const std::string_view value(raw);const auto parsed=std::from_chars(value.data(),value.data()+value.size(),benchmarkFrames);
            if(parsed.ec!=std::errc{}||parsed.ptr!=value.data()+value.size()||benchmarkFrames<1||benchmarkFrames>120)
                throw std::runtime_error("DRAKENGARD_NATIVE_FIELD_BENCH_FRAMES must be an integer 1..120");
        }
        initializeRasterDevice();runGpuTask([&]{GpuContextScope ctx;native_model_pass_detail::State pass;
            pass.terrainRenderer.setScopedBatching(scopedTerrain);
            try{
                const auto draw=[&]{return native_model_pass_detail::drawFieldSnapshot(pass,frame,mode,withSky?&sky:nullptr,withSky?&skyAsset:nullptr,withWater?&waterAsset:nullptr,actorPlan,false,withGradient?&gradient:nullptr,withEnemyBars?&enemyBars:nullptr,baseHud.get(),argc==10?&glyph:nullptr,false,withBlur?&blur:nullptr);};
                if(benchmarkFrames){
                    constexpr unsigned warmupFrames=2;
                    for(unsigned i=0;i<warmupFrames;++i){if(!draw())throw std::runtime_error("Native benchmark warmup failed");glFinish();}
                    std::vector<double> milliseconds;milliseconds.reserve(benchmarkFrames);
                    std::string previousLog;
                    for(unsigned i=0;i<benchmarkFrames;++i){
                        // Preserve the first diagnostic and any changed/failed
                        // output; keep repeated console I/O outside timings.
                        std::ostringstream diagnostics;
                        bool ok=false;
                        struct RestoreLog {
                            std::streambuf* previous;
                            explicit RestoreLog(std::streambuf* redirect):previous(std::cerr.rdbuf(redirect)){}
                            ~RestoreLog(){std::cerr.rdbuf(previous);}
                        };
                        const auto start=std::chrono::steady_clock::now();
                        try{
                            RestoreLog buffer(diagnostics.rdbuf());ok=draw();glFinish();
                        }catch(...){std::cerr<<diagnostics.str();throw;}
                        const auto end=std::chrono::steady_clock::now();
                        milliseconds.push_back(std::chrono::duration<double,std::milli>(end-start).count());
                        auto currentLog=diagnostics.str();
                        if(!ok||currentLog!=previousLog)std::cerr<<currentLog;
                        previousLog=std::move(currentLog);
                        if(!ok)throw std::runtime_error("Native benchmark frame failed");
                    }
                    std::sort(milliseconds.begin(),milliseconds.end());
                    const size_t n=milliseconds.size();
                    const double median=(milliseconds[(n-1)/2]+milliseconds[n/2])*0.5;
                    const size_t p95=static_cast<size_t>(std::ceil(0.95*double(n)))-1;
                    std::cout<<std::fixed<<std::setprecision(3)
                        <<"[native-field-benchmark] render-only static snapshot; not gameplay FPS"
                        <<" frame="<<frame.actors->frameId<<" viewport=640x480"
                        <<" mode="<<(argc>=6?argv[5]:"dual")<<" actor_plan="<<actorPlan<<" terrain_scoped="<<scopedTerrain<<" blur="<<(withBlur&&blur.enabled)
                        <<" warmup="<<warmupFrames<<" timed="<<n
                        <<" median_ms="<<median<<" p95_ms="<<milliseconds[p95]<<" max_ms="<<milliseconds.back()<<'\n';
                }else if(!draw())throw std::runtime_error("Native replay failed");
                // One screenshot outside timed frames, as in normal replay.
                if(!native_model_pass_detail::captureFieldPpm(pass,argv[4]))throw std::runtime_error("Native replay screenshot failed");
            }
            catch(...){native_model_pass_detail::release(pass);throw;}
            native_model_pass_detail::release(pass);
        });
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

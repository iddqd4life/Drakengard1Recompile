// Standalone native HUD consumer integration test, using only synthetic FPK.
#define main nativeHudRectProbeMain
#include "test_native_hud_rect_gpu.cpp" // WGL helpers and synthetic packed asset
#undef main
#include "native_hud_scene_renderer.h"
#include <limits>
namespace drakengard {
void* gpuProc(const char* name){
    auto f=wglGetProcAddress(name);if(!f||reinterpret_cast<uintptr_t>(f)<4||reinterpret_cast<uintptr_t>(f)==UINTPTR_MAX)f=GetProcAddress(GetModuleHandleW(L"opengl32.dll"),name);
    if(!f)throw std::runtime_error(std::string("No GL entry: ")+name);return reinterpret_cast<void*>(f);
}
}
static bool syntheticPauseMarkerSourceFixture(){
    // Pure synthetic guest-RAM fixture for the capture/source boundary; this
    // builds only the documented stack/table/FPK/wZIM bytes and runs no EE.
    std::vector<uint8_t> ram(0x600000);auto w32=[&](size_t p,uint32_t v){put32(ram,p,v);};
    constexpr uint32_t sp=0x300000,gp=0x80000,menu=0x90000,texture=0x100000,pack=0x510000,actorTable=0x572920;
    constexpr size_t fpkTable=0x80,fpkData=fpkTable+37*16;
    w32(0x4fa9b4,pack);w32(pack,0x006b7066);w32(pack+8,37);w32(pack+0xc,16);w32(pack+0x10,fpkTable);w32(pack+0x14,fpkTable);w32(pack+0x28,fpkData);w32(pack+0x2c,0x100);
    for(unsigned row:{31u,32u,33u,36u})w32(pack+fpkTable+row*16,texture);
    w32(texture,0x4d495a77);w32(texture+0x2c,5u|(3u<<16));w32(texture+0x34,16);put64(ram,texture+0x38,uint64_t(20)<<20);w32(texture+0x48,0x170);w32(texture+0x4c,64);
    for(unsigned i=0;i<16;++i)ram[texture+0x160+i]=0x11;ram[texture+0x170+0xa0+4]=255;ram[texture+0x170+0xa0+7]=128;
    w32(gp-0x1b88,menu);w32(menu,1);w32(menu+4,5);w32(menu+0x14,10);
    w32(menu+0x20,std::bit_cast<uint32_t>(0.f));w32(menu+0x24,std::bit_cast<uint32_t>(10.f));w32(menu+0x28,std::bit_cast<uint32_t>(0.f));w32(menu+0x2c,std::bit_cast<uint32_t>(10.f));
    std::array<uint32_t,32> g{};g[28]=gp;g[29]=sp;g[31]=0x2aa28c;g[4]=sp+0x180;g[5]=0x4f94f0;g[6]=3;g[7]=4;g[8]=53000;g[9]=64;g[10]=g[11]=128;
    w32(g[4],texture);w32(sp,128);w32(sp+8,UINT32_MAX);w32(sp+16,UINT32_MAX);w32(sp+24,0);w32(sp+32,0);w32(sp+40,UINT32_MAX);w32(sp+48,UINT32_MAX);w32(sp+56,UINT32_MAX);w32(sp+64,0);
    w32(sp+0xa0,0x26e1d0);w32(sp+0xa8,std::bit_cast<uint32_t>(0.25f));w32(sp+0x70,actorTable);w32(sp+0x88,1);w32(sp+0x90,0);
    w32(sp+0xc0+0x64,g[6]);w32(sp+0xc0+0x68,g[7]);w32(sp+0xc0+0x6c,0);w32(sp+0xc0+0x70,1);
    w32(actorTable+0x220,1);w32(actorTable+0x20,std::bit_cast<uint32_t>(3.f));w32(actorTable+0x28,std::bit_cast<uint32_t>(4.f));w32(actorTable+0x2c,0);
    const auto bytes=std::span<const uint8_t>(ram);auto word=[&](uint32_t p,uint32_t& v){if(!nativeHudRange(p,4,bytes.size()))return false;v=nativeHudU32(bytes,p);return true;};
    uint32_t why{};auto first=nativePauseMapMarkerSource(bytes,g,0.25f,1.f,&why);if(!first){std::cerr<<"synthetic marker caller 26e1d0 rejected at source reason "<<why<<"\n";return false;}if(first->draw.gameCaller!=0x26e1d0u||first->row!=31||first->test!=0x33001u||first->draw.rect.destination!=std::array<float,4>{3,4,5,3}){std::cerr<<"synthetic marker caller 26e1d0 result mismatch\n";return false;}
    // Actor-bar caller 0x26e55c uses a pre-captured return-argument receipt.
    g[31]=0x2a9f6c;w32(sp+0xa0,0x26e55c);w32(sp+0xa8,std::bit_cast<uint32_t>(.5f));w32(sp+64,1);w32(sp+0x70,actorTable);w32(sp+0x88,1);w32(sp+0x90,0);
    g[8]=53000;g[9]=64;w32(sp+0x88,1);w32(actorTable+0x2c,1);
    auto captureG=g;captureG[29]=sp+0xc0;captureG[4]=texture;auto receipt=NativePauseMarkerArgsReceipt::capture(0x26e554u,captureG,0.5f,1.5f);
    if(!receipt){std::cerr<<"synthetic marker caller 26e55c receipt failed\n";return false;}auto actor=nativePauseMapMarkerSource(bytes,g,0.5f,1.5f,&why,&*receipt);
    if(!actor){std::cerr<<"synthetic marker caller 26e55c rejected at source reason "<<why<<"\n";return false;}if(actor->draw.gameCaller!=0x26e55cu||actor->row!=36||actor->test!=0x21001u||actor->draw.rect.transform!=std::array<float,4>{1,.5f,1.5f,0}){std::cerr<<"synthetic marker caller 26e55c result mismatch\n";return false;}
    // Entry caller 0x26e958 captures a local type-1 entry and pulse-scaled pose.
    w32(sp+0xa0,0x26e958);w32(sp+0xa8,std::bit_cast<uint32_t>(.5f));w32(sp+0x70,0x70);w32(sp+64,1);w32(sp+0x88,0);w32(sp+0x90,0);g[8]=54000;
    w32(menu+0x70,1);w32(menu+0x74,1);w32(menu+0x78,std::bit_cast<uint32_t>(3.f));w32(menu+0x7c,std::bit_cast<uint32_t>(4.f));
    captureG=g;captureG[29]=sp+0xc0;captureG[4]=texture;receipt=NativePauseMarkerArgsReceipt::capture(0x26e950u,captureG,0.5f,1.25f);
    if(!receipt){std::cerr<<"synthetic marker caller 26e958 receipt failed\n";return false;}auto entry=nativePauseMapMarkerSource(bytes,g,0.5f,1.25f,&why,&*receipt);
    if(!entry){std::cerr<<"synthetic marker caller 26e958 rejected at source reason "<<why<<"\n";return false;}
    if(entry->draw.gameCaller!=0x26e958u||entry->row!=33||entry->test!=0x33001u||entry->draw.rect.transform!=std::array<float,4>{1,.5f,1.25f,0}){std::cerr<<"synthetic marker caller 26e958 result mismatch\n";return false;}return true;
}
int main(int argc,char** argv){
    try{
        if(!syntheticPauseMarkerSourceFixture()){std::cerr<<"synthetic native pause marker source/capture fixture failed\n";return 1;}
        const bool markerOnly=argc==2&&std::string_view(argv[1])=="--pause-marker-env-off";
        // Exact authored corners are opt-in in production; enable them before
        // the first eligible drawRange call in this isolated synthetic test.
        _putenv_s("DRAKENGARD_NATIVE_SPRITE_EXACT_CORNERS",markerOnly?"0":"1");
        // Preloaded original pack, two overlapping ordered draws from the same
        // immutable archive. Use the actual collector, no raw guest packets.
        NativeHudSceneBridge bridge;auto disk=makePack();auto archive=bridge.preload(1028,disk);assert(archive);
        NativeHudSceneCollector collector;assert(collector.begin(1));
        NativeHudRectArgs a{};a.zimAddress=0x1000;a.x=a.y=2;a.w=a.h=4;a.sx=1;a.sy=0;a.sw=a.sh=1;a.red=a.green=a.blue=128;a.alpha=64;a.depth=0xffff;
        NativeHudSceneSubmission d{};d.archive=archive;d.contentId=archive->identities[0];d.sourceFunction=0x2a931c;assert(decodeNativeHudRect(a,archive->textures[0],d.rect));assert(collector.add(1,d));
        a.x=a.y=3;a.w=a.h=3;a.sx=2;a.alpha=128;d.ordinal=1;assert(decodeNativeHudRect(a,archive->textures[0],d.rect));assert(collector.add(1,d)&&collector.end(1,2));
        WNDCLASSW cls{};cls.style=CS_OWNDC;cls.lpfnWndProc=DefWindowProcW;cls.hInstance=GetModuleHandleW(nullptr);cls.lpszClassName=L"DrakengardHudSceneTestWindow";
        if(!RegisterClassW(&cls))throw std::runtime_error("register window");HWND win=CreateWindowExW(0,cls.lpszClassName,L"",WS_POPUP,0,0,8,8,nullptr,nullptr,cls.hInstance,nullptr);
        HDC dc=GetDC(win);PIXELFORMATDESCRIPTOR pfd{};pfd.nSize=sizeof pfd;pfd.nVersion=1;pfd.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL;pfd.iPixelType=PFD_TYPE_RGBA;pfd.cColorBits=32;
        int fmt=ChoosePixelFormat(dc,&pfd);if(!fmt||!SetPixelFormat(dc,fmt,&pfd))throw std::runtime_error("pixel format");HGLRC boot=wglCreateContext(dc);if(!boot||!wglMakeCurrent(dc,boot))throw std::runtime_error("bootstrap GL");
        using CreateContext=HGLRC(WINAPI*)(HDC,HGLRC,const int*);auto create=reinterpret_cast<CreateContext>(wglGetProcAddress("wglCreateContextAttribsARB"));const int attrs[]={0x2091,4,0x2092,3,0x9126,1,0};HGLRC ctx=create?create(dc,nullptr,attrs):nullptr;
        if(!ctx||!wglMakeCurrent(dc,ctx))throw std::runtime_error("GL4.3 context");wglDeleteContext(boot);
        GLuint tex=0,fbo=0;glGenTextures(1,&tex);glBindTexture(GL_TEXTURE_2D,tex);glTexImage2D(GL_TEXTURE_2D,0,0x8058,8,8,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glcall<void>("glGenFramebuffers",GLsizei(1),&fbo);glcall<void>("glBindFramebuffer",GLenum(0x8d40),fbo);glcall<void>("glFramebufferTexture2D",GLenum(0x8d40),GLenum(0x8ce0),GLenum(GL_TEXTURE_2D),tex,GLint(0));
        if(glcall<GLenum>("glCheckFramebufferStatus",GLenum(0x8d40))!=0x8cd5)throw std::runtime_error("FBO incomplete");
        glViewport(0,0,8,8);glClearColor(0,0,1,1);glClear(GL_COLOR_BUFFER_BIT);
        // Simulate arbitrary state from terrain/actor renderer, verify restore.
        glcall<void>("glBindFramebuffer",GLenum(0x8ca9),GLuint(0));glViewport(1,1,4,4);glEnable(GL_SCISSOR_TEST);glScissor(0,0,1,1);glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
        NativeHudSceneRenderer renderer;std::string err;std::array<uint8_t,8*8*4> pix{};bool pass=true;uint64_t exactFixtureFrame=100;
        auto pauseMarkerFixtures=[&](){
            // Solid synthetic 5x3 indexed4 source. Index 1 is red with alpha
            // 128; dimensions deliberately odd to exercise center truncation.
            // Expected coverage comes from authored integer half extents (2,1),
            // independently scaled edges, rotation about (2,2), and per-corner
            // truncation, followed by OpenGL pixel-center coverage. For the
            // +90 case the ordered corners are (1,4),(0,-1),(4,4),(4,-1):
            // the left edge is slanted, not a constant x=1 bbox edge. Readback
            // row masks below assume the current GL raster edge convention;
            // pixels exactly on an edge can vary with GL edge rules/driver.
            // e1d0: x[-1,6),y[0,5) -> mask 3f on rows 0..4;
            // e55c (+90): mask 0f,0f,0e,0e on rows 0..3;
            // e958 (-90): x[0,3),y[0,5) -> mask 07 on rows 0..4.
            // Source alpha 128 * modulation .5 produces 64; pause test 21001
            // writes destination alpha, while 33001 masks it (clear alpha 255).
            std::vector<uint8_t> markerBytes(8+64,0);for(unsigned i=0;i<8;++i)markerBytes[i]=0x11;
            markerBytes[8+4]=255;markerBytes[8+7]=128;
            const NativeHudTexture markerTexture{0,72,0,8,8,64,5,3,4};uint64_t markerId{};
            if(!nativeHudContentIdentity(markerBytes,markerTexture,markerId))throw std::runtime_error("marker fixed archive identity");
            auto markerArchive=std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{NativeHudLiveSourceRoot,std::move(markerBytes),{markerTexture},{markerId}});
            struct MarkerFixture{uint32_t caller,test,depth;float angle,scale;std::array<uint8_t,8> rows;uint8_t expectedInsideAlpha;};
            const std::array<MarkerFixture,3> fixtures{{
                {0x26e1d0u,0x33001u,53000u,0.f,1.5f,{0x3f,0x3f,0x3f,0x3f,0x3f,0,0,0},255},
                {0x26e55cu,0x21001u,53000u,1.57079637f,1.f,{0x0f,0x0f,0x0e,0x0e,0,0,0,0},64},
                {0x26e958u,0x33001u,54000u,-1.57079637f,1.f,{0x07,0x07,0x07,0x07,0x07,0,0,0},255}
            }};
            auto makeMarker=[&](uint32_t caller,uint32_t test,uint32_t depth,float angle,float scale){
                NativeHudSceneSubmission marker{};marker.sourceFunction=0x2a9754u;marker.gameCaller=caller;marker.pausePanelTest=test;
                marker.archive=markerArchive;marker.contentId=markerId;marker.rect.destination={2,2,5,3};marker.rect.source={0,0,5,3};
                marker.rect.rgbaScale={1,1,1,.5f};marker.rect.texture={0,8,4,5};marker.rect.textureHeight=3;marker.rect.depth=depth;
                marker.rect.transform={1,angle,scale,0};return marker;
            };
            // These three WGL fixtures manually submit to drawRange; they
            // cover renderer admission/rasterization, not NativePauseSimpleCapture
            // frame assembly. A separate RAM-only source fixture runs at main entry.
            bool fixturesPass=true;
            for(size_t fixtureIndex=0;fixtureIndex<fixtures.size();++fixtureIndex){const auto& f=fixtures[fixtureIndex];auto marker=makeMarker(f.caller,f.test,f.depth,f.angle,f.scale);
                NativeHudSceneFrame frame{exactFixtureFrame++,{marker}};
                glcall<void>("glBindFramebuffer",GLenum(0x8ca9),fbo);glDisable(GL_SCISSOR_TEST);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glClearColor(0,0,1,1);glClear(GL_COLOR_BUFFER_BIT);
                const bool stateProbe=fixtureIndex==0;
                if(stateProbe){
                    glcall<void>("glBindFramebuffer",GLenum(0x8ca9),GLuint(0));glViewport(1,2,3,4);
                    glEnable(GL_SCISSOR_TEST);glScissor(0,0,1,1);glEnable(GL_BLEND);glcall<void>("glBlendEquationSeparate",GLenum(0x800b),GLenum(0x800b));
                    glcall<void>("glBlendFuncSeparate",GLenum(GL_ONE),GLenum(GL_ZERO),GLenum(GL_ZERO),GLenum(GL_ONE));glEnable(GL_DEPTH_TEST);glDepthFunc(0x0204);glDepthMask(GL_TRUE);
                    glColorMask(GL_FALSE,GL_TRUE,GL_FALSE,GL_TRUE);
                }
                std::string markerError;const auto receipt=renderer.drawRange(frame,0,1,fbo,8,8,8,8,&markerError);
                if(!receipt.complete||receipt.drawn!=1||receipt.failed||!markerError.empty()){
                    std::cerr<<"pause marker drawRange rejected caller=0x"<<std::hex<<f.caller<<std::dec<<" angle="<<f.angle<<" scale="<<f.scale<<" error=\""<<markerError<<"\"\n";fixturesPass=false;continue;
                }
                if(stateProbe){
                    GLint restoredFbo{},viewport[4]{},blendEqRgb{},blendEqAlpha{},srcRgb{},dstRgb{},srcAlpha{},dstAlpha{},depthFunc{};GLboolean colorMask[4]{},depthWrite{};
                    glGetIntegerv(0x8ca6,&restoredFbo);glGetIntegerv(GL_VIEWPORT,viewport);glGetIntegerv(0x8009,&blendEqRgb);glGetIntegerv(0x883d,&blendEqAlpha);
                    glGetIntegerv(0x80c9,&srcRgb);glGetIntegerv(0x80c8,&dstRgb);glGetIntegerv(0x80cb,&srcAlpha);glGetIntegerv(0x80ca,&dstAlpha);glGetIntegerv(0x0b74,&depthFunc);
                    glGetBooleanv(0x0c23,colorMask);glGetBooleanv(0x0b72,&depthWrite);
                    if(restoredFbo!=0||viewport[0]!=1||viewport[1]!=2||viewport[2]!=3||viewport[3]!=4||!glIsEnabled(GL_SCISSOR_TEST)||!glIsEnabled(GL_BLEND)||!glIsEnabled(GL_DEPTH_TEST)||blendEqRgb!=0x800b||blendEqAlpha!=0x800b||srcRgb!=GL_ONE||dstRgb!=GL_ZERO||srcAlpha!=GL_ZERO||dstAlpha!=GL_ONE||depthFunc!=0x0204||!depthWrite||colorMask[0]!=GL_FALSE||colorMask[1]!=GL_TRUE||colorMask[2]!=GL_FALSE||colorMask[3]!=GL_TRUE){
                        std::cerr<<"pause marker GL state restore mismatch caller=0x"<<std::hex<<f.caller<<std::dec<<"\n";fixturesPass=false;
                    }
                }
                glcall<void>("glBindFramebuffer",GLenum(0x8ca9),fbo);glDisable(GL_SCISSOR_TEST);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
                glReadPixels(0,0,8,8,GL_RGBA,GL_UNSIGNED_BYTE,pix.data());
                for(int y=0;y<8;++y)for(int x=0;x<8;++x){const bool inside=(f.rows[y]&(1u<<x))!=0;const size_t j=((7-y)*8+x)*4;
                    const int expectedRed=inside?128:0,expectedBlue=255;
                    const int expectedAlpha=inside?f.expectedInsideAlpha:255;
                    if(std::abs(int(pix[j])-expectedRed)>1||pix[j+1]!=0||std::abs(int(pix[j+2])-expectedBlue)>1||std::abs(int(pix[j+3])-expectedAlpha)>1){
                        std::cerr<<"pause marker fixed fixture mismatch caller=0x"<<std::hex<<f.caller<<std::dec<<" angle="<<f.angle<<" scale="<<f.scale<<" size=5x3 pixel=("<<x<<","<<y<<") got=("<<int(pix[j])<<","<<int(pix[j+1])<<","<<int(pix[j+2])<<","<<int(pix[j+3])<<") expected=("<<expectedRed<<",0,"<<expectedBlue<<","<<expectedAlpha<<")\n";fixturesPass=false;break;
                    }
                }
            }
            // Validate renderer admission first, then require a failed receipt
            // and byte-identical FBO for each invalid marker field. These are
            // marker-specific gates, not assertions about ordinary HUD draws.
            struct RejectedMarker{const char* name;void(*mutate)(NativeHudSceneSubmission&);};
            const std::array<RejectedMarker,6> rejected{{
                {"wrong pausePanelTest",[](NativeHudSceneSubmission& d){d.pausePanelTest=0x21001u;}},
                {"alpha above marker admission",[](NativeHudSceneSubmission& d){d.rect.rgbaScale[3]=std::nextafter(.5f,1.f);}},
                {"depth at excluded upper bound",[](NativeHudSceneSubmission& d){d.rect.depth=54536u;}},
                {"transform mode disabled",[](NativeHudSceneSubmission& d){d.rect.transform[0]=0.f;}},
                {"nonzero transform reserved word",[](NativeHudSceneSubmission& d){d.rect.transform[3]=1.f;}},
                {"negative admitted scale",[](NativeHudSceneSubmission& d){d.rect.transform[2]=-.25f;}}
            }};
            for(const auto& test:rejected){
                auto marker=makeMarker(0x26e1d0u,0x33001u,53000u,.25f,1.f);test.mutate(marker);
                if(nativePauseStableMarkerDraw(marker)){std::cerr<<"negative marker test did not cross admission: "<<test.name<<"\n";fixturesPass=false;continue;}
                glcall<void>("glBindFramebuffer",GLenum(0x8ca9),fbo);glDisable(GL_SCISSOR_TEST);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glClearColor(.25f,.5f,.75f,.3f);glClear(GL_COLOR_BUFFER_BIT);
                std::array<uint8_t,8*8*4> before{},after{};glReadPixels(0,0,8,8,GL_RGBA,GL_UNSIGNED_BYTE,before.data());
                NativeHudSceneFrame frame{exactFixtureFrame++,{marker}};std::string rejection;const auto receipt=renderer.drawRange(frame,0,1,fbo,8,8,8,8,&rejection);
                glReadPixels(0,0,8,8,GL_RGBA,GL_UNSIGNED_BYTE,after.data());
                if(receipt.complete||receipt.drawn||receipt.failed!=1||rejection!="Unverified native pause draw source"||after!=before){
                    std::cerr<<"marker fail-closed mismatch case=\""<<test.name<<"\" receipt complete="<<receipt.complete<<" drawn="<<receipt.drawn<<" failed="<<receipt.failed<<" error=\""<<rejection<<"\" framebuffer_unchanged="<<(after==before)<<"\n";fixturesPass=false;
                }
            }
            return fixturesPass;
        };
        if(markerOnly){
            if(nativeSpriteExactCornersEnabled()){std::cerr<<"diagnostic exact-corners flag unexpectedly enabled in marker-only process\n";pass=false;}
            if(!pauseMarkerFixtures())pass=false;
            renderer.shutdown();if(glGetError()!=GL_NO_ERROR)pass=false;
            std::cout<<"Pause marker GPU exact mode with DRAKENGARD_NATIVE_SPRITE_EXACT_CORNERS=0: "<<(pass?"PASS":"FAIL")<<"\n";
            wglMakeCurrent(nullptr,nullptr);wglDeleteContext(ctx);ReleaseDC(win,dc);DestroyWindow(win);return pass?0:1;
        }
        auto result=renderer.draw(*collector.latest(),fbo,8,8,8,8,&err);
        if(!result.complete)throw std::runtime_error(err.empty()?"HUD incomplete":err);
        assert(result.drawn==2&&renderer.archiveUploads()==1);GLint restoredFbo{},viewport[4]{};glGetIntegerv(0x8ca6,&restoredFbo);glGetIntegerv(GL_VIEWPORT,viewport);
        assert(restoredFbo==0&&viewport[0]==1&&viewport[1]==1&&viewport[2]==4&&viewport[3]==4&&glIsEnabled(GL_SCISSOR_TEST)&&!glIsEnabled(GL_BLEND)&&glIsEnabled(GL_DEPTH_TEST));
        glReadPixels(0,0,8,8,GL_RGBA,GL_UNSIGNED_BYTE,pix.data());
        for(int y=0;y<8;y++)for(int x=0;x<8;x++){
            int r=0,g=0,b=255;if(x>=2&&x<6&&y>=2&&y<6){r=128;b=127;}if(x>=3&&x<6&&y>=3&&y<6){r=96;g=64;b=95;}
            size_t j=((7-y)*8+x)*4;if(std::abs(int(pix[j])-r)>1||std::abs(int(pix[j+1])-g)>1||std::abs(int(pix[j+2])-b)>1){std::cerr<<"unexpected pixel "<<x<<","<<y<<" -> "<<int(pix[j])<<","<<int(pix[j+1])<<","<<int(pix[j+2])<<"\n";pass=false;}
        }
        // Same immutable archive rendered again without duplicate upload. Empty
        // HUD frame must not touch the caller color surface or stale sprites.
        result=renderer.draw(*collector.latest(),fbo,8,8,8,8);assert(result.complete&&renderer.archiveUploads()==1);
        assert(collector.begin(2)&&collector.end(2,0));result=renderer.draw(*collector.latest(),fbo,8,8,8,8);assert(result.complete&&result.drawn==0&&renderer.archiveUploads()==1);
        // Alternate alignment mode2 = top-center, mode1 = scale X only.
        NativeHudAlternateArgs alt{};alt.pc=0x2c04c8;alt.alignment=2;alt.scaleMode=1;alt.scale=2;
        alt.rect=a;alt.rect.x=4;alt.rect.y=4;alt.rect.w=2;alt.rect.h=2;alt.rect.sx=1;alt.rect.alpha=64;
        NativeHudAlternateQuad q;assert(decodeNativeHudAlternateQuad(alt,archive->textures[0],q));
        d.ordinal=0;d.sourceFunction=alt.pc;d.rect=q.rect;d.alternateQuad=true;d.alternateAnchorOffset=q.anchorOffset;d.alternateScaleXY=q.scaleXY;d.alternateAngle=q.angle;d.alternateRotate=q.rotate;
        assert(collector.begin(3)&&collector.add(3,d)&&collector.end(3,1));
        glcall<void>("glBindFramebuffer",GLenum(0x8ca9),fbo);glDisable(GL_SCISSOR_TEST);glClear(GL_COLOR_BUFFER_BIT);
        result=renderer.draw(*collector.latest(),fbo,8,8,8,8);assert(result.complete&&result.drawn==1&&renderer.archiveUploads()==1);
        glReadPixels(0,0,8,8,GL_RGBA,GL_UNSIGNED_BYTE,pix.data());
        for(int y=0;y<8;y++)for(int x=0;x<8;x++){
            const bool inside=x>=2&&x<6&&y>=4&&y<6;const int r=inside?128:0,b=inside?127:255;
            const size_t j=((7-y)*8+x)*4;if(std::abs(int(pix[j])-r)>1||pix[j+1]!=0||std::abs(int(pix[j+2])-b)>1){std::cerr<<"alternate unexpected pixel "<<x<<","<<y<<"\n";pass=false;}
        }
        // Exercise the real public drawRange path with exact fixed framebuffer
        // fixtures. No CPU rasterization/reference renderer is involved.
        auto exactDraw=[&](float angle,float scale,const std::array<uint8_t,8>& rows,bool accepted,int32_t fx=2,int32_t fy=2,int32_t fw=4,int32_t fh=2,const char* expectedError=nullptr){
            NativeHudSceneSubmission exact{};exact.archive=archive;exact.contentId=archive->identities[0];exact.ordinal=0;
            exact.sourceFunction=0x2a931c;NativeHudRectArgs fixed{};fixed.zimAddress=0x1000;fixed.x=fx;fixed.y=fy;fixed.w=fw;fixed.h=fh;
            fixed.sx=1;fixed.sy=0;fixed.sw=1;fixed.sh=1;fixed.red=128;fixed.green=128;fixed.blue=128;fixed.alpha=64;fixed.depth=0xffff;
            if(!decodeNativeHudRect(fixed,archive->textures[0],exact.rect))throw std::runtime_error("fixed exact-corner fixture decode");
            exact.rect.destination={float(fx),float(fy),float(fw),float(fh)};exact.rect.depth=0xffff;
            exact.rect.transform={1,angle,scale,0};
            NativeHudSceneFrame frame{exactFixtureFrame++,{exact}};
            glcall<void>("glBindFramebuffer",GLenum(0x8ca9),fbo);glDisable(GL_SCISSOR_TEST);glClearColor(0,0,1,1);glClear(GL_COLOR_BUFFER_BIT);
            std::array<uint8_t,8*8*4> before{};if(!accepted)glReadPixels(0,0,8,8,GL_RGBA,GL_UNSIGNED_BYTE,before.data());
            std::string exactError;const auto receipt=renderer.drawRange(frame,0,1,fbo,8,8,8,8,&exactError);
            if(!accepted){
                if(receipt.complete||receipt.failed!=1||exactError!=expectedError){std::cerr<<"expected exact-corner rejection for x="<<fx<<" y="<<fy<<" w="<<fw<<" h="<<fh<<" angle="<<angle<<" scale="<<scale<<" got complete="<<receipt.complete<<" drawn="<<receipt.drawn<<" failed="<<receipt.failed<<" error=\""<<exactError<<"\" expected=\""<<(expectedError?expectedError:"<null>")<<"\"\n";pass=false;}
                std::array<uint8_t,8*8*4> after{};glReadPixels(0,0,8,8,GL_RGBA,GL_UNSIGNED_BYTE,after.data());
                if(after!=before){std::cerr<<"unsupported exact-corner input changed framebuffer: x="<<fx<<" y="<<fy<<" w="<<fw<<" h="<<fh<<" angle="<<angle<<" scale="<<scale<<"\n";pass=false;}
                return;
            }
            if(!receipt.complete||receipt.drawn!=1||receipt.failed||!exactError.empty()){std::cerr<<"drawRange exact-corner fixture failed for x="<<fx<<" y="<<fy<<" w="<<fw<<" h="<<fh<<" angle="<<angle<<" scale="<<scale<<" got complete="<<receipt.complete<<" drawn="<<receipt.drawn<<" failed="<<receipt.failed<<" error=\""<<exactError<<"\"\n";pass=false;return;}
            glReadPixels(0,0,8,8,GL_RGBA,GL_UNSIGNED_BYTE,pix.data());
            bool reported=false;std::array<uint8_t,8> actualRows{};
            for(int y=0;y<8;++y)for(int x=0;x<8;++x){const bool inside=(rows[y]&(1u<<x))!=0;const size_t j=((7-y)*8+x)*4;
                if(pix[j]>8)actualRows[y]|=uint8_t(1u<<x);
                if(!reported&&(std::abs(int(pix[j])-(inside?128:0))>1||pix[j+1]!=0||std::abs(int(pix[j+2])-(inside?127:255))>1)){std::cerr<<"exact-corner fixed coverage mismatch for x="<<fx<<" y="<<fy<<" w="<<fw<<" h="<<fh<<" angle="<<angle<<" scale="<<scale<<" pixel=("<<x<<","<<y<<") got=("<<int(pix[j])<<","<<int(pix[j+1])<<","<<int(pix[j+2])<<") expected=("<<(inside?128:0)<<",0,"<<(inside?127:255)<<")\n";pass=false;reported=true;}}
             if(reported)std::cerr<<"observed framebuffer row masks:";if(reported)for(auto row:actualRows)std::cerr<<" 0x"<<std::hex<<unsigned(row)<<std::dec; if(reported)std::cerr<<"\n";
        };
        // 0 angle, fractional scale, both rotation signs, and upper scale /
        // angle acceptance boundaries. Rows are authored expected coverage.
        exactDraw(0.f,1.f,{0,0x0f,0x0f,0,0,0,0,0},true);
        exactDraw(0.f,1.5f,{0x1f,0x1f,0x1f,0,0,0,0,0},true);
        exactDraw(1.57079637f,1.f,{0x07,0x07,0x06,0x06,0,0,0,0},true);
        exactDraw(-1.57079637f,1.f,{0x06,0x06,0x07,0x07,0,0,0,0},true);
        exactDraw(0.f,64.f,{0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff},true);
        exactDraw(0.f,std::bit_cast<float>(1u),{0,0,0,0,0,0,0,0},true); // minimum positive subnormal
        exactDraw(std::bit_cast<float>(0x43490f80u),0.f,{0,0,0,0,0,0,0,0},true); // max admitted angle
        // Independent expected: Python math.sin/cos (binary64) on the exact
        // float bit-pattern, authored truncation of each edge then rotated
        // corners, and OpenGL pixel-center coverage. For x=2,y=1,w=8,h=6,
        // scale=1.75, both angles quantize to (-6,2),(3,-7),(0,9),(10,0).
        // Closest pre-truncation coordinate is >0.414 from an integer, and no
        // pixel center lies on a triangle edge; masks are fixed, not GPU-derived.
        // This Python binary64 reference is NOT the old authored polynomial
        // reducer and does not establish real-game/PS2 sprite parity.
        constexpr std::array<uint8_t,8> reducerBoundaryCoverage{0xff,0xff,0x7f,0x3f,0x1f,0x0f,0x07,0x03};
        exactDraw(std::bit_cast<float>(0x3f490fd8u),1.75f,reducerBoundaryCoverage,true,2,1,8,6);
        exactDraw(std::bit_cast<float>(0x3f490fd9u),1.75f,reducerBoundaryCoverage,true,2,1,8,6);
        exactDraw(std::bit_cast<float>(0x43490f81u),1.f,{0,0,0,0,0,0,0,0},false,2,2,4,2,"Unverified authored sprite rotation range"); // first rejected float
        // Integer admission edges: extreme authored coordinate and maximum
        // width are accepted with a zero-scale collapsed sprite; first values
        // outside coordinate/size limits must fail closed without FBO writes.
        exactDraw(0.f,0.f,{0,0,0,0,0,0,0,0},true,65535,-65535,1,1);
        exactDraw(0.f,0.f,{0,0,0,0,0,0,0,0},true,2,2,65535,1);
        exactDraw(0.f,1.f,{0,0,0,0,0,0,0,0},false,65536,2,1,1,"Invalid authored integer sprite bounds");
        exactDraw(0.f,1.f,{0,0,0,0,0,0,0,0},false,2,-65536,1,1,"Invalid authored integer sprite bounds");
        exactDraw(0.f,1.f,{0,0,0,0,0,0,0,0},false,2,2,65536,1,"Invalid authored integer sprite bounds");
        exactDraw(0.f,1.f,{0,0,0,0,0,0,0,0},false,2,2,1,65536,"Invalid authored integer sprite bounds");
        // Scale and angle admission failures must not alter any framebuffer
        // byte. The comparisons use exact GL readback snapshots, not tolerance.
        exactDraw(0.f,64.00001f,{0,0,0,0,0,0,0,0},false,2,2,4,2,"Unverified authored sprite rotation range");
        exactDraw(0.f,std::numeric_limits<float>::infinity(),{0,0,0,0,0,0,0,0},false,2,2,4,2,"Unverified authored sprite rotation range");
        exactDraw(0.f,-std::numeric_limits<float>::infinity(),{0,0,0,0,0,0,0,0},false,2,2,4,2,"Unverified authored sprite rotation range");
        exactDraw(0.f,std::numeric_limits<float>::quiet_NaN(),{0,0,0,0,0,0,0,0},false,2,2,4,2,"Unverified authored sprite rotation range");
        exactDraw(std::numeric_limits<float>::infinity(),1.f,{0,0,0,0,0,0,0,0},false,2,2,4,2,"Unverified authored sprite rotation range");
        exactDraw(-std::numeric_limits<float>::infinity(),1.f,{0,0,0,0,0,0,0,0},false,2,2,4,2,"Unverified authored sprite rotation range");
        exactDraw(std::numeric_limits<float>::quiet_NaN(),1.f,{0,0,0,0,0,0,0,0},false,2,2,4,2,"Unverified authored sprite rotation range");
        // Alternate-quad exact corners use their independent anchor/scale/
        // angle fields, but still execute through the real drawRange shader.
        auto alternateExactDraw=[&](float angle,float sx,float sy,const std::array<uint8_t,8>& rows){
            NativeHudSceneSubmission exact{};exact.archive=archive;exact.contentId=archive->identities[0];exact.ordinal=0;exact.sourceFunction=0x2c04c8;
            NativeHudRectArgs fixed{};fixed.zimAddress=0x1000;fixed.x=2;fixed.y=2;fixed.w=4;fixed.h=2;
            fixed.sx=1;fixed.sy=0;fixed.sw=1;fixed.sh=1;fixed.red=128;fixed.green=128;fixed.blue=128;fixed.alpha=64;fixed.depth=0xffff;
            if(!decodeNativeHudRect(fixed,archive->textures[0],exact.rect))throw std::runtime_error("fixed alternate-corner fixture decode");
            exact.rect.destination={2,2,4,2};exact.rect.depth=0xffff;exact.alternateQuad=true;
            exact.alternateAnchorOffset={-2,-1};exact.alternateScaleXY={sx,sy};exact.alternateAngle=angle;exact.alternateRotate=true;
            NativeHudSceneFrame frame{exactFixtureFrame++,{exact}};
            glcall<void>("glBindFramebuffer",GLenum(0x8ca9),fbo);glDisable(GL_SCISSOR_TEST);glClearColor(0,0,1,1);glClear(GL_COLOR_BUFFER_BIT);
            std::string alternateError;const auto receipt=renderer.drawRange(frame,0,1,fbo,8,8,8,8,&alternateError);
            if(!receipt.complete||receipt.drawn!=1||receipt.failed||!alternateError.empty()){std::cerr<<"alternate exact drawRange rejected angle="<<angle<<" scale="<<sx<<","<<sy<<" error=\""<<alternateError<<"\"\n";pass=false;return;}
            glReadPixels(0,0,8,8,GL_RGBA,GL_UNSIGNED_BYTE,pix.data());
            for(int y=0;y<8;++y)for(int x=0;x<8;++x){const bool inside=(rows[y]&(1u<<x))!=0;const size_t j=((7-y)*8+x)*4;
                if(std::abs(int(pix[j])-(inside?128:0))>1||pix[j+1]!=0||std::abs(int(pix[j+2])-(inside?127:255))>1){std::cerr<<"alternate fixed coverage mismatch angle="<<angle<<" scale="<<sx<<","<<sy<<" pixel=("<<x<<","<<y<<") got=("<<int(pix[j])<<","<<int(pix[j+1])<<","<<int(pix[j+2])<<") expected=("<<(inside?128:0)<<",0,"<<(inside?127:255)<<")\n";pass=false;return;}}
        };
        alternateExactDraw(0.f,1.5f,.5f,{0,0x1f,0,0,0,0,0,0});
        alternateExactDraw(1.57079637f,1.f,1.f,{0x07,0x07,0x06,0x06,0,0,0,0});
        alternateExactDraw(-1.57079637f,1.f,1.f,{0x06,0x06,0x07,0x07,0,0,0,0});
        // Synthetic reserved font archive: alternating 2-bit coverage resolved
        // to RGBA before bilinear filtering. 8x8 output gives exact fractions
        // 23*(2*x+1)/16; every tap remains within the original 24x24 footprint.
        std::vector<uint8_t> fontBytes(288+64);const NativeHudTexture ft{0,288,0,288,288,64,24,24,4};
        auto covIndex=[](int x,int y){return unsigned((x&1)|((y&1)<<1));};
        for(int y=0;y<24;++y)for(int x=0;x<24;++x){const unsigned i=unsigned(y*24+x);fontBytes[i/2]|=uint8_t(covIndex(x,y)<<((i&1)*4));}
        for(unsigned i=0;i<16;++i){for(unsigned c=0;c<3;++c)fontBytes[288+i*4+c]=255;fontBytes[288+i*4+3]=NativeHudFontAlpha[i&3];}
        uint64_t fontId{};assert(nativeHudContentIdentity(fontBytes,ft,fontId));
        auto fontArchive=std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{NativeHudBuiltinFontRootIndex,fontBytes,{ft},{fontId}});
        NativeHudSceneSubmission glyph{};glyph.sourceFunction=0x2a6708;glyph.archive=fontArchive;glyph.contentId=fontId;glyph.rect.destination={0,0,8,8};glyph.rect.source={0,0,24,24};glyph.rect.rgbaScale={1,1,1,1};glyph.rect.texture={0,288,4,24};glyph.rect.textureHeight=24;glyph.rect.depth=0xffffff;
        assert(collector.begin(4)&&collector.add(4,glyph)&&collector.end(4,1));glClear(GL_COLOR_BUFFER_BIT);
        result=renderer.draw(*collector.latest(),fbo,8,8,8,8);assert(result.complete&&result.drawn==1&&result.diagnosticGlyphLinear==1&&result.diagnosticDepth==0&&renderer.archiveUploads()==2);
        glReadPixels(0,0,8,8,GL_RGBA,GL_UNSIGNED_BYTE,pix.data());
        for(int y=0;y<8;++y)for(int x=0;x<8;++x){
            const int qx=23*(2*x+1),qy=23*(2*y+1),ix=qx/16,iy=qy/16,fx=qx%16,fy=qy%16;
            auto c=[&](int u,int v){return int(NativeHudFontAlpha[covIndex(u,v)]);};
            const int lo=c(ix,iy)*(16-fx)+c(ix+1,iy)*fx,hi=c(ix,iy+1)*(16-fx)+c(ix+1,iy+1)*fx;
            const int alpha=(lo*(16-fy)+hi*fy+128)/256,expected=(255*alpha+64)/128;
            const size_t j=((7-y)*8+x)*4;
            if(std::abs(int(pix[j])-expected)>1||std::abs(int(pix[j+1])-expected)>1||pix[j+2]!=255){std::cerr<<"glyph unexpected pixel "<<x<<","<<y<<" got "<<int(pix[j])<<" expected "<<expected<<"\n";pass=false;}
        }
        // Bad footprint cannot be presented as a verified sampled glyph.
        glyph.rect.source[2]=25;assert(collector.begin(5)&&collector.add(5,glyph)&&collector.end(5,1));result=renderer.draw(*collector.latest(),fbo,8,8,8,8);assert(!result.complete&&result.failed==1&&result.drawn==0);
        // Preserve resource identity when replay assembles distinct shared_ptrs
        // for exactly equal archive bytes. Stress 70 independent versions in
        // a single frame, checking capacity, GL binding restoration, and reuse.
        NativeHudSceneSubmission cacheDraw{};cacheDraw.sourceFunction=0x2a931c;cacheDraw.archive=archive;cacheDraw.contentId=archive->identities[0];assert(decodeNativeHudRect(a,archive->textures[0],cacheDraw.rect));
        auto duplicate=std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{archive->rootIndex,archive->bytes,archive->textures,archive->identities});
        cacheDraw.archive=duplicate;NativeHudSceneFrame cacheFrame{6,{cacheDraw}};const auto initialUploads=renderer.archiveUploads();
        assert(renderer.draw(cacheFrame,fbo,8,8,8,8).complete&&renderer.archiveUploads()==initialUploads);
        cacheFrame.draws.clear();NativeHudArchiveRef firstVersion,lastVersion;
        for(unsigned i=0;i<70;++i){auto bytes=archive->bytes;bytes[0x60]=uint8_t(i+1);auto variant=std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{archive->rootIndex,std::move(bytes),archive->textures,archive->identities});
            if(!firstVersion)firstVersion=variant;lastVersion=variant;cacheDraw.archive=variant;cacheDraw.ordinal=i;cacheFrame.draws.push_back(cacheDraw);}
        result=renderer.draw(cacheFrame,fbo,8,8,8,8);assert(result.complete&&result.drawn==70&&renderer.residentArchives()==32&&renderer.archiveUploads()==initialUploads+70&&renderer.archiveEvictions()==initialUploads+70-32);
        cacheDraw.ordinal=0;cacheDraw.archive=lastVersion;cacheFrame.draws={cacheDraw};auto lastUploads=renderer.archiveUploads();assert(renderer.draw(cacheFrame,fbo,8,8,8,8).complete&&renderer.archiveUploads()==lastUploads);
        cacheDraw.archive=firstVersion;cacheFrame.draws={cacheDraw};assert(renderer.draw(cacheFrame,fbo,8,8,8,8).complete&&renderer.archiveUploads()==lastUploads+1&&renderer.residentArchives()==32);
        if(!pauseMarkerFixtures())pass=false;
        renderer.shutdown();if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL error");std::cout<<"Native HUD scene consumer: "<<(pass?"PASS":"FAIL")<<" (synthetic marker source, fixed generic/alternate/reducer coverage, pause marker callers/alpha/state/fail-closed snapshots, ordered/HUD/LRU fixtures)\n";
        wglMakeCurrent(nullptr,nullptr);wglDeleteContext(ctx);ReleaseDC(win,dc);DestroyWindow(win);return pass?0:1;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 2;}
}

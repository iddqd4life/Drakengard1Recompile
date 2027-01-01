// Standalone native HUD consumer integration test, using only synthetic FPK.
#define main nativeHudRectProbeMain
#include "test_native_hud_rect_gpu.cpp" // WGL helpers and synthetic packed asset
#undef main
#include "native_hud_scene_renderer.h"
namespace drakengard {
void* gpuProc(const char* name){
    auto f=wglGetProcAddress(name);if(!f||reinterpret_cast<uintptr_t>(f)<4||reinterpret_cast<uintptr_t>(f)==UINTPTR_MAX)f=GetProcAddress(GetModuleHandleW(L"opengl32.dll"),name);
    if(!f)throw std::runtime_error(std::string("No GL entry: ")+name);return reinterpret_cast<void*>(f);
}
}
int main(){
    try{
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
        NativeHudSceneRenderer renderer;std::string err;auto result=renderer.draw(*collector.latest(),fbo,8,8,8,8,&err);
        if(!result.complete)throw std::runtime_error(err.empty()?"HUD incomplete":err);
        assert(result.drawn==2&&renderer.archiveUploads()==1);GLint restoredFbo{},viewport[4]{};glGetIntegerv(0x8ca6,&restoredFbo);glGetIntegerv(GL_VIEWPORT,viewport);
        assert(restoredFbo==0&&viewport[0]==1&&viewport[1]==1&&viewport[2]==4&&viewport[3]==4&&glIsEnabled(GL_SCISSOR_TEST)&&!glIsEnabled(GL_BLEND)&&glIsEnabled(GL_DEPTH_TEST));
        std::array<uint8_t,8*8*4> pix{};glReadPixels(0,0,8,8,GL_RGBA,GL_UNSIGNED_BYTE,pix.data());
        bool pass=true;for(int y=0;y<8;y++)for(int x=0;x<8;x++){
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
        renderer.shutdown();if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL error");std::cout<<"Native HUD scene consumer: "<<(pass?"PASS":"FAIL")<<" (ordered alpha, 192 pixels incl alternate and verified-footprint linear glyph, existing FBO, state restored, 70-version LRU resource reuse)\n";
        wglMakeCurrent(nullptr,nullptr);wglDeleteContext(ctx);ReleaseDC(win,dc);DestroyWindow(win);return pass?0:1;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 2;}
}

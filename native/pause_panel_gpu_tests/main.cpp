#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <GL/gl.h>
#include "native_hud_scene_renderer.h"
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace drakengard {
void* gpuProc(const char* name) {
    PROC p=wglGetProcAddress(name);
    if(!p||reinterpret_cast<uintptr_t>(p)<4||reinterpret_cast<uintptr_t>(p)==UINTPTR_MAX)
        p=GetProcAddress(GetModuleHandleW(L"opengl32.dll"),name);
    if(!p)throw std::runtime_error(std::string("missing GL function: ")+name);
    return reinterpret_cast<void*>(p);
}
}

template<class R,class... A> R glcall(const char* name,A... args) {
    using Fn=R (APIENTRY*)(A...);
    return reinterpret_cast<Fn>(drakengard::gpuProc(name))(args...);
}

struct Fixture {
    const char* name;
    float scale;
    float angle;
    std::array<std::array<float,2>,4> expected;
};

static drakengard::NativeHudSceneSubmission panelReceipt(uint32_t caller=0x26d638u,uint32_t test=0x30000u,uint32_t depth=51000u) {
    using namespace drakengard;
    const NativeHudTexture texture{0,0,0,0,0,0,16,16,8};
    auto archive=std::make_shared<const NativeHudSceneArchive>(
        NativeHudSceneArchive{NativeHudLiveSourceRoot,{}, {texture},{0x1234}});
    NativeHudSceneSubmission d{};
    d.sourceFunction=0x26f9d8u;d.gameCaller=caller;d.pausePanelTest=test;
    d.contentId=0x1234;d.archive=archive;d.rect.depth=depth;
    d.rect.source={0,0,16,16};d.rect.rgbaScale={1,1,1,.5f};
    d.rect.destination={90,96,12,8};d.alternateQuad=true;
    d.alternateAnchorOffset={100,100};d.alternateScaleXY={1.5f,1.5f};
    d.alternateAngle=0;d.alternateRotate=true;
    NativePausePanelEvidence e{};
    e.frameId=7;e.generation=11;e.contentId=d.contentId;e.caller=caller;
    e.branch=caller==0x26d638u?3u:5u;e.root=0x123400u;
    e.seal=caller==0x26d638u?0x26d748u:caller==0x26dc0cu?0x26defcu:0x26ec6cu;
    e.depth=depth;e.test=test;e.scaleBits=std::bit_cast<uint32_t>(1.5f);
    e.receiptMask=0xfu;e.sourceWidth=e.sourceHeight=16;
    e.textureAddress=0x123450u;e.panelSp=0x110e0u;
    e.pivotX=e.pivotY=100;e.left=90;e.top=96;e.right=102;e.bottom=104;
    e.inputX={85,103,85,103};e.inputY={94,94,106,106};
    e.storeX=e.returnX=e.inputX;e.storeY=e.returnY=e.inputY;
    e.returnPc={0x26fe84u,0x26ff14u,0x26ffa0u,0x270010u};
    e.parentSp.fill(0x11000u);e.storeAddressX.fill(0x11018u);e.storeAddressY.fill(0x1101cu);
    d.pausePanelEvidence=e;return d;
}

static void checkPanelAdmission() {
    using namespace drakengard;
    if(!nativePauseSimplePanelDraw(panelReceipt())||
       !nativePauseSimplePanelDraw(panelReceipt(0x26dc0cu,0x53001u,51000u))||
       !nativePauseSimplePanelDraw(panelReceipt(0x26eb50u,0x33001u,55000u)))
        throw std::runtime_error("valid panel/compass source contract rejected");
    auto bad=panelReceipt(0x26eb50u,0x33001u,55000u);bad.pausePanelTest=0x53001u;
    if(nativePauseSimplePanelDraw(bad))throw std::runtime_error("compass branch/test mismatch admitted");
    bad=panelReceipt();bad.alternateQuad=false;
    if(nativePauseSimplePanelDraw(bad))throw std::runtime_error("CPU-corner panel submission admitted");
    bad=panelReceipt();bad.pausePanelEvidence.reset();
    if(nativePauseSimplePanelDraw(bad))throw std::runtime_error("missing receipt admitted");
}


// Real source variants differ in evidence kind even when authored geometry,
// frame identity and material are identical. These are isolated fixtures,
// not receipts claimed from a running game.
static drakengard::NativeHudSceneSubmission directOrObservedMap(bool direct){
    using namespace drakengard;
    auto d=panelReceipt();
    d.rect.destination={90,96,512,512};d.rect.source={0,0,512,512};
    d.alternateScaleXY={1,1};
    const NativeHudTexture texture{0,0,0,0,0,0,512,512,8};
    d.archive=std::make_shared<const NativeHudSceneArchive>(
       NativeHudSceneArchive{NativeHudLiveSourceRoot,{},{texture},{d.contentId}});
    auto& e=*d.pausePanelEvidence;
    e.sourceWidth=e.sourceHeight=512;
    e.originalAngleBits=0x40c90fdbu;e.scaleBits=std::bit_cast<uint32_t>(1.f);
    if(!direct){
        // Exact 2*pi -> 0 reduction; this observation uses its actual endpoint
        // and coordinate evidence. Direct mode below deliberately has none.
        e.right=602;e.bottom=608;e.inputX={90,602,90,602};e.inputY={96,96,608,608};
        e.storeX=e.returnX=e.inputX;e.storeY=e.returnY=e.inputY;
        return d;
    }
    e.sourceKind=NativePausePanelSourceKind::DirectSemanticSource;
    e.directSource=NativePausePanelDirectSource{512,512,0x26d630u,0x26d630u,0x26d638u,0x26d434u,
        0x26eca8u,e.panelSp,0x180080u,0x180080u,0x180090u,0x180090u};
    e.seal=e.receiptMask=e.reducedAngleBits=0;e.right=e.bottom=0;
    e.inputX={};e.inputY={};e.storeX={};e.storeY={};e.returnX={};e.returnY={};
    e.returnPc={};e.parentSp={};e.storeAddressX={};e.storeAddressY={};
    d.alternateAngle=std::bit_cast<float>(e.originalAngleBits);
    return d;
}

static void checkGpuAdmission(){
    using namespace drakengard;
    using A=NativePausePanelAdmission;
    NativeHudSceneRenderer renderer;
    struct Cleanup{NativeHudSceneRenderer& r;~Cleanup(){r.shutdown();}} cleanup{renderer};
    std::string err;
    const auto finish=[&](const NativeHudSceneFrame& f){
        for(int i=0;i<500;++i){
            const auto v=renderer.admitPausePanels(f,&err);
            if(v!=A::Pending)return v;
            Sleep(1);
        }
        throw std::runtime_error("GPU admission fence timed out in isolated test");
    };
    NativeHudSceneFrame valid{7,{panelReceipt(0x26dc0cu,0x53001u,51000u),panelReceipt(0x26eb50u,0x33001u,55000u)}};
    valid.draws[1].ordinal=valid.draws[1].pausePanelEvidence->ordinal=1;
    auto before=renderer.drawRange(valid,0,1,0,8,8,640,480,&err);
    if(before.failed!=1||before.drawn||before.complete||err.find("admission")==std::string::npos)
        throw std::runtime_error("drawRange admitted panel before GPU preflight");
    if(renderer.admitPausePanels(valid,&err)!=A::Pending||finish(valid)!=A::Ready)
        throw std::runtime_error("valid two-panel GPU proof rejected: "+err);
    if(renderer.admitPausePanels(valid,&err)!=A::Ready)
        throw std::runtime_error("identical immutable proof was not reused");

    auto bad=valid;bad.draws[0].pausePanelEvidence->originalAngleBits=std::bit_cast<uint32_t>(1.f);
    auto stale=renderer.drawRange(bad,0,1,0,8,8,640,480,&err);
    if(stale.failed!=1||stale.drawn||stale.complete||err.find("admission")==std::string::npos)
        throw std::runtime_error("same frame ID but corrupt source reused cached approval");
    const auto rejectGpu=[&](const NativeHudSceneFrame& f,const char* label){
        if(!nativePauseSimplePanelDraw(f.draws[0]))throw std::runtime_error(std::string("negative case never reached GPU: ")+label);
        if(renderer.admitPausePanels(f,&err)!=A::Pending||finish(f)!=A::Rejected||err.find("GPU evidence mismatch")==std::string::npos)
            throw std::runtime_error(std::string("invalid evidence not rejected by GPU: ")+label+" / "+err);
    };
    rejectGpu(bad,"reduced angle");
    bad=valid;++bad.draws[0].pausePanelEvidence->inputX[0];rejectGpu(bad,"edge input");
    bad=valid;++bad.draws[0].pausePanelEvidence->storeX[0];++bad.draws[0].pausePanelEvidence->returnX[0];rejectGpu(bad,"plausible wrong rotated coordinate");
    bad=valid;bad.draws[0].pausePanelEvidence->storeY[0]=bad.draws[0].pausePanelEvidence->returnY[0]=10000;rejectGpu(bad,"pivot-relative radius");

    bad=valid;bad.draws[0].pausePanelEvidence->receiptMask=7;
    if(renderer.admitPausePanels(bad,&err)!=A::Rejected)throw std::runtime_error("incomplete receipts admitted");
    bad=valid;bad.draws[0].pausePanelEvidence->frameId=6;
    if(renderer.admitPausePanels(bad,&err)!=A::Rejected)throw std::runtime_error("stale frame receipt admitted");
    if(renderer.admitPausePanels(valid,&err)!=A::Pending)throw std::runtime_error("proof never queued after reject");
    // Discard one in-flight job, then requeue the same key. No stale GPU result
    // can be adopted under a replaced/rejected key.
    renderer.discardPausePanelAdmission();
    if(renderer.admitPausePanels(valid,&err)!=A::Pending||finish(valid)!=A::Ready)
        throw std::runtime_error("requeued exact proof rejected: "+err);
    // Signed source coordinates, nonzero original angle, independent exact
    // reduction to zero. Guest source/return coordinates remain evidence only.
    auto signedReceipt=panelReceipt();
    signedReceipt.rect.destination={-10,-4,12,8};signedReceipt.alternateAnchorOffset={-2,-1};
    auto& e=*signedReceipt.pausePanelEvidence;e.pivotX=-2;e.pivotY=-1;
    e.left=-10;e.top=-4;e.right=2;e.bottom=4;e.originalAngleBits=0x40c90fdbu;
    e.inputX={-14,4,-14,4};e.inputY={-5,-5,6,6};e.storeX=e.returnX=e.inputX;e.storeY=e.returnY=e.inputY;
    NativeHudSceneFrame signedFrame{7,{signedReceipt}};
    if(renderer.admitPausePanels(signedFrame,&err)!=A::Pending||finish(signedFrame)!=A::Ready)
        throw std::runtime_error("valid signed/angle reduction proof rejected: "+err);

    NativeHudSceneFrame observedMap{7,{directOrObservedMap(false)}},directMap{7,{directOrObservedMap(true)}};
    if(renderer.admitPausePanels(observedMap,&err)!=A::Pending||finish(observedMap)!=A::Ready)
        throw std::runtime_error("valid observed-map comparison rejected: "+err);
    stale=renderer.drawRange(directMap,0,1,0,8,8,640,480,&err);
    if(stale.failed!=1||stale.drawn||stale.complete||err.find("admission")==std::string::npos)
        throw std::runtime_error("observed-mode proof reused for direct source");
    if(renderer.admitPausePanels(directMap,&err)!=A::Pending||finish(directMap)!=A::Ready)
        throw std::runtime_error("valid direct semantic map rejected: "+err);
    stale=renderer.drawRange(observedMap,0,1,0,8,8,640,480,&err);
    if(stale.failed!=1||stale.drawn||stale.complete||err.find("admission")==std::string::npos)
        throw std::runtime_error("direct-mode proof reused for observed source");
    bad=directMap;bad.draws[0].pausePanelEvidence->directSource.reset();
    if(renderer.admitPausePanels(bad,&err)!=A::Rejected)throw std::runtime_error("direct source missing actual continuation admitted");
    bad=directMap;bad.draws[0].pausePanelEvidence->directSource->resumePc=0x26d748u;
    if(renderer.admitPausePanels(bad,&err)!=A::Rejected)throw std::runtime_error("direct source fake legacy seal resume admitted");
    bad=directMap;++bad.draws[0].pausePanelEvidence->directSource->allocatorAfter;
    if(renderer.admitPausePanels(bad,&err)!=A::Rejected)throw std::runtime_error("direct source allocator advance admitted");
    bad=directMap;bad.draws[0].pausePanelEvidence->receiptMask=15;
    if(renderer.admitPausePanels(bad,&err)!=A::Rejected)throw std::runtime_error("direct source invented mask admitted");
    bad=directMap;bad.draws[0].pausePanelEvidence->storeX[0]=90;
    if(renderer.admitPausePanels(bad,&err)!=A::Rejected)throw std::runtime_error("direct source invented store admitted");
    bad=directMap;bad.draws[0].pausePanelEvidence->sourceKind=static_cast<NativePausePanelSourceKind>(9);
    if(renderer.admitPausePanels(bad,&err)!=A::Rejected)throw std::runtime_error("invalid source kind admitted");
    // Authored bounds and scale individually valid; only GPU-derived scaled
    // coordinates fall outside the formerly admitted original input domain.
    bad=directMap;auto& bd=bad.draws[0];auto& be=*bd.pausePanelEvidence;
    bd.rect.destination={-8192,-8192,512,512};bd.alternateAnchorOffset={8192,8192};bd.alternateScaleXY={64,64};
    be.left=be.top=-8192;be.pivotX=be.pivotY=8192;be.scaleBits=std::bit_cast<uint32_t>(64.f);
    rejectGpu(bad,"direct source scaled coordinate domain");
}

int main() {
    HWND window{};HDC dc{};HGLRC bootstrap{},context{};
    struct Cleanup {
        HWND& window;HDC& dc;HGLRC& bootstrap;HGLRC& context;
        ~Cleanup(){if(context){wglMakeCurrent(nullptr,nullptr);wglDeleteContext(context);}if(bootstrap)wglDeleteContext(bootstrap);if(dc&&window)ReleaseDC(window,dc);if(window)DestroyWindow(window);}
    } cleanup{window,dc,bootstrap,context};
    try {
        checkPanelAdmission();
        WNDCLASSW cls{};cls.style=CS_OWNDC;cls.lpfnWndProc=DefWindowProcW;
        cls.hInstance=GetModuleHandleW(nullptr);cls.lpszClassName=L"NativePausePanelGpuTest";
        if(!RegisterClassW(&cls))throw std::runtime_error("RegisterClassW failed");
        window=CreateWindowExW(0,cls.lpszClassName,L"",WS_POPUP,0,0,8,8,nullptr,nullptr,cls.hInstance,nullptr);
        if(!window)throw std::runtime_error("CreateWindowExW failed");
        dc=GetDC(window);PIXELFORMATDESCRIPTOR pfd{};pfd.nSize=sizeof pfd;pfd.nVersion=1;
        pfd.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL;pfd.iPixelType=PFD_TYPE_RGBA;pfd.cColorBits=32;
        const int format=ChoosePixelFormat(dc,&pfd);
        if(!format||!SetPixelFormat(dc,format,&pfd))throw std::runtime_error("WGL pixel format failed");
        bootstrap=wglCreateContext(dc);
        if(!bootstrap||!wglMakeCurrent(dc,bootstrap))throw std::runtime_error("WGL bootstrap failed");
        using CreateContext=HGLRC(WINAPI*)(HDC,HGLRC,const int*);
        auto create=reinterpret_cast<CreateContext>(wglGetProcAddress("wglCreateContextAttribsARB"));
        const int attrs[]={0x2091,4,0x2092,3,0x9126,1,0};
        context=create?create(dc,nullptr,attrs):nullptr;
        if(!context||!wglMakeCurrent(dc,context))throw std::runtime_error("OpenGL 4.3 core WGL context unavailable");
        wglDeleteContext(bootstrap);bootstrap=nullptr;
        checkGpuAdmission();

        const std::array<Fixture,3> fixtures{{
            {"unit scale / zero angle",1.0f,0.0f,{{{90,96},{102,96},{90,104},{102,104}}}},
            {"fractional scale / zero angle",1.5f,0.0f,{{{85,94},{103,94},{85,106},{103,106}}}},
            {"distinct pivot / positive quarter turn",1.0f,std::bit_cast<float>(0x3fc90fdbu),{{{96,110},{96,98},{104,110},{104,98}}}}
        }};
        const std::string source=drakengard::nativeHudSceneVertexShaderSource();
        const GLuint vs=glcall<GLuint>("glCreateShader",GLenum(0x8b31));
        const char* text=source.c_str();
        glcall<void>("glShaderSource",vs,GLsizei(1),&text,static_cast<const GLint*>(nullptr));
        glcall<void>("glCompileShader",vs);
        GLint compiled=0;glcall<void>("glGetShaderiv",vs,GLenum(0x8b81),&compiled);
        if(!compiled)throw std::runtime_error("production vertex shader compile failed");
        const GLuint program=glcall<GLuint>("glCreateProgram");
        glcall<void>("glAttachShader",program,vs);
        const char* varying="nativeHudCornerPosition";
        glcall<void>("glTransformFeedbackVaryings",program,GLsizei(1),&varying,GLenum(0x8c8c));
        glcall<void>("glLinkProgram",program);
        GLint linked=0;glcall<void>("glGetProgramiv",program,GLenum(0x8b82),&linked);
        if(!linked)throw std::runtime_error("production vertex shader link failed");
        glcall<void>("glUseProgram",program);
        GLuint vao{},buffer{};glcall<void>("glGenVertexArrays",GLsizei(1),&vao);
        glcall<void>("glBindVertexArray",vao);glcall<void>("glGenBuffers",GLsizei(1),&buffer);
        glcall<void>("glBindBuffer",GLenum(0x8c8e),buffer);
        glcall<void>("glBufferData",GLenum(0x8c8e),ptrdiff_t(sizeof(float)*8),nullptr,GLenum(0x88e8));
        glcall<void>("glBindBufferBase",GLenum(0x8c8e),GLuint(0),buffer);
        const GLint destination=glcall<GLint>("glGetUniformLocation",program,"uDestination");
        const GLint canvas=glcall<GLint>("glGetUniformLocation",program,"uCanvas");
        const GLint transform=glcall<GLint>("glGetUniformLocation",program,"uTransform");
        const GLint mode=glcall<GLint>("glGetUniformLocation",program,"uAlternateMode");
        const GLint anchor=glcall<GLint>("glGetUniformLocation",program,"uAlternateAnchorScale");
        if(destination<0||canvas<0||transform<0||mode<0||anchor<0)
            throw std::runtime_error("production pause-map uniforms missing");
        const std::array<float,4> dst{90,96,12,8},anchorValue{100,100,1,1},zero{};
        glcall<void>("glUniform4fv",destination,GLsizei(1),dst.data());
        glcall<void>("glUniform2f",canvas,256.f,256.f);
        glcall<void>("glUniform4fv",anchor,GLsizei(1),anchorValue.data());
        glcall<void>("glUniform4fv",transform,GLsizei(1),zero.data());
        glcall<void>("glEnable",GLenum(0x8c89));
        for(const auto& f:fixtures) for(bool direct:{false,true}) {
            const std::array<float,4> semanticAnchor{100,100,f.scale,f.scale};
            const float angle=direct&&f.angle==0.f?std::bit_cast<float>(0x40c90fdbu):f.angle;
            const std::array<float,4> modeValue{1,angle,1,direct?4.f:3.f};
            glcall<void>("glUniform4fv",anchor,GLsizei(1),semanticAnchor.data());
            glcall<void>("glUniform4fv",mode,GLsizei(1),modeValue.data());
            glcall<void>("glBeginTransformFeedback",GLenum(0));
            glcall<void>("glDrawArrays",GLenum(0),GLint(0),GLsizei(4));
            glcall<void>("glEndTransformFeedback");
            std::array<float,8> got{};
            glcall<void>("glGetBufferSubData",GLenum(0x8c8e),ptrdiff_t(0),ptrdiff_t(sizeof got),got.data());
            for(size_t vertex=0;vertex<4;++vertex)for(size_t axis=0;axis<2;++axis) {
                if(!std::isfinite(got[vertex*2+axis])||
                   std::abs(got[vertex*2+axis]-f.expected[vertex][axis])>0.001f) {
                    std::fprintf(stderr,"FAIL %s corner %zu axis %zu got %.9g expected %.9g\n",
                        f.name,vertex,axis,got[vertex*2+axis],f.expected[vertex][axis]);
                    return 1;
                }
            }
        }
        std::puts("PASS: pause-map semantic GPU corners (3 fixed fixtures x 4 corners x observed/direct shader modes) and asynchronous panel/compass evidence admission plus mutation rejection");
        return 0;
    } catch(const std::exception& e) {
        std::fprintf(stderr,"FAIL: %s\n",e.what());return 1;
    }
}

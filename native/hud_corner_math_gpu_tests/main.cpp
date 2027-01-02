#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <GL/gl.h>
#include "native_hud_scene_renderer.h"
#include <array>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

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

static GLuint compileShader(GLenum kind,const std::string& source) {
    const GLuint shader=glcall<GLuint>("glCreateShader",kind);
    const char* text=source.c_str();
    glcall<void>("glShaderSource",shader,GLsizei(1),&text,static_cast<const GLint*>(nullptr));
    glcall<void>("glCompileShader",shader);
    GLint ok=0;glcall<void>("glGetShaderiv",shader,GLenum(0x8b81),&ok);
    if(!ok){char log[8192]{};glcall<void>("glGetShaderInfoLog",shader,GLsizei(sizeof log),static_cast<GLsizei*>(nullptr),log);throw std::runtime_error(log);}
    return shader;
}

static void checkDirectLogoUsesGpuFullImageDecode() {
    using namespace drakengard;
    using Pixel=std::array<uint8_t,4>;
    // Independent, asymmetric reference image: all four corners and each row
    // are distinct, so a transpose, vertical flip, wrong edge, or constant UV
    // cannot pass merely because the source is uniform.
    constexpr std::array<Pixel,16> expectedImage{{
        {240,20,30,128}, {20,220,40,128}, {30,50,230,128}, {210,180,25,128},
        {70,15,160,128}, {160,90,10,128}, {15,170,170,128}, {180,25,110,128},
        {35,120,215,128}, {225,65,75,128}, {95,205,20,128}, {130,35,190,128},
        {185,145,45,128}, {45,185,125,128}, {115,30,225,128}, {25,100,75,128}
    }};
    // Independent scalar reference for the fixture's GL pixel centers and the
    // production title sampler's documented 1/16-texel bilinear weights.
    // This reads only the literal expected image above, never shader output.
    auto expectedSample=[&](int pixelX,int framebufferY) {
        const int qx=12*pixelX+6;
        const int qy=90-12*framebufferY;
        const int ix=qx>>4,iy=qy>>4,fx=qx&15,fy=qy&15;
        Pixel raw{};
        for(size_t c=0;c<raw.size();++c) {
            const uint32_t c00=expectedImage[size_t(iy)*4+size_t(ix)][c];
            const uint32_t c10=expectedImage[size_t(iy)*4+size_t(ix+1)][c];
            const uint32_t c01=expectedImage[size_t(iy+1)*4+size_t(ix)][c];
            const uint32_t c11=expectedImage[size_t(iy+1)*4+size_t(ix+1)][c];
            const uint32_t lo=c00*uint32_t(16-fx)+c10*uint32_t(fx);
            const uint32_t hi=c01*uint32_t(16-fx)+c11*uint32_t(fx);
            raw[c]=uint8_t((lo*uint32_t(16-fy)+hi*uint32_t(fy)+128u)>>8u);
        }
        return raw;
    };
    std::vector<uint8_t> bytes(0x500u);
    auto put32=[&](size_t p,uint32_t v){for(unsigned i=0;i<4;++i)bytes[p+i]=uint8_t(v>>(8u*i));};
    auto put64=[&](size_t p,uint64_t v){put32(p,uint32_t(v));put32(p+4,uint32_t(v>>32));};
    const uint64_t tex0=(uint64_t(1)<<34)|(uint64_t(2)<<30)|(uint64_t(2)<<26)|(uint64_t(20)<<20);
    put64(0x48,tex0);
    for(size_t i=0;i<expectedImage.size();++i) {
        bytes[0x100+i/2]|=uint8_t(i<<((i&1u)*4u));
        std::copy(expectedImage[i].begin(),expectedImage[i].end(),bytes.begin()+0x120+ptrdiff_t(i*4));
    }
    const NativeHudTexture texture{0x10,0x100,0x100,8,0x120,64,4,4,4};
    uint64_t identity{};
    if(!nativeHudContentIdentity(bytes,texture,identity))throw std::runtime_error("logo fixture identity failed");
    auto archive=std::make_shared<const NativeHudSceneArchive>(
        NativeHudSceneArchive{1075u,std::move(bytes),{texture},{identity}});
    NativeHudSceneSubmission draw{};
    draw.sourceFunction=0x2e1604u;draw.gameCaller=0x2e4f24u;draw.entryIndex=0;
    draw.contentId=identity;draw.archive=archive;
    draw.rect.rgbaScale={1,1,1,128};draw.rect.texture={texture.texelOffset,texture.paletteOffset,texture.bitsPerTexel,texture.width};
    draw.rect.textureHeight=texture.height;draw.rect.depth=0xffffu;
    NativeHudTitleSampling sampling{};
    if(!nativeHudTitleSamplingSpec(draw,sampling)||sampling.maskX!=3||sampling.maskY!=3)
        throw std::runtime_error("direct-logo sampling contract rejected fixture");
    auto wrongIdentity=draw;wrongIdentity.contentId^=1u;
    if(nativeHudTitleSamplingSpec(wrongIdentity,sampling))
        throw std::runtime_error("direct-logo sampling accepted a stale texture identity");
    for(const uint8_t alpha:{uint8_t(0),uint8_t(64),uint8_t(128)}) {
        draw.rect.rgbaScale[3]=float(alpha);uint8_t raw{};
        if(!nativeHudDirectLogoRawAlpha(draw,raw)||raw!=alpha||
           !nativeHudSemanticAlphaMatches(draw,float(alpha))||
           nativeHudSemanticAlphaMatches(draw,float(unsigned(alpha)^1u)))
            throw std::runtime_error("direct-logo semantic-alpha consumer mismatch");
        if(nativeHudTitleAlphaMilli(draw)!=int(std::lround(1000.f*float(alpha)/128.f)))
            throw std::runtime_error("direct-logo quality alpha telemetry mismatch");
    }
    draw.rect.rgbaScale[3]=128.f;
    auto legacyAlpha=draw;legacyAlpha.sourceFunction=0x2a931cu;legacyAlpha.gameCaller=0x2e17dcu;
    legacyAlpha.rect.rgbaScale[3]=.5f;
    uint8_t shouldNotBeLogoAlpha{};
    if(nativeHudDirectLogoRawAlpha(legacyAlpha,shouldNotBeLogoAlpha)||
       !nativeHudSemanticAlphaMatches(legacyAlpha,64.f)||
       nativeHudSemanticAlphaMatches(legacyAlpha,128.f)||nativeHudTitleAlphaMilli(legacyAlpha)!=500)
        throw std::runtime_error("normalized non-direct alpha consumer contract changed");
    std::printf("PASS: title alpha consumers preserve raw logo bytes 0/64/128, normalized legacy alpha, and milli telemetry\n");

    GLuint framebuffer{},colorTexture{};
    glcall<void>("glGenFramebuffers",GLsizei(1),&framebuffer);
    glcall<void>("glBindFramebuffer",GLenum(0x8d40),framebuffer);
    glcall<void>("glGenTextures",GLsizei(1),&colorTexture);
    glcall<void>("glBindTexture",GLenum(0x0de1),colorTexture);
    glcall<void>("glTexImage2D",GLenum(0x0de1),GLint(0),GLint(0x8058),GLsizei(8),GLsizei(8),GLint(0),GLenum(0x1908),GLenum(0x1401),static_cast<const void*>(nullptr));
    glcall<void>("glFramebufferTexture2D",GLenum(0x8d40),GLenum(0x8ce0),GLenum(0x0de1),colorTexture,GLint(0));
    if(glcall<GLenum>("glCheckFramebufferStatus",GLenum(0x8d40))!=0x8cd5u)
        throw std::runtime_error("logo fixture RGBA8 framebuffer is incomplete");
    NativeHudSceneRenderer renderer;std::string error;
    constexpr Pixel background{17,19,23,255};
    auto render=[&](const NativeHudSceneSubmission& submission,uint64_t frameId) {
        NativeHudSceneFrame current{};current.frameId=frameId;current.draws.push_back(submission);
        glClearColor(background[0]/255.f,background[1]/255.f,background[2]/255.f,1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        std::array<uint8_t,8*8*4> before{};
        glcall<void>("glReadPixels",GLint(0),GLint(0),GLsizei(8),GLsizei(8),GLenum(0x1908),GLenum(0x1401),before.data());
        const auto result=renderer.draw(current,framebuffer,8,8,8,8,&error,true);
        if(!result.complete||result.failed||result.drawn!=1)
            throw std::runtime_error("production logo GPU pass rejected image fixture: "+error);
        std::array<uint8_t,8*8*4> after{};
        glcall<void>("glReadPixels",GLint(0),GLint(0),GLsizei(8),GLsizei(8),GLenum(0x1908),GLenum(0x1401),after.data());
        glFinish();
        return std::pair{before,after};
    };
    for(const uint8_t alpha:{uint8_t(0),uint8_t(64),uint8_t(128)}) {
        auto direct=draw;direct.rect.rgbaScale[3]=float(alpha);
        auto legacy=draw;legacy.sourceFunction=0x2a931cu;legacy.gameCaller=0x2e17dcu;
        legacy.rect.destination={0,0,4,4};legacy.rect.source={0,0,4,4};
        legacy.rect.rgbaScale[3]=float(alpha)/128.f;
        const auto [directBase,directPixels]=render(direct,uint64_t(10+alpha));
        const auto [legacyBase,legacyPixels]=render(legacy,uint64_t(20+alpha));
        for(int y=0;y<8;++y)for(int x=0;x<8;++x) {
            const bool inside=x<4&&y>=4;
            const size_t p=size_t(y*8+x)*4;
            if(directBase[p]!=legacyBase[p]||directBase[p+1]!=legacyBase[p+1]||
               directBase[p+2]!=legacyBase[p+2]||directBase[p+3]!=legacyBase[p+3])
                throw std::runtime_error("direct/legacy framebuffer baselines differed");
            const Pixel texel=inside?expectedSample(x,y):Pixel{};
            const float a=inside?float(texel[3])*float(alpha)/16384.f:0.f;
            for(size_t c=0;c<4;++c) {
                const float value=inside?(c<3?float(texel[c])*a+float(directBase[p+c])*(1.f-a):255.f*a*a+float(directBase[p+c])*(1.f-a)):float(directBase[p+c]);
                const uint8_t want=uint8_t(std::lround(value));
                if(std::abs(int(directPixels[p+c])-int(want))>1) {
                    std::fprintf(stderr,"direct-logo mismatch alpha=%u xy=%d,%d c=%zu got=%u want=%u\n",unsigned(alpha),x,y,c,unsigned(directPixels[p+c]),unsigned(want));
                    throw std::runtime_error("production logo GPU alpha/full-framebuffer mismatch");
                }
                if(std::abs(int(legacyPixels[p+c])-int(want))>1)
                    throw std::runtime_error("legacy GPU image differed from independent expected image");
                if(directPixels[p+c]!=legacyPixels[p+c])
                    throw std::runtime_error("direct and normalized legacy GPU outputs differ");
            }
        }
        constexpr std::array<std::array<int,2>,4> corners{{{{0,7}},{{3,7}},{{0,4}},{{3,4}}}};
        for(size_t i=0;i<corners.size();++i) {
            const auto [x,y]=corners[i];const size_t p=size_t(y*8+x)*4;
            const auto want=expectedSample(x,y);
            const float a=float(want[3])*float(alpha)/16384.f;
            for(size_t c=0;c<4;++c) {
                const float value=c<3?float(want[c])*a+float(directBase[p+c])*(1.f-a):255.f*a*a+float(directBase[p+c])*(1.f-a);
                if(std::abs(int(directPixels[p+c])-int(std::lround(value)))>1)
                    throw std::runtime_error("logo corner/flip sample mismatch");
            }
        }
        if(expectedSample(0,7)==expectedSample(0,4)||expectedSample(3,7)==expectedSample(3,4))
            throw std::runtime_error("synthetic image does not distinguish vertical flip at its corners");
        std::printf("PASS: direct-logo top/bottom orientation and edge UVs, alpha=%u\n",unsigned(alpha));
        std::printf("PASS: asymmetric direct/legacy image, four edges/corners, alpha=%u\n",unsigned(alpha));
    }
    glClearColor(background[0]/255.f,background[1]/255.f,background[2]/255.f,1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    const auto before= [&] {std::array<uint8_t,8*8*4> p{};glcall<void>("glReadPixels",GLint(0),GLint(0),GLsizei(8),GLsizei(8),GLenum(0x1908),GLenum(0x1401),p.data());return p;}();
    NativeHudSceneFrame frame{};frame.frameId=99;frame.draws.push_back(draw);
    auto invalid=frame;invalid.frameId++;
    invalid.draws[0].sourceFunction=0x2e1604u;invalid.draws[0].gameCaller=0x2e4f24u;
    invalid.draws[0].rect.destination={};invalid.draws[0].rect.source={};
    invalid.draws[0].rect.rgbaScale={1,1,1,128};invalid.draws[0].contentId^=1u;
    const auto rejected=renderer.draw(invalid,framebuffer,8,8,8,8,&error,true);
    std::array<uint8_t,8*8*4> after{};
    glcall<void>("glReadPixels",GLint(0),GLint(0),GLsizei(8),GLsizei(8),GLenum(0x1908),GLenum(0x1401),after.data());
    if(rejected.drawn!=0||!rejected.failed||before!=after)
        throw std::runtime_error("stale logo texture identity was not rejected before drawing");
    renderer.shutdown();
    glcall<void>("glDeleteTextures",GLsizei(1),&colorTexture);
    glcall<void>("glDeleteFramebuffers",GLsizei(1),&framebuffer);
}

struct Fixture {
    const char* name;
    float angle,scale;
    std::array<std::array<float,2>,4> expected;
};

int main() {
    HWND window{};HDC dc{};HGLRC bootstrap{},context{};
    struct Cleanup {
        HWND& window;HDC& dc;HGLRC& bootstrap;HGLRC& context;
        ~Cleanup(){if(context){wglMakeCurrent(nullptr,nullptr);wglDeleteContext(context);}if(bootstrap)wglDeleteContext(bootstrap);if(dc&&window)ReleaseDC(window,dc);if(window)DestroyWindow(window);}
    } cleanup{window,dc,bootstrap,context};
    try {
        WNDCLASSW cls{};cls.style=CS_OWNDC;cls.lpfnWndProc=DefWindowProcW;
        cls.hInstance=GetModuleHandleW(nullptr);cls.lpszClassName=L"NativeHudCornerMathGpuTest";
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
        GLint major{},minor{},profile{};
        glGetIntegerv(0x821b,&major);glGetIntegerv(0x821c,&minor);glGetIntegerv(0x9126,&profile);
        const auto* rendererName=glGetString(0x1f01);
        if(major<4||(major==4&&minor<3)||(profile&1)==0||!rendererName)
            throw std::runtime_error("fixture requires an active OpenGL 4.3+ core WGL context");
        std::printf("WGL fixture context: OpenGL %d.%d core; renderer=%s; RGBA8 offscreen framebuffer\n",
                    major,minor,reinterpret_cast<const char*>(rendererName));

        // Fixed expected coordinates were generated once by nativeSpriteExactCorners
        // in native/runner/native_sprite_corners.h (the project's existing scalar
        // math); they are deliberately literal fixtures, not computed at test time.
        // They are exact integer-pixel positions. Cross-GPU bit parity is not claimed.
        const std::array<Fixture,11> fixtures{{
            {"fractional scale / zero angle",0.0f,1.5f,{{{95,97},{106,97},{95,104},{106,104}}}},
            {"negative signed zero",std::bit_cast<float>(0x80000000u),1.25f,{{{96,97},{105,97},{96,103},{105,103}}}},
            {"small-reducer lower neighbor",std::bit_cast<float>(0x3f490fd7u),0.75f,{{{96,100},{100,96},{99,103},{103,99}}}},
            {"small-reducer upper neighbor",std::bit_cast<float>(0x3f490fd9u),1.375f,{{{94,101},{101,94},{99,106},{106,99}}}},
            {"medium-reducer lower neighbor",std::bit_cast<float>(0x4016cbe2u),0.625f,{{{100,102},{97,100},{102,100},{99,97}}}},
            {"table-reducer first value",std::bit_cast<float>(0x4016cbe4u),1.125f,{{{100,104},{95,99},{104,100},{99,95}}}},
            {"table reducer / pi",3.1415927f,0.875f,{{{103,102},{97,102},{103,98},{97,98}}}},
            {"positive quarter turn",std::bit_cast<float>(0x3fc90fdbu),1.0f,{{{98,103},{98,96},{103,103},{103,96}}}},
            {"negative quarter turn",std::bit_cast<float>(0xbfc90fdbu),1.0f,{{{102,97},{102,104},{97,97},{97,104}}}},
            {"large admitted angle",64.0f,1.625f,{{{94,103},{98,92},{101,106},{106,96}}}},
            {"subnormal angle and scale",std::bit_cast<float>(1u),std::bit_cast<float>(1u),{{{100,100},{100,100},{100,100},{100,100}}}}
        }};

        // This is the exact production vertex shader string consumed by
        // NativeHudSceneRenderer::initialize, not a test-side shader duplicate.
        const std::string vertexSource=drakengard::nativeHudSceneVertexShaderSource();
        const GLuint vs=compileShader(0x8b31,vertexSource),program=glcall<GLuint>("glCreateProgram");
        glcall<void>("glAttachShader",program,vs);
        const char* feedbackName="nativeHudCornerPosition";
        glcall<void>("glTransformFeedbackVaryings",program,GLsizei(1),&feedbackName,GLenum(0x8c8c));
        glcall<void>("glLinkProgram",program);GLint linked=0;
        glcall<void>("glGetProgramiv",program,GLenum(0x8b82),&linked);
        if(!linked){char log[8192]{};glcall<void>("glGetProgramInfoLog",program,GLsizei(sizeof log),static_cast<GLsizei*>(nullptr),log);throw std::runtime_error(log);}
        glcall<void>("glUseProgram",program);
        GLuint vao{},buffer{};glcall<void>("glGenVertexArrays",GLsizei(1),&vao);glcall<void>("glBindVertexArray",vao);
        glcall<void>("glGenBuffers",GLsizei(1),&buffer);
        glcall<void>("glBindBuffer",GLenum(0x8c8e),buffer);
        glcall<void>("glBufferData",GLenum(0x8c8e),ptrdiff_t(sizeof(float)*8),nullptr,GLenum(0x88e8));
        glcall<void>("glBindBufferBase",GLenum(0x8c8e),GLuint(0),buffer);
        const GLint dest=glcall<GLint>("glGetUniformLocation",program,"uDestination");
        const GLint canvas=glcall<GLint>("glGetUniformLocation",program,"uCanvas");
        const GLint transform=glcall<GLint>("glGetUniformLocation",program,"uTransform");
        const GLint mode=glcall<GLint>("glGetUniformLocation",program,"uAlternateMode");
        if(dest<0||canvas<0||transform<0||mode<0)throw std::runtime_error("production shader uniforms missing");
        const std::array<float,4> destination{100,100,7,5},modeValue{0,0,0,2};
        glcall<void>("glUniform4fv",dest,GLsizei(1),destination.data());
        glcall<void>("glUniform2f",canvas,256.f,256.f);
        glcall<void>("glUniform4fv",mode,GLsizei(1),modeValue.data());
        glcall<void>("glEnable",GLenum(0x8c89)); // GL_RASTERIZER_DISCARD
        for(const auto& f:fixtures) {
            const std::array<float,4> tr{1,f.angle,f.scale,0};
            glcall<void>("glUniform4fv",transform,GLsizei(1),tr.data());
            glcall<void>("glBeginTransformFeedback",GLenum(0)); // GL_POINTS
            glcall<void>("glDrawArrays",GLenum(0),GLint(0),GLsizei(4));
            glcall<void>("glEndTransformFeedback");
            std::array<float,8> got{};
            glcall<void>("glGetBufferSubData",GLenum(0x8c8e),ptrdiff_t(0),ptrdiff_t(sizeof got),got.data());
            for(size_t vertex=0;vertex<4;++vertex)for(size_t axis=0;axis<2;++axis) {
                const float value=got[vertex*2+axis],expected=f.expected[vertex][axis];
                if(!std::isfinite(value)||std::abs(value-expected)>0.001f) {
                    std::fprintf(stderr,"FAIL %s vertex %zu axis %zu got %.9g expected %.9g\n",f.name,vertex,axis,value,expected);
                    return 1;
                }
            }
        }
        glcall<void>("glDisable",GLenum(0x8c89)); // GL_RASTERIZER_DISCARD from transform feedback
        checkDirectLogoUsesGpuFullImageDecode();
        std::printf("PASS: production WGL shader transform-feedback coordinates for %zu fixtures and native logo full-image GPU sampling\n",fixtures.size());
        return 0;
    } catch(const std::exception& e) {
        std::fprintf(stderr,"FAIL: %s\n",e.what());return 1;
    }
}

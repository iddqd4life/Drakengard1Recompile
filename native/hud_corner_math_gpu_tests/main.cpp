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

static GLuint compileShader(GLenum kind,const std::string& source) {
    const GLuint shader=glcall<GLuint>("glCreateShader",kind);
    const char* text=source.c_str();
    glcall<void>("glShaderSource",shader,GLsizei(1),&text,static_cast<const GLint*>(nullptr));
    glcall<void>("glCompileShader",shader);
    GLint ok=0;glcall<void>("glGetShaderiv",shader,GLenum(0x8b81),&ok);
    if(!ok){char log[8192]{};glcall<void>("glGetShaderInfoLog",shader,GLsizei(sizeof log),static_cast<GLsizei*>(nullptr),log);throw std::runtime_error(log);}
    return shader;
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
        std::printf("PASS: production WGL shader transform-feedback coordinates for %zu fixed fixtures (4 vertices each)\n",fixtures.size());
        return 0;
    } catch(const std::exception& e) {
        std::fprintf(stderr,"FAIL: %s\n",e.what());return 1;
    }
}

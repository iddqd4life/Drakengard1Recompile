// Hidden WGL test of the production impostor shaders with synthetic CT32 data.
#include <windows.h>
#include <GL/gl.h>
#include <array>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "native_actor_impostor_renderer.h"

namespace drakengard {
void* gpuProc(const char* name){
    auto p=wglGetProcAddress(name);
    if(!p||reinterpret_cast<uintptr_t>(p)<4||reinterpret_cast<uintptr_t>(p)==UINTPTR_MAX)
        p=GetProcAddress(GetModuleHandleW(L"opengl32.dll"),name);
    if(!p)throw std::runtime_error(std::string("Missing GL function ")+name);
    return reinterpret_cast<void*>(p);
}
}
template<class T> T proc(const char* name){return reinterpret_cast<T>(drakengard::gpuProc(name));}
#define GLFN(ret,name,...) using name##Type=ret(APIENTRY*)(__VA_ARGS__); auto name=proc<name##Type>("gl" #name)

int main(){
    HWND win{};HDC dc{};HGLRC ctx{},boot{};bool pass=true;
    try{
        WNDCLASSW cls{};cls.style=CS_OWNDC;cls.lpfnWndProc=DefWindowProcW;
        cls.hInstance=GetModuleHandleW(nullptr);cls.lpszClassName=L"DrakengardImpostorSizesTest";
        if(!RegisterClassW(&cls))throw std::runtime_error("RegisterClass");
        win=CreateWindowExW(0,cls.lpszClassName,L"",WS_POPUP,0,0,8,8,nullptr,nullptr,cls.hInstance,nullptr);
        if(!win||(dc=GetDC(win))==nullptr)throw std::runtime_error("Hidden window");
        PIXELFORMATDESCRIPTOR pfd{};pfd.nSize=sizeof pfd;pfd.nVersion=1;
        pfd.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL;pfd.iPixelType=PFD_TYPE_RGBA;pfd.cColorBits=32;
        int fmt=ChoosePixelFormat(dc,&pfd);if(!fmt||!SetPixelFormat(dc,fmt,&pfd))throw std::runtime_error("Pixel format");
        boot=wglCreateContext(dc);if(!boot||!wglMakeCurrent(dc,boot))throw std::runtime_error("Bootstrap GL");
        using CreateContext=HGLRC(WINAPI*)(HDC,HGLRC,const int*);
        auto create=reinterpret_cast<CreateContext>(wglGetProcAddress("wglCreateContextAttribsARB"));
        const int attrs[]={0x2091,4,0x2092,3,0x9126,1,0};
        ctx=create?create(dc,nullptr,attrs):nullptr;
        if(!ctx||!wglMakeCurrent(dc,ctx))throw std::runtime_error("GL 4.3 context");
        wglDeleteContext(boot);boot=nullptr;
        GLFN(GLuint,CreateShader,GLenum);GLFN(void,ShaderSource,GLuint,GLsizei,const char*const*,const GLint*);
        GLFN(void,CompileShader,GLuint);GLFN(void,GetShaderiv,GLuint,GLenum,GLint*);
        GLFN(void,GetShaderInfoLog,GLuint,GLsizei,GLsizei*,char*);GLFN(void,DeleteShader,GLuint);
        GLFN(GLuint,CreateProgram);GLFN(void,AttachShader,GLuint,GLuint);GLFN(void,LinkProgram,GLuint);
        GLFN(void,GetProgramiv,GLuint,GLenum,GLint*);GLFN(void,UseProgram,GLuint);GLFN(void,DeleteProgram,GLuint);
        GLFN(void,GenVertexArrays,GLsizei,GLuint*);GLFN(void,BindVertexArray,GLuint);GLFN(void,DeleteVertexArrays,GLsizei,const GLuint*);
        GLFN(GLint,GetUniformLocation,GLuint,const char*);GLFN(void,Uniform1i,GLint,GLint);
        GLFN(void,Uniform1ui,GLint,GLuint);GLFN(void,Uniform2f,GLint,GLfloat,GLfloat);
        GLFN(void,Uniform4f,GLint,GLfloat,GLfloat,GLfloat,GLfloat);GLFN(void,Uniform4ui,GLint,GLuint,GLuint,GLuint,GLuint);
        GLFN(void,GenFramebuffers,GLsizei,GLuint*);GLFN(void,BindFramebuffer,GLenum,GLuint);
        GLFN(void,FramebufferTexture2D,GLenum,GLenum,GLenum,GLuint,GLint);GLFN(GLenum,CheckFramebufferStatus,GLenum);
        GLFN(void,DeleteFramebuffers,GLsizei,const GLuint*);GLFN(void,ActiveTexture,GLenum);
        GLFN(void,DrawArrays,GLenum,GLint,GLsizei);
        auto compile=[&](GLenum kind,const char* src){
            GLuint s=CreateShader(kind);ShaderSource(s,1,&src,nullptr);CompileShader(s);GLint ok{};
            GetShaderiv(s,0x8b81,&ok);if(!ok){char log[4096]{};GetShaderInfoLog(s,sizeof log,nullptr,log);DeleteShader(s);throw std::runtime_error(log);}return s;
        };
        GLuint vs=compile(0x8b31,drakengard::nativeActorImpostorVertex);
        GLuint fs=compile(0x8b30,drakengard::nativeActorImpostorSizedFragment);
        GLuint program=CreateProgram();AttachShader(program,vs);AttachShader(program,fs);LinkProgram(program);
        GLint linked{};GetProgramiv(program,0x8b82,&linked);DeleteShader(vs);DeleteShader(fs);
        if(!linked)throw std::runtime_error("Program link");
        auto uniform=[&](const char* n){GLint loc=GetUniformLocation(program,n);if(loc<0)throw std::runtime_error(n);return loc;};
        GLuint target{},fbo{},vao{};glGenTextures(1,&target);glBindTexture(GL_TEXTURE_2D,target);
        glTexImage2D(GL_TEXTURE_2D,0,0x8058,8,8,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        GenFramebuffers(1,&fbo);BindFramebuffer(0x8d40,fbo);FramebufferTexture2D(0x8d40,0x8ce0,GL_TEXTURE_2D,target,0);
        if(CheckFramebufferStatus(0x8d40)!=0x8cd5)throw std::runtime_error("Incomplete FBO");
        GenVertexArrays(1,&vao);BindVertexArray(vao);UseProgram(program);
        Uniform1i(uniform("uSource"),0);Uniform1i(uniform("uPreviousColor"),1);
        Uniform2f(uniform("uOrigin"),0,0);Uniform2f(uniform("uSize"),8,8);
        Uniform4f(uniform("uRect"),0,0,128,128);Uniform4ui(uniform("uTint"),128,128,128,128);Uniform1ui(uniform("uDepth"),0);
        glViewport(0,0,8,8);glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);glDisable(GL_DITHER);
        constexpr std::array<std::array<uint8_t,4>,4> colors{{{{31,67,103,255}},{{151,41,83,255}},{{53,179,29,255}},{{211,127,19,255}}}};
        for(int n:{128,256}){
            std::vector<uint8_t> pixels(size_t(n)*n*4);
            for(int gy=0;gy<n;++gy)for(int x=0;x<n;++x){
                const int y=n-1-gy;const auto& c=colors[(x>=n/2?1:0)+(y>=n/2?2:0)];
                for(int k=0;k<4;++k)pixels[(size_t(gy)*n+x)*4+k]=c[k];
            }
            GLuint source{};glGenTextures(1,&source);ActiveTexture(0x84c0);glBindTexture(GL_TEXTURE_2D,source);
            glTexImage2D(GL_TEXTURE_2D,0,0x8058,n,n,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            ActiveTexture(0x84c1);glBindTexture(GL_TEXTURE_2D,source);ActiveTexture(0x84c0);
            // Two complete periods, with and without negative UVs.
            for(int offset:{0,-n/2}){
                const GLfloat q=GLfloat(offset*16),end=GLfloat((offset+2*n)*16);
                Uniform4f(uniform("uUv"),q,q,end,end);glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);
                DrawArrays(GL_TRIANGLES,0,6);std::array<uint8_t,8*8*4> result{};
                glReadPixels(0,0,8,8,GL_RGBA,GL_UNSIGNED_BYTE,result.data());
                for(int gy=0;gy<8;++gy)for(int x=0;x<8;++x){
                    const int tx=(offset+(2*x+1)*n/8)&(n-1);
                    const int ty=(offset+(2*(7-gy)+1)*n/8)&(n-1);
                    const auto& c=colors[(tx>=n/2?1:0)+(ty>=n/2?2:0)];
                    for(int k=0;k<4;++k){
                        const int expected=k==3?c[k]:(int(c[k])*255)>>8;
                        if(result[(gy*8+x)*4+k]!=expected){
                            std::fprintf(stderr,"size=%d offset=%d pixel=%d,%d channel=%d got=%u expected=%d\n",n,offset,x,gy,k,result[(gy*8+x)*4+k],expected);pass=false;
                        }
                    }
                }
            }
            glDeleteTextures(1,&source);
        }
        DeleteVertexArrays(1,&vao);DeleteProgram(program);DeleteFramebuffers(1,&fbo);glDeleteTextures(1,&target);
        if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL error");
        std::cout<<"Native impostor 128/256 shader sampling: "<<(pass?"PASS":"FAIL")<<"\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";pass=false;}
    wglMakeCurrent(nullptr,nullptr);if(ctx)wglDeleteContext(ctx);if(boot)wglDeleteContext(boot);
    if(dc&&win)ReleaseDC(win,dc);if(win)DestroyWindow(win);
    return pass?0:1;
}

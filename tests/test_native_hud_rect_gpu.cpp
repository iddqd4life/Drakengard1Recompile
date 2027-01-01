// Tiny synthetic, native OpenGL HUD proof. Run separately from the game.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <GL/gl.h>
#include "native_hud_rect.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace drakengard;

template<class R,class...A> R glcall(const char* name,A...a) {
    auto f=reinterpret_cast<R (APIENTRY*)(A...)>(wglGetProcAddress(name));
    if (!f || reinterpret_cast<uintptr_t>(f)<4 || reinterpret_cast<uintptr_t>(f)==UINTPTR_MAX)
        throw std::runtime_error(std::string("No GL entry: ")+name);
    return f(a...);
}
static GLuint shader(GLenum kind,const std::string& code) {
    GLuint h=glcall<GLuint>("glCreateShader",kind);const char* p=code.c_str();
    glcall<void>("glShaderSource",h,GLsizei(1),&p,static_cast<const GLint*>(nullptr));
    glcall<void>("glCompileShader",h); GLint ok=0;
    glcall<void>("glGetShaderiv",h,GLenum(0x8B81),&ok);
    if (!ok) { char log[4096]{};glcall<void>("glGetShaderInfoLog",h,GLsizei(sizeof log),static_cast<GLsizei*>(nullptr),log);throw std::runtime_error(log); }
    return h;
}
static void put32(std::vector<uint8_t>& b,size_t p,uint32_t v) {for(int i=0;i<4;i++) b.at(p+i)=uint8_t(v>>(i*8));}
static void put64(std::vector<uint8_t>& b,size_t p,uint64_t v) {put32(b,p,uint32_t(v));put32(b,p+4,uint32_t(v>>32));}
static std::vector<uint8_t> makePack() {
    std::vector<uint8_t> b(0x400);constexpr uint32_t z=0x100,pal=z+0x170;
    put32(b,0,0x006b7066);put32(b,8,1);put32(b,0xc,16);put32(b,0x10,0x80);put32(b,0x28,z);
    put32(b,0x88,0x300);put32(b,0x8c,0x007a696d);put32(b,z,0x4d495a77);put32(b,z+0x2c,4|(2<<16));
    put32(b,z+0x34,16);put64(b,z+0x38,uint64_t(20)<<20);put32(b,z+0x48,pal-z);put32(b,z+0x4c,64);
    put64(b,z+0xe0,uint64_t(20)<<56);put32(b,z+0x120,4);put32(b,z+0x124,2);put32(b,z+0x140,2);put64(b,z+0x150,0x0800000000008001ull);
    put32(b,pal+0x60,8);put32(b,pal+0x64,2);put32(b,pal+0x80,5);put64(b,pal+0x90,0x0800000000008004ull);
    // Each row indexes 0,1,2,3. Color 1 = opaque red, 2 = quarter-alpha green.
    b[z+0x160]=0x10;b[z+0x161]=0x32;b[z+0x162]=0x10;b[z+0x163]=0x32;
    put32(b,pal+0xa0+4,0x800000ffu);put32(b,pal+0xa0+8,0x2000ff00u);put32(b,pal+0xa0+12,0x80ff0000u);
    return b;
}
int main() {
    try {
        auto bytes=makePack();std::vector<NativeHudTexture> textures;
        assert(parseNativeHudPack(bytes,textures));assert(textures.size()==1);
        NativeHudRectArgs a{};a.zimAddress=0x1234;a.x=2;a.y=3;a.w=4;a.h=2;a.sx=1;a.sy=0;a.sw=2;a.sh=2;
        a.red=a.green=a.blue=128;a.alpha=64;NativeHudRect r;
        assert(decodeNativeHudRect(a,textures[0],r));assert(r.destination[2]==4 && r.source[0]==1 && r.rgbaScale[3]==0.5f);
        std::array<uint32_t,32> registers{};registers[4]=0x1000;registers[6]=2;registers[7]=3;registers[8]=42;registers[9]=64;registers[10]=128;registers[11]=128;registers[29]=0x2000;
        std::array<uint32_t,9> stack={128,4,2,1,0,2,2,UINT32_MAX,1};
        auto read=[&](uint32_t address,uint32_t& word){if(address==0x1000){word=0x1234;return true;}if(address<0x2000||address>0x2040||(address-0x2000)%8)return false;word=stack[(address-0x2000)/8];return true;};
        NativeHudRectArgs captured;assert(captureNativeHudRectArgs(registers,read,captured));assert(captured.zimAddress==0x1234 && captured.sx==1 && captured.depth==42 && captured.bindingHint==-1 && captured.blue==128);
        registers[29]=0xffffffffu;assert(!captureNativeHudRectArgs(registers,read,captured));
        auto defaults=a;defaults.w=defaults.h=defaults.sw=defaults.sh=-1;assert(decodeNativeHudRect(defaults,textures[0],r));assert(r.destination[2]==4 && r.destination[3]==2);
        defaults.w=0;assert(!decodeNativeHudRect(defaults,textures[0],r));assert(decodeNativeHudRect(a,textures[0],r));
        WNDCLASSW cls{};cls.style=CS_OWNDC;cls.lpfnWndProc=DefWindowProcW;cls.hInstance=GetModuleHandleW(nullptr);cls.lpszClassName=L"DrakengardHudTestWindow";
        if(!RegisterClassW(&cls)) throw std::runtime_error("register window");
        HWND win=CreateWindowExW(0,cls.lpszClassName,L"",WS_POPUP,0,0,8,8,nullptr,nullptr,cls.hInstance,nullptr);
        HDC dc=GetDC(win);PIXELFORMATDESCRIPTOR pfd{};pfd.nSize=sizeof pfd;pfd.nVersion=1;pfd.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL;pfd.iPixelType=PFD_TYPE_RGBA;pfd.cColorBits=32;
        int fmt=ChoosePixelFormat(dc,&pfd);if(!fmt||!SetPixelFormat(dc,fmt,&pfd))throw std::runtime_error("pixel format");
        HGLRC boot=wglCreateContext(dc);if(!boot||!wglMakeCurrent(dc,boot))throw std::runtime_error("bootstrap GL");
        using CreateContext=HGLRC(WINAPI*)(HDC,HGLRC,const int*);
        auto create=reinterpret_cast<CreateContext>(wglGetProcAddress("wglCreateContextAttribsARB"));const int attrs[]={0x2091,4,0x2092,3,0x9126,1,0};
        HGLRC ctx=create?create(dc,nullptr,attrs):nullptr;
        if(!ctx||!wglMakeCurrent(dc,ctx))throw std::runtime_error("GL4.3 context");wglDeleteContext(boot);
        auto vs=shader(0x8b31,std::string(nativeHudRectVertex)),fs=shader(0x8b30,nativeHudRectFragment());
        auto prog=glcall<GLuint>("glCreateProgram");glcall<void>("glAttachShader",prog,vs);glcall<void>("glAttachShader",prog,fs);glcall<void>("glLinkProgram",prog);
        GLint ok=0;glcall<void>("glGetProgramiv",prog,GLenum(0x8b82),&ok);if(!ok)throw std::runtime_error("link shader");
        glcall<void>("glUseProgram",prog);
        GLuint buffer=0;glcall<void>("glGenBuffers",GLsizei(1),&buffer);glcall<void>("glBindBuffer",GLenum(0x90d2),buffer);
        glcall<void>("glBufferData",GLenum(0x90d2),ptrdiff_t(bytes.size()),bytes.data(),GLenum(0x88e4));glcall<void>("glBindBufferBase",GLenum(0x90d2),GLuint(0),buffer);
        GLuint va=0;glcall<void>("glGenVertexArrays",GLsizei(1),&va);glcall<void>("glBindVertexArray",va);
        auto uniform=[&](const char* n){return glcall<GLint>("glGetUniformLocation",prog,n);};
        glcall<void>("glUniform4fv",uniform("uDestination"),GLsizei(1),r.destination.data());glcall<void>("glUniform4fv",uniform("uSource"),GLsizei(1),r.source.data());
        glcall<void>("glUniform4fv",uniform("uColor"),GLsizei(1),r.rgbaScale.data());glcall<void>("glUniform4uiv",uniform("uTexture"),GLsizei(1),r.texture.data());
        glcall<void>("glUniform1ui",uniform("uTextureHeight"),r.textureHeight);glcall<void>("glUniform2f",uniform("uCanvas"),8.0f,8.0f);
        GLuint tex=0,fbo=0;glGenTextures(1,&tex);glBindTexture(GL_TEXTURE_2D,tex);glTexImage2D(GL_TEXTURE_2D,0,0x8058,8,8,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glcall<void>("glGenFramebuffers",GLsizei(1),&fbo);glcall<void>("glBindFramebuffer",GLenum(0x8d40),fbo);glcall<void>("glFramebufferTexture2D",GLenum(0x8d40),GLenum(0x8ce0),GLenum(GL_TEXTURE_2D),tex,GLint(0));
        if(glcall<GLenum>("glCheckFramebufferStatus",GLenum(0x8d40))!=0x8cd5)throw std::runtime_error("FBO incomplete");
        glViewport(0,0,8,8);glDisable(GL_DITHER);glClearColor(0,0,1,1);glClear(GL_COLOR_BUFFER_BIT);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDrawArrays(GL_TRIANGLE_STRIP,0,4);
        std::array<uint8_t,8*8*4> pix{};glReadPixels(0,0,8,8,GL_RGBA,GL_UNSIGNED_BYTE,pix.data());
        auto pixel=[&](int x,int y,int red,int green,int blue){const size_t j=((7-y)*8+x)*4;auto isNear=[](int a,int b){return std::abs(a-b)<=1;};if(!isNear(pix[j],red)||!isNear(pix[j+1],green)||!isNear(pix[j+2],blue)){std::cerr<<"unexpected pixel "<<x<<","<<y<<": "<<int(pix[j])<<","<<int(pix[j+1])<<","<<int(pix[j+2])<<"\n";return false;}return true;};
        bool pass=true;for(int y=0;y<8;y++)for(int x=0;x<8;x++){
            if(y>=3&&y<5&&x>=2&&x<4)pass&=pixel(x,y,128,0,127);
            else if(y>=3&&y<5&&x>=4&&x<6)pass&=pixel(x,y,0,32,223);
            else pass&=pixel(x,y,0,0,255);
        }
        // fn_2a9754 uses center (4,4), scales around it, then rotates.
        NativeHudRectArgs center=a;center.x=center.y=4;
        auto drawTransformed=[&](float angle,float scale){
            assert(decodeNativeHudTransformedRect(center,textures[0],angle,scale,r));
            glcall<void>("glUniform4fv",uniform("uDestination"),GLsizei(1),r.destination.data());
            glcall<void>("glUniform4fv",uniform("uTransform"),GLsizei(1),r.transform.data());
            glClear(GL_COLOR_BUFFER_BIT);glDrawArrays(GL_TRIANGLE_STRIP,0,4);glReadPixels(0,0,8,8,GL_RGBA,GL_UNSIGNED_BYTE,pix.data());
        };
        drawTransformed(0.0f,2.0f);
        for(int y=0;y<8;y++)for(int x=0;x<8;x++){
            if(y>=2&&y<6&&x<4)pass&=pixel(x,y,128,0,127);
            else if(y>=2&&y<6)pass&=pixel(x,y,0,32,223);
            else pass&=pixel(x,y,0,0,255);
        }
        drawTransformed(1.57079632679f,1.0f);
        for(int y=0;y<8;y++)for(int x=0;x<8;x++){
            if(x>=3&&x<5&&y>=2&&y<4)pass&=pixel(x,y,0,32,223);
            else if(x>=3&&x<5&&y>=4&&y<6)pass&=pixel(x,y,128,0,127);
            else pass&=pixel(x,y,0,0,255);
        }
        if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL error");
        std::cout<<"Native HUD rectangle probe, "<<glGetString(GL_RENDERER)<<": "<<(pass?"PASS":"FAIL")<<" (192 pixels, 3 sprite draws)\n";
        wglMakeCurrent(nullptr,nullptr);wglDeleteContext(ctx);ReleaseDC(win,dc);DestroyWindow(win);return pass?0:1;
    } catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 2;}
}


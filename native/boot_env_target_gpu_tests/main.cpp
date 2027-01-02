#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <GL/gl.h>
#include "native_boot_env_target_pool.h"
#include <cstdio>
#include <stdexcept>
#include <array>
#include <cmath>

namespace drakengard {
void* gpuProc(const char* name){
    PROC p=wglGetProcAddress(name);
    if(!p||reinterpret_cast<uintptr_t>(p)<4||reinterpret_cast<uintptr_t>(p)==UINTPTR_MAX)
        p=GetProcAddress(GetModuleHandleW(L"opengl32.dll"),name);
    return reinterpret_cast<void*>(p);
}
}
template<class R,class...A> R glcall(const char* name,A...a){
    using Fn=R(APIENTRY*)(A...);auto p=reinterpret_cast<Fn>(drakengard::gpuProc(name));
    if(!p)throw std::runtime_error(name);return p(a...);
}
static void check(bool yes,const char* why){if(!yes)throw std::runtime_error(why);}
using namespace drakengard;
struct Wake {
    uint64_t serial{};unsigned count{};
    static bool run(void* context,uint64_t serial)noexcept{
        auto& self=*static_cast<Wake*>(context);self.serial=serial;++self.count;return true;
    }
};
static NativeBootEnvCommand cmd(uint64_t serial,std::array<uint8_t,4> clear){
    return {{serial,17,100+serial,0x572780,0x1ae1300},
        {100+serial,0x12345600+serial,640,480,27648,28928,clear,1.f},0,0x3f800000u};
}
static uint64_t issue(NativeBootEnvMailbox& m,NativeBootEnvTargetPool& pool,Wake& wake,const NativeBootEnvCommand& c){
    const unsigned before=wake.count;
    check(m.claim(c,&wake,Wake::run),"exact claim rejected");
    pool.serviceOnRaster();
    const auto p=m.terminal(c);check(p&&p->status==NativeBootEnvRasterStatus::Pending&&wake.count==before,"source incorrectly completed before actual fence poll");
    for(unsigned i=0;i<500;++i){
        pool.serviceOnRaster();
        const auto t=m.terminal(c);
        if(t&&t->status==NativeBootEnvRasterStatus::Ready){
            check(t->targetEpoch&&wake.count==before+1&&wake.serial==c.key.serial,"bad exact wake/epoch");
            check(m.retire(c),"retire exact complete failed");return t->targetEpoch;
        }
        check(!t||t->status!=NativeBootEnvRasterStatus::Failed,"GPU failed");
        Sleep(1);
    }
    throw std::runtime_error("fence timeout");
}
static void inspect(const NativeBootEnvBorrowedTarget& loan){
    glcall<void>("glBindFramebuffer",GLenum(0x8ca8),GLuint(loan.target.framebuffer));
    std::array<uint8_t,4> px{};
    float depth=0;
    for(const auto xy:{std::array<int,2>{0,0},std::array<int,2>{639,479},std::array<int,2>{320,240}}){
        glcall<void>("glReadPixels",GLint(xy[0]),GLint(xy[1]),GLsizei(1),GLsizei(1),GLenum(GL_RGBA),GLenum(GL_UNSIGNED_BYTE),static_cast<void*>(px.data()));
        check(px==loan.command.plan.clearRgba,"actual target color differs from source clear");
        glcall<void>("glReadPixels",GLint(xy[0]),GLint(xy[1]),GLsizei(1),GLsizei(1),GLenum(GL_DEPTH_COMPONENT),GLenum(GL_FLOAT),static_cast<void*>(&depth));
        check(std::abs(depth-1.f)<1e-6f,"actual target depth differs from source clear");
    }
    glcall<void>("glBindFramebuffer",GLenum(0x8ca8),GLuint(0));
    check(glGetError()==GL_NO_ERROR,"GL pixel verification failed");
}
static void test(){
    NativeBootEnvMailbox mailbox;NativeBootEnvDisplayDisposition disposition;
    NativeBootEnvTargetPool pool(mailbox,disposition);Wake wake;
    const auto a=cmd(1,{17,42,99,128});
    check(!mailbox.claim(a,&wake,Wake::run),"claim before real target preflight");
    check(pool.provisionOnRaster(),"real GL target provision failed");
    check(!mailbox.claim(a,&wake,Wake::run),"claim before raster service enabled");
    pool.enableClaimsOnRaster();
    // Poison prior raster state. Typed clear must override and restore it.
    glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);glDepthMask(GL_FALSE);
    glEnable(GL_SCISSOR_TEST);glScissor(0,0,1,1);glViewport(3,4,7,9);glDepthFunc(GL_ALWAYS);
    const auto epochA=issue(mailbox,pool,wake,a);
    GLboolean mask[4]{},d{};GLint viewport[4]{},depthfunc{};
    glGetBooleanv(GL_COLOR_WRITEMASK,mask);glGetBooleanv(GL_DEPTH_WRITEMASK,&d);
    glGetIntegerv(GL_VIEWPORT,viewport);glGetIntegerv(GL_DEPTH_FUNC,&depthfunc);
    check(!mask[0]&&!mask[1]&&!mask[2]&&!mask[3]&&!d&&glIsEnabled(GL_SCISSOR_TEST)&&viewport[0]==3&&viewport[1]==4&&viewport[2]==7&&viewport[3]==9&&depthfunc==GL_ALWAYS,"GL state not restored");
    check(!pool.adoptOnRaster(a,NativeBootEnvDrawable::Title),"target before source display closure");
    check(disposition.mark(a,NativeBootEnvDrawable::Title),"mark exact title");
    check(!disposition.mark(a,NativeBootEnvDrawable::Title),"duplicate mark");
    check(disposition.close(a),"close exact title");
    check(!pool.adoptOnRaster(a,NativeBootEnvDrawable::Story),"wrong drawable owner accepted");
    auto wrong=a;++wrong.key.generation;
    check(!pool.adoptOnRaster(wrong,NativeBootEnvDrawable::Title),"another display key relabeled");
    auto loanA=pool.adoptOnRaster(a,NativeBootEnvDrawable::Title);
    check(loanA&&loanA->epoch==epochA,"actual first target adoption");
    check(!pool.adoptOnRaster(a,NativeBootEnvDrawable::Title),"duplicate adoption");
    inspect(*loanA);
    check(!pool.releaseOnRaster(*loanA,false),"release without consumer ordering");
    auto wrongLoan=*loanA;++wrongLoan.epoch;
    check(!pool.releaseOnRaster(wrongLoan,true),"release wrong target epoch");

    // Next source must not modify a target still borrowed by window renderer.
    const auto b=cmd(2,{91,73,54,128});const auto epochB=issue(mailbox,pool,wake,b);
    check(epochB!=epochA&&disposition.mark(b,NativeBootEnvDrawable::Loading)&&disposition.close(b),"second source close");
    auto loanB=pool.adoptOnRaster(b,NativeBootEnvDrawable::Loading);
    check(loanB&&loanB->target!=loanA->target&&loanB->epoch==epochB,"borrowed target overwritten/relabelled");
    inspect(*loanA);inspect(*loanB);
    check(pool.releaseOnRaster(*loanA,true)&&pool.releaseOnRaster(*loanB,true),"exact ordered loans release");

    // Source display without drawable must explicitly close before recycling.
    const auto blank=cmd(3,{0,0,0,128});(void)issue(mailbox,pool,wake,blank);
    check(!disposition.recyclableUnadopted(blank),"unclosed target recycled");
    check(disposition.close(blank)&&disposition.recyclableUnadopted(blank),"no-drawable closure failed");
    pool.serviceOnRaster();check(!pool.adoptOnRaster(blank,NativeBootEnvDrawable::Title),"blank stale target adopted");

    const auto skipped=cmd(4,{1,2,3,128});(void)issue(mailbox,pool,wake,skipped);
    check(disposition.mark(skipped,NativeBootEnvDrawable::Story)&&disposition.close(skipped),"skipped candidate closure failed");
    check(!disposition.recyclableUnadopted(skipped),"current drawable incorrectly recycled");
    const auto latest=cmd(5,{4,5,6,128});(void)issue(mailbox,pool,wake,latest);
    check(!disposition.recyclableUnadopted(skipped),"new claim prematurely invalidated old candidate");
    check(disposition.mark(latest,NativeBootEnvDrawable::Story)&&disposition.close(latest),"new display close failed");
    pool.serviceOnRaster();
    check(!pool.adoptOnRaster(skipped,NativeBootEnvDrawable::Story),"superseded exact source relabeled");
    auto loan=pool.adoptOnRaster(latest,NativeBootEnvDrawable::Story);
    check(bool(loan),"new exact source absent");inspect(*loan);
    check(pool.releaseOnRaster(*loan,true),"latest ordered loan release");
    check(pool.closeOnRaster(),"target pool failed clean shutdown");
    check(!mailbox.claim(cmd(6,{0,0,0,128}),&wake,Wake::run),"claim after shutdown");
    check(!hardNativeFailureFatal(),"unexpected hard fail");
}
int main(){
    HWND window{};HDC dc{};HGLRC bootstrap{},context{};
    struct Cleanup{HWND& w;HDC& d;HGLRC& b;HGLRC& c;~Cleanup(){if(c){wglMakeCurrent(nullptr,nullptr);wglDeleteContext(c);}if(b)wglDeleteContext(b);if(d&&w)ReleaseDC(w,d);if(w)DestroyWindow(w);}}cleanup{window,dc,bootstrap,context};
    try{
        WNDCLASSW cls{};cls.style=CS_OWNDC;cls.lpfnWndProc=DefWindowProcW;cls.hInstance=GetModuleHandleW(nullptr);cls.lpszClassName=L"NativeBootEnvTargetFixture";
        check(RegisterClassW(&cls)!=0,"RegisterClassW");
        window=CreateWindowExW(0,cls.lpszClassName,L"",WS_POPUP,0,0,8,8,nullptr,nullptr,cls.hInstance,nullptr);
        check(bool(window),"test window");
        dc=GetDC(window);PIXELFORMATDESCRIPTOR pfd{};pfd.nSize=sizeof pfd;pfd.nVersion=1;pfd.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL;pfd.iPixelType=PFD_TYPE_RGBA;pfd.cColorBits=32;
        int format=ChoosePixelFormat(dc,&pfd);check(format&&SetPixelFormat(dc,format,&pfd),"WGL pixel format");
        bootstrap=wglCreateContext(dc);check(bootstrap&&wglMakeCurrent(dc,bootstrap),"WGL bootstrap");
        using CreateContext=HGLRC(WINAPI*)(HDC,HGLRC,const int*);
        auto create=reinterpret_cast<CreateContext>(wglGetProcAddress("wglCreateContextAttribsARB"));
        const int attrs[]={0x2091,4,0x2092,3,0x9126,1,0};
        context=create?create(dc,nullptr,attrs):nullptr;
        check(context&&wglMakeCurrent(dc,context),"WGL 4.3 core context");
        wglDeleteContext(bootstrap);bootstrap=nullptr;
        test();std::puts("PASS actual WGL boot target allocation/typed clear/fence/epoch/adoption/closure/consumer ownership tests");return 0;
    }catch(const std::exception& e){std::fprintf(stderr,"FAIL: %s\n",e.what());return 1;}
}

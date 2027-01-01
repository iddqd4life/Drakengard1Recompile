#include "native_field_gradient_renderer.h"

#include <windows.h>
#include <GL/gl.h>

#include <array>
#include <bit>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace drakengard;
using U = unsigned;
using I = int;
using B = unsigned char;
constexpr U Framebuffer = 0x8D40, ColorAttachment0 = 0x8CE0, Complete = 0x8CD5;
bool hideDualSource{};
using GetInteger = void(APIENTRY*)(U, I*);
GetInteger realGetInteger{};

using GenFramebuffers = void(APIENTRY*)(I, U*);
using BindFramebuffer = void(APIENTRY*)(U, U);
using AttachTexture = void(APIENTRY*)(U, U, U, U, I);
using CheckFramebuffer = U(APIENTRY*)(U);
using DeleteFramebuffers = void(APIENTRY*)(I, const U*);
using BlendFuncSeparate = void(APIENTRY*)(U, U, U, U);
using BlendEquationSeparate = void(APIENTRY*)(U, U);

void* loadProc(const char* name) {
    auto address = wglGetProcAddress(name);
    if (!address || address == reinterpret_cast<PROC>(1) ||
        address == reinterpret_cast<PROC>(2) || address == reinterpret_cast<PROC>(3) ||
        address == reinterpret_cast<PROC>(-1)) {
        static HMODULE gl = LoadLibraryW(L"opengl32.dll");
        address = gl ? reinterpret_cast<PROC>(GetProcAddress(gl, name)) : nullptr;
    }
    return reinterpret_cast<void*>(address);
}
void APIENTRY getIntegerWithoutDualSource(U name, I* value) {
    if (name == 0x88FC) { *value = 0; return; }
    realGetInteger(name, value);
}
struct Context {
    HWND window{};
    HDC dc{};
    HGLRC gl{};
    ~Context() {
        if (gl) { wglMakeCurrent(nullptr, nullptr); wglDeleteContext(gl); }
        if (dc && window) ReleaseDC(window, dc);
        if (window) DestroyWindow(window);
    }
};
LRESULT CALLBACK windowProc(HWND w, UINT m, WPARAM a, LPARAM b) {
    return DefWindowProcW(w, m, a, b);
}
bool createContext(Context& c, std::string& reason) {
    constexpr wchar_t name[] = L"NativeGradientPassIntegration";
    WNDCLASSW cls{}; cls.lpfnWndProc = windowProc; cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = name;
    if (!RegisterClassW(&cls) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        reason = "cannot register hidden WGL window"; return false;
    }
    c.window = CreateWindowExW(0, name, L"native gradient integration", WS_OVERLAPPED,
                               0, 0, 16, 16, nullptr, nullptr, cls.hInstance, nullptr);
    if (!c.window || !(c.dc = GetDC(c.window))) {
        reason = "cannot create hidden WGL window/device context"; return false;
    }
    PIXELFORMATDESCRIPTOR p{}; p.nSize = sizeof(p); p.nVersion = 1;
    p.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    p.iPixelType = PFD_TYPE_RGBA; p.cColorBits = 32; p.cAlphaBits = 8;
    p.iLayerType = PFD_MAIN_PLANE;
    const int format = ChoosePixelFormat(c.dc, &p);
    if (!format || !SetPixelFormat(c.dc, format, &p)) {
        reason = "no WGL pixel format"; return false;
    }
    HGLRC bootstrap = wglCreateContext(c.dc);
    if (!bootstrap || !wglMakeCurrent(c.dc, bootstrap)) {
        if (bootstrap) wglDeleteContext(bootstrap);
        reason = "WGL bootstrap unavailable"; return false;
    }
    using CreateContext = HGLRC(WINAPI*)(HDC, HGLRC, const int*);
    auto create = reinterpret_cast<CreateContext>(wglGetProcAddress("wglCreateContextAttribsARB"));
    if (!create) {
        wglMakeCurrent(nullptr, nullptr); wglDeleteContext(bootstrap);
        reason = "WGL_ARB_create_context unavailable"; return false;
    }
    constexpr int Major = 0x2091, Minor = 0x2092, Profile = 0x9126, Core = 1;
    const int attrs[]{Major,4,Minor,3,Profile,Core,0};
    c.gl = create(c.dc, nullptr, attrs);
    wglMakeCurrent(nullptr, nullptr); wglDeleteContext(bootstrap);
    if (!c.gl || !wglMakeCurrent(c.dc, c.gl)) {
        if (c.gl) { wglDeleteContext(c.gl); c.gl = nullptr; }
        reason = "OpenGL 4.3 core context unavailable"; return false;
    }
    return true;
}
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
void write32(std::vector<uint8_t>& ram, size_t at, uint32_t v) {
    for (size_t i=0; i<4; ++i) ram[at+i] = uint8_t(v >> (8*i));
}
std::vector<uint8_t> syntheticRam(const NativeFieldGradientInput& input) {
    std::vector<uint8_t> ram(0x570554u);
    write32(ram, 0x570550u, 4u);
    constexpr size_t object = 0x486910u;
    for (size_t i=0; i<4; ++i) {
        write32(ram, object+0x10+i*4, std::bit_cast<uint32_t>(input.upper[i]));
        write32(ram, object+0x30+i*4, std::bit_cast<uint32_t>(input.lower[i]));
    }
    write32(ram, object+0x54, std::bit_cast<uint32_t>(input.yBegin));
    write32(ram, object+0x64, std::bit_cast<uint32_t>(input.yEnd));
    return ram;
}
std::shared_ptr<const NativeFieldGradientSceneFrame> publish(
    NativeFieldGradientSceneCollector& collector, uint64_t id,
    const NativeFieldGradientInput& input) {
    const auto ram = syntheticRam(input);
    require(collector.begin(id), "collector begin failed");
    require(collector.gate(id, 0x19ffd0u, 4u), "collector gate failed");
    require(collector.capture(id, ram, 0x269608u, 0x486910u, 1u,
                             0x572c70u, 0x19ffe4u), "collector capture failed");
    require(collector.end(id, true), "collector publication failed");
    return collector.latest();
}

int run() {
    Context context;
    std::string reason;
    if (!createContext(context, reason)) {
        std::fprintf(stderr, "SKIP: %s\n", reason.c_str()); return 77;
    }
    std::string rendererName = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    std::string lower = rendererName;
    for (char& ch : lower) ch = char(std::tolower(static_cast<unsigned char>(ch)));
    if (lower.find("gdi generic") != std::string::npos ||
        lower.find("software") != std::string::npos ||
        lower.find("swiftshader") != std::string::npos ||
        lower.find("llvmpipe") != std::string::npos) {
        std::fprintf(stderr, "SKIP: software OpenGL renderer refused: %s\n", rendererName.c_str());
        return 77;
    }
    constexpr I width=320, height=240;
    auto genFbo = reinterpret_cast<GenFramebuffers>(loadProc("glGenFramebuffers"));
    auto bindFbo = reinterpret_cast<BindFramebuffer>(loadProc("glBindFramebuffer"));
    auto attach = reinterpret_cast<AttachTexture>(loadProc("glFramebufferTexture2D"));
    auto checkFbo = reinterpret_cast<CheckFramebuffer>(loadProc("glCheckFramebufferStatus"));
    auto deleteFbo = reinterpret_cast<DeleteFramebuffers>(loadProc("glDeleteFramebuffers"));
    auto blendFunc = reinterpret_cast<BlendFuncSeparate>(loadProc("glBlendFuncSeparate"));
    auto blendEq = reinterpret_cast<BlendEquationSeparate>(loadProc("glBlendEquationSeparate"));
    require(genFbo && bindFbo && attach && checkFbo && deleteFbo && blendFunc && blendEq,
            "required framebuffer GL entry point missing");
    U fbo{}, texture{};
    genFbo(1,&fbo); bindFbo(Framebuffer,fbo);
    glGenTextures(1,&texture); glBindTexture(GL_TEXTURE_2D,texture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    attach(Framebuffer,ColorAttachment0,GL_TEXTURE_2D,texture,0);
    require(checkFbo(Framebuffer)==Complete,"RGBA8 integration framebuffer incomplete");

    NativeFieldGradientSceneCollector collector;
    NativeFieldGradientRenderer wrapper;
    const std::array<B,4> destination{200,100,50,73};
    std::vector<B> pixels(size_t(width)*height*4);
    auto clearTarget = [&] {
        glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND); glDisable(0x8C89);
        glDisable(0x0B71); glDisable(0x0B44); glDisable(0x0BD0);
        glDisable(0x8DB9); glDisable(0x0BF2);
        glViewport(0,0,width,height); glColorMask(1,1,1,1); glDepthMask(1);
        glClearColor(destination[0]/255.f,destination[1]/255.f,
                     destination[2]/255.f,destination[3]/255.f);
        glClear(GL_COLOR_BUFFER_BIT);
        glViewport(7,9,13,17); glScissor(0,0,1,1);
        glEnable(GL_SCISSOR_TEST); glEnable(GL_BLEND); glEnable(0x8C89);
        glEnable(0x0B71); glEnable(0x0B44); glEnable(0x0BD0);
        glEnable(0x8DB9); glEnable(0x0BF2);
        glColorMask(0,1,0,1); glDepthMask(1);
        blendFunc(0x0307,0x0306,0x0305,0x0304);
        blendEq(0x800B,0x800A);
    };
    auto stateRestored = [&] {
        I vp[4]{}, bound{}, factors[4]{}, equations[2]{};
        B depth{}, mask[4]{};
        glGetIntegerv(0x0BA2,vp); glGetIntegerv(0x8CA6,&bound);
        glGetIntegerv(0x80C9,&factors[0]); glGetIntegerv(0x80C8,&factors[1]);
        glGetIntegerv(0x80CB,&factors[2]); glGetIntegerv(0x80CA,&factors[3]);
        glGetIntegerv(0x8009,&equations[0]); glGetIntegerv(0x883D,&equations[1]);
        glGetBooleanv(0x0B72,&depth); glGetBooleanv(0x0C23,mask);
        return vp[0]==7&&vp[1]==9&&vp[2]==13&&vp[3]==17&&bound==I(fbo)&&
            glIsEnabled(GL_SCISSOR_TEST)&&glIsEnabled(GL_BLEND)&&glIsEnabled(0x8C89)&&
            glIsEnabled(0x0B71)&&glIsEnabled(0x0B44)&&glIsEnabled(0x0BD0)&&
            glIsEnabled(0x8DB9)&&glIsEnabled(0x0BF2)&&depth==1&&
            mask[0]==0&&mask[1]==1&&mask[2]==0&&mask[3]==1&&
            factors[0]==0x0307&&factors[1]==0x0306&&factors[2]==0x0305&&factors[3]==0x0304&&
            equations[0]==0x800B&&equations[1]==0x800A;
    };
    auto pixel = [&](int x, int topY) {
        glFinish(); glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        size_t offset=(size_t(height-1-topY)*width+x)*4;
        return std::array<B,4>{pixels[offset],pixels[offset+1],pixels[offset+2],pixels[offset+3]};
    };
    constexpr std::array<int,3> alphas{0,64,128};
    constexpr std::array<std::array<B,4>,3> expected{{
        {200,100,50,0},{140,130,35,64},{80,160,20,128}}};
    for (size_t n=0;n<alphas.size();++n) {
        NativeFieldGradientInput in{};
        in.upper={80,160,20,alphas[n]}; in.lower=in.upper; in.yBegin=20; in.yEnd=100;
        auto snapshot=publish(collector,100+n,in);
        require(snapshot&&snapshot->input.upper==in.upper&&snapshot->input.lower==in.lower,
                "collector immutable snapshot did not preserve actual synthetic input");
        clearTarget();
        auto result=wrapper.draw(*snapshot,fbo,width,height,&reason);
        require(result.submitted&&!result.failed&&!result.diagnostic&&result.quads==40,
                "production wrapper rejected valid immutable snapshot");
        require(stateRestored(),"production wrapper failed to restore caller GL state");
        require(pixel(32,25)==expected[n],"framebuffer pixel disagrees with GS alpha/128 blend");
    }
    realGetInteger = reinterpret_cast<GetInteger>(loadProc("glGetIntegerv"));
    require(realGetInteger != nullptr, "glGetIntegerv unavailable");
    NativeFieldGradientInput supported{};
    supported.upper={80,160,20,64}; supported.lower=supported.upper;
    supported.yBegin=20; supported.yEnd=100;
    auto capabilitySnapshot=publish(collector,103,supported);
    clearTarget();
    hideDualSource=true;
    NativeFieldGradientRenderer noDualSourceWrapper;
    auto unsupportedCapability=noDualSourceWrapper.draw(
        *capabilitySnapshot,fbo,width,height,&reason);
    hideDualSource=false;
    require(!unsupportedCapability.submitted&&unsupportedCapability.diagnostic&&
            reason.find("dual-source blending unavailable")!=std::string::npos,
            "missing dual-source capability did not fail closed");
    require(stateRestored(),"unsupported capability path changed caller GL state");
    require(pixel(32,25)==destination,"unsupported capability path modified framebuffer");
    noDualSourceWrapper.shutdown();

    NativeFieldGradientInput bad{};
    bad.upper={80,160,20,129}; bad.lower={80,160,20,64}; bad.yBegin=20; bad.yEnd=100;
    auto badSnapshot=publish(collector,104,bad);
    require(badSnapshot&&badSnapshot->enabled&&badSnapshot->input.upper[3]==129&&
            badSnapshot->input.lower[3]==64,
            "collector did not publish alpha 129 in its accepted scalar domain");
    clearTarget();
    auto rejected=wrapper.draw(*badSnapshot,fbo,width,height,&reason);
    require(rejected.failed==40&&rejected.diagnostic&&!rejected.submitted&&
            reason.find("[0, 128]")!=std::string::npos,
            "production wrapper/GPU did not report alpha 129 rejection");
    require(stateRestored(),"invalid alpha path changed caller GL state");
    require(pixel(32,25)==destination,"invalid alpha path modified framebuffer");
    wrapper.shutdown();
    bindFbo(Framebuffer,0); deleteFbo(1,&fbo); glDeleteTextures(1,&texture);
    std::puts("PASS: collector snapshot -> production wrapper -> GPU framebuffer");
    return 0;
}
}
namespace drakengard {
void* gpuProc(const char* name) {
    if (hideDualSource && std::string_view(name)=="glGetIntegerv")
        return reinterpret_cast<void*>(getIntegerWithoutDualSource);
    return loadProc(name);
}
}
int main() {
    try { return run(); }
    catch (const std::exception& e) { std::fprintf(stderr,"FAIL: %s\n",e.what()); return 1; }
}

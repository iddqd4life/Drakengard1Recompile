#include "field_gradient_gpu.h"

#include <windows.h>
#include <GL/gl.h>

#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using U = unsigned;
using I = int;
using B = unsigned char;

constexpr U Framebuffer = 0x8D40;
constexpr U ColorAttachment0 = 0x8CE0;
constexpr U FramebufferComplete = 0x8CD5;

using GenFramebuffersFn = void(APIENTRY*)(I, U*);
using BindFramebufferFn = void(APIENTRY*)(U, U);
using FramebufferTexture2DFn = void(APIENTRY*)(U, U, U, U, I);
using CheckFramebufferStatusFn = U(APIENTRY*)(U);
using DeleteFramebuffersFn = void(APIENTRY*)(I, const U*);

void* loadProcAddress(const char* name) {
    auto address = wglGetProcAddress(name);
    if (!address || address == reinterpret_cast<PROC>(1) ||
        address == reinterpret_cast<PROC>(2) || address == reinterpret_cast<PROC>(3) ||
        address == reinterpret_cast<PROC>(-1)) {
        static HMODULE gl = LoadLibraryW(L"opengl32.dll");
        address = gl ? reinterpret_cast<PROC>(GetProcAddress(gl, name)) : nullptr;
    }
    return reinterpret_cast<void*>(address);
}

template<class T>
T loadGl(const char* name) {
    void* address = loadProcAddress(name);
    if (!address) throw std::runtime_error(std::string("missing OpenGL function ") + name);
    return reinterpret_cast<T>(address);
}

struct Context {
    HWND window{};
    HDC dc{};
    HGLRC gl{};
    ~Context() {
        if (gl) {
            wglMakeCurrent(nullptr, nullptr);
            wglDeleteContext(gl);
        }
        if (dc && window) ReleaseDC(window, dc);
        if (window) DestroyWindow(window);
    }
};

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    return DefWindowProcW(window, message, wParam, lParam);
}

bool createContext(Context& context, std::string& reason) {
    static constexpr wchar_t className[] = L"FieldGradientGpuProbeWindow";
    WNDCLASSW cls{};
    cls.lpfnWndProc = windowProc;
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = className;
    if (!RegisterClassW(&cls) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        reason = "cannot register hidden WGL window";
        return false;
    }
    context.window = CreateWindowExW(0, className, L"GPU field-gradient probe",
                                     WS_OVERLAPPED, 0, 0, 16, 16, nullptr, nullptr,
                                     cls.hInstance, nullptr);
    if (!context.window || !(context.dc = GetDC(context.window))) {
        reason = "cannot create hidden WGL window/device context";
        return false;
    }
    PIXELFORMATDESCRIPTOR descriptor{};
    descriptor.nSize = sizeof(descriptor);
    descriptor.nVersion = 1;
    descriptor.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    descriptor.iPixelType = PFD_TYPE_RGBA;
    descriptor.cColorBits = 32;
    descriptor.cAlphaBits = 8;
    descriptor.iLayerType = PFD_MAIN_PLANE;
    const int format = ChoosePixelFormat(context.dc, &descriptor);
    if (!format || !SetPixelFormat(context.dc, format, &descriptor)) {
        reason = "no WGL pixel format";
        return false;
    }
    HGLRC bootstrap = wglCreateContext(context.dc);
    if (!bootstrap || !wglMakeCurrent(context.dc, bootstrap)) {
        if (bootstrap) wglDeleteContext(bootstrap);
        reason = "WGL bootstrap context unavailable";
        return false;
    }
    using CreateContextAttribsFn = HGLRC(WINAPI*)(HDC, HGLRC, const int*);
    auto createAttribs = reinterpret_cast<CreateContextAttribsFn>(
        wglGetProcAddress("wglCreateContextAttribsARB"));
    if (!createAttribs) {
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(bootstrap);
        reason = "WGL_ARB_create_context unavailable (OpenGL 4.3 required)";
        return false;
    }
    constexpr int WGL_CONTEXT_MAJOR_VERSION_ARB = 0x2091;
    constexpr int WGL_CONTEXT_MINOR_VERSION_ARB = 0x2092;
    constexpr int WGL_CONTEXT_PROFILE_MASK_ARB = 0x9126;
    constexpr int WGL_CONTEXT_CORE_PROFILE_BIT_ARB = 0x00000001;
    const int attributes[] = {WGL_CONTEXT_MAJOR_VERSION_ARB, 4,
                              WGL_CONTEXT_MINOR_VERSION_ARB, 3,
                              WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB, 0};
    context.gl = createAttribs(context.dc, nullptr, attributes);
    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(bootstrap);
    if (!context.gl || !wglMakeCurrent(context.dc, context.gl)) {
        if (context.gl) {
            wglDeleteContext(context.gl);
            context.gl = nullptr;
        }
        reason = "OpenGL 4.3 core context unavailable";
        return false;
    }
    return true;
}

std::string infoString(U name) {
    const auto* value = glGetString(name);
    return value ? reinterpret_cast<const char*>(value) : "<unavailable>";
}

int run() {
    Context context;
    std::string reason;
    if (!createContext(context, reason)) {
        std::fprintf(stderr, "SKIP: %s\n", reason.c_str());
        return 77;
    }
    const std::string renderer = infoString(GL_RENDERER);
    const std::string version = infoString(GL_VERSION);
    std::string lowerRenderer = renderer;
    for (char& ch : lowerRenderer)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (lowerRenderer.find("gdi generic") != std::string::npos ||
        lowerRenderer.find("basic render") != std::string::npos ||
        lowerRenderer.find("llvmpipe") != std::string::npos ||
        lowerRenderer.find("swiftshader") != std::string::npos ||
        lowerRenderer.find("software") != std::string::npos) {
        std::fprintf(stderr, "SKIP: software OpenGL renderer refused: %s\n", renderer.c_str());
        return 77;
    }
    std::printf("OpenGL version: %s\nRenderer: %s\n", version.c_str(), renderer.c_str());

    const auto genFramebuffers = loadGl<GenFramebuffersFn>("glGenFramebuffers");
    const auto bindFramebuffer = loadGl<BindFramebufferFn>("glBindFramebuffer");
    const auto framebufferTexture2D = loadGl<FramebufferTexture2DFn>("glFramebufferTexture2D");
    const auto checkFramebufferStatus = loadGl<CheckFramebufferStatusFn>("glCheckFramebufferStatus");
    const auto deleteFramebuffers = loadGl<DeleteFramebuffersFn>("glDeleteFramebuffers");

    constexpr I width = 640;
    constexpr I height = 480;
    U texture{};
    U framebuffer{};
    genFramebuffers(1, &framebuffer);
    bindFramebuffer(Framebuffer, framebuffer);
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    framebufferTexture2D(Framebuffer, ColorAttachment0, GL_TEXTURE_2D, texture, 0);
    if (checkFramebufferStatus(Framebuffer) != FramebufferComplete)
        throw std::runtime_error("RGBA8 test framebuffer is incomplete");

    // The test owns context/FBO/texture and uses only the public renderer API
    // for the gradient operation. Destroy the GPU component before its context.
    {
        field_gradient_gpu::Renderer rendererGpu(loadProcAddress);
        const render_commands::GradientCommand input{
            .upperColor = {10, 20, 30, 40},
            .lowerColor = {110, 220, 130, 140},
            .yBegin = 20,
            .yEnd = 100,
        };
        const auto invalid = rendererGpu.draw(
            render_commands::GradientCommand{
                .upperColor = {},
                .lowerColor = {},
                .yBegin = 40,
                .yEnd = 40,
            },
            framebuffer, width, height);
        if (invalid.submitted || invalid.error.empty())
            throw std::runtime_error("public API accepted invalid synthetic input");

        glViewport(0, 0, width, height);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
        glViewport(7, 9, 13, 17);
        glEnable(GL_SCISSOR_TEST);
        glScissor(0, 0, 1, 1);
        glEnable(GL_BLEND);
        glEnable(0x8C89); // GL_RASTERIZER_DISCARD
        const auto result = rendererGpu.draw(input, framebuffer, width, height);
        if (!result.submitted)
            throw std::runtime_error(std::string("public GPU renderer rejected input: ") + result.error);
        I restoredViewport[4]{};
        I restoredFramebuffer{};
        glGetIntegerv(0x0BA2, restoredViewport);
        glGetIntegerv(0x8CA6, &restoredFramebuffer);
        if (restoredViewport[0] != 7 || restoredViewport[1] != 9 ||
            restoredViewport[2] != 13 || restoredViewport[3] != 17 ||
            restoredFramebuffer != static_cast<I>(framebuffer) ||
            !glIsEnabled(GL_SCISSOR_TEST) || !glIsEnabled(GL_BLEND) ||
            !glIsEnabled(0x8C89))
            throw std::runtime_error("public renderer did not restore caller GL state");
        glFinish();

        std::vector<B> pixels(static_cast<size_t>(width) * height * 4);
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        const auto pixel = [&](I x, I topY) {
            const size_t row = static_cast<size_t>(height - 1 - topY);
            const size_t offset = (row * width + static_cast<size_t>(x)) * 4;
            return std::array<B, 4>{pixels[offset], pixels[offset + 1],
                                    pixels[offset + 2], pixels[offset + 3]};
        };
        const auto checkPixel = [&](I x, I y, std::array<B, 4> expected, const char* label) {
            const auto actual = pixel(x, y);
            if (actual != expected) {
                std::fprintf(stderr, "FAIL %s at (%d,%d): got %u,%u,%u,%u expected %u,%u,%u,%u\n",
                             label, x, y, actual[0], actual[1], actual[2], actual[3],
                             expected[0], expected[1], expected[2], expected[3]);
                return false;
            }
            return true;
        };
        // At y=25.5 the first band is 5.5/20 through its endpoint colors.
        // This is a fixed expectation for the synthetic hypothesis only.
        const bool passed =
            checkPixel(32, 25, {16, 33, 36, 46}, "GPU-interpolated first band") &&
            checkPixel(32, 10, {0, 0, 0, 0}, "outside band remains clear") &&
            checkPixel(639, 25, {16, 33, 36, 46}, "rightmost generated column");
        if (!passed) return 1;
        rendererGpu.shutdown();
    }

    bindFramebuffer(Framebuffer, 0);
    deleteFramebuffers(1, &framebuffer);
    glDeleteTextures(1, &texture);
    std::puts("PASS: public GPU renderer framebuffer checks");
    return 0;
}
} // namespace

int main() {
    try {
        return run();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: %s\n", error.what());
        return 1;
    }
}

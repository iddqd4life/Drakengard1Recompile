#include "field_gradient_gpu.h"

#include <windows.h>
#include <GL/gl.h>

#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using U = unsigned;
using I = int;
using F = float;
using B = unsigned char;

constexpr U Framebuffer = 0x8D40;
constexpr U ColorAttachment0 = 0x8CE0;
constexpr U FramebufferComplete = 0x8CD5;

using GenFramebuffersFn = void(APIENTRY*)(I, U*);
using BindFramebufferFn = void(APIENTRY*)(U, U);
using FramebufferTexture2DFn = void(APIENTRY*)(U, U, U, U, I);
using CheckFramebufferStatusFn = U(APIENTRY*)(U);
using DeleteFramebuffersFn = void(APIENTRY*)(I, const U*);
using BlendFuncSeparateiFn = void(APIENTRY*)(U, U, U, U, U);
using BlendEquationSeparateiFn = void(APIENTRY*)(U, U, U);
using GetIntegervFn = void(APIENTRY*)(U, I*);
using GetIntegeriVFn = void(APIENTRY*)(U, U, I*);
using IsEnablediFn = B(APIENTRY*)(U, U);
using EnableiFn = void(APIENTRY*)(U, U);
using DrawArraysFn = void(APIENTRY*)(U, I, I);
GetIntegervFn originalGetIntegerv{};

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

void APIENTRY reportNoDualSource(U name, I* value) {
    if (name == 0x88FC) { // GL_MAX_DUAL_SOURCE_DRAW_BUFFERS
        *value = 0;
        return;
    }
    originalGetIntegerv(name, value);
}

void* loadProcAddressWithoutDualSource(const char* name) {
    if (std::strcmp(name, "glGetIntegerv") == 0) {
        originalGetIntegerv = reinterpret_cast<GetIntegervFn>(loadProcAddress(name));
        return reinterpret_cast<void*>(reportNoDualSource);
    }
    return loadProcAddress(name);
}

void APIENTRY injectDrawCommandError(U, I, I) {
    glEnable(0xFFFFFFFFu); // deterministic GL_INVALID_ENUM, and no draw call
}

void* loadProcAddressWithDrawError(const char* name) {
    if (std::strcmp(name, "glDrawArrays") == 0)
        return reinterpret_cast<void*>(injectDrawCommandError);
    return loadProcAddress(name);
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
    const auto blendFuncSeparatei = loadGl<BlendFuncSeparateiFn>("glBlendFuncSeparatei");
    const auto blendEquationSeparatei = loadGl<BlendEquationSeparateiFn>("glBlendEquationSeparatei");
    const auto getIntegeriV = loadGl<GetIntegeriVFn>("glGetIntegeri_v");
    const auto isEnabledi = loadGl<IsEnablediFn>("glIsEnabledi");
    const auto enablei = loadGl<EnableiFn>("glEnablei");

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
        enablei(GL_BLEND, 0);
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
            !glIsEnabled(GL_SCISSOR_TEST) || !isEnabledi(GL_BLEND, 0) ||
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
        const auto clearTarget = [&](F r, F g, F b, F a) {
            glDisable(GL_SCISSOR_TEST);
            glDisable(0x8C89); // GL_RASTERIZER_DISCARD
            glDisable(GL_BLEND);
            glDisable(0x0B71); // GL_DEPTH_TEST
            glDisable(0x0B44); // GL_CULL_FACE
            glDisable(0x0BD0); // GL_DITHER
            glDisable(0x8DB9); // GL_FRAMEBUFFER_SRGB
            glDisable(0x0BF2); // GL_COLOR_LOGIC_OP
            glViewport(0, 0, width, height);
            glColorMask(1, 1, 1, 1);
            glDepthMask(1);
            glClearColor(r, g, b, a);
            glClear(GL_COLOR_BUFFER_BIT);
        };
        const auto setCallerState = [&] {
            glViewport(7, 9, 13, 17);
            glScissor(0, 0, 1, 1);
            glEnable(GL_SCISSOR_TEST);
            enablei(GL_BLEND, 0);
            enablei(GL_BLEND, 1);
            glEnable(0x8C89); // GL_RASTERIZER_DISCARD
            glEnable(0x0B71); // GL_DEPTH_TEST
            glEnable(0x0B44); // GL_CULL_FACE
            glEnable(0x0BD0); // GL_DITHER
            glEnable(0x8DB9); // GL_FRAMEBUFFER_SRGB
            glEnable(0x0BF2); // GL_COLOR_LOGIC_OP
            glColorMask(0, 1, 0, 1);
            glDepthMask(1);
            blendFuncSeparatei(0, 0x0307, 0x0306, 0x0305, 0x0304);
            blendEquationSeparatei(0, 0x800B, 0x800A);
            blendFuncSeparatei(1, 0x0301, 0x0300, 0x0302, 0x0303);
            blendEquationSeparatei(1, 0x800A, 0x800B);
        };
        const auto callerStateRestored = [&] {
            I viewportState[4]{};
            I framebufferState{};
            I blendState[12]{};
            B depthMaskState{};
            B colorMaskState[4]{};
            glGetIntegerv(0x0BA2, viewportState);
            glGetIntegerv(0x8CA6, &framebufferState);
            getIntegeriV(0x80C9, 0, &blendState[0]);
            getIntegeriV(0x80C8, 0, &blendState[1]);
            getIntegeriV(0x80CB, 0, &blendState[2]);
            getIntegeriV(0x80CA, 0, &blendState[3]);
            getIntegeriV(0x8009, 0, &blendState[4]);
            getIntegeriV(0x883D, 0, &blendState[5]);
            getIntegeriV(0x80C9, 1, &blendState[6]);
            getIntegeriV(0x80C8, 1, &blendState[7]);
            getIntegeriV(0x80CB, 1, &blendState[8]);
            getIntegeriV(0x80CA, 1, &blendState[9]);
            getIntegeriV(0x8009, 1, &blendState[10]);
            getIntegeriV(0x883D, 1, &blendState[11]);
            glGetBooleanv(0x0B72, &depthMaskState);
            glGetBooleanv(0x0C23, colorMaskState);
            return viewportState[0] == 7 && viewportState[1] == 9 &&
                   viewportState[2] == 13 && viewportState[3] == 17 &&
                   framebufferState == static_cast<I>(framebuffer) &&
                   glIsEnabled(GL_SCISSOR_TEST) && isEnabledi(GL_BLEND, 0) &&
                   isEnabledi(GL_BLEND, 1) &&
                   glIsEnabled(0x8C89) && glIsEnabled(0x0B71) &&
                   glIsEnabled(0x0B44) && glIsEnabled(0x0BD0) &&
                   glIsEnabled(0x8DB9) && glIsEnabled(0x0BF2) &&
                   depthMaskState == 1 && colorMaskState[0] == 0 &&
                   colorMaskState[1] == 1 && colorMaskState[2] == 0 &&
                   colorMaskState[3] == 1 &&
                   blendState[0] == 0x0307 && blendState[1] == 0x0306 &&
                   blendState[2] == 0x0305 && blendState[3] == 0x0304 &&
                   blendState[4] == 0x800B && blendState[5] == 0x800A &&
                   blendState[6] == 0x0301 && blendState[7] == 0x0300 &&
                   blendState[8] == 0x0302 && blendState[9] == 0x0303 &&
                   blendState[10] == 0x800A && blendState[11] == 0x800B;
        };
        // At y=25.5 the first band is 5.5/20 through its endpoint colors.
        // This is a fixed expectation for the synthetic hypothesis only.
        const bool passed =
            checkPixel(32, 25, {16, 33, 36, 46}, "GPU-interpolated first band") &&
            checkPixel(32, 10, {0, 0, 0, 0}, "outside band remains clear") &&
            checkPixel(639, 25, {16, 33, 36, 46}, "rightmost generated column");
        if (!passed) return 1;

        struct AlphaCase {
            I sourceAlpha;
            std::array<B, 4> expected;
        };
        constexpr std::array<AlphaCase, 3> alphaCases{{
            {0, {200, 100, 50, 0}},
            {64, {140, 130, 35, 64}},
            {128, {80, 160, 20, 128}},
        }};
        for (const auto& test : alphaCases) {
            clearTarget(200.0f / 255.0f, 100.0f / 255.0f,
                        50.0f / 255.0f, 73.0f / 255.0f);
            setCallerState();

            const render_commands::GradientCommand compositeInput{
                .upperColor = {80, 160, 20, test.sourceAlpha},
                .lowerColor = {80, 160, 20, test.sourceAlpha},
                .yBegin = 20,
                .yEnd = 100,
            };
            const auto composite = rendererGpu.draw(
                compositeInput, framebuffer, width, height,
                field_gradient_gpu::CompositeMode::GsAlpha128SeparateAlpha);
            if (!composite.submitted)
                throw std::runtime_error(std::string("GS alpha/128 draw rejected: ") + composite.error);
            if (!callerStateRestored())
                throw std::runtime_error("GS alpha/128 draw did not restore caller GL state");

            glFinish();
            glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            if (!checkPixel(32, 25, test.expected, "GS alpha/128 + separate alpha"))
                return 1;
        }

        const auto rejectedAlphaLeavesTargetAndState = [&](const render_commands::GradientCommand& command,
                                                            const char* label) {
            constexpr std::array<B, 4> untouched{31, 62, 93, 73};
            clearTarget(31.0f / 255.0f, 62.0f / 255.0f,
                        93.0f / 255.0f, 73.0f / 255.0f);
            setCallerState();
            const auto rejected = rendererGpu.draw(
                command, framebuffer, width, height,
                field_gradient_gpu::CompositeMode::GsAlpha128SeparateAlpha);
            if (rejected.submitted || rejected.error.empty() || !callerStateRestored())
                throw std::runtime_error(std::string(label) + ": invalid alpha did not fail closed");
            glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            return checkPixel(32, 25, untouched, label);
        };
        if (!rejectedAlphaLeavesTargetAndState(
                {{80, 160, 20, 129}, {80, 160, 20, 64}, 20, 100},
                "upper endpoint alpha 129 rejected") ||
            !rejectedAlphaLeavesTargetAndState(
                {{80, 160, 20, 64}, {80, 160, 20, 129}, 20, 100},
                "lower endpoint alpha 129 rejected") ||
            !rejectedAlphaLeavesTargetAndState(
                {{80, 160, 20, -1}, {80, 160, 20, 64}, 20, 100},
                "negative upper endpoint alpha rejected"))
            return 1;

        clearTarget(31.0f / 255.0f, 62.0f / 255.0f,
                    93.0f / 255.0f, 73.0f / 255.0f);
        setCallerState();
        {
            // This test-only loader lies only about the capability query and
            // forwards every other GL call to the real current context.
            field_gradient_gpu::Renderer noDualSourceRenderer(loadProcAddressWithoutDualSource);
            const render_commands::GradientCommand supportedAlpha{
                .upperColor = {80, 160, 20, 64},
                .lowerColor = {80, 160, 20, 64},
                .yBegin = 20,
                .yEnd = 100,
            };
            const auto unsupported = noDualSourceRenderer.draw(
                supportedAlpha, framebuffer, width, height,
                field_gradient_gpu::CompositeMode::GsAlpha128SeparateAlpha);
            if (unsupported.submitted ||
                unsupported.error.find("dual-source blending unavailable") == std::string::npos ||
                !callerStateRestored())
                throw std::runtime_error("missing dual-source capability did not fail closed");
            glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            if (!checkPixel(32, 25, {31, 62, 93, 73},
                            "missing dual-source capability leaves target untouched"))
                return 1;
            noDualSourceRenderer.shutdown();
        }

        U incompleteFramebuffer{};
        genFramebuffers(1, &incompleteFramebuffer);
        clearTarget(31.0f / 255.0f, 62.0f / 255.0f,
                    93.0f / 255.0f, 73.0f / 255.0f);
        setCallerState();
        const auto incomplete = rendererGpu.draw(
            input, incompleteFramebuffer, width, height);
        if (incomplete.submitted ||
            incomplete.error.find("caller framebuffer incomplete") == std::string::npos ||
            !callerStateRestored())
            throw std::runtime_error("incomplete framebuffer did not fail closed");
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        if (!checkPixel(32, 25, {31, 62, 93, 73},
                        "incomplete framebuffer leaves caller target untouched"))
            return 1;
        deleteFramebuffers(1, &incompleteFramebuffer);

        clearTarget(31.0f / 255.0f, 62.0f / 255.0f,
                    93.0f / 255.0f, 73.0f / 255.0f);
        setCallerState();
        glEnable(0xFFFFFFFFu); // queue one real GL_INVALID_ENUM before draw
        const auto preexistingError = rendererGpu.draw(input, framebuffer, width, height);
        if (preexistingError.submitted ||
            preexistingError.error.find("pre-existing OpenGL errors consumed and reported: 0x0500") ==
                std::string::npos ||
            !callerStateRestored() || glGetError() != 0)
            throw std::runtime_error("pre-existing GL error was not reported/fail-closed");
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        if (!checkPixel(32, 25, {31, 62, 93, 73},
                        "pre-existing GL error leaves target untouched"))
            return 1;

        clearTarget(31.0f / 255.0f, 62.0f / 255.0f,
                    93.0f / 255.0f, 73.0f / 255.0f);
        setCallerState();
        {
            // The test loader injects a real GL error at glDrawArrays and
            // deliberately does not issue a draw.
            field_gradient_gpu::Renderer errorRenderer(loadProcAddressWithDrawError);
            const auto commandError = errorRenderer.draw(input, framebuffer, width, height);
            if (commandError.submitted ||
                commandError.error.find("OpenGL errors during gradient draw/state restore: 0x0500") ==
                    std::string::npos ||
                !callerStateRestored() || glGetError() != 0)
                throw std::runtime_error("GL command error was not reported/fail-closed");
            glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            if (!checkPixel(32, 25, {31, 62, 93, 73},
                            "GL command error leaves target untouched"))
                return 1;
            errorRenderer.shutdown();
        }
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

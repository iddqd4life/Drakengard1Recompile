#include "engine_state_extraction.h"
#include "field_gradient_gpu.h"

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
using U = unsigned;
using I = int;
using B = unsigned char;
constexpr U Framebuffer = 0x8D40;
constexpr U ColorAttachment0 = 0x8CE0;
constexpr U FramebufferComplete = 0x8CD5;

using GenFramebuffers = void(APIENTRY*)(I, U*);
using BindFramebuffer = void(APIENTRY*)(U, U);
using AttachTexture = void(APIENTRY*)(U, U, U, U, I);
using CheckFramebuffer = U(APIENTRY*)(U);
using DeleteFramebuffers = void(APIENTRY*)(I, const U*);

bool validWglProc(PROC address) noexcept {
    return address != nullptr &&
           address != reinterpret_cast<PROC>(1) &&
           address != reinterpret_cast<PROC>(2) &&
           address != reinterpret_cast<PROC>(3) &&
           address != reinterpret_cast<PROC>(-1);
}

void* loadProcAddress(const char* name) {
    auto address = wglGetProcAddress(name);
    if (!validWglProc(address)) {
        static HMODULE gl = LoadLibraryW(L"opengl32.dll");
        address = gl ? reinterpret_cast<PROC>(GetProcAddress(gl, name)) : nullptr;
    }
    return validWglProc(address) ? reinterpret_cast<void*>(address) : nullptr;
}

template<class T>
T load(const char* name) {
    auto result = reinterpret_cast<T>(loadProcAddress(name));
    if (!result) throw std::runtime_error(std::string("missing OpenGL function ") + name);
    return result;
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
    WNDCLASSW cls{};
    cls.lpfnWndProc = windowProc;
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = L"GradientEngineExtractGpuTest";
    if (!RegisterClassW(&cls) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        reason = "cannot register hidden WGL window";
        return false;
    }
    context.window = CreateWindowExW(
        0, cls.lpszClassName, L"", WS_OVERLAPPED, 0, 0, 16, 16,
        nullptr, nullptr, cls.hInstance, nullptr);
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
    if (!bootstrap) {
        reason = "WGL bootstrap context unavailable";
        return false;
    }
    if (!wglMakeCurrent(context.dc, bootstrap)) {
        wglDeleteContext(bootstrap);
        reason = "cannot make WGL bootstrap context current";
        return false;
    }

    using CreateContextAttribs = HGLRC(WINAPI*)(HDC, HGLRC, const int*);
    const PROC createProc = wglGetProcAddress("wglCreateContextAttribsARB");
    if (!validWglProc(createProc)) {
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(bootstrap);
        reason = "WGL_ARB_create_context unavailable";
        return false;
    }
    const auto create = reinterpret_cast<CreateContextAttribs>(createProc);
    constexpr int Major = 0x2091;
    constexpr int Minor = 0x2092;
    constexpr int Profile = 0x9126;
    constexpr int Core = 0x00000001;
    const int attributes[] = {Major, 4, Minor, 3, Profile, Core, 0};
    context.gl = create(context.dc, nullptr, attributes);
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

std::array<B, 4> readTopOriginPixel(I x, I y, I height) {
    std::array<B, 4> pixel{};
    glReadPixels(x, height - 1 - y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
    return pixel;
}

void storeU32(std::vector<std::uint8_t>& ram, std::uint32_t address,
              std::uint32_t value) {
    for (unsigned i = 0; i != 4; ++i)
        ram[address + i] = std::uint8_t(value >> (i * 8));
}

void storeS32(std::vector<std::uint8_t>& ram, std::uint32_t address,
              std::int32_t value) {
    storeU32(ram, address, std::bit_cast<std::uint32_t>(value));
}

void writeSyntheticObject(std::vector<std::uint8_t>& ram) {
    constexpr std::uint32_t object = 0x486910u;
    constexpr std::uint32_t gp = 0x572c70u;
    storeU32(ram, gp - 0x2720u, 4u);
    constexpr std::array<std::int32_t, 4> upper{10, 20, 30, 40};
    constexpr std::array<std::int32_t, 4> lower{110, 220, 130, 140};
    for (unsigned i = 0; i != 4; ++i) {
        storeS32(ram, object + 0x10u + i * 4u, upper[i]);
        storeS32(ram, object + 0x30u + i * 4u, lower[i]);
    }
    storeS32(ram, object + 0x54u, 20);
    storeS32(ram, object + 0x64u, 100);
}

int run() {
    Context context;
    std::string reason;
    if (!createContext(context, reason)) {
        std::fprintf(stderr, "SKIP: %s\n", reason.c_str());
        return 77;
    }
    const auto* rendererName = glGetString(GL_RENDERER);
    std::string renderer = rendererName
        ? reinterpret_cast<const char*>(rendererName) : "";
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

    constexpr I width = 640;
    constexpr I height = 480;
    const auto genFramebuffers = load<GenFramebuffers>("glGenFramebuffers");
    const auto bindFramebuffer = load<BindFramebuffer>("glBindFramebuffer");
    const auto attachTexture = load<AttachTexture>("glFramebufferTexture2D");
    const auto checkFramebuffer = load<CheckFramebuffer>("glCheckFramebufferStatus");
    const auto deleteFramebuffers = load<DeleteFramebuffers>("glDeleteFramebuffers");

    U framebuffer{};
    U texture{};
    genFramebuffers(1, &framebuffer);
    bindFramebuffer(Framebuffer, framebuffer);
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    attachTexture(Framebuffer, ColorAttachment0, GL_TEXTURE_2D, texture, 0);
    if (checkFramebuffer(Framebuffer) != FramebufferComplete)
        throw std::runtime_error("extractor-to-GPU test framebuffer incomplete");

    constexpr std::uint32_t object = 0x486910u;
    constexpr std::uint32_t gp = 0x572c70u;
    constexpr std::size_t ramSize = 0x570554u;
    std::vector<std::uint8_t> ram(ramSize);
    writeSyntheticObject(ram);
    const auto makeCall = [&] {
        return gradient_engine_state::CallView{
            ram, 0x269608u, 0x19ffe4u, object, 1u, gp};
    };

    glViewport(0, 0, width, height);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    glFinish();

    {
        field_gradient_gpu::Renderer rendererGpu(loadProcAddress);
        // Unsupported call state must leave the output alone and never reach
        // Renderer::draw. Confirm that the clear framebuffer is still intact.
        render_commands::GradientCommand output{
            .upperColor = {-1, -2, -3, -4},
            .lowerColor = {-5, -6, -7, -8},
            .yBegin = -9,
            .yEnd = -10,
        };
        const auto before = output;
        auto unsupported = makeCall();
        ++unsupported.pc;
        if (gradient_engine_state::extractGradient(unsupported, output) !=
                gradient_engine_state::ExtractionError::wrongEntry ||
            output.upperColor != before.upperColor ||
            output.lowerColor != before.lowerColor ||
            output.yBegin != before.yBegin || output.yEnd != before.yEnd)
            throw std::runtime_error("unsupported extraction changed output");
        glFinish();
        if (readTopOriginPixel(32, 25, height) != std::array<B, 4>{0, 0, 0, 0})
            throw std::runtime_error("unsupported extraction changed framebuffer");

        const auto valid = gradient_engine_state::extractGradient(makeCall(), output);
        if (valid != gradient_engine_state::ExtractionError::none)
            throw std::runtime_error("synthetic engine state was not extracted");
        const auto draw = rendererGpu.draw(output, framebuffer, width, height);
        if (!draw.submitted)
            throw std::runtime_error("GPU renderer rejected extracted command: " + draw.error);
        glFinish();
        if (readTopOriginPixel(32, 25, height) !=
            std::array<B, 4>{16, 33, 36, 46})
            throw std::runtime_error("extractor-to-GPU framebuffer pixel mismatch");
        rendererGpu.shutdown();
    }

    bindFramebuffer(Framebuffer, 0);
    deleteFramebuffers(1, &framebuffer);
    glDeleteTextures(1, &texture);
    std::puts("PASS: synthetic engine RAM -> extractor -> GPU renderer -> framebuffer");
    return 0;
}

void APIENTRY sentinelTestTarget() {}

int runWglProcSentinelTest() {
    const std::array<PROC, 5> invalid{
        nullptr,
        reinterpret_cast<PROC>(1),
        reinterpret_cast<PROC>(2),
        reinterpret_cast<PROC>(3),
        reinterpret_cast<PROC>(-1),
    };
    for (const PROC address : invalid) {
        if (validWglProc(address)) {
            std::fputs("FAIL: invalid WGL sentinel was accepted\n", stderr);
            return 1;
        }
    }
    if (!validWglProc(reinterpret_cast<PROC>(&sentinelTestTarget))) {
        std::fputs("FAIL: ordinary function pointer was rejected\n", stderr);
        return 1;
    }
    std::puts("PASS: WGL null/1/2/3/-1 sentinels rejected");
    return 0;
}
} // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--test-wgl-proc-sentinels")
        return runWglProcSentinelTest();
    try {
        return run();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: %s\n", error.what());
        return 1;
    } catch (...) {
        std::fputs("FAIL: unexpected extractor-to-GPU test error\n", stderr);
        return 1;
    }
}

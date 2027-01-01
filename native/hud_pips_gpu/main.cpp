#include "hud_pips_gpu.h"
#include "hud_pips_gpu_test_seams.h"

#include <windows.h>
#include <GL/gl.h>

#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using U = unsigned;
using I = int;
template<class T>
T glProc(const char* name) {
    auto address = wglGetProcAddress(name);
    if (!address || address == reinterpret_cast<PROC>(1) ||
        address == reinterpret_cast<PROC>(2) || address == reinterpret_cast<PROC>(3) ||
        address == reinterpret_cast<PROC>(-1)) {
        const auto module = GetModuleHandleW(L"opengl32.dll");
        address = module ? reinterpret_cast<PROC>(GetProcAddress(module, name)) : nullptr;
    }
    if (!address) throw std::runtime_error(std::string("missing GL function: ") + name);
    return reinterpret_cast<T>(address);
}

void* resolve(const char* name) {
    auto address = wglGetProcAddress(name);
    if (!address || address == reinterpret_cast<PROC>(1) ||
        address == reinterpret_cast<PROC>(2) || address == reinterpret_cast<PROC>(3) ||
        address == reinterpret_cast<PROC>(-1)) {
        const auto module = GetModuleHandleW(L"opengl32.dll");
        address = module ? reinterpret_cast<PROC>(GetProcAddress(module, name)) : nullptr;
    }
    return reinterpret_cast<void*>(address);
}

struct WglContext {
    HWND window{};
    HDC dc{};
    HGLRC context{};
    ~WglContext() {
        if (context) {
            wglMakeCurrent(nullptr, nullptr);
            wglDeleteContext(context);
        }
        if (dc && window) ReleaseDC(window, dc);
        if (window) DestroyWindow(window);
    }
};

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    return DefWindowProcW(window, message, wParam, lParam);
}

void createContext(WglContext& out) {
    constexpr wchar_t name[] = L"NativeHudPipsGpuProbe";
    WNDCLASSW cls{};
    cls.lpfnWndProc = windowProc;
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = name;
    if (!RegisterClassW(&cls) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        throw std::runtime_error("RegisterClassW failed");
    out.window = CreateWindowExW(0, name, L"", WS_OVERLAPPED, 0, 0, 8, 8,
                                 nullptr, nullptr, cls.hInstance, nullptr);
    if (!out.window || !(out.dc = GetDC(out.window)))
        throw std::runtime_error("hidden WGL window creation failed");

    PIXELFORMATDESCRIPTOR pfd{};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cAlphaBits = 8;
    pfd.iLayerType = PFD_MAIN_PLANE;
    const int format = ChoosePixelFormat(out.dc, &pfd);
    if (!format || !SetPixelFormat(out.dc, format, &pfd))
        throw std::runtime_error("WGL pixel format unavailable");

    HGLRC bootstrap = wglCreateContext(out.dc);
    if (!bootstrap || !wglMakeCurrent(out.dc, bootstrap))
        throw std::runtime_error("WGL bootstrap context unavailable");
    using CreateContextFn = HGLRC(WINAPI*)(HDC, HGLRC, const int*);
    auto create = reinterpret_cast<CreateContextFn>(wglGetProcAddress("wglCreateContextAttribsARB"));
    if (!create) {
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(bootstrap);
        throw std::runtime_error("WGL_ARB_create_context unavailable; OpenGL 4.3 required");
    }
    constexpr int Major = 0x2091, Minor = 0x2092, ProfileMask = 0x9126, CoreProfile = 1;
    const int attributes[]{Major, 4, Minor, 3, ProfileMask, CoreProfile, 0};
    out.context = create(out.dc, nullptr, attributes);
    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(bootstrap);
    if (!out.context || !wglMakeCurrent(out.dc, out.context))
        throw std::runtime_error("OpenGL 4.3 core context unavailable");
}

std::vector<std::uint8_t> syntheticAsset() {
    // Four row-major indexed4 pixels (indices 1,2,3,4), then a 16-entry RGBA8
    // palette. This is a deliberately tiny test format, not a game asset.
    std::vector<std::uint8_t> bytes(2 + 64, 0);
    bytes[0] = 0x21;
    bytes[1] = 0x43;
    const auto set = [&](unsigned index, std::array<std::uint8_t, 4> rgba) {
        for (unsigned c = 0; c < 4; ++c) bytes[2 + index * 4 + c] = rgba[c];
    };
    set(1, {255, 0, 0, 255});
    set(2, {0, 255, 0, 128});
    set(3, {0, 0, 255, 128});
    set(4, {255, 255, 255, 64});
    return bytes;
}

bool nearByte(int actual, int expected) {
    return std::abs(actual - expected) <= 1;
}

void runSafetySeamTests() {
    using native_hud_pips::detail::acquireObjectPair;
    using native_hud_pips::detail::validateIndexed4Layout;
    std::string error;
    if (!validateIndexed4Layout(66, 0, 2, 4, 1, error))
        throw std::runtime_error("valid tiny indexed4 layout rejected: " + error);
    if (validateIndexed4Layout(std::uint64_t(UINT32_MAX) + 1u, 0, 2, 4, 1, error) ||
        error.find("uint address space") == std::string::npos)
        throw std::runtime_error("greater-than-uint32 asset size was not rejected safely");
    if (validateIndexed4Layout(UINT32_MAX, 0, UINT32_MAX - 31u, 4, 1, error) ||
        error.empty())
        throw std::runtime_error("overflowing palette end was not rejected");

    std::uint32_t buffer{}, vao{};
    std::uint32_t deletedBuffer{}, deletedVao{};
    const bool created = acquireObjectPair(
        buffer, vao,
        [](std::uint32_t& id) { id = 17; },
        [&](std::uint32_t id) { deletedBuffer = id; },
        [](std::uint32_t& id) { id = 0; },
        [&](std::uint32_t id) { deletedVao = id; },
        error);
    if (created || buffer || vao || deletedBuffer != 17 || deletedVao || error.empty())
        throw std::runtime_error("partial GL object allocation did not roll back");

    deletedBuffer = deletedVao = 0;
    const bool complete = acquireObjectPair(
        buffer, vao,
        [](std::uint32_t& id) { id = 21; },
        [&](std::uint32_t id) { deletedBuffer = id; },
        [](std::uint32_t& id) { id = 22; },
        [&](std::uint32_t id) { deletedVao = id; },
        error);
    if (!complete || buffer != 21 || vao != 22 || deletedBuffer || deletedVao)
        throw std::runtime_error("complete GL object allocation seam failed");
}
} // namespace

int main() {
    try {
        runSafetySeamTests();
        WglContext context;
        createContext(context);
        const auto version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
        if (!version) throw std::runtime_error("OpenGL version query failed");
        const auto rendererName = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        if (!rendererName) throw std::runtime_error("OpenGL renderer query failed");
        std::string rendererText(rendererName);
        std::string lowerRenderer = rendererText;
        for (char& ch : lowerRenderer)
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (lowerRenderer.find("gdi generic") != std::string::npos ||
            lowerRenderer.find("basic render") != std::string::npos ||
            lowerRenderer.find("llvmpipe") != std::string::npos ||
            lowerRenderer.find("swiftshader") != std::string::npos ||
            lowerRenderer.find("software") != std::string::npos) {
            std::cerr << "SKIP: software OpenGL renderer refused: " << rendererText << "\n";
            return 77;
        }
        std::cout << "OpenGL " << version << " | " << rendererText << "\n";

        using GenTexturesFn = void(APIENTRY*)(I, U*);
        using BindTextureFn = void(APIENTRY*)(U, U);
        using TexImage2DFn = void(APIENTRY*)(U, I, I, I, I, I, U, U, const void*);
        using TexParameteriFn = void(APIENTRY*)(U, U, I);
        using GenFramebuffersFn = void(APIENTRY*)(I, U*);
        using BindFramebufferFn = void(APIENTRY*)(U, U);
        using FramebufferTexture2DFn = void(APIENTRY*)(U, U, U, U, I);
        using CheckFramebufferStatusFn = U(APIENTRY*)(U);
        const auto genTextures = glProc<GenTexturesFn>("glGenTextures");
        const auto bindTexture = glProc<BindTextureFn>("glBindTexture");
        const auto texImage2D = glProc<TexImage2DFn>("glTexImage2D");
        const auto texParameteri = glProc<TexParameteriFn>("glTexParameteri");
        const auto genFramebuffers = glProc<GenFramebuffersFn>("glGenFramebuffers");
        const auto bindFramebuffer = glProc<BindFramebufferFn>("glBindFramebuffer");
        const auto framebufferTexture2D = glProc<FramebufferTexture2DFn>("glFramebufferTexture2D");
        const auto checkFramebufferStatus = glProc<CheckFramebufferStatusFn>("glCheckFramebufferStatus");

        U target{}, fbo{};
        genTextures(1, &target);
        bindTexture(0x0de1, target);
        texImage2D(0x0de1, 0, 0x8058, 3, 1, 0, 0x1908, 0x1401, nullptr);
        texParameteri(0x0de1, 0x2801, 0x2600);
        texParameteri(0x0de1, 0x2800, 0x2600);
        genFramebuffers(1, &fbo);
        bindFramebuffer(0x8d40, fbo);
        framebufferTexture2D(0x8d40, 0x8ce0, 0x0de1, target, 0);
        if (checkFramebufferStatus(0x8d40) != 0x8cd5)
            throw std::runtime_error("synthetic RGBA8 framebuffer incomplete");

        glViewport(0, 0, 3, 1);
        glDisable(0x0bd0); // dither
        glClearColor(0, 0, 1, 1);
        glClear(GL_COLOR_BUFFER_BIT);

        auto bytes = syntheticAsset();
        native_hud_pips::HudPipsGpu renderer(resolve);
        std::string error;
        const native_hud_pips::Indexed4Texture texture{bytes, 0, 2, 4, 1};
        if (!renderer.upload(texture, error)) throw std::runtime_error(error);

        using native_hud_pips::PipDraw;
        // Pixel 0: red -> half-alpha green -> half-alpha blue.
        // Pixel 1: red -> half-alpha green.
        // Pixel 2: green -> opaque red, proving submission order matters.
        const std::array<PipDraw, 7> draws{{
            {0, 0, 1, 1, 0, 0, 255},
            {1, 0, 1, 1, 0, 0, 255},
            {0, 0, 1, 1, 1, 0, 255},
            {1, 0, 1, 1, 1, 0, 255},
            {0, 0, 1, 1, 2, 0, 255},
            {2, 0, 1, 1, 1, 0, 255},
            {2, 0, 1, 1, 0, 0, 255},
        }};
        for (const auto& draw : draws)
            if (!renderer.draw(draw, 3, 1, error)) throw std::runtime_error(error);

        std::array<std::uint8_t, 12> pixels{};
        glReadPixels(0, 0, 3, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        const std::array<std::array<int, 4>, 3> expected{{
            {{63, 64, 128, 255}}, {{127, 128, 0, 255}}, {{255, 0, 0, 255}}
        }};
        bool pass = true;
        for (std::size_t i = 0; i < expected.size(); ++i) {
            for (std::size_t c = 0; c < 4; ++c) {
                if (!nearByte(pixels[i * 4 + c], expected[i][c])) {
                    std::cerr << "pixel " << i << " channel " << c << ": got "
                              << unsigned(pixels[i * 4 + c]) << ", expected "
                              << expected[i][c] << "\n";
                    pass = false;
                }
            }
        }

        const native_hud_pips::PipDraw outOfBounds{3, 0, 1, 1, 0, 0, 255};
        if (renderer.draw(outOfBounds, 3, 1, error) || error.empty())
            throw std::runtime_error("out-of-bounds semantic draw was not rejected");
        renderer.shutdown();
        const auto getError = glProc<U(APIENTRY*)()>("glGetError");
        if (getError() != GL_NO_ERROR) throw std::runtime_error("OpenGL error");
        std::cout << "Indexed4 GPU pips: " << (pass ? "PASS" : "FAIL")
                  << " (GPU quad, palette decode, alpha/order framebuffer check)\n";
        return pass ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << "native_hud_pips_gpu_test: " << e.what() << "\n";
        return 2;
    }
}

#include <windows.h>
#include <GL/gl.h>

#include "frame_resource_lifetime.h"
#include "hud_pips_gpu.h"

#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace drakengard::frame_resource_lifetime;
using Enum = unsigned;
using UInt = unsigned;
using Int = int;
using Size = int;
using Sync = void*;

constexpr Enum kFramebuffer = 0x8d40;
constexpr Enum kColorAttachment0 = 0x8ce0;
constexpr Enum kFramebufferComplete = 0x8cd5;
constexpr Enum kTexture2D = 0x0de1;
constexpr Enum kRgba8 = 0x8058;
constexpr Enum kRgba = 0x1908;
constexpr Enum kUnsignedByte = 0x1401;
constexpr Enum kTextureMinFilter = 0x2801;
constexpr Enum kTextureMagFilter = 0x2800;
constexpr Enum kNearest = 0x2600;
constexpr Enum kFenceSync = 0x9117;
constexpr Enum kAlreadySignaled = 0x911a;
constexpr Enum kTimeoutExpired = 0x911b;
constexpr Enum kConditionSatisfied = 0x911c;
constexpr Enum kWaitFailed = 0x911d;
constexpr Enum kInvalidValue = 0x0501;

using GenFramebuffers = void(APIENTRY*)(Size, UInt*);
using BindFramebuffer = void(APIENTRY*)(Enum, UInt);
using FramebufferTexture2D = void(APIENTRY*)(Enum, Enum, Enum, UInt, Int);
using CheckFramebufferStatus = Enum(APIENTRY*)(Enum);
using DeleteFramebuffers = void(APIENTRY*)(Size, const UInt*);
using FenceSync = Sync(APIENTRY*)(Enum, unsigned);
using ClientWaitSync = Enum(APIENTRY*)(Sync, unsigned, std::uint64_t);
using DeleteSync = void(APIENTRY*)(Sync);
using Flush = void(APIENTRY*)();
using GenTextures = void(APIENTRY*)(Size, UInt*);
using BindTexture = void(APIENTRY*)(Enum, UInt);
using TexParameteri = void(APIENTRY*)(Enum, Enum, Int);
using TexImage2D = void(APIENTRY*)(Enum, Int, Int, Size, Size, Int, Enum, Enum, const void*);

void* resolve(const char* name) {
    auto address = wglGetProcAddress(name);
    if (!address || address == reinterpret_cast<PROC>(1) ||
        address == reinterpret_cast<PROC>(2) || address == reinterpret_cast<PROC>(3) ||
        address == reinterpret_cast<PROC>(-1)) {
        static HMODULE gl = LoadLibraryW(L"opengl32.dll");
        address = gl ? reinterpret_cast<PROC>(GetProcAddress(gl, name)) : nullptr;
    }
    return reinterpret_cast<void*>(address);
}

template<class Function>
Function loadGl(const char* name) {
    auto* address = resolve(name);
    if (!address) throw std::runtime_error(std::string("missing OpenGL function ") + name);
    return reinterpret_cast<Function>(address);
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

bool createContext(WglContext& out, std::string& reason) {
    constexpr wchar_t name[] = L"FrameResourceHudSsboVerticalTest";
    WNDCLASSW cls{};
    cls.lpfnWndProc = windowProc;
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = name;
    if (!RegisterClassW(&cls) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        reason = "RegisterClassW failed";
        return false;
    }
    out.window = CreateWindowExW(0, name, L"", WS_OVERLAPPED, 0, 0, 8, 8,
                                 nullptr, nullptr, cls.hInstance, nullptr);
    if (!out.window || !(out.dc = GetDC(out.window))) {
        reason = "hidden WGL window creation failed";
        return false;
    }
    PIXELFORMATDESCRIPTOR pfd{};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cAlphaBits = 8;
    pfd.iLayerType = PFD_MAIN_PLANE;
    const int format = ChoosePixelFormat(out.dc, &pfd);
    if (!format || !SetPixelFormat(out.dc, format, &pfd)) {
        reason = "WGL pixel format unavailable";
        return false;
    }

    HGLRC bootstrap = wglCreateContext(out.dc);
    if (!bootstrap || !wglMakeCurrent(out.dc, bootstrap)) {
        if (bootstrap) wglDeleteContext(bootstrap);
        reason = "WGL bootstrap context unavailable";
        return false;
    }
    using CreateContext = HGLRC(WINAPI*)(HDC, HGLRC, const int*);
    auto create = reinterpret_cast<CreateContext>(wglGetProcAddress("wglCreateContextAttribsARB"));
    if (!create) {
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(bootstrap);
        reason = "WGL_ARB_create_context unavailable";
        return false;
    }
    constexpr int major = 0x2091, minor = 0x2092, profileMask = 0x9126, coreProfile = 1;
    const int attributes[]{major, 4, minor, 3, profileMask, coreProfile, 0};
    out.context = create(out.dc, nullptr, attributes);
    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(bootstrap);
    if (!out.context || !wglMakeCurrent(out.dc, out.context)) {
        if (out.context) {
            wglDeleteContext(out.context);
            out.context = nullptr;
        }
        reason = "OpenGL 4.3 core context unavailable";
        return false;
    }
    return true;
}

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

bool isKnownSoftwareRenderer(std::string name) {
    for (char& ch : name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return name.find("gdi generic") != std::string::npos ||
           name.find("basic render") != std::string::npos ||
           name.find("llvmpipe") != std::string::npos ||
           name.find("swiftshader") != std::string::npos ||
           name.find("software") != std::string::npos;
}

enum class Poll {
    Pending,
    Completed,
    Failed,
    Stale,
};

// Test-only adapter. It owns the sole HudPipsGpu instance, and consequently
// routes every upload/draw call made by this harness through Registry.
// It is not a guard for unrelated callers or a production integration layer.
class HudSsboAdapter final {
public:
    explicit HudSsboAdapter(ClientWaitSync wait, DeleteSync del, FenceSync fence, Flush flush)
        : renderer_(resolve), wait_(wait), delete_(del), fence_(fence), flush_(flush) {}

    ~HudSsboAdapter() {
        if (producerFence_) delete_(producerFence_);
        if (consumerFence_) delete_(consumerFence_);
    }

    bool upload(Generation generation, const native_hud_pips::Indexed4Texture& asset,
                std::string& error) {
        if (producerFence_ || consumerFence_ ||
            !registry_.acquireProducer(kResource, generation))
            return false;
        generation_ = generation;
        ++uploadCalls_;

        const bool uploaded = renderer_.upload(asset, error);
        require(registry_.producerSubmitted(kResource, generation),
                "producer ownership transition failed after upload attempt");
        if (!uploaded) {
            require(registry_.producerCompleted(kResource, generation, Completion::Failed),
                    "failed upload could not quarantine SSBO");
            return false;
        }

        producerFence_ = fence_(kFenceSync, 0);
        if (!producerFence_) {
            require(registry_.producerCompleted(kResource, generation, Completion::Failed),
                    "failed producer fence could not quarantine SSBO");
            error = "glFenceSync failed after HudPipsGpu::upload";
            return false;
        }
        flush_();
        return true;
    }

    Poll pollProducer(Generation generation, bool report) {
        if (generation != generation_ || !producerFence_) return Poll::Stale;
        const Enum status = wait_(producerFence_, 0, 0);
        if (report || status != kTimeoutExpired)
            std::printf("HUD producer glClientWaitSync(timeout=0) -> 0x%04x\n", status);
        if (status == kTimeoutExpired) return Poll::Pending;

        const auto completion = status == kAlreadySignaled || status == kConditionSatisfied
                                    ? Completion::Signaled
                                    : status == kWaitFailed ? Completion::Failed : Completion::Unknown;
        require(registry_.producerCompleted(kResource, generation, completion),
                "producer fence status rejected by Registry");
        delete_(producerFence_);
        producerFence_ = nullptr;
        return completion == Completion::Signaled ? Poll::Completed : Poll::Failed;
    }

    bool draw(Generation generation, const native_hud_pips::PipDraw& pip,
              Int canvasWidth, Int canvasHeight, std::string& error) {
        if (generation != generation_ ||
            !registry_.acquireConsumer(kResource, generation))
            return false;
        const bool drawn = renderer_.draw(pip, canvasWidth, canvasHeight, error);
        require(registry_.consumerSubmitted(kResource, generation),
                "consumer ownership transition failed after draw attempt");
        if (!drawn) {
            require(registry_.consumerCompleted(kResource, generation, Completion::Failed),
                    "failed draw could not quarantine SSBO");
            return false;
        }

        consumerFence_ = fence_(kFenceSync, 0);
        if (!consumerFence_) {
            require(registry_.consumerCompleted(kResource, generation, Completion::Failed),
                    "failed consumer fence could not quarantine SSBO");
            error = "glFenceSync failed after HudPipsGpu::draw";
            return false;
        }
        flush_();
        return true;
    }

    Poll pollConsumer(Generation generation, bool report) {
        if (generation != generation_ || !consumerFence_) return Poll::Stale;
        const Enum status = wait_(consumerFence_, 0, 0);
        if (report || status != kTimeoutExpired)
            std::printf("HUD consumer glClientWaitSync(timeout=0) -> 0x%04x\n", status);
        if (status == kTimeoutExpired) return Poll::Pending;

        const auto completion = status == kAlreadySignaled || status == kConditionSatisfied
                                    ? Completion::Signaled
                                    : status == kWaitFailed ? Completion::Failed : Completion::Unknown;
        require(registry_.consumerCompleted(kResource, generation, completion),
                "consumer fence status rejected by Registry");
        delete_(consumerFence_);
        consumerFence_ = nullptr;
        return completion == Completion::Signaled ? Poll::Completed : Poll::Failed;
    }

    State state() const { return registry_.inspect(kResource).state; }
    std::size_t uploadCalls() const { return uploadCalls_; }

private:
    static constexpr ResourceId kResource = 0x4855445353424full;
    Registry registry_;
    native_hud_pips::HudPipsGpu renderer_;
    ClientWaitSync wait_{};
    DeleteSync delete_{};
    FenceSync fence_{};
    Flush flush_{};
    Sync producerFence_{};
    Sync consumerFence_{};
    Generation generation_{};
    std::size_t uploadCalls_{};
};

std::vector<std::uint8_t> syntheticAsset() {
    std::vector<std::uint8_t> bytes(2 + 64, 0);
    bytes[0] = 0x21;
    bytes[1] = 0x43;
    const auto set = [&](unsigned index, std::array<std::uint8_t, 4> rgba) {
        for (unsigned c = 0; c < 4; ++c) bytes[2 + index * 4 + c] = rgba[c];
    };
    set(1, {255, 0, 0, 255});
    set(2, {0, 255, 0, 128});
    return bytes;
}

bool pollToCompletion(HudSsboAdapter& adapter, bool producer, Generation generation) {
    for (unsigned attempt = 0; attempt < 5000; ++attempt) {
        const Poll status = producer ? adapter.pollProducer(generation, attempt == 0)
                                     : adapter.pollConsumer(generation, attempt == 0);
        if (status == Poll::Pending) {
            Sleep(1);
            continue;
        }
        return status == Poll::Completed;
    }
    return false;
}

void verifyFailureQuarantine(ClientWaitSync wait) {
    using namespace drakengard::frame_resource_lifetime;
    Registry registry;
    constexpr ResourceId resource = 0x4552524f52;
    require(registry.acquireProducer(resource, 1), "error-path producer ownership rejected");
    require(registry.producerSubmitted(resource, 1), "error-path producer submit rejected");
    const Enum status = wait(nullptr, 0, 0);
    const Enum glError = glGetError();
    std::printf("invalid GLsync glClientWaitSync(timeout=0) -> 0x%04x, glGetError -> 0x%04x\n",
                status, glError);
    require(status == kWaitFailed && glError == kInvalidValue,
            "invalid sync did not yield real GL_WAIT_FAILED/GL_INVALID_VALUE");
    require(registry.producerCompleted(resource, 1, Completion::Failed),
            "real API failure rejected by Registry");
    require(registry.inspect(resource).state == State::Quarantined,
            "real API failure did not quarantine resource");
    require(!registry.acquireProducer(resource, 2), "quarantined resource was reusable");
}

int run() {
    WglContext context;
    std::string reason;
    if (!createContext(context, reason)) {
        std::fprintf(stderr, "SKIP: %s\n", reason.c_str());
        return 77;
    }
    const auto* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const auto* rendererName = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    if (!version || !rendererName) throw std::runtime_error("OpenGL context query failed");
    if (isKnownSoftwareRenderer(rendererName)) {
        std::fprintf(stderr, "SKIP: known software OpenGL renderer: %s\n", rendererName);
        return 77;
    }
    std::printf("OpenGL %s; renderer: %s\n", version, rendererName);

    const auto genFramebuffers = loadGl<GenFramebuffers>("glGenFramebuffers");
    const auto bindFramebuffer = loadGl<BindFramebuffer>("glBindFramebuffer");
    const auto attachTexture = loadGl<FramebufferTexture2D>("glFramebufferTexture2D");
    const auto checkFramebuffer = loadGl<CheckFramebufferStatus>("glCheckFramebufferStatus");
    const auto deleteFramebuffers = loadGl<DeleteFramebuffers>("glDeleteFramebuffers");
    const auto genTextures = loadGl<GenTextures>("glGenTextures");
    const auto bindTexture = loadGl<BindTexture>("glBindTexture");
    const auto texParameteri = loadGl<TexParameteri>("glTexParameteri");
    const auto texImage2D = loadGl<TexImage2D>("glTexImage2D");
    const auto fence = loadGl<FenceSync>("glFenceSync");
    const auto wait = loadGl<ClientWaitSync>("glClientWaitSync");
    const auto deleteSync = loadGl<DeleteSync>("glDeleteSync");
    const auto flush = loadGl<Flush>("glFlush");

    UInt texture{}, framebuffer{};
    genTextures(1, &texture);
    bindTexture(kTexture2D, texture);
    texParameteri(kTexture2D, kTextureMinFilter, kNearest);
    texParameteri(kTexture2D, kTextureMagFilter, kNearest);
    texImage2D(kTexture2D, 0, static_cast<Int>(kRgba8), 1, 1, 0, kRgba, kUnsignedByte, nullptr);
    genFramebuffers(1, &framebuffer);
    bindFramebuffer(kFramebuffer, framebuffer);
    attachTexture(kFramebuffer, kColorAttachment0, kTexture2D, texture, 0);
    require(checkFramebuffer(kFramebuffer) == kFramebufferComplete,
            "test RGBA8 framebuffer is incomplete");
    glViewport(0, 0, 1, 1);
    glDisable(0x0bd0); // GL_DITHER
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);

    {
        HudSsboAdapter adapter(wait, deleteSync, fence, flush);
        auto bytes = syntheticAsset();
        const native_hud_pips::Indexed4Texture asset{bytes, 0, 2, 4, 1};
        std::string error;
        constexpr Generation generation = 41;
        require(adapter.upload(generation, asset, error),
                ("actual HudPipsGpu::upload failed: " + error).c_str());
        require(adapter.state() == drakengard::frame_resource_lifetime::State::ProducerPending,
                "SSBO not held pending producer fence");

        require(adapter.pollProducer(generation - 1, true) == Poll::Stale,
                "stale producer generation was accepted");
        require(adapter.state() == drakengard::frame_resource_lifetime::State::ProducerPending,
                "stale producer poll changed ownership");
        require(!adapter.upload(generation + 1, asset, error),
                "second real upload was not blocked while producer pending");
        require(adapter.uploadCalls() == 1, "blocked upload reached HudPipsGpu");

        require(pollToCompletion(adapter, true, generation),
                "real producer fence failed or exceeded bounded test timeout");
        require(adapter.state() == drakengard::frame_resource_lifetime::State::Ready,
                "producer fence did not grant consumer readiness");
        require(!adapter.upload(generation + 1, asset, error),
                "upload was allowed before consumer ownership/completion");
        require(adapter.uploadCalls() == 1, "ready-state blocked upload reached HudPipsGpu");

        const native_hud_pips::PipDraw pip{0, 0, 1, 1, 0, 0, 255};
        require(adapter.draw(generation, pip, 1, 1, error),
                ("actual HudPipsGpu::draw failed: " + error).c_str());
        require(adapter.state() == drakengard::frame_resource_lifetime::State::ConsumerPending,
                "SSBO not held pending consumer fence");
        require(adapter.pollConsumer(generation - 1, true) == Poll::Stale,
                "stale consumer generation was accepted");
        require(adapter.state() == drakengard::frame_resource_lifetime::State::ConsumerPending,
                "stale consumer poll changed ownership");
        require(!adapter.upload(generation + 1, asset, error),
                "actual SSBO upload was allowed before consumer fence completion");
        require(adapter.uploadCalls() == 1,
                "consumer-pending blocked upload reached HudPipsGpu");

        require(pollToCompletion(adapter, false, generation),
                "real consumer fence failed or exceeded bounded test timeout");
        require(adapter.state() == drakengard::frame_resource_lifetime::State::Free,
                "consumer fence did not release SSBO ownership");
        const auto staleCompletion = adapter.pollConsumer(generation, true);
        require(staleCompletion == Poll::Stale, "deleted consumer fence remained pollable");

        std::array<std::uint8_t, 4> pixel{};
        glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
        require(pixel == std::array<std::uint8_t, 4>{255, 0, 0, 255},
                "test framebuffer did not contain the GPU-drawn pip");
        require(glGetError() == GL_NO_ERROR, "unexpected GL error after HUD test");
    }

    verifyFailureQuarantine(wait);
    loadGl<BindFramebuffer>("glBindFramebuffer")(kFramebuffer, 0);
    deleteFramebuffers(1, &framebuffer);
    loadGl<void(APIENTRY*)(Size, const UInt*)>("glDeleteTextures")(1, &texture);
    std::puts("PASS: HudPipsGpu SSBO upload/draw guarded by real producer/consumer fences");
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

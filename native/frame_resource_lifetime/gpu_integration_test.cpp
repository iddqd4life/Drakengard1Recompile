#include <windows.h>
#include <GL/gl.h>

#include "frame_resource_lifetime.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>

namespace {
using Enum = unsigned;
using UInt = unsigned;
using Int = int;
using Size = int;
using Sync = void*;

constexpr Enum kComputeShader = 0x91b9;
constexpr Enum kShaderStorageBuffer = 0x90d2;
constexpr Enum kDynamicDraw = 0x88e8;
constexpr Enum kShaderStorageBarrierBit = 0x00002000;
constexpr Enum kGlVersion = 0x1f02;
constexpr Enum kGlRenderer = 0x1f01;
constexpr Enum kGlMajorVersion = 0x821b;
constexpr Enum kGlMinorVersion = 0x821c;
constexpr Enum kFenceSync = 0x9117;
constexpr Enum kAlreadySignaled = 0x911a;
constexpr Enum kTimeoutExpired = 0x911b;
constexpr Enum kConditionSatisfied = 0x911c;
constexpr Enum kWaitFailed = 0x911d;
constexpr Enum kInvalidValue = 0x0501;

using CreateShader = UInt(APIENTRY*)(Enum);
using ShaderSource = void(APIENTRY*)(UInt, Size, const char* const*, const Int*);
using CompileShader = void(APIENTRY*)(UInt);
using GetShaderiv = void(APIENTRY*)(UInt, Enum, Int*);
using GetShaderInfoLog = void(APIENTRY*)(UInt, Size, Size*, char*);
using DeleteShader = void(APIENTRY*)(UInt);
using CreateProgram = UInt(APIENTRY*)();
using AttachShader = void(APIENTRY*)(UInt, UInt);
using LinkProgram = void(APIENTRY*)(UInt);
using GetProgramiv = void(APIENTRY*)(UInt, Enum, Int*);
using GetProgramInfoLog = void(APIENTRY*)(UInt, Size, Size*, char*);
using DeleteProgram = void(APIENTRY*)(UInt);
using UseProgram = void(APIENTRY*)(UInt);
using GenBuffers = void(APIENTRY*)(Size, UInt*);
using BindBuffer = void(APIENTRY*)(Enum, UInt);
using BufferData = void(APIENTRY*)(Enum, std::intptr_t, const void*, Enum);
using BindBufferBase = void(APIENTRY*)(Enum, UInt, UInt);
using DeleteBuffers = void(APIENTRY*)(Size, const UInt*);
using DispatchCompute = void(APIENTRY*)(UInt, UInt, UInt);
using MemoryBarrier = void(APIENTRY*)(Enum);
using FenceSync = Sync(APIENTRY*)(Enum, unsigned);
using ClientWaitSync = Enum(APIENTRY*)(Sync, unsigned, std::uint64_t);
using DeleteSync = void(APIENTRY*)(Sync);
using GetIntegerv = void(APIENTRY*)(Enum, Int*);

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

template<class Function>
Function loadGl(const char* name) {
    auto* address = loadProcAddress(name);
    if (!address) throw std::runtime_error(std::string("missing OpenGL function ") + name);
    return reinterpret_cast<Function>(address);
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
    static constexpr wchar_t className[] = L"FrameResourceLifetimeGpuTestWindow";
    WNDCLASSW cls{};
    cls.lpfnWndProc = windowProc;
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = className;
    if (!RegisterClassW(&cls) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        reason = "cannot register hidden WGL window";
        return false;
    }
    context.window = CreateWindowExW(0, className, L"Frame resource lifetime GPU test",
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
    using CreateContextAttribs = HGLRC(WINAPI*)(HDC, HGLRC, const int*);
    auto createAttribs = reinterpret_cast<CreateContextAttribs>(
        wglGetProcAddress("wglCreateContextAttribsARB"));
    if (!createAttribs) {
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(bootstrap);
        reason = "WGL_ARB_create_context unavailable (OpenGL 4.3 required)";
        return false;
    }
    constexpr int majorVersion = 0x2091;
    constexpr int minorVersion = 0x2092;
    constexpr int profileMask = 0x9126;
    constexpr int coreProfile = 0x00000001;
    const int attributes[]{majorVersion, 4, minorVersion, 3, profileMask, coreProfile, 0};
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

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

std::string infoString(Enum name) {
    const auto* value = glGetString(name);
    return value ? reinterpret_cast<const char*>(value) : "<unavailable>";
}

bool isSoftwareRenderer(std::string name) {
    for (char& ch : name) {
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    }
    return name.find("gdi generic") != std::string::npos ||
           name.find("basic render") != std::string::npos ||
           name.find("llvmpipe") != std::string::npos ||
           name.find("swiftshader") != std::string::npos ||
           name.find("software") != std::string::npos;
}

UInt makeComputeProgram(const char* source) {
    const auto createShader = loadGl<CreateShader>("glCreateShader");
    const auto shaderSource = loadGl<ShaderSource>("glShaderSource");
    const auto compileShader = loadGl<CompileShader>("glCompileShader");
    const auto getShaderiv = loadGl<GetShaderiv>("glGetShaderiv");
    const auto getShaderInfoLog = loadGl<GetShaderInfoLog>("glGetShaderInfoLog");
    const auto deleteShader = loadGl<DeleteShader>("glDeleteShader");
    const auto createProgram = loadGl<CreateProgram>("glCreateProgram");
    const auto attachShader = loadGl<AttachShader>("glAttachShader");
    const auto linkProgram = loadGl<LinkProgram>("glLinkProgram");
    const auto getProgramiv = loadGl<GetProgramiv>("glGetProgramiv");
    const auto getProgramInfoLog = loadGl<GetProgramInfoLog>("glGetProgramInfoLog");
    const auto deleteProgram = loadGl<DeleteProgram>("glDeleteProgram");

    const UInt shader = createShader(kComputeShader);
    require(shader != 0, "glCreateShader returned zero");
    shaderSource(shader, 1, &source, nullptr);
    compileShader(shader);
    Int compiled{};
    getShaderiv(shader, 0x8b81, &compiled); // GL_COMPILE_STATUS
    if (!compiled) {
        char log[2048]{};
        getShaderInfoLog(shader, sizeof(log), nullptr, log);
        deleteShader(shader);
        throw std::runtime_error(std::string("compute shader compile failed: ") + log);
    }

    const UInt program = createProgram();
    require(program != 0, "glCreateProgram returned zero");
    attachShader(program, shader);
    linkProgram(program);
    deleteShader(shader);
    Int linked{};
    getProgramiv(program, 0x8b82, &linked); // GL_LINK_STATUS
    if (!linked) {
        char log[2048]{};
        getProgramInfoLog(program, sizeof(log), nullptr, log);
        deleteProgram(program);
        throw std::runtime_error(std::string("compute program link failed: ") + log);
    }
    return program;
}

void dispatch(UInt program, UInt buffer, UInt groupCount) {
    const auto useProgram = loadGl<UseProgram>("glUseProgram");
    const auto bindBufferBase = loadGl<BindBufferBase>("glBindBufferBase");
    const auto dispatchCompute = loadGl<DispatchCompute>("glDispatchCompute");
    const auto memoryBarrier = loadGl<MemoryBarrier>("glMemoryBarrier");
    useProgram(program);
    bindBufferBase(kShaderStorageBuffer, 0, buffer);
    dispatchCompute(groupCount, 1, 1);
    memoryBarrier(kShaderStorageBarrierBit);
}

enum class PollResult {
    Pending,
    Completed,
    Failed,
};

PollResult pollRealFence(ClientWaitSync wait, Sync fence, const char* label, bool report) {
    // The test intentionally uses timeout=0. Any bounded retry policy is in
    // this harness, never in the state machine or a game/render path.
    const Enum status = wait(fence, 0, 0);
    if (report || status != kTimeoutExpired)
        std::printf("%s glClientWaitSync(timeout=0) -> 0x%04x\n", label, status);
    if (status == kTimeoutExpired) return PollResult::Pending;
    if (status == kAlreadySignaled || status == kConditionSatisfied)
        return PollResult::Completed;
    return PollResult::Failed;
}

void completeFromPoll(drakengard::frame_resource_lifetime::Registry& registry,
                      bool producer, drakengard::frame_resource_lifetime::ResourceId id,
                      drakengard::frame_resource_lifetime::Generation generation,
                      PollResult poll) {
    using namespace drakengard::frame_resource_lifetime;
    if (poll == PollResult::Pending) return;
    const auto completion = poll == PollResult::Completed ? Completion::Signaled
                                                           : Completion::Failed;
    const bool accepted = producer ? registry.producerCompleted(id, generation, completion)
                                   : registry.consumerCompleted(id, generation, completion);
    require(accepted, "real fence result rejected by the lifetime model");
}

bool pollUntilReported(drakengard::frame_resource_lifetime::Registry& registry,
                       bool producer, drakengard::frame_resource_lifetime::ResourceId id,
                       drakengard::frame_resource_lifetime::Generation generation,
                       Sync fence, ClientWaitSync wait, const char* label) {
    using namespace drakengard::frame_resource_lifetime;
    for (unsigned attempt = 0; attempt < 5000; ++attempt) {
        const auto result = pollRealFence(wait, fence, label, attempt == 0);
        if (result == PollResult::Pending) {
            require(registry.inspect(id).state ==
                        (producer ? State::ProducerPending : State::ConsumerPending),
                    "timeout must retain pending ownership");
            Sleep(1);
            continue;
        }
        completeFromPoll(registry, producer, id, generation, result);
        return result == PollResult::Completed;
    }
    return false;
}

int run() {
    Context context;
    std::string reason;
    if (!createContext(context, reason)) {
        std::fprintf(stderr, "SKIP: %s\n", reason.c_str());
        return 77;
    }

    Int major{}, minor{};
    loadGl<GetIntegerv>("glGetIntegerv")(kGlMajorVersion, &major);
    loadGl<GetIntegerv>("glGetIntegerv")(kGlMinorVersion, &minor);
    if (major < 4 || (major == 4 && minor < 3)) {
        std::fprintf(stderr, "SKIP: OpenGL %d.%d found, 4.3 required\n", major, minor);
        return 77;
    }
    const auto renderer = infoString(kGlRenderer);
    if (isSoftwareRenderer(renderer)) {
        std::fprintf(stderr, "SKIP: software OpenGL renderer refused: %s\n", renderer.c_str());
        return 77;
    }
    std::printf("OpenGL %s; renderer: %s\n", infoString(kGlVersion).c_str(), renderer.c_str());

    using namespace drakengard::frame_resource_lifetime;
    const auto createBuffer = loadGl<GenBuffers>("glGenBuffers");
    const auto bindBuffer = loadGl<BindBuffer>("glBindBuffer");
    const auto bufferData = loadGl<BufferData>("glBufferData");
    const auto deleteBuffer = loadGl<DeleteBuffers>("glDeleteBuffers");
    const auto deleteProgram = loadGl<DeleteProgram>("glDeleteProgram");
    const auto fenceSync = loadGl<FenceSync>("glFenceSync");
    const auto waitSync = loadGl<ClientWaitSync>("glClientWaitSync");
    const auto deleteSync = loadGl<DeleteSync>("glDeleteSync");

    constexpr char producerSource[] =
        "#version 430 core\n"
        "layout(local_size_x=64) in;\n"
        "layout(std430,binding=0) buffer Data { uint value[]; };\n"
        "void main(){ uint x=gl_GlobalInvocationID.x; "
        "uint v=x+17u; for(uint i=0u;i<128u;++i) v=v*1664525u+1013904223u; "
        "value[x]=v; }\n";
    constexpr char consumerSource[] =
        "#version 430 core\n"
        "layout(local_size_x=64) in;\n"
        "layout(std430,binding=0) buffer Data { uint value[]; };\n"
        "void main(){ uint x=gl_GlobalInvocationID.x; value[x]=value[x]^0x5a5a5a5au; }\n";
    constexpr UInt workGroups = 64;
    constexpr std::intptr_t bufferBytes = workGroups * 64 * sizeof(std::uint32_t);
    const UInt producerProgram = makeComputeProgram(producerSource);
    const UInt consumerProgram = makeComputeProgram(consumerSource);
    UInt buffer{};
    createBuffer(1, &buffer);
    require(buffer != 0, "glGenBuffers returned zero");
    bindBuffer(kShaderStorageBuffer, buffer);
    bufferData(kShaderStorageBuffer, bufferBytes, nullptr, kDynamicDraw);

    Registry registry;
    constexpr ResourceId resource = 0x1001;
    constexpr Generation generation = 9;
    require(registry.acquireProducer(resource, generation), "producer ownership rejected");
    dispatch(producerProgram, buffer, workGroups);
    Sync producerFence = fenceSync(kFenceSync, 0);
    require(producerFence != nullptr, "real producer glFenceSync failed");
    loadGl<void(APIENTRY*)()>("glFlush")();
    require(registry.producerSubmitted(resource, generation), "producer submit rejected");
    require(registry.inspect(resource).state == State::ProducerPending,
            "resource released before producer fence was polled");
    if (!pollUntilReported(registry, true, resource, generation, producerFence, waitSync,
                           "producer")) {
        deleteSync(producerFence);
        throw std::runtime_error("producer fence did not signal within bounded harness timeout");
    }
    deleteSync(producerFence);
    require(registry.inspect(resource).state == State::Ready,
            "producer readiness did not come from real fence completion");

    require(registry.acquireConsumer(resource, generation), "consumer ownership rejected");
    dispatch(consumerProgram, buffer, workGroups);
    Sync consumerFence = fenceSync(kFenceSync, 0);
    require(consumerFence != nullptr, "real consumer glFenceSync failed");
    loadGl<void(APIENTRY*)()>("glFlush")();
    require(registry.consumerSubmitted(resource, generation), "consumer submit rejected");
    require(registry.inspect(resource).state == State::ConsumerPending,
            "resource released before consumer fence was polled");
    if (!pollUntilReported(registry, false, resource, generation, consumerFence, waitSync,
                           "consumer")) {
        deleteSync(consumerFence);
        throw std::runtime_error("consumer fence did not signal within bounded harness timeout");
    }
    deleteSync(consumerFence);
    require(registry.inspect(resource).state == State::Free,
            "resource not reusable after both real fence completions");
    require(registry.acquireProducer(resource, generation + 1),
            "resource reuse with newer generation failed");
    require(registry.cancelProducer(resource, generation + 1),
            "unsubmitted reuse lease could not be cancelled");

    // Exercise a genuine GL API error. A null GLsync is invalid by the API;
    // GL_WAIT_FAILED must be mapped to failed completion and quarantine.
    Registry failedRegistry;
    constexpr ResourceId failedResource = 0x1002;
    require(failedRegistry.acquireProducer(failedResource, 1), "error-path ownership rejected");
    require(failedRegistry.producerSubmitted(failedResource, 1), "error-path submit rejected");
    const Enum failedStatus = waitSync(nullptr, 0, 0);
    const Enum glError = glGetError();
    std::printf("invalid glClientWaitSync(timeout=0) -> 0x%04x, glGetError -> 0x%04x\n",
                failedStatus, glError);
    require(failedStatus == kWaitFailed && glError == kInvalidValue,
            "invalid GLsync did not produce the expected real API failure");
    require(failedRegistry.producerCompleted(failedResource, 1, Completion::Failed),
            "real API failure was not accepted as failed completion");
    require(failedRegistry.inspect(failedResource).state == State::Quarantined,
            "GL API failure did not quarantine the resource");
    require(!failedRegistry.acquireProducer(failedResource, 2),
            "resource reused after GL API failure");

    deleteProgram(consumerProgram);
    deleteProgram(producerProgram);
    deleteBuffer(1, &buffer);
    std::puts("PASS: real OpenGL fence lifecycle and fail-closed API error");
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

#include "field_gradient_gpu.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

namespace field_gradient_gpu {
namespace {
#if defined(_WIN32)
#define FIELD_GRADIENT_GL_CALL __stdcall
#else
#define FIELD_GRADIENT_GL_CALL
#endif
using U = unsigned;
using I = int;
using B = unsigned char;

constexpr U VertexShaderType = 0x8B31;
constexpr U FragmentShaderType = 0x8B30;
constexpr U CompileStatus = 0x8B81;
constexpr U LinkStatus = 0x8B82;
constexpr U InfoLogLength = 0x8B84;
constexpr U DrawFramebuffer = 0x8CA9;
constexpr U DrawFramebufferBinding = 0x8CA6;
constexpr U ColorAttachment0 = 0x8CE0;
constexpr U Triangles = 0x0004;
constexpr U Blend = 0x0BE2;
constexpr U DepthTest = 0x0B71;
constexpr U CullFace = 0x0B44;
constexpr U ScissorTest = 0x0C11;
constexpr U Dither = 0x0BD0;
constexpr U FramebufferSrgb = 0x8DB9;
constexpr U ColorLogicOp = 0x0BF2;
constexpr U RasterizerDiscard = 0x8C89;
constexpr U BlendSourceRgb = 0x80C9;
constexpr U BlendDestinationRgb = 0x80C8;
constexpr U BlendSourceAlpha = 0x80CB;
constexpr U BlendDestinationAlpha = 0x80CA;
constexpr U BlendEquationRgb = 0x8009;
constexpr U BlendEquationAlpha = 0x883D;
constexpr U FuncAdd = 0x8006;
constexpr U Src1Alpha = 0x8589;
constexpr U OneMinusSrc1Alpha = 0x88FB;
constexpr U One = 1;
constexpr U Zero = 0;
constexpr U MaxDualSourceDrawBuffers = 0x88FC;
constexpr U NoError = 0;
constexpr U FramebufferComplete = 0x8CD5;
constexpr U DrawBufferIndex = 0;
constexpr U DepthWriteMask = 0x0B72;
constexpr U ColorWriteMask = 0x0C23;
constexpr U CurrentProgram = 0x8B8D;
constexpr U VertexArrayBinding = 0x85B5;
constexpr U ViewportState = 0x0BA2;

using CreateShaderFn = U(FIELD_GRADIENT_GL_CALL*)(U);
using ShaderSourceFn = void(FIELD_GRADIENT_GL_CALL*)(U, I, const char* const*, const I*);
using CompileShaderFn = void(FIELD_GRADIENT_GL_CALL*)(U);
using GetShaderivFn = void(FIELD_GRADIENT_GL_CALL*)(U, U, I*);
using GetShaderInfoLogFn = void(FIELD_GRADIENT_GL_CALL*)(U, I, I*, char*);
using DeleteShaderFn = void(FIELD_GRADIENT_GL_CALL*)(U);
using CreateProgramFn = U(FIELD_GRADIENT_GL_CALL*)();
using AttachShaderFn = void(FIELD_GRADIENT_GL_CALL*)(U, U);
using LinkProgramFn = void(FIELD_GRADIENT_GL_CALL*)(U);
using GetProgramivFn = void(FIELD_GRADIENT_GL_CALL*)(U, U, I*);
using GetProgramInfoLogFn = void(FIELD_GRADIENT_GL_CALL*)(U, I, I*, char*);
using DeleteProgramFn = void(FIELD_GRADIENT_GL_CALL*)(U);
using UseProgramFn = void(FIELD_GRADIENT_GL_CALL*)(U);
using GetUniformLocationFn = I(FIELD_GRADIENT_GL_CALL*)(U, const char*);
using Uniform4ivFn = void(FIELD_GRADIENT_GL_CALL*)(I, I, const I*);
using Uniform2iFn = void(FIELD_GRADIENT_GL_CALL*)(I, I, I);
using GenVertexArraysFn = void(FIELD_GRADIENT_GL_CALL*)(I, U*);
using BindVertexArrayFn = void(FIELD_GRADIENT_GL_CALL*)(U);
using DeleteVertexArraysFn = void(FIELD_GRADIENT_GL_CALL*)(I, const U*);
using DrawArraysFn = void(FIELD_GRADIENT_GL_CALL*)(U, I, I);
using GetIntegervFn = void(FIELD_GRADIENT_GL_CALL*)(U, I*);
using GetIntegeriVFn = void(FIELD_GRADIENT_GL_CALL*)(U, U, I*);
using GetBooleanvFn = void(FIELD_GRADIENT_GL_CALL*)(U, B*);
using IsEnabledFn = B(FIELD_GRADIENT_GL_CALL*)(U);
using EnableFn = void(FIELD_GRADIENT_GL_CALL*)(U);
using DisableFn = void(FIELD_GRADIENT_GL_CALL*)(U);
using IsEnablediFn = B(FIELD_GRADIENT_GL_CALL*)(U, U);
using EnableiFn = void(FIELD_GRADIENT_GL_CALL*)(U, U);
using DisableiFn = void(FIELD_GRADIENT_GL_CALL*)(U, U);
using ViewportFn = void(FIELD_GRADIENT_GL_CALL*)(I, I, I, I);
using BindFramebufferFn = void(FIELD_GRADIENT_GL_CALL*)(U, U);
using CheckFramebufferStatusFn = U(FIELD_GRADIENT_GL_CALL*)(U);
using DepthMaskFn = void(FIELD_GRADIENT_GL_CALL*)(B);
using ColorMaskFn = void(FIELD_GRADIENT_GL_CALL*)(B, B, B, B);
using BlendFuncSeparateiFn = void(FIELD_GRADIENT_GL_CALL*)(U, U, U, U, U);
using BlendEquationSeparateiFn = void(FIELD_GRADIENT_GL_CALL*)(U, U, U);
using GetErrorFn = U(FIELD_GRADIENT_GL_CALL*)();

template<class T>
T load(ProcLoader loader, const char* name) {
    if (!loader) throw std::runtime_error("OpenGL procedure loader is null");
    void* address = loader(name);
    if (!address) throw std::runtime_error(std::string("missing OpenGL function ") + name);
    return reinterpret_cast<T>(address);
}

struct Api {
    explicit Api(ProcLoader loader)
        : createShader(load<CreateShaderFn>(loader, "glCreateShader")),
          shaderSource(load<ShaderSourceFn>(loader, "glShaderSource")),
          compileShader(load<CompileShaderFn>(loader, "glCompileShader")),
          getShaderiv(load<GetShaderivFn>(loader, "glGetShaderiv")),
          getShaderInfoLog(load<GetShaderInfoLogFn>(loader, "glGetShaderInfoLog")),
          deleteShader(load<DeleteShaderFn>(loader, "glDeleteShader")),
          createProgram(load<CreateProgramFn>(loader, "glCreateProgram")),
          attachShader(load<AttachShaderFn>(loader, "glAttachShader")),
          linkProgram(load<LinkProgramFn>(loader, "glLinkProgram")),
          getProgramiv(load<GetProgramivFn>(loader, "glGetProgramiv")),
          getProgramInfoLog(load<GetProgramInfoLogFn>(loader, "glGetProgramInfoLog")),
          deleteProgram(load<DeleteProgramFn>(loader, "glDeleteProgram")),
          useProgram(load<UseProgramFn>(loader, "glUseProgram")),
          getUniformLocation(load<GetUniformLocationFn>(loader, "glGetUniformLocation")),
          uniform4iv(load<Uniform4ivFn>(loader, "glUniform4iv")),
          uniform2i(load<Uniform2iFn>(loader, "glUniform2i")),
          genVertexArrays(load<GenVertexArraysFn>(loader, "glGenVertexArrays")),
          bindVertexArray(load<BindVertexArrayFn>(loader, "glBindVertexArray")),
          deleteVertexArrays(load<DeleteVertexArraysFn>(loader, "glDeleteVertexArrays")),
          drawArrays(load<DrawArraysFn>(loader, "glDrawArrays")),
          getIntegerv(load<GetIntegervFn>(loader, "glGetIntegerv")),
          getIntegeriV(load<GetIntegeriVFn>(loader, "glGetIntegeri_v")),
          getBooleanv(load<GetBooleanvFn>(loader, "glGetBooleanv")),
          isEnabled(load<IsEnabledFn>(loader, "glIsEnabled")),
          enable(load<EnableFn>(loader, "glEnable")),
          disable(load<DisableFn>(loader, "glDisable")),
          isEnabledi(load<IsEnablediFn>(loader, "glIsEnabledi")),
          enablei(load<EnableiFn>(loader, "glEnablei")),
          disablei(load<DisableiFn>(loader, "glDisablei")),
          viewport(load<ViewportFn>(loader, "glViewport")),
          bindFramebuffer(load<BindFramebufferFn>(loader, "glBindFramebuffer")),
          checkFramebufferStatus(load<CheckFramebufferStatusFn>(loader, "glCheckFramebufferStatus")),
          depthMask(load<DepthMaskFn>(loader, "glDepthMask")),
          colorMask(load<ColorMaskFn>(loader, "glColorMask")),
          blendFuncSeparatei(load<BlendFuncSeparateiFn>(loader, "glBlendFuncSeparatei")),
          blendEquationSeparatei(load<BlendEquationSeparateiFn>(loader, "glBlendEquationSeparatei")),
          getError(load<GetErrorFn>(loader, "glGetError")) {}

    CreateShaderFn createShader;
    ShaderSourceFn shaderSource;
    CompileShaderFn compileShader;
    GetShaderivFn getShaderiv;
    GetShaderInfoLogFn getShaderInfoLog;
    DeleteShaderFn deleteShader;
    CreateProgramFn createProgram;
    AttachShaderFn attachShader;
    LinkProgramFn linkProgram;
    GetProgramivFn getProgramiv;
    GetProgramInfoLogFn getProgramInfoLog;
    DeleteProgramFn deleteProgram;
    UseProgramFn useProgram;
    GetUniformLocationFn getUniformLocation;
    Uniform4ivFn uniform4iv;
    Uniform2iFn uniform2i;
    GenVertexArraysFn genVertexArrays;
    BindVertexArrayFn bindVertexArray;
    DeleteVertexArraysFn deleteVertexArrays;
    DrawArraysFn drawArrays;
    GetIntegervFn getIntegerv;
    GetIntegeriVFn getIntegeriV;
    GetBooleanvFn getBooleanv;
    IsEnabledFn isEnabled;
    EnableFn enable;
    DisableFn disable;
    IsEnablediFn isEnabledi;
    EnableiFn enablei;
    DisableiFn disablei;
    ViewportFn viewport;
    BindFramebufferFn bindFramebuffer;
    CheckFramebufferStatusFn checkFramebufferStatus;
    DepthMaskFn depthMask;
    ColorMaskFn colorMask;
    BlendFuncSeparateiFn blendFuncSeparatei;
    BlendEquationSeparateiFn blendEquationSeparatei;
    GetErrorFn getError;
};

constexpr std::array<U, 7> ToggledCapabilities{
    DepthTest, CullFace, ScissorTest, Dither, FramebufferSrgb, ColorLogicOp,
    RasterizerDiscard};

struct SavedState {
    explicit SavedState(Api& api) : gl(api) {
        gl.getIntegerv(DrawFramebufferBinding, &framebuffer);
        gl.getIntegerv(CurrentProgram, &program);
        gl.getIntegerv(VertexArrayBinding, &vao);
        gl.getIntegerv(ViewportState, viewport.data());
        blendEnabled = gl.isEnabledi(Blend, DrawBufferIndex);
        gl.getIntegeriV(BlendSourceRgb, DrawBufferIndex, &blendSourceRgb);
        gl.getIntegeriV(BlendDestinationRgb, DrawBufferIndex, &blendDestinationRgb);
        gl.getIntegeriV(BlendSourceAlpha, DrawBufferIndex, &blendSourceAlpha);
        gl.getIntegeriV(BlendDestinationAlpha, DrawBufferIndex, &blendDestinationAlpha);
        gl.getIntegeriV(BlendEquationRgb, DrawBufferIndex, &blendEquationRgb);
        gl.getIntegeriV(BlendEquationAlpha, DrawBufferIndex, &blendEquationAlpha);
        gl.getBooleanv(DepthWriteMask, &depthWrite);
        gl.getBooleanv(ColorWriteMask, colorWrite.data());
        for (size_t i = 0; i < capabilities.size(); ++i)
            capabilities[i] = gl.isEnabled(ToggledCapabilities[i]);
    }

    ~SavedState() {
        gl.blendEquationSeparatei(DrawBufferIndex, static_cast<U>(blendEquationRgb),
                                  static_cast<U>(blendEquationAlpha));
        gl.blendFuncSeparatei(DrawBufferIndex, static_cast<U>(blendSourceRgb),
                              static_cast<U>(blendDestinationRgb),
                              static_cast<U>(blendSourceAlpha),
                              static_cast<U>(blendDestinationAlpha));
        (blendEnabled ? gl.enablei : gl.disablei)(Blend, DrawBufferIndex);
        gl.depthMask(depthWrite);
        gl.colorMask(colorWrite[0], colorWrite[1], colorWrite[2], colorWrite[3]);
        for (size_t i = 0; i < capabilities.size(); ++i)
            (capabilities[i] ? gl.enable : gl.disable)(ToggledCapabilities[i]);
        gl.bindVertexArray(static_cast<U>(vao));
        gl.useProgram(static_cast<U>(program));
        gl.bindFramebuffer(DrawFramebuffer, static_cast<U>(framebuffer));
        gl.viewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    }

    Api& gl;
    I framebuffer{};
    I program{};
    I vao{};
    std::array<I, 4> viewport{};
    I blendSourceRgb{};
    I blendDestinationRgb{};
    I blendSourceAlpha{};
    I blendDestinationAlpha{};
    I blendEquationRgb{};
    I blendEquationAlpha{};
    B depthWrite{};
    std::array<B, 4> colorWrite{};
    std::array<B, ToggledCapabilities.size()> capabilities{};
    B blendEnabled{};
};

constexpr char VertexShader[] = R"GLSL(#version 430 core
uniform ivec4 uUpper;
uniform ivec4 uLower;
uniform ivec2 uY;
noperspective out vec4 vColor;
void main() {
    const int corners[6] = int[6](0, 1, 2, 2, 1, 3);
    int localVertex = gl_VertexID % 6;
    int corner = corners[localVertex];
    int quad = gl_VertexID / 6;
    int column = quad / 4;
    int row = quad % 4 + (corner >> 1);
    int stepY = (uY.y - uY.x) / 4;
    ivec4 rowColor = clamp(uUpper + row * ((uLower - uUpper) / 4), ivec4(0), ivec4(255));
    vec2 p = vec2(float(column + (corner & 1)) * 64.0,
                  float(uY.x + row * stepY));
    gl_Position = vec4(p.x / 320.0 - 1.0, 1.0 - p.y / 240.0, 0.0, 1.0);
    vColor = vec4(rowColor);
}
)GLSL";

constexpr char FragmentShader[] = R"GLSL(#version 430 core
noperspective in vec4 vColor;
layout(location = 0) out vec4 color;
layout(location = 0, index = 1) out vec4 blendFactor;
void main() {
    vec4 raw = floor(clamp(vColor, 0.0, 255.0));
    color = raw / 255.0;
    blendFactor = vec4(0.0, 0.0, 0.0, raw.a / 128.0);
}
)GLSL";

U compile(Api& gl, U type, const char* source) {
    const U shader = gl.createShader(type);
    if (!shader) throw std::runtime_error("OpenGL shader allocation failed");
    gl.shaderSource(shader, 1, &source, nullptr);
    gl.compileShader(shader);
    I ok{};
    gl.getShaderiv(shader, CompileStatus, &ok);
    if (!ok) {
        I length{};
        gl.getShaderiv(shader, InfoLogLength, &length);
        std::vector<char> message(static_cast<size_t>(std::max(length, 0)) + 1);
        gl.getShaderInfoLog(shader, static_cast<I>(message.size()), nullptr, message.data());
        gl.deleteShader(shader);
        throw std::runtime_error(std::string("gradient shader compile failed: ") + message.data());
    }
    return shader;
}

bool valid(const render_commands::GradientCommand& input) {
    if (input.yBegin < -1024 || input.yBegin > 1024 ||
        input.yEnd < -1024 || input.yEnd > 1024 ||
        input.yEnd <= input.yBegin || (input.yEnd - input.yBegin) / 4 == 0)
        return false;
    for (size_t i = 0; i < 4; ++i) {
        if (input.upperColor[i] < -4096 || input.upperColor[i] > 4096 ||
            input.lowerColor[i] < -4096 || input.lowerColor[i] > 4096)
            return false;
    }
    return true;
}

std::vector<U> collectGlErrors(Api& gl) {
    std::vector<U> errors;
    constexpr size_t MaxErrors = 16;
    for (size_t i = 0; i < MaxErrors; ++i) {
        const U error = gl.getError();
        if (error == NoError) break;
        errors.push_back(error);
    }
    return errors;
}

std::string formatGlErrors(const char* stage, const std::vector<U>& errors) {
    std::string message = stage;
    for (U error : errors) {
        char formatted[24]{};
        std::snprintf(formatted, sizeof(formatted), " 0x%04X", error);
        message += formatted;
    }
    return message;
}
} // namespace

struct Renderer::Impl {
    explicit Impl(ProcLoader loader) : gl(loader) {
        U vertex{};
        U fragment{};
        U candidateProgram{};
        U candidateVao{};
        try {
            vertex = compile(gl, VertexShaderType, VertexShader);
            fragment = compile(gl, FragmentShaderType, FragmentShader);
            candidateProgram = gl.createProgram();
            if (!candidateProgram) throw std::runtime_error("gradient program allocation failed");
            gl.attachShader(candidateProgram, vertex);
            gl.attachShader(candidateProgram, fragment);
            gl.linkProgram(candidateProgram);
            I linked{};
            gl.getProgramiv(candidateProgram, LinkStatus, &linked);
            if (!linked) {
                I length{};
                gl.getProgramiv(candidateProgram, InfoLogLength, &length);
                std::vector<char> message(static_cast<size_t>(std::max(length, 0)) + 1);
                gl.getProgramInfoLog(candidateProgram, static_cast<I>(message.size()),
                                     nullptr, message.data());
                throw std::runtime_error(std::string("gradient program link failed: ") + message.data());
            }
            upperLocation = gl.getUniformLocation(candidateProgram, "uUpper");
            lowerLocation = gl.getUniformLocation(candidateProgram, "uLower");
            yLocation = gl.getUniformLocation(candidateProgram, "uY");
            if (upperLocation < 0 || lowerLocation < 0 || yLocation < 0)
                throw std::runtime_error("gradient semantic input uniforms missing");
            gl.genVertexArrays(1, &candidateVao);
            if (!candidateVao) throw std::runtime_error("gradient VAO allocation failed");
            program = candidateProgram;
            vao = candidateVao;
            candidateProgram = candidateVao = 0;
        } catch (...) {
            if (candidateProgram) gl.deleteProgram(candidateProgram);
            if (candidateVao) gl.deleteVertexArrays(1, &candidateVao);
            if (vertex) gl.deleteShader(vertex);
            if (fragment) gl.deleteShader(fragment);
            throw;
        }
        gl.deleteShader(vertex);
        gl.deleteShader(fragment);
    }

    Api gl;
    U program{};
    U vao{};
    I upperLocation{-1};
    I lowerLocation{-1};
    I yLocation{-1};

    void release() noexcept {
        if (vao) gl.deleteVertexArrays(1, &vao);
        if (program) gl.deleteProgram(program);
        vao = program = 0;
        upperLocation = lowerLocation = yLocation = -1;
    }
};

Renderer::Renderer(ProcLoader loader) : impl_(std::make_unique<Impl>(loader)) {}

Renderer::~Renderer() {
    shutdown();
}

DrawResult Renderer::draw(const render_commands::GradientCommand& input,
                          std::uint32_t framebuffer,
                          std::int32_t width,
                          std::int32_t height,
                          CompositeMode mode) {
    if (!impl_) return {false, "renderer has been shut down"};
    if (!valid(input)) return {false, "semantic gradient input is outside supported synthetic bounds"};
    if (width <= 0 || height <= 0) return {false, "framebuffer viewport must be positive"};
    if (mode != CompositeMode::Replace &&
        mode != CompositeMode::GsAlpha128SeparateAlpha)
        return {false, "unsupported gradient composite mode"};
    if (mode == CompositeMode::GsAlpha128SeparateAlpha &&
        (input.upperColor[3] < 0 || input.upperColor[3] > 128 ||
         input.lowerColor[3] < 0 || input.lowerColor[3] > 128))
        return {false, "GS alpha/128 mode requires endpoint alpha in [0, 128]"};
    auto errors = collectGlErrors(impl_->gl);
    if (!errors.empty())
        return {false, formatGlErrors("pre-existing OpenGL errors consumed and reported:", errors)};
    if (mode == CompositeMode::GsAlpha128SeparateAlpha) {
        I maxDualSourceDrawBuffers{};
        impl_->gl.getIntegerv(MaxDualSourceDrawBuffers, &maxDualSourceDrawBuffers);
        errors = collectGlErrors(impl_->gl);
        if (!errors.empty())
            return {false, formatGlErrors("OpenGL errors during dual-source capability query:", errors)};
        if (maxDualSourceDrawBuffers < 1)
            return {false, "dual-source blending unavailable; refusing GS alpha/128 draw"};
    }
    U framebufferStatus{};
    try {
        {
            SavedState restore(impl_->gl);
            impl_->gl.bindFramebuffer(DrawFramebuffer, framebuffer);
            framebufferStatus = impl_->gl.checkFramebufferStatus(DrawFramebuffer);
            if (framebufferStatus == FramebufferComplete) {
                impl_->gl.viewport(0, 0, width, height);
                impl_->gl.useProgram(impl_->program);
                impl_->gl.bindVertexArray(impl_->vao);
                for (U capability : ToggledCapabilities) impl_->gl.disable(capability);
                if (mode == CompositeMode::GsAlpha128SeparateAlpha) {
                    impl_->gl.enablei(Blend, DrawBufferIndex);
                    impl_->gl.blendEquationSeparatei(DrawBufferIndex, FuncAdd, FuncAdd);
                    impl_->gl.blendFuncSeparatei(DrawBufferIndex, Src1Alpha,
                                                  OneMinusSrc1Alpha, One, Zero);
                } else {
                    impl_->gl.disablei(Blend, DrawBufferIndex);
                }
                impl_->gl.depthMask(0);
                impl_->gl.colorMask(1, 1, 1, 1);
                impl_->gl.uniform4iv(impl_->upperLocation, 1, input.upperColor.data());
                impl_->gl.uniform4iv(impl_->lowerLocation, 1, input.lowerColor.data());
                impl_->gl.uniform2i(impl_->yLocation, input.yBegin, input.yEnd);
                impl_->gl.drawArrays(Triangles, 0, 240);
            }
        }
        errors = collectGlErrors(impl_->gl);
        if (!errors.empty())
            return {false, formatGlErrors("OpenGL errors during gradient draw/state restore:", errors)};
        if (framebufferStatus != FramebufferComplete) {
            char status[48]{};
            std::snprintf(status, sizeof(status), "caller framebuffer incomplete (status 0x%04X)",
                          framebufferStatus);
            return {false, status};
        }
        return {true, {}};
    } catch (const std::exception& error) {
        return {false, error.what()};
    } catch (...) {
        return {false, "gradient GPU submission failed"};
    }
}

void Renderer::shutdown() noexcept {
    if (impl_) {
        impl_->release();
        impl_.reset();
    }
}

} // namespace field_gradient_gpu
#undef FIELD_GRADIENT_GL_CALL

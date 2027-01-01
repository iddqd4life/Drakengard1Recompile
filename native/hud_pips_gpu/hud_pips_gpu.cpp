#include "hud_pips_gpu.h"
#include "hud_pips_gpu_test_seams.h"

#include <windows.h>

#include <array>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace native_hud_pips {
namespace {
using U = unsigned;
using I = int;
constexpr U ShaderStorageBuffer = 0x90d2;
constexpr U VertexShader = 0x8b31;
constexpr U FragmentShader = 0x8b30;
constexpr U CompileStatus = 0x8b81;
constexpr U LinkStatus = 0x8b82;
constexpr U DynamicDraw = 0x88e8;
constexpr U TriangleStrip = 0x0005;
constexpr U Blend = 0x0be2;
constexpr U SrcAlpha = 0x0302;
constexpr U OneMinusSrcAlpha = 0x0303;
constexpr U One = 1;
constexpr U FuncAdd = 0x8006;
constexpr U Dither = 0x0bd0;
constexpr U FramebufferSrgb = 0x8db9;

struct Gl {
    using CreateShaderFn = U(APIENTRY*)(U);
    using ShaderSourceFn = void(APIENTRY*)(U, I, const char* const*, const I*);
    using CompileShaderFn = void(APIENTRY*)(U);
    using GetShaderivFn = void(APIENTRY*)(U, U, I*);
    using GetShaderInfoLogFn = void(APIENTRY*)(U, I, I*, char*);
    using DeleteShaderFn = void(APIENTRY*)(U);
    using CreateProgramFn = U(APIENTRY*)();
    using AttachShaderFn = void(APIENTRY*)(U, U);
    using LinkProgramFn = void(APIENTRY*)(U);
    using GetProgramivFn = void(APIENTRY*)(U, U, I*);
    using GetProgramInfoLogFn = void(APIENTRY*)(U, I, I*, char*);
    using DeleteProgramFn = void(APIENTRY*)(U);
    using UseProgramFn = void(APIENTRY*)(U);
    using GetUniformLocationFn = I(APIENTRY*)(U, const char*);
    using Uniform2iFn = void(APIENTRY*)(I, I, I);
    using Uniform4iFn = void(APIENTRY*)(I, I, I, I, I);
    using Uniform1uiFn = void(APIENTRY*)(I, U);
    using GenBuffersFn = void(APIENTRY*)(I, U*);
    using DeleteBuffersFn = void(APIENTRY*)(I, const U*);
    using BindBufferFn = void(APIENTRY*)(U, U);
    using BindBufferBaseFn = void(APIENTRY*)(U, U, U);
    using BufferDataFn = void(APIENTRY*)(U, std::ptrdiff_t, const void*, U);
    using GenVertexArraysFn = void(APIENTRY*)(I, U*);
    using DeleteVertexArraysFn = void(APIENTRY*)(I, const U*);
    using BindVertexArrayFn = void(APIENTRY*)(U);
    using DrawArraysFn = void(APIENTRY*)(U, I, I);
    using EnableFn = void(APIENTRY*)(U);
    using DisableFn = void(APIENTRY*)(U);
    using BlendFuncSeparateFn = void(APIENTRY*)(U, U, U, U);
    using BlendEquationSeparateFn = void(APIENTRY*)(U, U);

    template<class T>
    static T load(ProcResolver resolver, const char* name) {
        auto* p = resolver(name);
        if (!p) throw std::runtime_error(std::string("missing OpenGL entry point: ") + name);
        return reinterpret_cast<T>(p);
    }

    explicit Gl(ProcResolver r)
        : createShader(load<CreateShaderFn>(r, "glCreateShader")),
          shaderSource(load<ShaderSourceFn>(r, "glShaderSource")),
          compileShader(load<CompileShaderFn>(r, "glCompileShader")),
          getShaderiv(load<GetShaderivFn>(r, "glGetShaderiv")),
          getShaderInfoLog(load<GetShaderInfoLogFn>(r, "glGetShaderInfoLog")),
          deleteShader(load<DeleteShaderFn>(r, "glDeleteShader")),
          createProgram(load<CreateProgramFn>(r, "glCreateProgram")),
          attachShader(load<AttachShaderFn>(r, "glAttachShader")),
          linkProgram(load<LinkProgramFn>(r, "glLinkProgram")),
          getProgramiv(load<GetProgramivFn>(r, "glGetProgramiv")),
          getProgramInfoLog(load<GetProgramInfoLogFn>(r, "glGetProgramInfoLog")),
          deleteProgram(load<DeleteProgramFn>(r, "glDeleteProgram")),
          useProgram(load<UseProgramFn>(r, "glUseProgram")),
          getUniformLocation(load<GetUniformLocationFn>(r, "glGetUniformLocation")),
          uniform2i(load<Uniform2iFn>(r, "glUniform2i")),
          uniform4i(load<Uniform4iFn>(r, "glUniform4i")),
          uniform1ui(load<Uniform1uiFn>(r, "glUniform1ui")),
          genBuffers(load<GenBuffersFn>(r, "glGenBuffers")),
          deleteBuffers(load<DeleteBuffersFn>(r, "glDeleteBuffers")),
          bindBuffer(load<BindBufferFn>(r, "glBindBuffer")),
          bindBufferBase(load<BindBufferBaseFn>(r, "glBindBufferBase")),
          bufferData(load<BufferDataFn>(r, "glBufferData")),
          genVertexArrays(load<GenVertexArraysFn>(r, "glGenVertexArrays")),
          deleteVertexArrays(load<DeleteVertexArraysFn>(r, "glDeleteVertexArrays")),
          bindVertexArray(load<BindVertexArrayFn>(r, "glBindVertexArray")),
          drawArrays(load<DrawArraysFn>(r, "glDrawArrays")),
          enable(load<EnableFn>(r, "glEnable")),
          disable(load<DisableFn>(r, "glDisable")),
          blendFuncSeparate(load<BlendFuncSeparateFn>(r, "glBlendFuncSeparate")),
          blendEquationSeparate(load<BlendEquationSeparateFn>(r, "glBlendEquationSeparate")) {}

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
    Uniform2iFn uniform2i;
    Uniform4iFn uniform4i;
    Uniform1uiFn uniform1ui;
    GenBuffersFn genBuffers;
    DeleteBuffersFn deleteBuffers;
    BindBufferFn bindBuffer;
    BindBufferBaseFn bindBufferBase;
    BufferDataFn bufferData;
    GenVertexArraysFn genVertexArrays;
    DeleteVertexArraysFn deleteVertexArrays;
    BindVertexArrayFn bindVertexArray;
    DrawArraysFn drawArrays;
    EnableFn enable;
    DisableFn disable;
    BlendFuncSeparateFn blendFuncSeparate;
    BlendEquationSeparateFn blendEquationSeparate;
};

constexpr char VertexSource[] = R"GLSL(#version 430 core
uniform ivec2 uCanvas;
uniform ivec4 uDestination;
uniform ivec4 uSource;
out vec2 pipUv;
void main() {
    const vec2 corner = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1));
    const vec2 pixel = vec2(uDestination.xy) + corner * vec2(uDestination.zw);
    gl_Position = vec4(pixel.x / float(uCanvas.x) * 2.0 - 1.0,
                       1.0 - pixel.y / float(uCanvas.y) * 2.0, 0.0, 1.0);
    pipUv = vec2(uSource.xy) + corner * vec2(uSource.zw);
}
)GLSL";

constexpr char FragmentSource[] = R"GLSL(#version 430 core
layout(std430, binding=0) readonly buffer PipAsset { uint bytes[]; };
uniform uint uTexelOffset;
uniform uint uPaletteOffset;
uniform uint uTextureWidth;
uniform uint uAlpha;
in vec2 pipUv;
out vec4 outColor;
uint byteAt(uint p) { return (bytes[p >> 2u] >> ((p & 3u) * 8u)) & 255u; }
void main() {
    uvec2 xy = uvec2(floor(pipUv));
    uint linearPixel = xy.y * uTextureWidth + xy.x;
    uint packedByte = byteAt(uTexelOffset + (linearPixel >> 1u));
    uint texelIndex = (packedByte >> ((linearPixel & 1u) * 4u)) & 15u;
    uint p = uPaletteOffset + texelIndex * 4u;
    vec4 color = vec4(byteAt(p), byteAt(p+1u), byteAt(p+2u), byteAt(p+3u)) / 255.0;
    color.a *= float(uAlpha) / 255.0;
    outColor = color;
}
)GLSL";

U compile(Gl& gl, U kind, const char* source) {
    const U shader = gl.createShader(kind);
    if (!shader) throw std::runtime_error("OpenGL shader allocation failed");
    gl.shaderSource(shader, 1, &source, nullptr);
    gl.compileShader(shader);
    I ok{};
    gl.getShaderiv(shader, CompileStatus, &ok);
    if (!ok) {
        std::array<char, 4096> log{};
        gl.getShaderInfoLog(shader, I(log.size()), nullptr, log.data());
        gl.deleteShader(shader);
        throw std::runtime_error(std::string("shader compilation failed: ") + log.data());
    }
    return shader;
}
} // namespace

struct HudPipsGpu::Impl {
    explicit Impl(ProcResolver resolver) : gl(resolver) {
        U vs{}, fs{}, p{};
        try {
            vs = compile(gl, VertexShader, VertexSource);
            fs = compile(gl, FragmentShader, FragmentSource);
            p = gl.createProgram();
            if (!p) throw std::runtime_error("OpenGL program allocation failed");
            gl.attachShader(p, vs);
            gl.attachShader(p, fs);
            gl.linkProgram(p);
            I ok{};
            gl.getProgramiv(p, LinkStatus, &ok);
            if (!ok) {
                std::array<char, 4096> log{};
                gl.getProgramInfoLog(p, I(log.size()), nullptr, log.data());
                throw std::runtime_error(std::string("shader link failed: ") + log.data());
            }
            program = p;
            p = 0;
            destination = gl.getUniformLocation(program, "uDestination");
            source = gl.getUniformLocation(program, "uSource");
            canvas = gl.getUniformLocation(program, "uCanvas");
            texelOffset = gl.getUniformLocation(program, "uTexelOffset");
            paletteOffset = gl.getUniformLocation(program, "uPaletteOffset");
            textureWidth = gl.getUniformLocation(program, "uTextureWidth");
            alpha = gl.getUniformLocation(program, "uAlpha");
            if (destination < 0 || source < 0 || canvas < 0 || texelOffset < 0 ||
                paletteOffset < 0 || textureWidth < 0 || alpha < 0)
                throw std::runtime_error("required shader uniform missing");
            std::string objectError;
            const bool objectsReady = detail::acquireObjectPair(
                ssbo, vao,
                [&](U& object) { gl.genBuffers(1, &object); },
                [&](U object) { gl.deleteBuffers(1, &object); },
                [&](U& object) { gl.genVertexArrays(1, &object); },
                [&](U object) { gl.deleteVertexArrays(1, &object); },
                objectError);
            if (!objectsReady) throw std::runtime_error(objectError);
        } catch (...) {
            if (p) gl.deleteProgram(p);
            if (program) {
                gl.deleteProgram(program);
                program = 0;
            }
            if (vs) gl.deleteShader(vs);
            if (fs) gl.deleteShader(fs);
            throw;
        }
        gl.deleteShader(vs);
        gl.deleteShader(fs);
    }

    Gl gl;
    U program{}, ssbo{}, vao{};
    I destination{-1}, source{-1}, canvas{-1}, texelOffset{-1},
      paletteOffset{-1}, textureWidth{-1}, alpha{-1};
    U width{}, height{}, texels{}, palette{};

    bool upload(const Indexed4Texture& t, std::string& error) {
        error.clear();
        if (!detail::validateIndexed4Layout(t.bytes.size(), t.texelOffset,
                                             t.paletteOffset, t.width, t.height,
                                             error))
            return false;
        if (t.bytes.size() > std::numeric_limits<std::ptrdiff_t>::max()) {
            error = "asset buffer too large";
            return false;
        }
        std::vector<std::uint8_t> padded(t.bytes.begin(), t.bytes.end());
        padded.resize((padded.size() + 3u) & ~std::size_t(3u));
        gl.bindBuffer(ShaderStorageBuffer, ssbo);
        gl.bufferData(ShaderStorageBuffer, std::ptrdiff_t(padded.size()),
                      padded.data(), DynamicDraw);
        gl.bindBufferBase(ShaderStorageBuffer, 0, ssbo);
        width = t.width;
        height = t.height;
        texels = t.texelOffset;
        palette = t.paletteOffset;
        return true;
    }

    bool draw(const PipDraw& d, I cw, I ch, std::string& error) {
        error.clear();
        if (!width || cw <= 0 || ch <= 0 || d.width <= 0 || d.height <= 0 ||
            d.x < 0 || d.y < 0 || d.sourceX < 0 || d.sourceY < 0 ||
            std::int64_t(d.x) + d.width > cw || std::int64_t(d.y) + d.height > ch ||
            std::int64_t(d.sourceX) + d.width > width ||
            std::int64_t(d.sourceY) + d.height > height) {
            error = "pip draw lies outside canvas or indexed4 texture";
            return false;
        }
        gl.useProgram(program);
        gl.bindVertexArray(vao);
        gl.bindBufferBase(ShaderStorageBuffer, 0, ssbo);
        gl.uniform2i(canvas, cw, ch);
        gl.uniform4i(destination, d.x, d.y, d.width, d.height);
        gl.uniform4i(source, d.sourceX, d.sourceY, d.width, d.height);
        gl.uniform1ui(texelOffset, texels);
        gl.uniform1ui(paletteOffset, palette);
        gl.uniform1ui(textureWidth, width);
        gl.uniform1ui(alpha, d.alpha);

        gl.disable(Dither);
        gl.disable(FramebufferSrgb);
        gl.enable(Blend);
        gl.blendEquationSeparate(FuncAdd, FuncAdd);
        gl.blendFuncSeparate(SrcAlpha, OneMinusSrcAlpha, One, OneMinusSrcAlpha);
        gl.drawArrays(TriangleStrip, 0, 4);
        return true;
    }

    void shutdown() noexcept {
        if (ssbo) gl.deleteBuffers(1, &ssbo);
        if (vao) gl.deleteVertexArrays(1, &vao);
        if (program) gl.deleteProgram(program);
        ssbo = vao = program = 0;
        width = height = 0;
    }
};

HudPipsGpu::HudPipsGpu(ProcResolver resolver) {
    if (!resolver) throw std::invalid_argument("OpenGL procedure resolver is required");
    impl_ = new Impl(resolver);
}

HudPipsGpu::~HudPipsGpu() {
    shutdown();
    delete impl_;
}

bool HudPipsGpu::upload(const Indexed4Texture& texture, std::string& error) {
    if (!impl_) { error = "GPU renderer is shut down"; return false; }
    try { return impl_->upload(texture, error); }
    catch (const std::exception& e) { error = e.what(); return false; }
}

bool HudPipsGpu::draw(const PipDraw& pip, std::int32_t canvasWidth,
                      std::int32_t canvasHeight, std::string& error) {
    if (!impl_) { error = "GPU renderer is shut down"; return false; }
    try { return impl_->draw(pip, canvasWidth, canvasHeight, error); }
    catch (const std::exception& e) { error = e.what(); return false; }
}

void HudPipsGpu::shutdown() noexcept {
    if (impl_) impl_->shutdown();
}

} // namespace native_hud_pips

#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>

#include "render_commands/gradient_command.h"

namespace field_gradient_gpu {

struct DrawResult {
    bool submitted{};
    std::string error;
};

enum class CompositeMode {
    Replace,
    GsAlpha128SeparateAlpha,
};

using ProcLoader = void* (*)(const char* name);

// Requires a current OpenGL 4.3 core context when constructed and when
// shutdown()/destruction occurs. Does not create or own a context, window,
// framebuffer, attachments, or caller's input storage.
class Renderer final {
public:
    explicit Renderer(ProcLoader loader);
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    Renderer(Renderer&&) = delete;
    Renderer& operator=(Renderer&&) = delete;

    // Renders into the caller-owned framebuffer's COLOR_ATTACHMENT0 and
    // restores the GL state it changes. The caller must keep the context and
    // framebuffer alive and current for this call. No CPU rendering fallback.
    DrawResult draw(const render_commands::GradientCommand& input,
                    std::uint32_t framebuffer,
                    std::int32_t width,
                    std::int32_t height,
                    CompositeMode mode = CompositeMode::Replace);

    // Release program/VAO while the creating GL context is current. The
    // destructor does the same; explicit shutdown is useful for context order.
    void shutdown() noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace field_gradient_gpu

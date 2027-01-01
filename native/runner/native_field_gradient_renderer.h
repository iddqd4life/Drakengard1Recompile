#pragma once

#include "field_gradient_gpu.h"
#include "native_field_gradient_scene.h"

#include <memory>
#include <stdexcept>
#include <string>

namespace drakengard {

void* gpuProc(const char* name);

struct NativeFieldGradientDrawResult {
    size_t quads{};
    size_t failed{};
    bool submitted{};
    bool diagnostic{};
};

inline bool nativeFieldGradientDrawAccepted(
    bool enabled, const NativeFieldGradientDrawResult& result) noexcept {
    return result.failed == 0 && (!enabled || result.submitted);
}

// Native GL gradient pass. The GPU component consumes the immutable signed
// scene snapshot directly and draws into the caller-owned framebuffer. Call
// after world/deferred actors and before HUD. The GPU component owns only its
// GL program and VAO; its lifetime is bounded by the current owner context.
class NativeFieldGradientRenderer {
    std::unique_ptr<field_gradient_gpu::Renderer> renderer_;

public:
    NativeFieldGradientRenderer() = default;
    NativeFieldGradientRenderer(const NativeFieldGradientRenderer&) = delete;
    NativeFieldGradientRenderer& operator=(const NativeFieldGradientRenderer&) = delete;

    NativeFieldGradientDrawResult draw(const NativeFieldGradientSceneFrame& frame,
                                       uint32_t framebuffer,
                                       int32_t width,
                                       int32_t height,
                                       std::string* error = nullptr) noexcept {
        if (error) error->clear();
        NativeFieldGradientDrawResult result;
        try {
            if (!validNativeFieldGradientSceneFrame(frame) || width <= 0 || height <= 0)
                throw std::runtime_error("Invalid gradient frame/viewport");
            if (!frame.enabled) return result;

            if (!renderer_)
                renderer_ = std::make_unique<field_gradient_gpu::Renderer>(&gpuProc);
            const render_commands::GradientCommand command{
                frame.input.upper, frame.input.lower, frame.input.yBegin, frame.input.yEnd};
            const auto gpuResult = renderer_->draw(
                command, framebuffer, width, height,
                field_gradient_gpu::CompositeMode::GsAlpha128SeparateAlpha);
            if (!gpuResult.submitted) throw std::runtime_error(gpuResult.error);

            result.quads = 40;
            result.submitted = true;
            return result;
        } catch (const std::exception& e) {
            if (error) *error = e.what();
        } catch (...) {
            if (error) *error = "Gradient GPU draw failed";
        }
        result.failed = frame.enabled ? 40 : 1;
        result.diagnostic = true;
        return result;
    }

    // Must run while the GL context that created the renderer is current.
    void shutdown() noexcept {
        if (renderer_) renderer_->shutdown();
        renderer_.reset();
    }
};

} // namespace drakengard

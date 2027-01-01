#pragma once

#include <cstdint>
#include <span>
#include <string>

namespace native_hud_pips {

// A standalone, synthetic indexed4 source. Offsets are byte offsets in the
// caller-owned byte array; this API has no game/guest-memory interpretation.
struct Indexed4Texture {
    std::span<const std::uint8_t> bytes;
    std::uint32_t texelOffset{};
    std::uint32_t paletteOffset{};
    std::uint16_t width{};
    std::uint16_t height{};
};

// Coordinates use a top-left logical canvas. The vertex shader creates the
// quad from these semantic values; the CPU does not build vertices.
struct PipDraw {
    std::int32_t x{};
    std::int32_t y{};
    std::int32_t width{};
    std::int32_t height{};
    std::int32_t sourceX{};
    std::int32_t sourceY{};
    std::uint8_t alpha{255};
};

using ProcResolver = void* (*)(const char* name);

class HudPipsGpu {
public:
    explicit HudPipsGpu(ProcResolver resolver);
    ~HudPipsGpu();
    HudPipsGpu(const HudPipsGpu&) = delete;
    HudPipsGpu& operator=(const HudPipsGpu&) = delete;

    // Copies the synthetic asset to a GPU SSBO. Requires a current OpenGL 4.3
    // context. Returns false with a diagnostic on invalid input/GL setup.
    bool upload(const Indexed4Texture& texture, std::string& error);

    // Draws one pip to the currently bound color framebuffer. Call order is
    // preserved by issuing one ordered native draw per pip. Uses straight
    // source-alpha RGB blending and conventional accumulated alpha.
    bool draw(const PipDraw& pip, std::int32_t canvasWidth,
              std::int32_t canvasHeight, std::string& error);

    void shutdown() noexcept;

private:
    struct Impl;
    Impl* impl_{};
};

} // namespace native_hud_pips

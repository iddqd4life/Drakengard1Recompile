#pragma once

#include <cstdint>
#include <limits>
#include <string>

namespace native_hud_pips::detail {

// Validate the exact byte ranges consumed by the uint-addressed GLSL shader.
// Kept independent of a backing allocation so overflow cases can be tested
// without constructing or touching a multi-gigabyte span.
inline bool validateIndexed4Layout(std::uint64_t byteSize,
                                   std::uint32_t texelOffset,
                                   std::uint32_t paletteOffset,
                                   std::uint16_t width,
                                   std::uint16_t height,
                                   std::string& error) {
    error.clear();
    if (!byteSize || !width || !height) {
        error = "empty indexed4 texture";
        return false;
    }
    if (byteSize > std::numeric_limits<std::uint32_t>::max()) {
        error = "indexed4 asset exceeds the GLSL uint address space";
        return false;
    }
    const std::uint64_t pixelCount = std::uint64_t(width) * height;
    const std::uint64_t texelBytes = (pixelCount + 1u) / 2u;
    const std::uint64_t texelEnd = std::uint64_t(texelOffset) + texelBytes;
    const std::uint64_t paletteEnd = std::uint64_t(paletteOffset) + 64u;
    if (texelEnd > byteSize || paletteEnd > byteSize ||
        (std::uint64_t(texelOffset) < paletteEnd &&
         std::uint64_t(paletteOffset) < texelEnd)) {
        error = "indexed4 texel/palette ranges are invalid or overlap";
        return false;
    }
    return true;
}

// Tiny generic seam around the two GL object allocations. Production passes
// the actual GL calls; tests inject deterministic success/failure callbacks.
// Any partial pair is deleted and both outputs are reset before returning.
template<class CreateBuffer, class DeleteBuffer,
         class CreateVertexArray, class DeleteVertexArray>
bool acquireObjectPair(std::uint32_t& buffer, std::uint32_t& vertexArray,
                       CreateBuffer&& createBuffer, DeleteBuffer&& deleteBuffer,
                       CreateVertexArray&& createVertexArray,
                       DeleteVertexArray&& deleteVertexArray,
                       std::string& error) {
    error.clear();
    buffer = 0;
    vertexArray = 0;
    try {
        createBuffer(buffer);
        if (buffer) createVertexArray(vertexArray);
    } catch (...) {
        error = "OpenGL object creation callback threw";
    }
    if (buffer && vertexArray) return true;

    if (error.empty()) error = "OpenGL object allocation failed";
    try {
        if (vertexArray) deleteVertexArray(vertexArray);
    } catch (...) {
    }
    try {
        if (buffer) deleteBuffer(buffer);
    } catch (...) {
    }
    buffer = 0;
    vertexArray = 0;
    return false;
}

} // namespace native_hud_pips::detail

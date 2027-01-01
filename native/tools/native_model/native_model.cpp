#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "gs_gpu_wgl.h"
#include "native_model_renderer.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <GL/gl.h>

namespace {
constexpr uint32_t kMagic = drakengard::NativeMesh::Magic;
constexpr int kSize = 512;
constexpr GLenum kFramebuffer = 0x8D40, kColorAttachment0 = 0x8CE0;
constexpr GLenum kDepthAttachment = 0x8D00, kRenderbuffer = 0x8D41;
constexpr GLenum kDepthComponent24 = 0x81A6, kFramebufferComplete = 0x8CD5;

[[noreturn]] void fail(const std::string& message) { throw std::runtime_error(message); }
uint16_t u16(const std::vector<uint8_t>& b, size_t p) {
    if (p + 2 > b.size()) fail("Synthetic fixture bounds failure");
    return static_cast<uint16_t>(b[p] | (uint16_t(b[p + 1]) << 8));
}
uint32_t u32(const std::vector<uint8_t>& b, size_t p) {
    if (p + 4 > b.size()) fail("Synthetic fixture bounds failure");
    return uint32_t(b[p]) | (uint32_t(b[p + 1]) << 8) | (uint32_t(b[p + 2]) << 16) |
           (uint32_t(b[p + 3]) << 24);
}
void put16(std::vector<uint8_t>& b, size_t p, uint16_t x) {
    b.at(p) = static_cast<uint8_t>(x); b.at(p + 1) = static_cast<uint8_t>(x >> 8);
}
void put32(std::vector<uint8_t>& b, size_t p, uint32_t x) {
    for (unsigned i = 0; i < 4; ++i) b.at(p + i) = static_cast<uint8_t>(x >> (i * 8));
}
uint64_t align16(uint64_t x) { return (x + 15u) & ~uint64_t(15u); }

std::vector<uint8_t> readIsoSpan(const std::filesystem::path& path, uint64_t offset,
                                 uint32_t partCount, std::vector<uint32_t>& partOffsets) {
    if (partCount == 0 || partCount > 64) fail("parts must be in [1,64]");
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) fail("Cannot open ISO read-only");
    struct Close { HANDLE h; ~Close() { CloseHandle(h); } } close{file};
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || offset >= static_cast<uint64_t>(size.QuadPart))
        fail("ISO offset is outside the file");
    uint64_t cursor = offset;
    std::array<uint8_t, 0x50> header{};
    for (uint32_t i = 0; i < partCount; ++i) {
        if (cursor - offset > UINT32_MAX) fail("CSFg part offset exceeds parser range");
        partOffsets.push_back(static_cast<uint32_t>(cursor - offset));
        if (cursor > uint64_t(size.QuadPart) || 0x50 > uint64_t(size.QuadPart) - cursor)
            fail("ISO part header is truncated");
        LARGE_INTEGER at{}; at.QuadPart = static_cast<LONGLONG>(cursor);
        DWORD got = 0;
        if (!SetFilePointerEx(file, at, nullptr, FILE_BEGIN) ||
            !ReadFile(file, header.data(), static_cast<DWORD>(header.size()), &got, nullptr) ||
            got != header.size()) fail("Cannot read ISO part header");
        auto readHeader32 = [&](size_t p) {
            return uint32_t(header[p]) | (uint32_t(header[p + 1]) << 8) |
                   (uint32_t(header[p + 2]) << 16) | (uint32_t(header[p + 3]) << 24);
        };
        if (readHeader32(0) != kMagic) fail("CSFg magic mismatch in ISO");
        const uint32_t end = readHeader32(0x48);
        if (end < 0x50 || end > 64u * 1024u * 1024u ||
            cursor + end > uint64_t(size.QuadPart)) fail("Invalid or oversized CSFg part");
        cursor = align16(cursor + end);
    }
    const uint64_t span = cursor - offset;
    if (span > 256u * 1024u * 1024u) fail("CSFg span exceeds 256 MiB");
    std::vector<uint8_t> bytes(static_cast<size_t>(span));
    LARGE_INTEGER at{}; at.QuadPart = static_cast<LONGLONG>(offset);
    DWORD got = 0;
    if (!SetFilePointerEx(file, at, nullptr, FILE_BEGIN) ||
        !ReadFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &got, nullptr) ||
        got != bytes.size()) fail("Cannot read CSFg data from ISO");
    return bytes;
}

std::vector<uint8_t> readIsoRange(const std::filesystem::path& path, uint64_t offset,
                                  uint64_t size) {
    if (!size || size > 16u * 1024u * 1024u || size > UINT32_MAX)
        fail("Invalid or oversized alltx range");
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) fail("Cannot open ISO read-only for alltx");
    struct Close { HANDLE h; ~Close() { CloseHandle(h); } } close{file};
    LARGE_INTEGER fileSize{};
    if (!GetFileSizeEx(file, &fileSize) || offset > uint64_t(fileSize.QuadPart) ||
        size > uint64_t(fileSize.QuadPart) - offset) fail("alltx range is outside the ISO");
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    LARGE_INTEGER at{}; at.QuadPart = static_cast<LONGLONG>(offset);
    DWORD got = 0;
    if (!SetFilePointerEx(file, at, nullptr, FILE_BEGIN) ||
        !ReadFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &got, nullptr) ||
        got != bytes.size()) fail("Cannot read alltx range from ISO");
    return bytes;
}

template<class T>
T gl(const char* name) { return reinterpret_cast<T>(drakengard::gpuProc(name)); }

struct Target {
    using GenFramebuffers = void (APIENTRY*)(GLsizei, GLuint*);
    using BindFramebuffer = void (APIENTRY*)(GLenum, GLuint);
    using CheckFramebufferStatus = GLenum (APIENTRY*)(GLenum);
    using FramebufferTexture2D = void (APIENTRY*)(GLenum, GLenum, GLenum, GLuint, GLint);
    using DeleteFramebuffers = void (APIENTRY*)(GLsizei, const GLuint*);
    using GenTextures = void (APIENTRY*)(GLsizei, GLuint*);
    using BindTexture = void (APIENTRY*)(GLenum, GLuint);
    using TexImage2D = void (APIENTRY*)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*);
    using TexParameteri = void (APIENTRY*)(GLenum, GLenum, GLint);
    using DeleteTextures = void (APIENTRY*)(GLsizei, const GLuint*);
    using GenRenderbuffers = void (APIENTRY*)(GLsizei, GLuint*);
    using BindRenderbuffer = void (APIENTRY*)(GLenum, GLuint);
    using RenderbufferStorage = void (APIENTRY*)(GLenum, GLenum, GLsizei, GLsizei);
    using FramebufferRenderbuffer = void (APIENTRY*)(GLenum, GLenum, GLenum, GLuint);
    using DeleteRenderbuffers = void (APIENTRY*)(GLsizei, const GLuint*);
    using ReadPixels = void (APIENTRY*)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*);
    using Clear = void (APIENTRY*)(GLbitfield);
    using ClearColor = void (APIENTRY*)(GLfloat, GLfloat, GLfloat, GLfloat);

    GLuint fbo{}, color{}, depth{};
    GenFramebuffers genFramebuffers = gl<GenFramebuffers>("glGenFramebuffers");
    BindFramebuffer bindFramebuffer = gl<BindFramebuffer>("glBindFramebuffer");
    CheckFramebufferStatus check = gl<CheckFramebufferStatus>("glCheckFramebufferStatus");
    FramebufferTexture2D attachTexture = gl<FramebufferTexture2D>("glFramebufferTexture2D");
    DeleteFramebuffers deleteFramebuffers = gl<DeleteFramebuffers>("glDeleteFramebuffers");
    GenTextures genTextures = gl<GenTextures>("glGenTextures");
    BindTexture bindTexture = gl<BindTexture>("glBindTexture");
    TexImage2D image2D = gl<TexImage2D>("glTexImage2D");
    TexParameteri parameter = gl<TexParameteri>("glTexParameteri");
    DeleteTextures deleteTextures = gl<DeleteTextures>("glDeleteTextures");
    GenRenderbuffers genRenderbuffers = gl<GenRenderbuffers>("glGenRenderbuffers");
    BindRenderbuffer bindRenderbuffer = gl<BindRenderbuffer>("glBindRenderbuffer");
    RenderbufferStorage renderbufferStorage = gl<RenderbufferStorage>("glRenderbufferStorage");
    FramebufferRenderbuffer attachRenderbuffer = gl<FramebufferRenderbuffer>("glFramebufferRenderbuffer");
    DeleteRenderbuffers deleteRenderbuffers = gl<DeleteRenderbuffers>("glDeleteRenderbuffers");
    ReadPixels readPixels = gl<ReadPixels>("glReadPixels");
    Clear clear = gl<Clear>("glClear");
    ClearColor clearColor = gl<ClearColor>("glClearColor");

    Target() {
        genFramebuffers(1, &fbo);
        bindFramebuffer(kFramebuffer, fbo);
        genTextures(1, &color);
        bindTexture(GL_TEXTURE_2D, color);
        image2D(GL_TEXTURE_2D, 0, GL_RGBA8, kSize, kSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        parameter(GL_TEXTURE_2D, 0x2801, GL_LINEAR);
        parameter(GL_TEXTURE_2D, 0x2800, GL_LINEAR);
        attachTexture(kFramebuffer, kColorAttachment0, GL_TEXTURE_2D, color, 0);
        genRenderbuffers(1, &depth);
        bindRenderbuffer(kRenderbuffer, depth);
        renderbufferStorage(kRenderbuffer, kDepthComponent24, kSize, kSize);
        attachRenderbuffer(kFramebuffer, kDepthAttachment, kRenderbuffer, depth);
        if (check(kFramebuffer) != kFramebufferComplete) fail("OpenGL RGBA8+depth FBO incomplete");
        clearColor(0.055f, 0.075f, 0.10f, 1.0f);
        clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }
    ~Target() {
        deleteRenderbuffers(1, &depth);
        deleteTextures(1, &color);
        deleteFramebuffers(1, &fbo);
    }
};

struct Image { std::vector<uint8_t> rgba; };
Image render(const std::vector<uint8_t>& bytes, const drakengard::NativeMesh& mesh,
             std::span<const uint8_t> alltx = {}, std::span<const uint8_t> pose = {},
             const std::array<float, 16>* camera = nullptr) {
    Image image{std::vector<uint8_t>(size_t(kSize) * kSize * 4)};
    drakengard::runGpuTask([&] {
        drakengard::GpuContextScope context;
        drakengard::native_model::Renderer renderer;
        std::string error;
        if (!renderer.initialize(&error)) fail(error);
        if (!renderer.setPose(pose, &error)) fail(error);
        if (camera) {
            const std::array<float, 16> scale{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
            std::array<uint8_t, 64> cameraBytes{}, scaleBytes{};
            std::memcpy(cameraBytes.data(), camera->data(), cameraBytes.size());
            std::memcpy(scaleBytes.data(), scale.data(), scaleBytes.size());
            if (!renderer.setProjection(cameraBytes, scaleBytes, {1728,1808}, {640,480}))
                fail("Synthetic projection rejected");
        }
        {
            Target target;
            if (!renderer.draw(bytes, mesh, target.fbo, kSize, kSize, alltx, &error)) fail(error);
            auto read = gl<Target::ReadPixels>("glReadPixels");
            read(0, 0, kSize, kSize, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
        }
        renderer.shutdown();
    });
    return image;
}

void writePpm(const std::filesystem::path& path, const Image& image) {
    std::ofstream out(path, std::ios::binary);
    if (!out) fail("Cannot create output PPM");
    out << "P6\n" << kSize << ' ' << kSize << "\n255\n";
    std::vector<uint8_t> row(size_t(kSize) * 3);
    for (int y = kSize - 1; y >= 0; --y) {
        for (int x = 0; x < kSize; ++x)
            std::memcpy(&row[size_t(x) * 3], &image.rgba[(size_t(y) * kSize + x) * 4], 3);
        out.write(reinterpret_cast<const char*>(row.data()), static_cast<std::streamsize>(row.size()));
    }
    if (!out) fail("Failed writing output PPM");
}

std::pair<std::vector<uint8_t>, drakengard::NativeMesh> syntheticModel() {
    std::vector<uint8_t> b(0x110);
    put32(b, 0, kMagic);
    put32(b, 8, 1); // ordinary native actor path
    put32(b, 0x38, 0x4c);
    put32(b, 0x40, 0x80);
    put32(b, 0x44, 0x100);
    put32(b, 0x48, 0x110);
    put32(b, 0x4c, 1);
    put32(b, 0x80, 1);
    put32(b, 0x90, 3);
    b[0x94] = 1; b[0x95] = 1; b[0x96] = 1; b[0x97] = 1;
    const std::array<std::array<int16_t, 3>, 3> pos{{{-15000,-12000,0},{15000,-12000,0},{0,15000,0}}};
    for (size_t i = 0; i < pos.size(); ++i)
        for (size_t c = 0; c < 3; ++c) put16(b, 0xa0 + i * 6 + c * 2, static_cast<uint16_t>(pos[i][c]));
    for (size_t i = 0; i < 3; ++i) put16(b, 0xc0 + i * 6 + 4, 32767);
    for (size_t i = 0; i < 3; ++i) b[0xe0 + i * 4] = 255;
    put32(b, 0x100, 3);
    const size_t p = 0x50, q = p + 28;
    put16(b, p + 4, 3); put16(b, p + 8, 1);
    put16(b, q, 3);
    put16(b, q + 2, 0); put16(b, q + 4, 0);
    put16(b, q + 6, 1); put16(b, q + 8, 4);
    put16(b, q + 10, 2); put16(b, q + 12, 8);
    drakengard::NativeMesh mesh;
    const uint32_t offsets[]{0};
    if (!drakengard::NativeMesh::parse(b, offsets, mesh)) fail("Synthetic NativeMesh parse failed");
    return {std::move(b), std::move(mesh)};
}

std::vector<uint8_t> syntheticMaterials() {
    constexpr uint32_t entrySize = 0x630, pixels = 16, palettePacket = 0x190;
    std::vector<uint8_t> bytes(0xc0 + 7 * entrySize);
    const auto put64 = [&](size_t offset, uint64_t value) {
        put32(bytes, offset, static_cast<uint32_t>(value));
        put32(bytes, offset + 4, static_cast<uint32_t>(value >> 32));
    };
    for (unsigned i = 0; i < 7; ++i) {
        const size_t table = 0x40 + i * 16;
        const size_t zim = 0xc0 + i * entrySize;
        put32(bytes, table + 4, i * entrySize);
        put32(bytes, table + 8, entrySize);
        put32(bytes, table + 12, 0x007a696d);
        put32(bytes, zim, 0x4d495a77);
        put16(bytes, zim + 0x2c, 4);
        put16(bytes, zim + 0x2e, 4);
        put32(bytes, zim + 0x34, pixels);
        put64(zim + 0x38, uint64_t(19) << 20);
        put32(bytes, zim + 0x48, palettePacket);
        put32(bytes, zim + 0x4c, 0x400);
        put32(bytes, zim + 0x140, 0x60000002);
        put64(zim + 0x150, 0x0800000000008001ull);
        put32(bytes, zim + palettePacket + 0x80, 0x60000041);
        put64(zim + palettePacket + 0x90, 0x0800000000008040ull);
        const size_t color = zim + palettePacket + 0xa0;
        bytes[color] = 255;
        bytes[color + 1] = 20;
        bytes[color + 2] = 20;
        bytes[color + 3] = 255;
    }
    return bytes;
}

void selfTestResourceCache() {
    auto [bytes, mesh] = syntheticModel();
    auto materials = syntheticMaterials();
    drakengard::NativeMaterialTable table{};
    if (!drakengard::parseNativeMaterial(materials, table)) fail("Synthetic material fixture rejected");

    drakengard::runGpuTask([&] {
        drakengard::GpuContextScope context;
        drakengard::native_model::Renderer renderer;
        std::string error;
        if (!renderer.initialize(&error)) fail(error);
        const auto draw = [&](std::span<const uint8_t> alltx) {
            Target target;
            if (!renderer.draw(bytes, mesh, target.fbo, kSize, kSize, alltx, &error)) fail(error);
            Image image{std::vector<uint8_t>(size_t(kSize) * kSize * 4)};
            target.readPixels(0, 0, kSize, kSize, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
            return image.rgba;
        };
        const auto expect = [&](uint64_t g, uint64_t m, uint64_t p, uint64_t b) {
            const auto stats = renderer.resourceStats();
            if (stats.geometryUploads != g || stats.materialUploads != m ||
                stats.poseUploads != p || stats.boundsComputes != b)
                fail("Native model resident resource generation mismatch");
        };
        const auto first = draw(materials);
        expect(1,1,1,1);
        std::vector<uint8_t> pose(2 * 64);
        const float one = 1.0f;
        for (size_t matrix = 0; matrix < 2; ++matrix)
            for (size_t diagonal : {size_t(0), size_t(5), size_t(10), size_t(15)})
                std::memcpy(pose.data() + matrix * 64 + diagonal * 4, &one, sizeof(one));
        float translation = 3000.0f;
        std::memcpy(pose.data() + 64 + 12 * 4, &translation, sizeof(translation));
        if (!renderer.setPose(pose, &error)) fail(error);
        if (draw(materials) == first) fail("Resident geometry did not use updated pose");
        expect(1,1,2,1);
        if (!renderer.setPose({}, &error)) fail(error);
        if (draw(materials) != first) fail("Repeated resource draw changed pixels");
        expect(1,1,3,1);

        // A byte mutation at exactly the same memory address must invalidate
        // geometry without touching the already resident texture resource.
        const auto* oldAddress = bytes.data();
        put16(bytes, 0xa0, static_cast<uint16_t>(-8000));
        if (bytes.data() != oldAddress) fail("Fixture unexpectedly reallocated");
        const auto edited = draw(materials);
        if (edited == first) fail("Same-buffer geometry edit did not reach GPU");
        expect(2,1,4,2);

        // Material content is independent and can change in place too.
        const auto* materialAddress = materials.data();
        std::swap(materials[table[0].paletteOffset], materials[table[0].paletteOffset + 1]);
        if (materials.data() != materialAddress) fail("Material fixture unexpectedly reallocated");
        const auto recolored = draw(materials);
        if (recolored == edited) fail("Same-buffer material edit did not reach GPU");
        expect(2,2,5,2);

        // Parsed topology can be altered without changing the source span.
        mesh.parts[0].drawGroups[0].strips[0].winding =
            !mesh.parts[0].drawGroups[0].strips[0].winding;
        draw(materials);
        expect(3,2,6,3);

        // Empty material fallback and a renderer reset must independently
        // rebuild the relevant buffer contents rather than reusing old ids.
        draw({});
        expect(3,3,7,3);
        draw({});
        expect(3,3,8,3);
        renderer.shutdown();
        expect(0,0,0,0);
        // The live renderer always uses projection. Check that camera
        // changes on one context also retain all static buffers, and that
        // the preview-only bounds kernel is never dispatched in this mode.
        std::array<float, 16> camera{0.00004f,0,0,0, 0,0.00004f,0,0,
                                    0,0,1,0, 2048,2048,524288,1};
        const std::array<float, 16> scale{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
        std::array<uint8_t, 64> cameraBytes{}, scaleBytes{};
        std::memcpy(scaleBytes.data(), scale.data(), scaleBytes.size());
        const auto project = [&] {
            std::memcpy(cameraBytes.data(), camera.data(), cameraBytes.size());
            if (!renderer.setProjection(cameraBytes, scaleBytes, {1728,1808}, {640,480}))
                fail("Synthetic resident camera rejected");
            return draw(materials);
        };
        const auto projected = project();
        expect(1,1,1,0);
        camera[12] += 80.0f;
        if (project() == projected) fail("Resident geometry did not use updated projection");
        expect(1,1,2,0);
        renderer.shutdown();
    });
    std::cout << "native_model resident resource generations, in-place geometry/material edits and reset passed\n";
}

void selfTestLighting() {
    auto [bytes, mesh] = syntheticModel();
    // A one-entry full FPK verifies variable material count through native GPU draw.
    const auto legacy=syntheticMaterials();
    const uint32_t entrySize=u32(legacy,0x48);
    std::vector<uint8_t> materials(0xc0+entrySize);
    put32(materials,0,0x006b7066); put32(materials,8,1);
    put32(materials,0x14,0x80); put32(materials,0x28,0xc0); put32(materials,0x2c,entrySize);
    std::memcpy(materials.data()+0x40,"alltx.bin",9);
    std::memcpy(materials.data()+0x80,legacy.data()+0x40,16);
    std::memcpy(materials.data()+0xc0,legacy.data()+0xc0,entrySize);
    drakengard::runGpuTask([&] {
        drakengard::GpuContextScope context;
        drakengard::native_model::Renderer renderer;
        std::string error;
        if (!renderer.initialize(&error)) fail(error);
        const std::array<float, 16> zero{};
        std::array<float, 16> color{0,0,0,0, 0,0,0,0, 0,0,0,0, 128,64,32,1};
        std::array<uint8_t, 64> lightBytes{}, colorBytes{};
        std::memcpy(lightBytes.data(), zero.data(), lightBytes.size());
        auto sample = [&] {
            std::memcpy(colorBytes.data(), color.data(), colorBytes.size());
            if (!renderer.setLighting(lightBytes,colorBytes)) fail("Synthetic light matrix rejected");
            Target target;
            if (!renderer.draw(bytes, mesh, target.fbo, kSize, kSize, materials, &error)) fail(error);
            std::array<uint8_t,4> pixel{};
            target.readPixels(kSize/2,kSize/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel.data());
            return pixel;
        };
        if (sample() != std::array<uint8_t,4>{255,10,5,255})
            fail("Ordinary actor RGB MODULATE mismatch");
        color[12]=64; color[13]=128; color[14]=64;
        if (sample() != std::array<uint8_t,4>{127,20,10,255})
            fail("Native light update not applied");
        const auto stats=renderer.resourceStats();
        if(stats.geometryUploads!=1 || stats.materialUploads!=1)
            fail("Lighting update reuploaded resident resources");
        renderer.shutdown();
    });
    std::cout << "native_model ordinary actor lighting and RGBA8 modulation passed\n";
}

void selfTest() {
    auto [bytes, mesh] = syntheticModel();
    if (mesh.parts.size() != 1 || mesh.parts[0].vertexCount != 3 ||
        mesh.parts[0].drawGroups[0].strips.size() != 1)
        fail("Synthetic NativeMesh fixture mismatch");
    const auto bindImage = render(bytes, mesh);
    size_t visible = 0;
    for (size_t p = 0; p < bindImage.rgba.size(); p += 4)
        if (bindImage.rgba[p] > 45 || bindImage.rgba[p + 1] > 55) ++visible;
    if (visible < 500) fail("Synthetic OpenGL render produced no visible geometry");
    std::vector<uint8_t> pose(2 * 64);
    for (size_t matrix = 0; matrix < 2; ++matrix)
        for (size_t diagonal : {size_t(0), size_t(5), size_t(10), size_t(15)}) {
            const float one = 1.0f;
            std::memcpy(pose.data() + matrix * 64 + diagonal * 4, &one, sizeof(one));
        }
    const float translateX = 6000.0f;
    std::memcpy(pose.data() + 64 + 12 * 4, &translateX, sizeof(translateX));
    const auto posedImage = render(bytes, mesh, {}, pose);
    size_t changed = 0;
    for (size_t p = 0; p < bindImage.rgba.size(); p += 4)
        if (std::memcmp(&bindImage.rgba[p], &posedImage.rgba[p], 3) != 0) ++changed;
    if (changed < 500) fail("Synthetic pose SSBO did not move the mesh on the GPU");
    std::array<float, 16> camera{0.00004f,0,0,0, 0,0.00004f,0,0,
                                 0,0,1,0, 2048,2048,524288,1};
    const auto projected = render(bytes, mesh, {}, {}, &camera);
    camera[12] += 80.0f;
    const auto shifted = render(bytes, mesh, {}, {}, &camera);
    const auto centroid = [](const Image& image) {
        size_t count = 0, sumX = 0;
        for (size_t p = 0; p < image.rgba.size(); p += 4) {
            if (image.rgba[p] > 45 || image.rgba[p + 1] > 55) {
                ++count;
                sumX += (p / 4) % kSize;
            }
        }
        if (count < 500) fail("Projected geometry is missing");
        return double(sumX) / count;
    };
    const double movement = centroid(shifted) - centroid(projected);
    if (movement < 62.0 || movement > 66.0) fail("Camera did not move projected GPU geometry by the expected 64 pixels");
    std::cout << "native_model synthetic NativeMesh, GPU pose, camera movement="
              << movement << " pixels and OpenGL render passed\n";
    selfTestResourceCache();
    selfTestLighting();
}

uint64_t parseOffset(const char* text) {
    const std::string value(text);
    size_t used = 0;
    const uint64_t offset = std::stoull(value, &used, 0);
    if (used != value.size()) fail("Invalid byte offset");
    return offset;
}
}

int main(int argc, char** argv) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    _set_error_mode(_OUT_TO_STDERR);
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--self-test") {
            drakengard::initializeRasterDevice();
            selfTest();
            return 0;
        }
        if (argc != 5 && argc != 7) {
            std::cerr << "usage: native_model <iso> <byte-offset> <parts> <output.ppm> [alltx-offset alltx-size]\n";
            return 2;
        }
        drakengard::initializeRasterDevice();
        const uint64_t offset = parseOffset(argv[2]);
        const uint32_t parts = static_cast<uint32_t>(std::stoul(argv[3]));
        std::vector<uint32_t> partOffsets;
        auto bytes = readIsoSpan(std::filesystem::path(argv[1]), offset, parts, partOffsets);
        std::vector<uint8_t> alltx;
        if (argc == 7)
            alltx = readIsoRange(std::filesystem::path(argv[1]), parseOffset(argv[5]),
                                 parseOffset(argv[6]));
        drakengard::NativeMesh mesh;
        if (!drakengard::NativeMesh::parse(bytes, partOffsets, mesh))
            fail("NativeMesh rejected the model from the ISO");
        uint32_t vertices = 0, strips = 0, triangles = 0, groups = 0;
        for (const auto& part : mesh.parts) {
            vertices += part.vertexCount;
            groups += static_cast<uint32_t>(part.drawGroups.size());
            for (const auto& group : part.drawGroups) for (const auto& strip : group.strips) {
                ++strips;
                if (strip.count >= 3) triangles += static_cast<uint32_t>(strip.count - 2);
            }
        }
        const auto image = render(bytes, mesh, alltx);
        writePpm(std::filesystem::path(argv[4]), image);
        std::cout << "Rendered CSFg: parts=" << mesh.parts.size() << " groups=" << groups
                  << " vertices=" << vertices << " strips=" << strips << " triangles=" << triangles
                  << " to " << argv[4] << " via OpenGL 4.3\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "native_model: " << e.what() << '\n';
        return 1;
    }
}

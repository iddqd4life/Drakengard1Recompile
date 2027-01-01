#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace drakengard {
struct NativeMesh {
    struct Strip {
        bool winding{};
        size_t indicesOffset{};
        uint16_t count{};
    };
    struct DrawGroup {
        uint16_t vertexCount{};
        uint16_t material{}, flags{};
        std::vector<Strip> strips;
        // Original CSFg header +14,+16,+18. Palette IDs are cache keys,
        // not separate alltx indexes. Reflection source row is +16.
        uint16_t basePaletteKey{UINT16_MAX},overlayMaterial{UINT16_MAX},overlayPaletteKey{UINT16_MAX};
    };
    struct PositionBlock {
        uint32_t vertexCount{};
        size_t boneIdsOffset{}, positionsOffset{}, normalsOffset{}, weightsOffset{};
    };
    struct Part {
        size_t offset{}, size{}, drawGroupsOffset{}, positionsSectionOffset{};
        size_t uvDataOffset{}, uvCount{};
        uint32_t vertexCount{}, modelFlags{};
        std::vector<DrawGroup> drawGroups;
        std::vector<PositionBlock> positionBlocks;
    };

    static constexpr uint32_t Magic = 0x67465343;
    std::vector<Part> parts;

    // Part offsets come from the enclosing model's part table. This validates
    // topology and component ranges only; vertex and UV payloads stay packed.
    static bool parse(std::span<const uint8_t> bytes,
                      std::span<const uint32_t> partOffsets,
                      NativeMesh& result) {
        const auto range = [&](size_t offset, size_t count) {
            return offset <= bytes.size() && count <= bytes.size() - offset;
        };
        const auto read16 = [&](size_t offset, uint16_t& value) {
            if (!range(offset, 2)) return false;
            value = uint16_t(bytes[offset]) | uint16_t(bytes[offset + 1]) << 8;
            return true;
        };
        const auto read32 = [&](size_t offset, uint32_t& value) {
            if (!range(offset, 4)) return false;
            value = uint32_t(bytes[offset]) | uint32_t(bytes[offset + 1]) << 8 |
                    uint32_t(bytes[offset + 2]) << 16 | uint32_t(bytes[offset + 3]) << 24;
            return true;
        };
        const auto align16 = [](size_t value, size_t& aligned) {
            if (value > size_t(-1) - 15) return false;
            aligned = (value + 15) & ~size_t(15);
            return true;
        };
        if (partOffsets.empty() || partOffsets.front() != 0) return false;
        NativeMesh parsed;
        parsed.parts.reserve(partOffsets.size());
        for (size_t partIndex = 0; partIndex < partOffsets.size(); ++partIndex) {
            const size_t base = partOffsets[partIndex];
            if (partIndex && base <= partOffsets[partIndex - 1]) return false;
            uint32_t magic{};
            if (!read32(base, magic) || magic != Magic) return false;
            uint32_t drawRel{}, positionsRel{}, uvRel{}, endRel{}, groupCount{}, modelFlags{};
            if (!read32(base + 8, modelFlags) || !read32(base + 0x38, drawRel) ||
                !read32(base + 0x40, positionsRel) ||
                !read32(base + 0x44, uvRel) ||
                !read32(base + 0x48, endRel) ||
                endRel < 0x50 || !range(base, endRel)) return false;
            const size_t end = base + endRel;
            if ((partIndex + 1 < partOffsets.size() && end > partOffsets[partIndex + 1]) ||
                drawRel < 0x4c || drawRel > positionsRel || positionsRel - drawRel < 4 ||
                positionsRel >= uvRel || uvRel > endRel - 4) return false;
            if (!read32(base + drawRel, groupCount)) return false;

            Part part;
            part.offset = base;
            part.size = endRel;
            part.modelFlags = modelFlags;
            part.drawGroupsOffset = base + drawRel + 4;
            part.positionsSectionOffset = base + positionsRel;
            size_t groupPos = part.drawGroupsOffset;
            const size_t groupLimit = base + positionsRel;
            if (groupPos > groupLimit || groupCount > (groupLimit - groupPos) / 28)
                return false;
            part.drawGroups.reserve(groupCount);
            for (uint32_t groupIndex = 0; groupIndex < groupCount; ++groupIndex) {
                if (groupPos > base + positionsRel ||
                    base + positionsRel - groupPos < 28) return false;
                uint16_t declaredVertices{}, stripCount{};
                if (!read16(groupPos + 4, declaredVertices) ||
                    !read16(groupPos + 8, stripCount)) return false;
                const size_t stripHeaders = groupPos + 28;
                if (stripHeaders > base + positionsRel ||
                    stripCount > (base + positionsRel - stripHeaders) / 2) return false;
                DrawGroup group;
                group.vertexCount = declaredVertices;
                if (!read16(groupPos, group.flags) || !read16(groupPos + 12, group.material) ||
                    !read16(groupPos + 14, group.basePaletteKey) || !read16(groupPos + 16, group.overlayMaterial) ||
                    !read16(groupPos + 18, group.overlayPaletteKey)) return false;
                group.strips.reserve(stripCount);
                size_t cursor = stripHeaders;
                uint64_t countedVertices{};
                for (uint16_t stripIndex = 0; stripIndex < stripCount; ++stripIndex) {
                    uint16_t header{};
                    if (cursor > base + positionsRel ||
                        base + positionsRel - cursor < 2 ||
                        !read16(cursor, header)) return false;
                    cursor += 2;
                    const size_t count = header & 0x7fff;
                    if (count > (base + positionsRel - cursor) / 4) return false;
                    Strip strip;
                    strip.winding = (header & 0x8000) != 0;
                    strip.indicesOffset = cursor;
                    strip.count = static_cast<uint16_t>(count);
                    for (size_t index = 0; index < count; ++index) {
                        uint16_t vertex{}, uvOffset{};
                        if (!read16(cursor + index * 4, vertex) ||
                            !read16(cursor + index * 4 + 2, uvOffset)) return false;
                    }
                    cursor += count * 4;
                    countedVertices += count;
                    if (countedVertices > declaredVertices) return false;
                    group.strips.push_back(std::move(strip));
                }
                if (countedVertices != declaredVertices) return false;
                groupPos = cursor;
                part.drawGroups.push_back(std::move(group));
            }
            if (groupPos > base + positionsRel) return false;

            uint32_t positionCount{}, uvCount{};
            if (!read32(base + positionsRel, positionCount) ||
                !read32(base + uvRel, uvCount)) return false;
            const size_t uvBytes = size_t(uvCount) * 4;
            if (uvBytes / 4 != uvCount || uvRel + 4 > endRel ||
                uvBytes != endRel - uvRel - 4) return false;
            part.uvDataOffset = base + uvRel + 4;
            part.uvCount = uvCount;

            size_t cursor{};
            if (!align16(size_t(positionsRel) + 4, cursor) || cursor > uvRel ||
                positionCount > (uvRel - cursor) / 8) return false;
            part.positionBlocks.reserve(positionCount);
            uint64_t totalVertices{};
            for (uint32_t blockIndex = 0; blockIndex < positionCount; ++blockIndex) {
                if (cursor > uvRel || uvRel - cursor < 8) return false;
                uint32_t vertexCount{};
                if (!read32(base + cursor, vertexCount)) return false;
                PositionBlock block;
                block.vertexCount = vertexCount;
                block.boneIdsOffset = base + cursor + 4;
                totalVertices += vertexCount;
                if (totalVertices > uint32_t(-1)) return false;
                if (!align16(cursor + 8, cursor) || cursor > uvRel) return false;
                block.positionsOffset = base + cursor;
                if (vertexCount > (uvRel - cursor) / 6) return false;
                cursor += size_t(vertexCount) * 6;
                if (!align16(cursor, cursor) || cursor > uvRel) return false;
                block.normalsOffset = base + cursor;
                if (vertexCount > (uvRel - cursor) / 6) return false;
                cursor += size_t(vertexCount) * 6;
                if (!align16(cursor, cursor) || cursor > uvRel) return false;
                block.weightsOffset = base + cursor;
                if (vertexCount > (uvRel - cursor) / 4) return false;
                cursor += size_t(vertexCount) * 4;
                if (blockIndex + 1 < positionCount &&
                    (!align16(cursor, cursor) || cursor > uvRel)) return false;
                part.positionBlocks.push_back(block);
            }
            part.vertexCount = static_cast<uint32_t>(totalVertices);
            for (const auto& group : part.drawGroups)
                for (const auto& strip : group.strips)
                    for (size_t index = 0; index < strip.count; ++index) {
                        uint16_t vertex{}, uvOffset{};
                        if (!read16(strip.indicesOffset + index * 4, vertex) ||
                            !read16(strip.indicesOffset + index * 4 + 2, uvOffset) ||
                            vertex >= part.vertexCount || (uvOffset & 3) ||
                            uvOffset > uvBytes || uvBytes - uvOffset < 4) return false;
                    }
            parsed.parts.push_back(std::move(part));
        }
        result = std::move(parsed);
        return true;
    }
};
} // namespace drakengard

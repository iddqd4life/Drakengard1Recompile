#pragma once
#include <cstdint>
#include <limits>
#include <cstdlib>

namespace drakengard {
// Exclusive native mode only. No raster/observer consumes intermediate
// attributes, but PRIM, transfer/fence effects and GIF completion remain live.
struct NativePackedVertexTagPlan {
    uint32_t bytes{}, vertices{};
    uint16_t finalAttributes{};
    int pending{}, index{};
    explicit operator bool() const noexcept { return bytes != 0; }
};

inline bool nativePackedVertexTagEnabled() noexcept {
    static const bool enabled=[] {
        const char* v=std::getenv("DRAKENGARD_NATIVE_GS_PACKED_BULK");
        return !v || v[0]!='0' || v[1]!='\0';
    }();
    return enabled;
}

inline NativePackedVertexTagPlan planNativePackedVertexTag(
        bool exclusive, bool observing, uint32_t loops, uint32_t nreg,
        uint64_t descriptors, uint32_t availableBytes, unsigned prim,
        int pending, int index) noexcept {
    if (!exclusive || observing || loops < 2 || loops > 0x7fffu ||
        nreg == 0 || nreg > 16 || prim > 6 || index < 0)
        return {};
    const uint32_t entries=loops*nreg;
    if (entries > availableBytes/16u) return {};
    constexpr int neededByPrim[]{1,2,2,3,3,3,2};
    const int needed=neededByPrim[prim];
    if (pending < 0 || pending >= needed) return {};
    uint32_t verticesPerLoop=0;
    uint16_t attributes=0;
    for(uint32_t r=0;r<nreg;++r) {
        switch((descriptors>>(4u*r))&15u) {
            case 1: case 2: case 3: case 0xa:
                attributes |= uint16_t(1u<<r);
                break;
            case 4: case 5: case 0xc: case 0xd:
                ++verticesPerLoop; break;
            case 0xf: break;
            default: return {}; // May change primitive, state, interrupt or transfer.
        }
    }
    const uint32_t vertices=loops*verticesPerLoop;
    if (vertices>uint32_t(std::numeric_limits<int>::max()-index)) return {};
    const int combined=pending+int(vertices);
    // XYZ3 and packed ADC still advance pending vertices like drawing kicks.
    const bool stripOrFan=prim==2||prim==4||prim==5;
    const int nextPending=stripOrFan
        ? (combined < needed ? combined : needed-1)
        : combined%needed;
    return {entries*16u,vertices,attributes,nextPending,index+int(vertices)};
}
}

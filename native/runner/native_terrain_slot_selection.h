#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace drakengard {
// PAL fn24FD7C: table at 0x4736a0 maps pass 0,1,2 to OT slots
// 3,5,10; the associated setup tails 4,6,11 are not geometry.
struct NativeTerrainSlotRange {
    uint32_t slot{};
    size_t firstOrdinal{};
    size_t endOrdinal{std::numeric_limits<size_t>::max()};
};
inline constexpr uint32_t nativeTerrainOtSlot(uint32_t pass) noexcept {
    return pass==0?3u:pass==1?5u:pass==2?10u:UINT32_MAX;
}
// Validate the full immutable sequence's ordinal/pass identities even when
// selecting a subrange: a malformed record cannot be silently omitted.
// A valid empty slot/range is a no-op; invalid input is an explicit failure.
template<class Draws>
inline bool nativeTerrainSelectSlot(const Draws& draws,NativeTerrainSlotRange range,
                                    std::vector<size_t>& indices) {
    indices.clear();
    const auto n=draws.size();
    const auto end=range.endOrdinal==std::numeric_limits<size_t>::max()?n:range.endOrdinal;
    if((range.slot!=3&&range.slot!=5&&range.slot!=10)||range.firstOrdinal>end||end>n)
        return false;
    for(size_t i=0;i<n;++i)
        if(draws[i].ordinal!=i||draws[i].pass>2)return false;
    indices.reserve(end-range.firstOrdinal);
    for(size_t i=range.firstOrdinal;i<end;++i)
        if(nativeTerrainOtSlot(draws[i].pass)==range.slot)indices.push_back(i);
    return true;
}
} // namespace drakengard

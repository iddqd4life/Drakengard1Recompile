#pragma once
#include <cstdint>
#include <atomic>
#include <cstdlib>
#include <vector>
#include "native_boot_text_joint_mode.h"
namespace drakengard {
// Side-effect-free EE query. Only actual raster-owned preflight may publish
// capability after allocating its retained target and linking source shader.
inline bool nativeTitleModalGlyphSourceRequested()noexcept{static const bool on=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_CARD_TEXT_CUT");return v&&v[0]=='1'&&!v[1];}();return on;}
inline bool nativeTitleModalGlyphBootConflict()noexcept{static const bool boot=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_BOOT_ENV_CUT");return v&&v[0]=='1'&&!v[1];}();return nativeTitleModalGlyphSourceRequested()&&boot&&!nativeBootTextJointRequested();}
namespace native_title_modal_glyph_detail {inline std::atomic<bool> rasterReady{false};}
inline bool nativeTitleModalGlyphSourceGpuReady()noexcept{return nativeTitleModalGlyphSourceRequested()&&!nativeTitleModalGlyphBootConflict()&&native_title_modal_glyph_detail::rasterReady.load(std::memory_order_acquire);}
// Formatter is a separate actual source family, never a mode4 relabel.
inline bool nativeTitleModalGlyphFormatterRequested()noexcept{static const bool on=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_CARD_FORMATTER_CUT");return v&&v[0]=='1'&&!v[1];}();return on;}
enum class NativeTitleModalGlyphKind:uint8_t { DirectCardText=1,DirectCardFormattedText=2 };
struct NativeTitleModalGlyphRange {
 uint64_t frameId{};
 uint32_t first{},count{},sourceCall{},slot{},groupOrdinal{};
 NativeTitleModalGlyphKind kind{};
 std::vector<uint64_t> contentIds;
 int32_t sourceYq4{}; // actual formatter parent Y; mode4 remains zero
};
inline bool nativeTitleModalGlyphCall(uint32_t call)noexcept{
 switch(call){case 0x2ee52cu:case 0x2ee56cu:case 0x2ee9ccu:case 0x2ee9fcu:case 0x2eea2cu:case 0x2eea5cu:case 0x2eea88u:return true;default:return false;}
}
inline bool nativeTitleModalGlyphFormattedCall(uint32_t call)noexcept{return call==0x2ef018u||call==0x2ef040u;}
inline bool nativeTitleModalGlyphCallForKind(NativeTitleModalGlyphKind kind,uint32_t call)noexcept{
 return kind==NativeTitleModalGlyphKind::DirectCardText?nativeTitleModalGlyphCall(call):kind==NativeTitleModalGlyphKind::DirectCardFormattedText&&nativeTitleModalGlyphFormattedCall(call);
}
}

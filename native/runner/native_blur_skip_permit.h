#pragma once
#include "runtime/gs/gs_types.h"
#include <cstdint>
namespace drakengard {
struct NativeBlurSkipPermit {
 const void* owner{};const GSPrimitiveBatch* batch{};
 uint64_t issue{},epoch{},generation{},frame{},hash{};
 uint32_t offset{},ordinal{};
 bool valid()const noexcept{return owner&&batch&&issue&&epoch&&generation&&frame&&hash&&ordinal<60;}
};
inline thread_local NativeBlurSkipPermit nativeBlurSkipPermit;
inline NativeBlurSkipPermit takeNativeBlurSkipPermit()noexcept{const auto p=nativeBlurSkipPermit;nativeBlurSkipPermit={};return p;}
}

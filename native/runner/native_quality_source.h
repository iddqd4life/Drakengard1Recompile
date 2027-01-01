#pragma once
#include <cstdint>
#include <cstdlib>
#include <mutex>
#include <chrono>
namespace drakengard {
inline const char* nativeQualityDirectory() noexcept {static const char* p=std::getenv("DRAKENGARD_NATIVE_QUALITY_DIR");return p&&*p?p:nullptr;}
struct NativeQualitySource {uint64_t serial{},frame{},us{};uint32_t domain{},state{},mode{},aux{};};
inline uint64_t nativeQualityClock()noexcept{return uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());}
inline std::mutex nativeQualitySourceMutex;inline NativeQualitySource nativeQualitySource;
// Test diagnostics only. A source receipt is not a render admission, and
// cannot be used to replace missing native content.
inline void nativeQualityNoteSource(uint32_t domain,uint32_t state,uint32_t mode,uint32_t aux,uint64_t frame=0)noexcept{
 if(!nativeQualityDirectory())return;try{std::lock_guard l(nativeQualitySourceMutex);nativeQualitySource={nativeQualitySource.serial+1,frame,nativeQualityClock(),domain,state,mode,aux};}catch(...){}
}
inline NativeQualitySource nativeQualityCurrentSource()noexcept{try{std::lock_guard l(nativeQualitySourceMutex);return nativeQualitySource;}catch(...){return {};}}
}

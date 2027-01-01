#pragma once
#include "native_hud_scene.h"
namespace drakengard {
// fn2B60BC emits ALPHA_2 0x8000000048 @2B61D0 then TEST_2
// 0x21001 @2B6274 before all its sprite wrappers; no later state
// override in this producer. Exact return PCs, not an address range.
inline bool nativeHudBonusSpriteMaterial(const NativeHudSceneSubmission& d)noexcept{
 if(!nativeHudBonusSpriteCaller(d.sourceFunction,d.gameCaller)||!d.archive||d.archive->rootIndex!=1028||d.entryIndex>=d.archive->textures.size()||d.entryIndex>=d.archive->identities.size()||d.contentId!=d.archive->identities[d.entryIndex]||d.rect.depth!=0xffffu)return false;
 // Four exact digit callers have fixed table row1 in the original code;
 // accept only the original or independently source-qualified immutable version.
 if(nativeHudDigitCaller(d.sourceFunction,d.gameCaller)){uint64_t id{};return d.entryIndex==NativeHudDigitIndex&&nativeHudDigitTextureLayout(d.archive)&&nativeHudContentIdentity(d.archive->bytes,d.archive->textures[NativeHudDigitIndex],id)&&id==d.contentId;}
 if(nativeHudBonusCounterCaller(d.sourceFunction,d.gameCaller)&&d.entryIndex==44u){uint64_t id{};return nativeHudCounterTextureLayout(d.archive)&&nativeHudContentIdentity(d.archive->bytes,d.archive->textures[44],id)&&id==d.contentId;}
 return true;
}
// fn166530 writes ALPHA_2 0x8000000044 @16667C, TEST_2 33001
// @16672C: alpha NEVER/RGB_ONLY and depth ALWAYS, preserving dest A/Z.
inline bool nativeHudBonusGlyphRgbOnly(uint32_t pc,uint32_t caller)noexcept{return pc==0x2a6708u&&(caller==0x166ae0u||caller==0x166b24u);}
}

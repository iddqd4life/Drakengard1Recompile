#pragma once
// Original R3 menu quads: high-level source arguments, never GS packet input.
// This resolves the authored tint and four option strips but is deliberately
// NOT a complete menu owner: weapon models, other panels and footer remain.
#include "native_hud_scene.h"
#include <optional>
namespace drakengard {
struct NativePauseMenuQuad { uint32_t source{},caller{},seal{},slot{},depth{},blend{},test{},row{}; NativeHudSceneSubmission draw; };
inline uint32_t nativePauseMenuTintSeal(uint32_t caller)noexcept{
 switch(caller){case 0x26d32cu:return 0x26d498u;case 0x26d918u:return 0x26da88u;case 0x26eeacu:return 0x26efc4u;default:return 0;}
}
inline NativeHudArchiveRef nativePauseMenuTintMaterial(){static auto a=[](){std::vector<uint8_t> b(80);for(unsigned i=16;i<20;++i)b[i]=128;NativeHudTexture t{0,80,0,16,16,64,1,1,4};uint64_t id{};nativeHudContentIdentity(b,t,id);return std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{0x504d544eu,std::move(b),{t},{id}});}();return a;}
inline std::optional<NativePauseMenuQuad> nativePauseMenuTintSource(std::span<const uint8_t> b,std::span<const uint32_t,32> g){
 // Actual source 26D324/26D910/26EEA4: source-over fullscreen tint; alpha
 // is the current menu object's +0x18. Commit slot154 is 4f94c0.
 uint32_t seal=nativePauseMenuTintSeal(g[31]);if(!seal||g[4]!=0x4f94f0u||g[5]||g[6]||g[7]!=50000u||g[8]!=640u||g[9]!=480u||g[10]>128u||g[11]!=15u||g[28]<0x1b88u||!nativeHudRange(g[28]-0x1b88u,4,b.size())||!nativeHudRange(g[29],20,b.size()))return {};
 auto menu=nativeHudU32(b,g[28]-0x1b88u);if(!nativeHudRange(menu,0x1c,b.size())||nativeHudU32(b,menu+0x18)!=g[10]||nativeHudU32(b,g[29])!=13||nativeHudU32(b,g[29]+8)!=10||nativeHudU32(b,g[29]+16)!=1)return {};
 NativePauseMenuQuad q{0x270088u,g[31],seal,154u,50000u,0x44u,0x30000u,0u,{}};auto a=nativePauseMenuTintMaterial();const auto&t=a->textures[0];auto& d=q.draw;d.sourceFunction=q.source;d.gameCaller=q.caller;d.archive=a;d.contentId=a->identities[0];d.rect.destination={0,0,640,480};d.rect.source={0,0,1,1};d.rect.rgbaScale={15.f/128,13.f/128,10.f/128,g[10]/128.f};d.rect.texture={t.texelOffset,t.paletteOffset,t.bitsPerTexel,t.width};d.rect.textureHeight=1;d.rect.depth=q.depth;return q;
}
inline std::optional<NativePauseMenuQuad> nativePauseMenuOptionSource(std::span<const uint8_t> b,std::span<const uint32_t,32> g,uint32_t row){
 // 271718's 4-iteration loop; every option is original d2d row35.
 // Reject foreign wrappers, wrong row, wrong O/T builder, wrong source
 // selection and unsupported alpha/depth; preserve actual leaf x coordinate.
 auto word=[&](uint32_t p,uint32_t& v){if(!nativeHudRange(p,4,b.size()))return false;v=nativeHudU32(b,p);return true;};
 NativeHudRectArgs a{};if(row>=4||g[31]!=0x2aa184u||nativeHudOuterCaller(g,word)!=0x271ad8u||g[28]<0x1b88u||!nativeHudRange(g[28]-0x1b84u,4,b.size())||!captureNativeHudRectArgs(g,word,a)||g[5]!=0x4f94f0u||a.y!=15+32*int(row)||a.x>10||a.depth!=60000||a.red!=128||a.green!=128||a.blue!=128||a.w!=-1||a.h!=-1||a.sx||a.sy||a.sw!=-1||a.sh!=-1||a.bindingHint!=-1||a.updateBinding!=0)return {};
 const auto detail=nativeHudU32(b,g[28]-0x1b84u);if(!nativeHudRange(detail,0x30,b.size()))return {};const auto selected=nativeHudU32(b,detail+0xc);if(selected>3||a.alpha!=(selected==row?64u:32u))return {};
 // Source 271778, 27177C, 271A70..271AA0: actual d2d pointer from
 // HUD object +1384, table+14, entry +230 (35*16).
 if(!nativeHudRange(0x4fa9b4u,4,b.size()))return {};const auto pack=nativeHudU32(b,0x4fa9b4u);if(!nativeHudRange(pack,0x18,b.size())||nativeHudU32(b,pack)!=0x006b7066u||nativeHudU32(b,pack+8)<=35u||nativeHudU32(b,pack+0xc)!=16u)return {};const auto table=nativeHudU32(b,pack+0x14);const auto entry=uint64_t(pack)+table+0x230u;if(entry>UINT32_MAX||!nativeHudRange(size_t(entry),4,b.size())||nativeHudU32(b,size_t(entry))!=a.zimAddress)return {};
 NativeHudTexture src{};uint64_t id{};if(!readNativeHudGuestTexture(b,a.zimAddress,src)||!nativeHudContentIdentity(b,src,id))return {};auto archive=nativeHudFreezeLiveSource(b,src,NativeHudLiveSourceRoot,id);if(!archive)return {};
 // 271B..271C00 seal uses the same slot154, after texture-binding-only group.
 NativePauseMenuQuad q{0x2a931cu,0x271ad8u,0x271c00u,154u,60000u,0x48u,0x33001u,row,{}};auto& d=q.draw;d.sourceFunction=q.source;d.gameCaller=q.caller;d.archive=std::move(archive);d.contentId=id;if(!decodeNativeHudRect(a,d.archive->textures[0],d.rect))return {};return q;
}
// Exactly four original strips have ALPHA48 additive and TEST33001:
// alpha NEVER/RGB_ONLY writes RGB only, depth ALWAYS, no depth/alpha write.
// This native consumer may therefore use dual-source additive RGB, without
// relying on the old GS depth buffer. Tint's Z state is not yet asserted.
inline bool nativePauseMenuOptionDraw(const NativeHudSceneSubmission& d)noexcept{
 if(d.sourceFunction!=0x2a931cu||d.gameCaller!=0x271ad8u||!d.archive||d.archive->rootIndex!=NativeHudLiveSourceRoot||d.entryIndex||d.archive->textures.size()!=1||d.archive->identities.size()!=1||d.archive->identities[0]!=d.contentId||d.alternateQuad||d.rect.depth!=60000u)return false;
 const auto& t=d.archive->textures[0];const auto& a=d.rect.rgbaScale;const auto& xy=d.rect.destination;
 return d.rect.source==std::array<float,4>{0,0,float(t.width),float(t.height)}&&d.rect.texture==std::array<uint32_t,4>{t.texelOffset,t.paletteOffset,t.bitsPerTexel,t.width}&&d.rect.textureHeight==t.height&&xy[0]<=10.f&&xy[2]==float(t.width)&&xy[3]==float(t.height)&&(xy[1]==15.f||xy[1]==47.f||xy[1]==79.f||xy[1]==111.f)&&a[0]==1.f&&a[1]==1.f&&a[2]==1.f&&(a[3]==.25f||a[3]==.5f);
}
}

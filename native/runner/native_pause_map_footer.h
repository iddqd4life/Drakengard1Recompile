#pragma once
#include "native_pause_map_markers.h"
#include "native_hud_font.h"
#include "native_hud_glyph_guest.h"
namespace drakengard {
// Complete authored footer components of stable fn26D120. These are native
// rectangles/textured sprites and formatted font calls, not GS packet reads.
inline bool nativePauseFooterOwner(std::span<const uint8_t>b,uint32_t gp)noexcept{
 if(gp<0x1b88||!nativeHudRange(gp-0x1b88,8,b.size()))return false;const auto menu=nativeHudU32(b,gp-0x1b88),detail=nativeHudU32(b,gp-0x1b84);return nativeHudRange(menu,8,b.size())&&nativeHudRange(detail,0x10,b.size())&&nativeHudU32(b,menu)==1&&nativeHudU32(b,menu+4)>=4&&nativeHudU32(b,menu+4)<=7&&!nativeHudU32(b,detail+4)&&nativeHudU32(b,detail+0xc)<2;
}
inline std::optional<NativeHudSceneSubmission> nativePauseFooterBand(std::span<const uint8_t>b,std::span<const uint32_t,32>g){
 // 26F024 entry, from 26ECA0 only. Original 26F244..26F258 emits
 // black RGBA(0,0,0,32), X0..640/Y430..454, Z64000, ALPHA44/TEST30000;
 // seal 26F370, slot154. No external texture needed.
 if(g[31]!=0x26eca8u||!nativePauseFooterOwner(b,g[28]))return {};auto archive=nativePauseMenuTintMaterial();const auto&t=archive->textures[0];NativeHudSceneSubmission d{};d.sourceFunction=0x26f024u;d.gameCaller=g[31];d.archive=archive;d.contentId=archive->identities[0];d.rect.destination={0,430,640,24};d.rect.source={0,0,1,1};d.rect.rgbaScale={0,0,0,.25f};d.rect.texture={t.texelOffset,t.paletteOffset,t.bitsPerTexel,t.width};d.rect.textureHeight=1;d.rect.depth=64000;return d;
}
inline std::optional<NativeHudSceneSubmission> nativePauseFooterSprite(std::span<const uint8_t>b,std::span<const uint32_t,32>g,uint32_t ordinal){
 auto word=[&](uint32_t p,uint32_t& v){if(!nativeHudRange(p,4,b.size()))return false;v=nativeHudU32(b,p);return true;};NativeHudRectArgs a{};
 if(ordinal>=5||g[31]!=0x2a9e60u||!nativePauseFooterOwner(b,g[28])||g[5]!=0x4f94f0u||!nativeHudRange(g[29],0x110,b.size())||!captureNativeHudRectArgs(g,word,a)||a.depth!=65000u||a.y!=431||a.alpha!=64||a.w!=14||a.h!=-1||a.sy||a.sw!=14||a.sh!=-1||a.bindingHint!=0x3000||a.updateBinding!=1)return {};
 const auto caller=nativeHudOuterCaller(g,word),parent=g[29]+0xb0;constexpr std::array<int,4>x{490,505,534,549};
 if(!ordinal){if(caller!=0x26f6b4u||a.x!=520||a.sx!=168||a.red!=120||a.green!=95||a.blue!=33)return {};}
 else {const uint32_t digit=nativeHudU32(b,parent+0x50+4*(ordinal-1));if(caller!=0x26f740u||a.x!=x[ordinal-1]||digit>9||a.sx!=int32_t(digit*14)||a.red!=128||a.green!=128||a.blue!=128)return {};}
 // Original d2d row79: same exact source pack for colon and four digits.
 if(!nativeHudRange(0x4fa9b4,4,b.size()))return {};const auto pack=nativeHudU32(b,0x4fa9b4);if(!nativeHudRange(pack,0x18,b.size())||nativeHudU32(b,pack)!=0x006b7066u||nativeHudU32(b,pack+8)<=79)return {};const uint64_t row=uint64_t(pack)+nativeHudU32(b,pack+0x14)+0x4f0u;if(row>UINT32_MAX||!nativeHudRange(size_t(row),4,b.size())||nativeHudU32(b,size_t(row))!=a.zimAddress)return {};NativeHudTexture src{};uint64_t id{};if(!readNativeHudGuestTexture(b,a.zimAddress,src)||!nativeHudContentIdentity(b,src,id)||a.sx<0||uint64_t(a.sx)+14>src.width||src.height>23)return {};auto archive=nativeHudFreezeLiveSource(b,src,NativeHudLiveSourceRoot,id);if(!archive)return {};
 NativeHudSceneSubmission d{};d.sourceFunction=0x2a931cu;d.gameCaller=caller;d.archive=std::move(archive);d.contentId=id;if(!decodeNativeHudRect(a,d.archive->textures[0],d.rect))return {};return d;
}
inline uint32_t nativePauseFooterGlyphIndex(uint32_t caller)noexcept{switch(caller){case 0x26f3d4u:return 0;case 0x26f408u:return 1;case 0x26f43cu:return 2;case 0x26f470u:return 3;case 0x26f4a8u:return 4;case 0x2e8660u:return 5;case 0x2e8694u:return 6;case 0x2e86bcu:return 7;default:return UINT32_MAX;}}
inline std::optional<uint32_t> nativePauseFooterGlyphSlot(std::span<const uint8_t>b,std::span<const uint32_t,32>g,uint32_t expectedCaller)noexcept{
 // Both 2C0180 and 2C02AC have 0x1E0 wrappers, but save their
 // caller at +1D0 vs +1D8 respectively (2C0218 / 2C031C).
 // The two lower frames are 0x70 + 0x100, so stage caller is +348.
 const auto sp=g[29];const auto pc=nativePauseFooterGlyphIndex(expectedCaller);if(pc==UINT32_MAX)return {};const uint32_t callerOffset=pc<5?0x340u:0x348u;if(g[31]!=0x2a6c7cu||!nativeHudRange(sp,callerOffset+4u,b.size())||nativeHudU32(b,sp+callerOffset)!=expectedCaller)return {};
 const auto textRa=nativeHudU32(b,sp+0x68),wrapperRa=nativeHudU32(b,sp+0x168),slot=nativeHudU32(b,sp+0x50),slotArg=nativeHudU32(b,sp+0x180);if((textRa!=0x2bfd28u&&textRa!=0x2bfd70u)||wrapperRa!=(pc<5?0x2c0278u:0x2c03b8u)||slot!=(pc<5?0u:3u)||slotArg!=slot)return {};return 154u+slot;
}
inline bool nativePauseFooterTextSource(std::span<const uint8_t>b,std::span<const uint32_t,32>g,uint32_t expectedCaller)noexcept{
 const auto i=nativePauseFooterGlyphIndex(expectedCaller);if(g[31]!=expectedCaller||i==UINT32_MAX||!nativePauseFooterOwner(b,g[28])||!nativeHudRange(g[29],28,b.size()))return false;
 if(i<5){constexpr std::array<uint32_t,5>x{338,342,338,342,340},y{431,431,433,433,432};if(g[5]!=93||g[6]!=x[i]||g[7]!=y[i]||g[8]!=16||g[9]!=128||g[10]!=(i<4?20u:120u)||g[11]!=(i<4?23u:95u)||nativeHudU32(b,g[29])!=(i<4?12u:33u)||nativeHudU32(b,g[29]+8)||nativeHudU32(b,g[29]+16)||nativeHudU32(b,g[29]+24)||!nativeHudRange(0x4fa994,4,b.size()))return false;
  const auto pack=nativeHudU32(b,0x4fa994);if(!nativeHudRange(pack,0x18,b.size())||nativeHudU32(b,pack)!=0x006b7066u||nativeHudU32(b,pack+8)<3)return false;const auto row=uint64_t(pack)+nativeHudU32(b,pack+0x14)+0x20;return row<=UINT32_MAX&&nativeHudRange(size_t(row),4,b.size())&&nativeHudU32(b,size_t(row))==g[4];}
 // Original stage label 2E8574 selects one/two localized entries from the
 // source game's current global stage code and language flags. Capture
 // actual formatted glyphs through 2C02AC; no guessed localized strings.
 if(!nativeHudRange(0x4077d8,4,b.size())||g[6]!=432||g[7]!=20||g[8]!=64||g[9]!=127||g[10]!=100||g[11]!=0||nativeHudU32(b,g[29])!=3)return false;const auto v=nativeHudU32(b,0x4077d8),stage=(v>>22)&31;
 if(i==5)return stage>0&&stage!=18&&g[4]==stage+159&&g[5]==32; if(i==6)return stage>0&&stage!=18&&g[4]==((v>>16&1)?200u:180u)+((v>>17)&31)-1&&g[5]>=40;return stage==18&&g[4]==176&&g[5]==32;
}
}

#pragma once
// PRIVATE PROPOSAL: title sprite TEX1=0x61 linear, CLAMP=0 repeat, from
// actual ordered title/load GS states. Only used by explicit title preview.
// Palette RGBA filtering; no guessed texture padding, alpha/depth change.
#include "native_hud_scene.h"
#include <array>
#include <cmath>
namespace drakengard {
struct NativeHudTitleSampling {uint32_t maskX{},maskY{};};
inline bool nativeHudDirectLogoSource(const NativeHudSceneSubmission& d)noexcept{
 return d.sourceFunction==0x2e1604u&&d.gameCaller==0x2e4f24u&&d.archive&&d.archive->rootIndex==1075u&&
        d.entryIndex<128u&&!d.alternateQuad;
}
// Direct-logo rgbaScale.a carries the source byte, not a normalized multiplier.
// Keep this interpretation narrow so every other submission retains the
// normalized NativeHudRect contract.
inline bool nativeHudDirectLogoRawAlpha(const NativeHudSceneSubmission& d,uint8_t& raw)noexcept{
 if(!nativeHudDirectLogoSource(d))return false;
 const float value=d.rect.rgbaScale[3];
 if(!std::isfinite(value)||value<0.f||value>255.f||std::trunc(value)!=value)return false;
 raw=uint8_t(value);return true;
}
inline bool nativeHudSemanticAlphaMatches(const NativeHudSceneSubmission& d,float observed)noexcept{
 uint8_t raw{};
 if(nativeHudDirectLogoSource(d))return nativeHudDirectLogoRawAlpha(d,raw)&&observed==float(raw);
 return std::isfinite(observed)&&std::isfinite(d.rect.rgbaScale[3])&&
        observed==d.rect.rgbaScale[3]*128.f;
}
// Existing quality telemetry stores thousandths of the source alpha / 128.
// This is diagnostic metadata only; it is not used to prepare render data.
inline int nativeHudTitleAlphaMilli(const NativeHudSceneSubmission& d)noexcept{
 uint8_t raw{};
 if(nativeHudDirectLogoRawAlpha(d,raw))return int(std::lround(1000.f*float(raw)/128.f));
 return std::isfinite(d.rect.rgbaScale[3])&&d.rect.rgbaScale[3]>=0.f&&d.rect.rgbaScale[3]<=255.f/128.f?
        int(std::lround(1000.f*d.rect.rgbaScale[3])):-1;
}
inline bool nativeHudTitleSamplingSpec(const NativeHudSceneSubmission& d,NativeHudTitleSampling& out)noexcept{
 if(!d.archive||d.archive->rootIndex!=1075u||d.entryIndex>=d.archive->textures.size()||d.entryIndex>=d.archive->identities.size()||!d.contentId||d.contentId!=d.archive->identities[d.entryIndex])return false;
 // Source object+3e advances through authored archive rows52..59 while
 // subtitle/load input idles. All eight real rows share dimensions 264x40
 // and TEX0 0x20000005a5418000; candidate already proves exact source row.
 const bool original=(d.sourceFunction==0x2c04c8u&&d.gameCaller==0x2e1b4cu&&d.entryIndex==116u)||(d.sourceFunction==0x2a931cu&&((d.gameCaller==0x2e1ba4u&&d.entryIndex==119u)||(d.gameCaller==0x2e1c14u&&(d.entryIndex==0u||(d.entryIndex>=52u&&d.entryIndex<=59u)))||(d.gameCaller==0x2e1ca8u&&d.entryIndex>=52u&&d.entryIndex<=59u)||(d.gameCaller==0x2e1d60u&&d.entryIndex>=52u&&d.entryIndex<=59u)||(d.gameCaller==0x2e1db8u&&d.entryIndex==122u)||(d.gameCaller==0x2e1d00u&&(d.entryIndex==120u||d.entryIndex==121u))||((d.gameCaller==0x2e1e30u||d.gameCaller==0x2e1e8cu||d.gameCaller==0x2e1edcu)&&d.entryIndex==124u)||(d.gameCaller==0x2e1f34u&&d.entryIndex==36u)));
 const auto& t=d.archive->textures[d.entryIndex];
 // The title candidate has already proved source-selected row +1d/+3e.
 // Only the two exact full-image press-prompt callsites may use that row.
 const bool press=d.sourceFunction==0x2a931cu&&d.entryIndex<128&&!d.alternateQuad&&((d.gameCaller==0x2e1c14u&&d.rect.destination[0]==380.f&&d.rect.destination[1]==202.f)||(d.gameCaller==0x2e1ca8u&&d.rect.destination[0]==380.f&&d.rect.destination[1]==227.f)||(d.gameCaller==0x2e1d60u&&d.rect.destination[0]==380.f&&d.rect.destination[1]==252.f))&&d.rect.destination[2]==float(t.width)&&d.rect.destination[3]==float(t.height)&&d.rect.source==std::array<float,4>{0,0,float(t.width),float(t.height)};
 // fn2e1604 phase0 calls the same full-source 2a931c sprite leaf; the
 // direct replacement carries the genuine source function instead. Unlike
 // title UI crops, the logo contract is a complete original texture at 0,0.
   uint8_t directLogoAlpha{};
   const bool directLogo=nativeHudDirectLogoRawAlpha(d,directLogoAlpha)&&d.rect.destination==std::array<float,4>{}&&d.rect.source==std::array<float,4>{}&&
       d.rect.rgbaScale[0]==1.f&&d.rect.rgbaScale[1]==1.f&&d.rect.rgbaScale[2]==1.f;
  const bool logo=d.entryIndex<128&&!d.alternateQuad&&((d.sourceFunction==0x2a931cu&&d.gameCaller==0x2e17dcu&&d.rect.destination==std::array<float,4>{0,0,float(t.width),float(t.height)}&&d.rect.source==std::array<float,4>{0,0,float(t.width),float(t.height)})||directLogo);
 if((!original&&!logo&&!press)||d.rect.depth!=0xffffu)return false;const auto b=std::span<const uint8_t>(d.archive->bytes);if(!t.width||!t.height||(t.bitsPerTexel!=4&&t.bitsPerTexel!=8)||!nativeHudRange(t.entryOffset,0x40,b.size()))return false;
 const auto tex0=nativeHudU64(b,t.entryOffset+0x38);const auto tw=uint32_t((tex0>>26)&15),th=uint32_t((tex0>>30)&15),psm=uint32_t((tex0>>20)&63);if(tw>10||th>10||((tex0>>34)&1)!=1||((tex0>>35)&3)!=0||(psm!=(t.bitsPerTexel==4?20u:19u)))return false;
 const uint32_t wrapX=1u<<tw,wrapY=1u<<th;if(t.width>wrapX||t.height>wrapY)return false;
 // Source UV inset endpoints guarantee all nonzero taps lie in uploaded
 // texels. Never synthesize POT padding or clamp to non-POT width as repeat.
  const auto& s=d.rect.source;if(!directLogo){for(float x:s)if(!std::isfinite(x))return false;if(s[0]<0||s[1]<0||s[2]<1||s[3]<1||s[0]+s[2]>t.width||s[1]+s[3]>t.height)return false;}
 out={wrapX-1,wrapY-1};return true;
}
struct NativeHudTitleLinearTaps {std::array<std::array<uint32_t,2>,4> xy{};uint32_t fx{},fy{};};
inline bool nativeHudTitleLinearTaps(float u,float v,uint32_t width,uint32_t height,NativeHudTitleSampling s,NativeHudTitleLinearTaps& out)noexcept{
 if(!std::isfinite(u)||!std::isfinite(v)||std::abs(u)>65536.f||std::abs(v)>65536.f||!width||!height||s.maskX>1023||s.maskY>1023||((s.maskX+1)&s.maskX)||((s.maskY+1)&s.maskY)||width>s.maskX+1||height>s.maskY+1)return false;
 const int32_t qx=int32_t(std::floor((u-.5f)*16.f)),qy=int32_t(std::floor((v-.5f)*16.f));const auto floor16=[](int32_t q){return q>=0?q/16:-int32_t((uint32_t(-q)+15u)/16u);};const int32_t ix=floor16(qx),iy=floor16(qy);const uint32_t fx=uint32_t(qx-ix*16),fy=uint32_t(qy-iy*16);
 NativeHudTitleLinearTaps t{};t.fx=fx;t.fy=fy;for(unsigned i=0;i<4;++i){const int32_t x=ix+int32_t((i&1)&&fx),y=iy+int32_t((i&2)&&fy);t.xy[i]={uint32_t(x)&s.maskX,uint32_t(y)&s.maskY};if(t.xy[i][0]>=width||t.xy[i][1]>=height)return false;}out=t;return true;
}
inline bool sampleNativeHudTitleLinearCpu(std::span<const uint8_t> bytes,const NativeHudTexture& t,NativeHudTitleSampling s,float u,float v,std::array<uint8_t,4>& out)noexcept{
 NativeHudTitleLinearTaps taps{};if(!nativeHudTitleLinearTaps(u,v,t.width,t.height,s,taps)||!nativeHudRange(t.texelOffset,t.texelBytes,bytes.size())||!nativeHudRange(t.paletteOffset,t.paletteBytes,bytes.size())||(t.bitsPerTexel!=4&&t.bitsPerTexel!=8))return false;std::array<std::array<uint32_t,4>,4> c{};
 for(size_t i=0;i<4;++i){const auto& xy=taps.xy[i];const size_t p=size_t(xy[1])*t.width+xy[0],off=t.bitsPerTexel==4?p/2:p;if(off>=t.texelBytes)return false;uint32_t index=bytes[t.texelOffset+off];if(t.bitsPerTexel==4)index=(index>>((p&1)*4))&15u;else index=(index&0xe7u)|((index&8u)<<1u)|((index&16u)>>1u);if(index*4+4>t.paletteBytes)return false;for(unsigned k=0;k<4;++k)c[i][k]=bytes[t.paletteOffset+index*4+k];}
 for(unsigned k=0;k<4;++k){const uint32_t lo=c[0][k]*(16-taps.fx)+c[1][k]*taps.fx,hi=c[2][k]*(16-taps.fx)+c[3][k]*taps.fx;out[k]=uint8_t((lo*(16-taps.fy)+hi*taps.fy+128u)>>8u);}return true;
}
inline constexpr std::string_view nativeHudTitleLinearGlsl=R"GLSL(
// Title only: raw CLUT RGBA bilinear, 1/16 weights; hardware fractional
// rounding still diagnostic. Bit masks are verified original TEX0 TW/TH.
uniform uvec4 uTitleSampling; // mode, maskX, maskY, reserved
bool sampleNativeHudTitleLinear(vec2 uv,out uvec4 raw) {
    ivec2 q=ivec2(floor((uv-0.5)*16.0));ivec2 i=q>>4;uvec2 f=uvec2(q&15);
    uvec2 mask=uTitleSampling.yz,limit=uvec2(uTexture.w,uTextureHeight);
    uvec2 p00=uvec2(i)&mask,p10=uvec2(i+ivec2(f.x!=0u?1:0,0))&mask;
    uvec2 p01=uvec2(i+ivec2(0,f.y!=0u?1:0))&mask,p11=uvec2(i+ivec2(f.x!=0u?1:0,f.y!=0u?1:0))&mask;
    if(any(greaterThanEqual(p00,limit))||any(greaterThanEqual(p10,limit))||any(greaterThanEqual(p01,limit))||any(greaterThanEqual(p11,limit)))return false;
    uvec4 c00=sampleNativeHudRaw(uTexture.x,uTexture.y,uTexture.z,uTexture.w,p00),c10=c00,c01=c00,c11=c00;
    if(f.x!=0u)c10=sampleNativeHudRaw(uTexture.x,uTexture.y,uTexture.z,uTexture.w,p10);
    if(f.y!=0u)c01=sampleNativeHudRaw(uTexture.x,uTexture.y,uTexture.z,uTexture.w,p01);
    if(f.x!=0u&&f.y!=0u)c11=sampleNativeHudRaw(uTexture.x,uTexture.y,uTexture.z,uTexture.w,p11);
    uvec4 lo=c00*(16u-f.x)+c10*f.x,hi=c01*(16u-f.x)+c11*f.x;
    raw=(lo*(16u-f.y)+hi*f.y+uvec4(128u))>>8u;return true;
}
)GLSL";
} // namespace drakengard

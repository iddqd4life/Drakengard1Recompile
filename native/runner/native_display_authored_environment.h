#pragma once
// Decode original CPU-authored environment records, NOT GIF packets or GS
// hardware state. Values preserve source semantics; no renderer ownership is
// inferred from a successfully decoded record.
#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
namespace drakengard {
struct NativeEnvTextureAlpha {uint8_t alpha0{},alpha1{};bool zeroRgbTransparent{};};
struct NativeEnvRasterGlobal {NativeEnvTextureAlpha textureAlpha;bool perPixelBlend{},dither{},clampColor{},usePrimitiveAttrs{};uint8_t scanMask{};std::array<int8_t,16> ditherMatrix{};uint32_t authoredMatrixSelector{};};
struct NativeEnvAlphaDepth {bool alphaTest{},destAlphaTest{},destAlphaHigh{},depthTest{};uint8_t alphaCompare{},alphaReference{},alphaFail{},depthCompare{};};
struct NativeEnvTargetState {uint16_t colorBase{},depthBase{};uint8_t rowBlocks{},colorFormat{},depthFormat{};uint32_t colorWriteMask{};bool depthWriteDisabled{};};
struct NativeEnvClip {uint16_t x0{},x1{},y0{},y1{},originXq4{},originYq4{};};
struct NativeEnvBlend {uint8_t sourceA{},sourceB{},sourceFactor{},sourceD{},fixedAlpha{};};
struct NativeEnvSampler {uint8_t uMode{},vMode{};uint16_t uMin{},uMax{},vMin{},vMax{};};
struct NativeEnvContext {uint32_t context{};bool forceAlphaHigh{};NativeEnvAlphaDepth test;NativeEnvTargetState target;NativeEnvClip clip;NativeEnvBlend blend;NativeEnvSampler sampler;};
struct NativeEnvAuthoredState {NativeEnvRasterGlobal resolveGlobal{},drawGlobal{};NativeEnvContext resolve{},draw0{},draw1{};uint32_t fieldWidth{},fieldHeight{},drawWidth{},drawHeight{};std::array<uint8_t,4> clearRgba{};uint64_t clearQ{};bool clearEnabled{};};
inline uint64_t nativeEnvField(std::span<const uint8_t> ram,uint32_t a)noexcept{uint64_t v{};std::memcpy(&v,ram.data()+a,8);return v;}
inline uint32_t nativeEnvWord(std::span<const uint8_t> ram,uint32_t a)noexcept{uint32_t v{};std::memcpy(&v,ram.data()+a,4);return v;}
inline NativeEnvRasterGlobal nativeEnvGlobal(std::span<const uint8_t> r,uint32_t m,uint32_t b)noexcept{
 const auto t=nativeEnvField(r,m+b);const uint32_t sel=nativeEnvWord(r,m+b+0x30);const uint64_t matrix=sel==0?0x1504736204156273ull:sel==1?0x1504041515040415ull:0x7362627373626273ull;
 NativeEnvRasterGlobal g{{uint8_t(t),uint8_t(t>>32),bool(t&(1ull<<15))},bool(nativeEnvField(r,m+b+8)&1),bool(nativeEnvField(r,m+b+16)&1),bool(nativeEnvField(r,m+b+24)&1),bool(nativeEnvField(r,m+b+32)&1),uint8_t(nativeEnvField(r,m+b+40)&3),{},sel};
 for(size_t i=0;i<16;++i){const int v=(matrix>>(i*4))&7;g.ditherMatrix[i]=int8_t(v>=4?v-8:v);}return g;
}
inline NativeEnvContext nativeEnvContext(std::span<const uint8_t> r,uint32_t env,uint32_t blend)noexcept{
 auto q=[&](uint32_t o){return nativeEnvField(r,env+o);};const uint64_t t=q(8),z=q(16),f=q(24),s=q(32),xy=q(40),a=nativeEnvField(r,blend),c=nativeEnvField(r,blend+8);
 NativeEnvContext out{};out.context=nativeEnvWord(r,env+48);out.forceAlphaHigh=bool(q(0)&1);
 out.test={bool(t&1),bool(t&(1ull<<14)),bool(t&(1ull<<15)),bool(t&(1ull<<16)),uint8_t((t>>1)&7),uint8_t((t>>4)&255),uint8_t((t>>12)&3),uint8_t((t>>17)&3)};
 out.target={uint16_t(f&0x1ff),uint16_t(z&0x1ff),uint8_t((f>>16)&63),uint8_t((f>>24)&63),uint8_t((z>>24)&15),uint32_t(f>>32),bool(z&(1ull<<32))};
 out.clip={uint16_t(s&2047),uint16_t((s>>16)&2047),uint16_t((s>>32)&2047),uint16_t((s>>48)&2047),uint16_t(xy),uint16_t(xy>>32)};
 out.blend={uint8_t(a&3),uint8_t((a>>2)&3),uint8_t((a>>4)&3),uint8_t((a>>6)&3),uint8_t(a>>32)};
 out.sampler={uint8_t(c&3),uint8_t((c>>2)&3),uint16_t((c>>4)&1023),uint16_t((c>>14)&1023),uint16_t((c>>24)&1023),uint16_t((c>>34)&1023)};return out;
}
inline std::optional<NativeEnvAuthoredState> readNativeEnvAuthoredState(std::span<const uint8_t> r,uint32_t m)noexcept{
 if(m!=0x4f57d0u||r.size()!=0x2000000u)return {};NativeEnvAuthoredState n{};n.resolveGlobal=nativeEnvGlobal(r,m,0x1108);n.drawGlobal=nativeEnvGlobal(r,m,0x1190);
 n.resolve=nativeEnvContext(r,m+0x1140,m+0x1178);n.draw0=nativeEnvContext(r,m+0x11c8,m+0x1238);n.draw1=nativeEnvContext(r,m+0x1200,m+0x1250);
 if(n.resolve.context>1||n.draw0.context>1||n.draw1.context>1||n.draw0.context==n.draw1.context)return {};
 n.fieldWidth=nativeEnvWord(r,m+0x1020);n.fieldHeight=nativeEnvWord(r,m+0x1024);n.drawWidth=nativeEnvWord(r,m+0x1040);n.drawHeight=nativeEnvWord(r,m+0x1044);const auto color=nativeEnvField(r,m+0xff8);for(size_t i=0;i<4;++i)n.clearRgba[i]=uint8_t(color>>(8*i));n.clearQ=color>>32;n.clearEnabled=nativeEnvWord(r,m+0xfe8)==1;return n;
}
}

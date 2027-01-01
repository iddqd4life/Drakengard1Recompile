#pragma once
#include <array>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <vector>
namespace drakengard {
// Original CSpEffectParticle vtable render entry 21CE34. Asset producer
// 21DCC8 -> 21DD84/2A8228 registers original static wZIM 4611C0[0]
// into gp-1408, used at 21CEF4; not an emulated texture or framebuffer.
struct NativeSpParticleAsset {
 std::array<uint8_t,1024> indices{},clut{};
};
struct NativeSpParticleSource {std::array<float,4> position{};float size{};};
struct NativeSpParticleBatch {
 uint32_t object{},rgba[3]{},radiusLimit{};
 float alpha{};uint64_t blend{};
 std::array<float,16> camera{};
 std::array<float,4> lower{},upper{};
 std::vector<NativeSpParticleSource> points;
 std::shared_ptr<const NativeSpParticleAsset> asset;
};
inline uint32_t nativeSpRead32(std::span<const uint8_t> b,size_t a){uint32_t x{};std::memcpy(&x,b.data()+a,4);return x;}
inline uint64_t nativeSpRead64(std::span<const uint8_t> b,size_t a){uint64_t x{};std::memcpy(&x,b.data()+a,8);return x;}
inline bool nativeSpRange(std::span<const uint8_t> b,size_t a,size_t n){return a<=b.size()&&n<=b.size()-a;}
inline std::shared_ptr<const NativeSpParticleAsset> nativeSpParticleAsset(std::span<const uint8_t> b){
 constexpr size_t z=0x4611c0u;
 if(!nativeSpRange(b,z,0xa20)||nativeSpRead32(b,z)!=0x4d495a77u||nativeSpRead32(b,z+8)!=1||nativeSpRead32(b,z+0x10)!=0x20||nativeSpRead32(b,z+0x2c)!=0x00200020u||nativeSpRead32(b,z+0x34)!=1024||nativeSpRead32(b,z+0x48)!=0x580||nativeSpRead32(b,z+0x4c)!=1024||((nativeSpRead64(b,z+0x38)>>20)&63)!=19)return {};
 auto a=std::make_shared<NativeSpParticleAsset>();std::copy_n(b.begin()+z+0x160,1024,a->indices.begin());std::copy_n(b.begin()+z+0x620,1024,a->clut.begin());auto digest=[](const auto& arr){uint64_t h=14695981039346656037ull;for(uint8_t x:arr)h=(h^x)*1099511628211ull;return h;};if(digest(a->indices)!=0x372f633e011fb951ull||digest(a->clut)!=0x19ada359b3acf81aull)return {};return a;
}
inline bool nativeSpParticleInputs(std::span<const uint8_t> ram,uint32_t object,uint32_t gp,NativeSpParticleBatch& out){
 if(!nativeSpRange(ram,object,0x5d0)||gp!=0x572c70u||!nativeSpRange(ram,0x4f6ec0,64)||!nativeSpRange(ram,0x5ecc20,32)||!nativeSpRange(ram,gp-0x1408u,8))return false;
 const auto n=nativeSpRead32(ram,object+0x20);if(n>43u)return false; // fixed object particle array ends before color params at +598.
 NativeSpParticleBatch x;x.object=object;if(!n){out=std::move(x);return true;}
 const auto tex0=nativeSpRead64(ram,gp-0x1408u);
 // Actual source wZIM material, indexed 32x32 modulated RGBA and atlas
 // relocation as specified by source 21DD84 (texture base 3840/palette 3780).
 constexpr uint64_t mask=0x3fffull|(0x3fffull<<37);
 if((tex0&mask)!=(0x3840ull|(0x3780ull<<37))||
     ((tex0>>20)&63)!=19||((tex0>>26)&15)!=5||((tex0>>30)&15)!=5||((tex0>>34)&7)!=1)return false;
 x.asset=nativeSpParticleAsset(ram);if(!x.asset)return false;
 x.blend=nativeSpRead64(ram,object+0x5c8); // source ALPHA register data, exact selectors
 if((x.blend&~0xff000000ffull)||((x.blend&3)==3)||(((x.blend>>2)&3)==3)||(((x.blend>>4)&3)==3)||(((x.blend>>6)&3)==3))return false;
 for(unsigned i=0;i<3;++i){x.rgba[i]=nativeSpRead32(ram,object+0x5b0+4*i)&255u;}
 x.alpha=std::bit_cast<float>(nativeSpRead32(ram,object+0x5a0));x.radiusLimit=nativeSpRead32(ram,object+0x5c0);
 std::memcpy(x.camera.data(),ram.data()+0x4f6ec0,64);std::memcpy(x.lower.data(),ram.data()+0x5ecc20,16);std::memcpy(x.upper.data(),ram.data()+0x5ecc30,16);
 auto finite=[](const auto& a){for(float f:a)if(!std::isfinite(f))return false;return true;};
 if(!std::isfinite(x.alpha)||x.alpha<0||x.alpha>255||x.radiusLimit>0x7ffffu||!finite(x.camera)||!finite(x.lower)||!finite(x.upper))return false;
 x.points.reserve(n);for(uint32_t i=0;i<n;++i){NativeSpParticleSource p;const auto a=object+0x30u+32*i;std::memcpy(p.position.data(),ram.data()+a,16);p.size=std::bit_cast<float>(nativeSpRead32(ram,a+0x1c));if(!finite(p.position)||!std::isfinite(p.size)||p.size<0)return false;x.points.push_back(p);}
 out=std::move(x);return true;
}
}



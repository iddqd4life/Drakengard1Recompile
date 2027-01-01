#pragma once
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <optional>
namespace drakengard {
inline bool nativeSpriteExactCornersEnabled()noexcept {
 static const bool e=[] {const char* q=std::getenv("DRAKENGARD_NATIVE_SPRITE_EXACT_CORNERS");return q&&q[0]=='1'&&q[1]=='\0';}();return e;
}
// CPU-side admission only. Keep the same bounds and finite/range checks as
// nativeSpriteExactCorners without evaluating any corners or trigonometry.
inline bool nativeSpriteExactCornersAdmitted(int32_t x,int32_t y,int32_t w,int32_t h,int32_t ox,int32_t oy,float sx,float sy,float angle,bool rotate)noexcept {
 if(w<=0||h<=0||w>65535||h>65535||std::abs(int64_t(x))>65535||std::abs(int64_t(y))>65535||std::abs(int64_t(ox))>65535||std::abs(int64_t(oy))>65535||!std::isfinite(sx)||!std::isfinite(sy)||std::abs(sx)>64.f||std::abs(sy)>64.f)return false;
 if(!rotate)return true;
 const uint32_t a=std::bit_cast<uint32_t>(angle)&0x7fffffffu;
 return std::isfinite(angle)&&a<=0x43490f80u;
}
// Scalar graphics math from original 2F7448/2F7548, 2FB0C0/2FBA78 and
// 2F9BE0 through 2F9E98. Normal finite UI angles through |x|<=201.061 are
// covered; huge-angle reducer 2FB210 is deliberately not admitted yet.
// Explicit separate source operations; no contraction into host FMA.
namespace nativeSpriteMath {
inline constexpr float bits(uint32_t x){return std::bit_cast<float>(x);}
inline constexpr uint32_t word(float x){return std::bit_cast<uint32_t>(x);}
inline float normal(float x){return (word(x)&0x7f800000u)?x:bits(word(x)&0x80000000u);}
inline float add(float x,float y){volatile float r=x+y;return normal(r);}
inline float sub(float x,float y){volatile float r=x-y;return normal(r);}
inline float mul(float x,float y){volatile float r=x*y;return normal(r);}
inline float neg(float x){return bits(word(x)^0x80000000u);}
inline float cosKernel(float x,float y){
 const uint32_t a=word(x)&0x7fffffff;
 if(a<=0x31ffffff)return 1.f;
 const float z=mul(x,x);
 float p=bits(0xad47d74e);
 for(uint32_t c:{0x310f74f5u,0xb493f27bu,0x37d00d00u,0xbab60b60u,0x3d2aaaaau})p=add(mul(z,p),bits(c));
 const float zp=mul(z,p),t=sub(mul(z,zp),mul(x,y)),h=mul(z,.5f);
 if(a<=0x3e999999)return sub(1.f,sub(h,t));
 const float q=a>0x3f480000?bits(0x3e900000):bits(a-0x01000000u);
 return sub(sub(1.f,q),sub(sub(h,q),t));
}
inline float sinKernel(float x,float y,bool tail){
 const uint32_t a=word(x)&0x7fffffff;
 if(a<=0x31ffffff)return x;
 const float z=mul(x,x),v=mul(z,x);
 float p=bits(0x2f2ec9d2);
 for(uint32_t c:{0xb2d72f34u,0x3638ef1au,0xb9500d01u,0x3c088889u})p=add(mul(z,p),bits(c));
 const float s1=bits(0xbe2aaaaa);
 if(!tail)return add(x,mul(v,add(mul(z,p),s1)));
 return sub(x,sub(sub(mul(z,sub(mul(y,.5f),mul(v,p))),y),mul(v,s1)));
}
struct Reduced {float x{},y{};int n{};};
inline std::optional<Reduced> reduce(float x){
 const uint32_t k=word(x)&0x7fffffff;const bool negative=word(x)>>31;
 if(k<=0x3f490fd8)return Reduced{x,0.f,0};
 const float p1=bits(0x3fc90f80),p1t=bits(0x37354442),p2=bits(0x373543ff),p2t=bits(0x2e85a308);
 if(k<=0x4016cbe3){
  float z=negative?add(x,p1):sub(x,p1);float d=p1t;
  if((k&0xfffffff0u)==0x3fc90fd0){z=negative?add(z,p2):sub(z,p2);d=p2t;}
  float y0=negative?add(z,d):sub(z,d);
  return Reduced{y0,negative?add(sub(z,y0),d):sub(sub(z,y0),d),negative?-1:1};
 }
 if(k>0x43490f80)return {};
 // Exact original 32-entry table at ELF VA 567C6C (first unused entry retained).
 constexpr std::array<uint32_t,32> table{0x6b,0x3fc90f00,0x40490f00,0x4096cb00,0x40c90f00,0x40fb5300,0x4116cb00,0x412fed00,0x41490f00,0x41623100,0x417b5300,0x418a3a00,0x4196cb00,0x41a35c00,0x41afed00,0x41bc7e00,0x41c90f00,0x41d5a000,0x41e23100,0x41eec200,0x41fb5300,0x4203f200,0x420a3a00,0x42108300,0x4216cb00,0x421d1400,0x42235c00,0x4229a500,0x422fed00,0x42363600,0x423c7e00,0x4242c700};
 const float a=bits(k);const int n=int(add(mul(a,bits(0x3f22f984)),.5f));const float nf=float(n);
 float z=sub(a,mul(nf,p1)),w=mul(nf,p1t),y0=sub(z,w);
 auto loss=[&](float v){return int(k>>23)-int((word(v)>>23)&255);};
 if((n>=32||(k&0xffffff00u)==table[size_t(n)])&&loss(y0)>=9){
  const float t=z;w=mul(nf,p2);z=sub(z,w);w=sub(mul(nf,p2t),sub(sub(t,z),w));y0=sub(z,w);
  if(loss(y0)>=26){const float q=z;w=mul(nf,bits(0x2e85a300));z=sub(z,w);w=sub(mul(nf,bits(0x248d3131)),sub(sub(q,z),w));y0=sub(z,w);}
 }
 const float y1=sub(sub(z,y0),w);
 return negative?Reduced{neg(y0),neg(y1),-n}:Reduced{y0,y1,n};
}
struct SinCos {float s{},c{};};
inline std::optional<SinCos> sinCos(float x){
 auto r=reduce(x);if(!r)return {};
 const bool tail=(word(x)&0x7fffffffu)>0x3f490fd8;
 const float s=sinKernel(r->x,r->y,tail),c=cosKernel(r->x,r->y);
 switch(unsigned(r->n)&3u){case 0:return SinCos{s,c};case 1:return SinCos{c,neg(s)};case 2:return SinCos{neg(s),neg(c)};default:return SinCos{neg(c),s};}
}
}
struct NativeSpriteCorners {std::array<float,4> x{},y{};};
// 2A9754 / 2C04C8 / 2C0C28 original authored integer anchor and independently
// scaled edges; 2A77A0 and 2C03E8 perform the second quantization after rotation.
inline std::optional<NativeSpriteCorners> nativeSpriteExactCorners(int32_t x,int32_t y,int32_t w,int32_t h,int32_t ox,int32_t oy,float sx,float sy,float angle,bool rotate){
 using namespace nativeSpriteMath;
 if(w<=0||h<=0||w>65535||h>65535||std::abs(int64_t(x))>65535||std::abs(int64_t(y))>65535||std::abs(int64_t(ox))>65535||std::abs(int64_t(oy))>65535||!std::isfinite(sx)||!std::isfinite(sy)||std::abs(sx)>64.f||std::abs(sy)>64.f)return {};
 auto trig=rotate?sinCos(angle):std::optional<SinCos>{SinCos{0.f,1.f}};if(!trig)return {};
 NativeSpriteCorners r{};
 for(unsigned i=0;i<4;++i){
  const int32_t px=int32_t(add(float(x),mul(float(ox+(i&1?w:0)),sx))),py=int32_t(add(float(y),mul(float(oy+(i&2?h:0)),sy)));
  if(!rotate){r.x[i]=float(px);r.y[i]=float(py);continue;}
  const float dx=float(px-x),dy=float(py-y),c=trig->c,s=trig->s;
  r.x[i]=float(int32_t(add(add(mul(c,dx),mul(s,dy)),float(x))));
  r.y[i]=float(int32_t(add(add(mul(neg(s),dx),mul(c,dy)),float(y))));
 }
 return r;
}
}

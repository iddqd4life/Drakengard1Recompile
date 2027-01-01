#pragma once
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include "native_hit_source_receipt.h"
#include <mutex>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <vector>
namespace drakengard {
// 23AE38 original texture registration, before 2A8228 constructs any
// packet. Parse authored wZIM descriptor table and pixel/palette payload.
// Runtime TEX0 relocation addresses are not the resource identity.
struct NativeBillboardAtlas {
 uint32_t source{},descriptor{},id{},width{},height{},bits{};uint64_t originalTex0{},hash{};
 std::vector<uint8_t> indices,clut;
};
inline bool particleAtlasRange(std::span<const uint8_t> b,uint64_t p,uint64_t n){return p<=b.size()&&n<=b.size()-p;}
inline uint32_t particleAtlasRead32(std::span<const uint8_t> b,size_t p){uint32_t x{};std::memcpy(&x,b.data()+p,4);return x;}
inline uint64_t particleAtlasRead64(std::span<const uint8_t> b,size_t p){uint64_t x{};std::memcpy(&x,b.data()+p,8);return x;}
inline uint16_t particleAtlasRead16(std::span<const uint8_t> b,size_t p){uint16_t x{};std::memcpy(&x,b.data()+p,2);return x;}
inline std::shared_ptr<const NativeBillboardAtlas> parseNativeBillboardAtlas(std::span<const uint8_t> ram,uint32_t source,uint32_t id){
 if(id>=256||!particleAtlasRange(ram,source,32)||particleAtlasRead32(ram,source)!=0x4d495a77u)return {};
 const uint32_t n=particleAtlasRead32(ram,source+8),palN=particleAtlasRead32(ram,source+12),table=particleAtlasRead32(ram,source+16),palTable=particleAtlasRead32(ram,source+20);
 if(!n||n>256||!palN||palN>256||table<32||palTable<table+n*40u||!particleAtlasRange(ram,uint64_t(source)+table,uint64_t(n)*40)||!particleAtlasRange(ram,uint64_t(source)+palTable,uint64_t(palN)*16))return {};
 const uint32_t d=source+table,pi=particleAtlasRead16(ram,d+4);if(pi>=palN)return {};
 const uint32_t p=source+palTable+pi*16,td=particleAtlasRead32(ram,d),tn=particleAtlasRead32(ram,d+20),pd=particleAtlasRead32(ram,p),pn=particleAtlasRead32(ram,p+4);
 const uint32_t w=particleAtlasRead16(ram,d+12),h=particleAtlasRead16(ram,d+14);const uint64_t tex0=particleAtlasRead64(ram,d+24);
 const uint32_t psm=(tex0>>20)&63,bits=psm==20?4u:psm==19?8u:0u;
 if(!bits||!w||!h||w>1024||h>1024||w!=(1u<<((tex0>>26)&15))||h!=(1u<<((tex0>>30)&15))||((tex0>>34)&7)!=1||((tex0>>51)&0x3ff)!=0u||
    tn!=((uint64_t(w)*h*bits/8+15)&~uint64_t(15))||pn!=(bits==4?64u:1024u)||td<palTable+palN*16||pd<td||!particleAtlasRange(ram,uint64_t(source)+td+0xa0,tn)||!particleAtlasRange(ram,uint64_t(source)+pd+0xa0,pn))return {};
 auto a=std::make_shared<NativeBillboardAtlas>();a->source=source;a->descriptor=d;a->id=id;a->width=w;a->height=h;a->bits=bits;a->originalTex0=tex0;
 a->indices.assign(ram.begin()+source+td+0xa0,ram.begin()+source+td+0xa0+tn);a->clut.assign(ram.begin()+source+pd+0xa0,ram.begin()+source+pd+0xa0+pn);
 uint64_t hash=14695981039346656037ull;for(auto b:a->indices)hash=(hash^b)*1099511628211ull;for(auto b:a->clut)hash=(hash^b)*1099511628211ull;a->hash=hash;return a;
}
inline bool nativeBillboardReceiptEnabled(){static const bool on=[](){auto* q=std::getenv("DRAKENGARD_NATIVE_BILLBOARD_TRACE");return q&&q[0]=='1'&&!q[1];}();return on;}
inline bool nativeBillboardBlendSupported(uint64_t a){return a==0x42u||a==0x44u||a==0x48u;} // exact authored 46a3a0 entries 0,1,2
inline void nativeBillboardReceipt(const char* reason,uint32_t id,uint64_t a=0,uint64_t b=0,uint64_t c=0,uint64_t d=0){
 if(!nativeBillboardReceiptEnabled())return;static unsigned n=0;if(n++>=48)return;
 std::fprintf(stderr,"[native-billboard-receipt] reason=%s id=%u a=%llx b=%llx c=%llx d=%llx\n",reason,id,(unsigned long long)a,(unsigned long long)b,(unsigned long long)c,(unsigned long long)d);
}
class NativeBillboardAtlasRegistry {
 mutable std::mutex mutex_;std::array<std::shared_ptr<const NativeBillboardAtlas>,256> assets_{};
public:
 bool registerSource(std::span<const uint8_t> ram,uint32_t manager,uint32_t source,uint32_t id){
  if(manager!=0x63c200u||id>=assets_.size())return false;
  auto asset=parseNativeBillboardAtlas(ram,source,id);std::lock_guard lock(mutex_);assets_[id]=asset;
  static unsigned logs{};if(logs<32||logs%120==0)std::fprintf(stderr,"[native-particle-atlas-source] id=%u admitted=%u width=%u height=%u bits=%u hash=%llx\n",id,unsigned(bool(asset)),asset?asset->width:0,asset?asset->height:0,asset?asset->bits:0,(unsigned long long)(asset?asset->hash:0ull));++logs;return bool(asset);
 }
 std::shared_ptr<const NativeBillboardAtlas> resolve(std::span<const uint8_t> ram,uint32_t id,uint64_t liveTex0)const{
  if(id>=assets_.size()){nativeBillboardReceipt("atlas-id",id,liveTex0);return {};}std::lock_guard lock(mutex_);auto a=assets_[id];if(!a||!particleAtlasRange(ram,a->descriptor+24,8)){nativeBillboardReceipt("atlas-missing",id,liveTex0);return {};}
  const uint64_t current=particleAtlasRead64(ram,a->descriptor+24);
  // Descriptor may relocate texture/CLUT bases, but live emitter must match
  // the current registered descriptor's texture state. Ignore CLD action bits.
  constexpr uint64_t mask=~(7ull<<61);
  if((current&mask)!=(liveTex0&mask)){nativeBillboardReceipt("atlas-state",id,current,liveTex0,a->originalTex0,a->descriptor);return {};}
  return a;
 }
};
inline NativeBillboardAtlasRegistry nativeBillboardAtlasRegistry;
struct NativeBillboardAcceptedQuad {uint32_t sourceIndex{},depth{};std::array<float,16> corners{};};
struct NativeBillboardParticleBatch {
 uint32_t queue{},queueOrdinal{},slot{},sourceCount{},acceptedCount{},rgba{};NativeHitBinding hit{};
 uint64_t blend{},clamp{};
 std::array<float,16> camera{};
 float size{},angle{},cameraScale{};
 std::array<uint16_t,4> uv{};
 uint32_t inputPoints{};std::vector<std::array<int16_t,4>> points;std::vector<NativeBillboardAcceptedQuad> acceptedQuads;
 std::shared_ptr<const NativeBillboardAtlas> asset;
 bool groundDecal{},direct{},environmentFire{};float sortKey{};
};
inline bool nativeBillboardInputs(std::span<const uint8_t> ram,uint32_t emitter,float cameraScale,uint32_t queue,uint32_t count,const float* matrix,NativeBillboardParticleBatch& out){
 if(!queue||!count||count>256||!matrix||!particleAtlasRange(ram,emitter,0x50)){nativeBillboardReceipt("input",0,emitter,std::bit_cast<uint32_t>(cameraScale),queue,count);return false;}
 const uint32_t id=particleAtlasRead32(ram,emitter+0x2c),selector=particleAtlasRead32(ram,emitter+0x28);if(selector>=3||!particleAtlasRange(ram,0x46a3a0u+selector*8u,8)){nativeBillboardReceipt("selector",id,selector);return false;}
 const auto material=particleAtlasRead64(ram,emitter+0x30);auto asset=nativeBillboardAtlasRegistry.resolve(ram,id,material);if(!asset)return false;
 NativeBillboardParticleBatch b;b.hit=nativeHitBinding(emitter,id);b.asset=std::move(asset);b.queue=queue;b.sourceCount=count;b.rgba=particleAtlasRead32(ram,emitter+0x1c);b.blend=particleAtlasRead64(ram,0x46a3a0u+selector*8u);b.clamp=particleAtlasRead64(ram,emitter+0x38);
 if(!nativeBillboardBlendSupported(b.blend)||b.clamp!=0){nativeBillboardReceipt("material",id,b.blend,b.clamp,material,selector);return false;}
 b.size=std::bit_cast<float>(particleAtlasRead32(ram,emitter+0x44));b.angle=std::bit_cast<float>(particleAtlasRead32(ram,emitter+0x48));b.cameraScale=cameraScale; // authored vf29.x loaded by 23EB4C from scratchpad camera object
 std::copy_n(matrix,16,b.camera.begin());if(!std::isfinite(b.size)||!std::isfinite(b.angle)||!std::isfinite(b.cameraScale)||std::abs(b.angle)>65536||!std::all_of(b.camera.begin(),b.camera.end(),[](float v){return std::isfinite(v);})){nativeBillboardReceipt("float",id,particleAtlasRead32(ram,emitter+0x44),particleAtlasRead32(ram,emitter+0x48),std::bit_cast<uint32_t>(cameraScale));return false;}
 for(unsigned i=0;i<4;++i)b.uv[i]=particleAtlasRead16(ram,emitter+0x20+i*2);if(b.uv[0]>=b.uv[2]||b.uv[1]>=b.uv[3]||b.uv[2]>b.asset->width*16||b.uv[3]>b.asset->height*16){nativeBillboardReceipt("uv",id,uint64_t(b.uv[0])<<32|b.uv[1],uint64_t(b.uv[2])<<32|b.uv[3],b.asset->width,b.asset->height);return false;}
 nativeBillboardReceipt("input-ok",id,b.blend,b.clamp,count,material);out=std::move(b);return true;
}
// 23EB60..23ECA4: independently project authored billboard centers/corners.
// First direct scope is an entire emitter with no clipping-boundary ambiguity.
inline bool nativeBillboardDirectProject(NativeBillboardParticleBatch& b,std::span<const uint8_t> ram,uint32_t points,float c,float s){
 if(!b.sourceCount||!particleAtlasRange(ram,points,b.sourceCount*8u)||!std::isfinite(c)||!std::isfinite(s)||b.size<=0.f||b.cameraScale<=0.f)return false;
 b.inputPoints=points;b.acceptedQuads.clear();b.acceptedQuads.reserve(b.sourceCount);
 for(uint32_t n=0;n<b.sourceCount;n++){
  std::array<int16_t,4> src{};std::memcpy(src.data(),ram.data()+points+n*8,8);const float x=float(src[0])/32768.f,y=float(src[1])/32768.f,z=float(src[2])/32768.f;std::array<float,4> v{};
  for(unsigned i=0;i<4;i++){const auto* a=b.camera.data();v[i]=((a[i]*x+a[4+i]*y)+a[8+i]*z)+a[12+i];}
  if(!std::isfinite(v[3])||v[3]<=0.f)return false;const float q=1.f/v[3];for(unsigned i=0;i<3;i++)v[i]*=q;
  const float radius=b.cameraScale*(b.size*q);const float dx=c*radius,dy=s*radius,rx=(-s)*radius,ry=c*radius;
  const std::array<float,4> xs{v[0]-dx,v[0]-rx,v[0]+rx,v[0]+dx},ys{v[1]-dy,v[1]-ry,v[1]+ry,v[1]+dy};
  const float zz=v[2]*16.f,ww=v[3]*16.f;if(!std::isfinite(zz)||!std::isfinite(ww)||zz<2.f||ww<2.f||zz>=2147483520.f||ww>=2147483520.f)return false;
  NativeBillboardAcceptedQuad a;a.sourceIndex=n;a.depth=(uint32_t(zz)>>4)&0xffffffu;
  for(unsigned i=0;i<4;i++){const float xx=xs[i]*16.f,yy=ys[i]*16.f;if(!std::isfinite(xx)||!std::isfinite(yy)||xx<2.f||yy<2.f||xx>=65408.f||yy>=65408.f)return false;a.corners[4*i]=float(uint32_t(xx));a.corners[4*i+1]=float(uint32_t(yy));a.corners[4*i+2]=float(a.depth);a.corners[4*i+3]=1.f;}
  b.acceptedQuads.push_back(a);
 }
 b.acceptedCount=uint32_t(b.acceptedQuads.size());return b.acceptedCount==b.sourceCount;
}
inline uint64_t nativeBillboardDirectDigest(const NativeBillboardParticleBatch& b){uint64_t h=14695981039346656037ull;auto mix=[&](uint64_t v){for(int i=0;i<8;i++){h=(h^(v&255))*1099511628211ull;v>>=8;}};mix(b.queue);mix(b.queueOrdinal);mix(b.sourceCount);mix(b.acceptedCount);mix(b.rgba);mix(b.blend);mix(b.clamp);mix(b.asset->id);mix(b.asset->hash);mix(std::bit_cast<uint32_t>(b.sortKey));for(auto v:b.uv)mix(v);for(const auto& v:b.acceptedQuads){mix(v.sourceIndex);mix(v.depth);for(float x:v.corners)mix(std::bit_cast<uint32_t>(x));}return h;}

}

